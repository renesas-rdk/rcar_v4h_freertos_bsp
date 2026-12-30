/*
 * Copyright (c) 2026 Renesas Electronics Corporation
 *
 * SPDX-License-Identifier: MIT
 *
 * This file uses the KickCAT EtherCAT master stack (https://github.com/leducp/KickCAT),
 * which is licensed separately under the CeCILL-C Free Software License Agreement v1.0.
 * KickCAT is not part of this file; see libraries/ethercat_kickcat/LICENSE_KickCAT.
 */

// KickCAT timing and delay test on CR52/FreeRTOS over the polling AVB0 socket, for the RZ/T2N
// SOES sample slave (rzt2n_soes_data_process). Same phases and defaults as the Ubuntu master
// kickcat_master_timing_ubuntu, so the two logs compare line by line:
//   1. RTT    (PRE_OP)  round trip of one FPRD datagram, master send -> receive
//   2. DC     (PRE_OP)  slave ESC timestamps: entry port, ESC internal delay, slave clock drift
//                       against the CR52 generic timer
//   3. CYCLIC (OP)      process data cycle: wake-up lateness, period jitter, exchange time
//                       (LRD + LWR + error counters), deadline misses, lost frames. The first
//                       TIMING_WARMUP cycles after OP run on the same grid but are not measured:
//                       the slave can answer them with a wrong working counter while its process
//                       data starts. Their errors go on a WARMUP line and do not fail the run.
// Every result line starts with [TIME]; the run ends with [TIME] RESULT: PASS|FAIL.
// The cycle is released by busy-waiting on the generic timer (CNTVCT), so lateness is the
// polling granularity plus anything that delays the task.
#include <cstdio>
#include <cstring>
#include <cerrno>
#include <memory>
#include <vector>
#include <string>
#include <algorithm>
#include <exception>
#include <typeinfo>
#include <sys/time.h>

#include "FreeRTOS.h"
#include "task.h"
#include "serial/r_serial.h"

#include "kickcat/AbstractSocket.h"
#include "kickcat/SocketNull.h"
#include "kickcat/Link.h"
#include "kickcat/Bus.h"
#include "kickcat/Error.h"
#include "kickcat/OS/Time.h"
#include "ethercat_kickcat/ethercat_kickcat_mac.h"
#include "ethercat_kickcat/cr52_link.h"

#include MARKER_H

using namespace kickcat;

#ifndef TIMING_CYCLE_US
#define TIMING_CYCLE_US 1000U
#endif
#ifndef TIMING_CYCLES
#define TIMING_CYCLES 10000U
#endif
#ifndef TIMING_WARMUP
#define TIMING_WARMUP 10U
#endif
#ifndef TIMING_RTT_SAMPLES
#define TIMING_RTT_SAMPLES 2000U
#endif
#ifndef TIMING_DC_SAMPLES
#define TIMING_DC_SAMPLES 200U
#endif
#ifndef TIMING_DRIFT_MS
#define TIMING_DRIFT_MS 2000U
#endif

namespace
{
    constexpr uint32_t RZT2_VENDOR  = 0x00000766;
    constexpr uint32_t RZT2_PRODUCT = 0x00000800;

    uint32_t g_tx_frames = 0, g_rx_frames = 0, g_rx_timeouts = 0, g_rx_foreign = 0;

    void kc_put_dec(uint32_t v) { char b[11]; int n = 10; b[n] = 0; do { b[--n] = '0' + v % 10; v /= 10; } while (v); kc_put(b + n); }

    class Cr52Socket final : public AbstractSocket
    {
    public:
        void open(std::string const&) override {}
        void setTimeout(nanoseconds t) override { timeout_ = t; }
        void close() noexcept override {}
        int32_t read(void* frame, int32_t size) override
        {
            uint64_t ticks = static_cast<uint64_t>(timeout_.count() < 0 ? 0 : timeout_.count()) * mac_cntfrq() / 1000000000ULL;
            const uint64_t t_start = mac_ticks();
            for (;;)
            {
                const uint64_t used = mac_ticks() - t_start;
                const uint64_t left = (used >= ticks) ? 0 : (ticks - used);
                int n = mac_rx(static_cast<uint8_t*>(frame), size, left);
                if (n > 0)
                {
                    /* keep EtherCAT only; destination (unicast or broadcast) and source MAC are not used */
                    if (kc_rx_accept(static_cast<const uint8_t*>(frame), n, g_mac)) { g_rx_frames++; return n; }
                    g_rx_foreign++;
                    if (used < ticks) { continue; }
                }
                break;
            }
            g_rx_timeouts++;
            if (g_rx_timeouts <= 3U) { mac_rx_report(); }   /* first timeouts only: counters help to see why nothing arrived */
            return -EAGAIN;
        }
        int32_t write(void const* frame, int32_t size) override
        {
            int n = mac_tx(static_cast<uint8_t const*>(frame), size);
            if (n > 0) { g_tx_frames++; }
            return n;
        }
    private:
        nanoseconds timeout_{10ms};
    };

    uint64_t ticks_to_ns(uint64_t t) { uint64_t f = mac_cntfrq(); return (t / f) * 1000000000ULL + ((t % f) * 1000000000ULL) / f; }
    uint64_t now_ns() { return ticks_to_ns(mac_ticks()); }
    void busy_until_ns(uint64_t t) { while (now_ns() < t) {} }

    uint64_t get_le(uint8_t const* p, int n)
    {
        uint64_t v = 0;
        for (int i = 0; i < n; ++i) { v |= uint64_t(p[i]) << (8 * i); }  // EtherCAT is little-endian
        return v;
    }

    // signed value with one decimal: v / div, e.g. ns -> "12.3" us
    void kc_put_fix(int64_t v, int64_t div)
    {
        if (v < 0) { kc_put("-"); v = -v; }
        int64_t ip = v / div;
        int64_t fp = (v % div) * 10 / div;
        kc_put_dec((uint32_t)ip); kc_put("."); kc_put_dec((uint32_t)fp);
    }

    // min / p50 / p99 / p99.9 / max / mean, same format as the Ubuntu master.
    struct Stats
    {
        std::vector<int32_t> v;
        explicit Stats(std::size_t reserve) { v.reserve(reserve); }
        void add(int64_t ns) { v.push_back((int32_t)ns); }
        void print(char const* name, bool in_ns = false)
        {
            char pad[24];
            std::snprintf(pad, sizeof(pad), "%-22s", name);
            kc_put("[TIME] "); kc_put(pad);
            if (v.empty()) { kc_put(" no samples\n"); return; }
            std::sort(v.begin(), v.end());
            int64_t const div = in_ns ? 10 : 1000;   // in_ns: still one decimal, of ns
            auto at = [&](double q) { return (int64_t)v[(std::size_t)(q * (double)(v.size() - 1))]; };
            int64_t sum = 0;
            for (auto x : v) { sum += x; }
            auto put = [&](char const* k, int64_t x) { kc_put(k); if (in_ns) { kc_put_fix(x * 10, div); } else { kc_put_fix(x, div); } };
            kc_put(" n="); kc_put_dec((uint32_t)v.size());
            put(" min=", at(0.0)); put(" p50=", at(0.5)); put(" p99=", at(0.99)); put(" p99.9=", at(0.999));
            put(" max=", at(1.0)); put(" mean=", sum / (int64_t)v.size());
            kc_put(in_ns ? " ns\n" : " us\n");
        }
        // valid after print(), which sorts the samples
        int64_t max_ns() const { return v.empty() ? 0 : v.back(); }
        int64_t p50_ns() const { return v.empty() ? 0 : v[(v.size() - 1) / 2]; }
    };
}

extern "C" {
extern void __real___cxa_throw(void*, void*, void (*)(void*));
void __wrap___cxa_throw(void* obj, void* tinfo, void (*dest)(void*))
{
    const char* nm = static_cast<std::type_info*>(tinfo)->name();
    kc_put("[KC] THROW type="); kc_put(nm);
    if (strncmp(nm, "N7kickcat", 9) == 0) { kc_put(" what="); kc_put(static_cast<std::exception*>(obj)->what()); }
    kc_put(" tx="); kc_put_hex(g_tx_frames); kc_put(" rx="); kc_put_hex(g_rx_frames); kc_put(" rx_to="); kc_put_hex(g_rx_timeouts);
    kc_put("\n");
    __real___cxa_throw(obj, tinfo, dest);
}
#define BASE_NS 1000000000000ULL
static uint64_t t2ns(uint64_t t) { uint64_t f = mac_cntfrq(); return (t / f) * 1000000000ULL + ((t % f) * 1000000000ULL) / f; }
uint64_t kos_clock_now(void) { return t2ns(mac_ticks()); }
int _gettimeofday(struct timeval* tv, void* tz)
{
    (void)tz;
    uint64_t ns = BASE_NS + t2ns(mac_ticks()) + 10957ULL * 86400ULL * 1000000000ULL;
    if (tv) { tv->tv_sec = (time_t)(ns / 1000000000ULL); tv->tv_usec = (suseconds_t)((ns % 1000000000ULL) / 1000); }
    return 0;
}
void kos_sleep_ns(uint64_t ns)
{
    uint64_t end = mac_ticks() + ns * mac_cntfrq() / 1000000000ULL;
    while (mac_ticks() < end) {}
}

static int g_bol = 1;
void kc_put(const char *s)
{
    while (*s) {
        if (g_bol) { static const char pre[] = "M:" KC_MARKER " "; (void)R_SERIAL_PutString((const unsigned char *)pre, (unsigned short)(sizeof(pre) - 1)); g_bol = 0; }
        const char *e = s; while (*e && *e != 10) e++;
        unsigned short n = (unsigned short)(e - s) + (*e ? 1 : 0);
        (void)R_SERIAL_PutString((const unsigned char *)s, n);
        if (*e) { g_bol = 1; e++; }
        s = e;
    }
}
void kc_put_hex(uint32_t v)
{
    char b[9];
    for (int i = 7; i >= 0; i--) { uint8_t n = (v >> (i * 4)) & 0xF; b[7 - i] = n < 10 ? '0' + n : 'A' + n - 10; }
    b[8] = 0; kc_put(b);
}
void kc_marker(void) { kc_put("MARKER: " KC_MARKER "\n"); }

int kc_run(void)
{
    kc_put("[KC] kc_run begin\n");
    int rc = mac_open();
    kc_put("[KC] mac_open rc="); kc_put_hex((uint32_t)rc); kc_put("\n");
    if (rc != 0) { return rc; }
    kc_put("RX_ARMED marker=" KC_MARKER "\n");
    mac_link_report();
    std::set_terminate([]() { kc_put("[KC] TERMINATE called\n"); mac_rollback_t rr; mac_close(&rr); kc_put("[KC] TERMINATE rollback done\n"); for (;;) {} });
    kos_sleep_ns(2000000000ULL);

    int fails = 0;
    const char* exc = "none";
    int64_t rtt_p50 = 0, rtt_max = 0, exch_max = 0, late_max = 0;
    uint32_t c_lost = 0, c_wkc = 0, c_miss = 0;
    try
    {
        auto nominal = std::make_shared<Cr52Socket>();
        auto redundancy = std::make_shared<SocketNull>();
        std::shared_ptr<Link> link;
        std::unique_ptr<Bus> bus;
        Slave* slave = nullptr;
        static uint8_t io_buffer[2048];

        // ---- bring-up to PRE_OP, retried ----
        for (int attempt = 1; attempt <= 3 && slave == nullptr; ++attempt)
        {
            try
            {
                bus.reset();
                link = std::make_shared<Link>(nominal, redundancy, []() {});
                link->setTimeout(20ms);
                bus = std::make_unique<Bus>(link);
                bus->init(100ms);   // ends in PRE_OP
                for (auto& s : bus->slaves())
                {
                    if (s.sii.info.vendor_id == RZT2_VENDOR && s.sii.info.product_code == RZT2_PRODUCT) { slave = &s; break; }
                }
                if (slave == nullptr) { kc_put("[TIME] no RZ/T2 slave found\n"); }
            }
            catch (std::exception const& e)
            {
                kc_put("[TIME] init attempt "); kc_put_dec((uint32_t)attempt); kc_put(" failed: "); kc_put(e.what()); kc_put("\n");
                kos_sleep_ns(500000000ULL);
            }
        }
        if (slave == nullptr) { throw std::runtime_error("could not reach PRE_OP"); }
        uint16_t const adp = slave->address;
        kc_put("[TIME] setup: slave="); kc_put_dec(adp); kc_put(" interface=AVB0 cycle_us="); kc_put_dec(TIMING_CYCLE_US);
        kc_put(" cycles="); kc_put_dec(TIMING_CYCLES); kc_put(" warmup="); kc_put_dec(TIMING_WARMUP); kc_put(" rtt_samples="); kc_put_dec(TIMING_RTT_SAMPLES);
        kc_put(" dc_samples="); kc_put_dec(TIMING_DC_SAMPLES); kc_put(" cntfrq="); kc_put_dec((uint32_t)mac_cntfrq()); kc_put("\n");

        link->setTimeout(2ms);
        // One datagram, sent and waited for. Returns false on timeout or wrong wkc.
        auto transact = [&](Command cmd, uint16_t ado, void const* wdata, uint16_t size, uint8_t* rdata, uint16_t expected_wkc)
        {
            bool ok = false;
            link->addDatagram(cmd, createAddress((cmd == Command::BWR || cmd == Command::BRD) ? 0 : adp, ado), wdata, size,
                [&](DatagramHeader const*, uint8_t const* data, uint16_t wkc)
                {
                    if (rdata != nullptr) { std::memcpy(rdata, data, size); }
                    ok = (wkc == expected_wkc);
                    return DatagramState::OK;
                },
                [&](DatagramState const&) { ok = false; });
            try { link->processDatagrams(); }
            catch (std::exception const&) { ok = false; }
            return ok;
        };

        // ---- phase 1: single datagram round trip ----
        {
            Stats rtt(TIMING_RTT_SAMPLES);
            uint32_t lost = 0;
            uint8_t buf[2];
            for (uint32_t i = 0; i < TIMING_RTT_SAMPLES; ++i)
            {
                uint64_t t0 = now_ns();
                bool ok = transact(Command::FPRD, reg::AL_STATUS, nullptr, sizeof(buf), buf, 1);
                uint64_t t1 = now_ns();
                if (ok) { rtt.add((int64_t)(t1 - t0)); } else { ++lost; }
                busy_until_ns(now_ns() + 200000ULL);
            }
            rtt.print("RTT FPRD 2 bytes");
            rtt_p50 = rtt.p50_ns();
            rtt_max = rtt.max_ns();
            kc_put("[TIME] RTT lost="); kc_put_dec(lost); kc_put("\n");
            if (lost > 0) { ++fails; }
        }

        // ---- phase 2: distributed clock timestamps ----
        {
            uint8_t feat[2] = {};
            transact(Command::FPRD, reg::ESC_FEATURES, nullptr, sizeof(feat), feat, 1);
            uint16_t features = (uint16_t)get_le(feat, 2);
            bool dc   = (features & (1u << 2)) != 0;
            bool dc64 = (features & (1u << 3)) != 0;
            kc_put("[TIME] DC ESC features="); kc_put_hex(features); kc_put(dc ? " dc=yes" : " dc=no"); kc_put(dc64 ? " width=64-bit\n" : " width=32-bit\n");
            if (!dc)
            {
                kc_put("[TIME] DC not supported by this ESC, skipped\n");
            }
            else
            {
                // DL status 0x0110: bits 4..7 physical link port 0..3, bits 9/11/13/15 communication port 0..3
                uint8_t dls[2] = {};
                transact(Command::FPRD, 0x0110, nullptr, sizeof(dls), dls, 1);
                uint16_t dl = (uint16_t)get_le(dls, 2);
                kc_put("[TIME] DC DL status="); kc_put_hex(dl); kc_put(" link p0..p3=");
                for (int p = 0; p < 4; ++p) { kc_put_dec((dl >> (4 + p)) & 1u); }
                kc_put(" comm p0..p3=");
                for (int p = 0; p < 4; ++p) { kc_put_dec((dl >> (9 + 2 * p)) & 1u); }
                kc_put("\n");

                // A BWR to 0x0900 latches the local receive time on each port that sees the frame;
                // the others keep their old value, so only ports that change count. The earliest
                // fresh port is where the frame entered. 0x0918: time at the processing unit.
                Stats proc(TIMING_DC_SAMPLES), fwd(TIMING_DC_SAMPLES * 3);
                uint32_t latched = 0, entry_hits[4] = {};
                uint32_t prev_ports[4] = {}, last_ports[4] = {};
                bool have_prev = false;
                for (uint32_t i = 0; i < TIMING_DC_SAMPLES + 1; ++i)
                {
                    uint8_t zero[4] = {};
                    if (!transact(Command::BWR, reg::DC_RECEIVED_TIME, zero, sizeof(zero), nullptr, 1)) { continue; }
                    uint8_t ports[16] = {}, ecat[8] = {};
                    if (!transact(Command::FPRD, reg::DC_RECEIVED_TIME, nullptr, sizeof(ports), ports, 1)) { continue; }
                    if (!transact(Command::FPRD, reg::DC_ECAT_RECEIVED_TIME, nullptr, sizeof(ecat), ecat, 1)) { continue; }
                    for (int p = 0; p < 4; ++p) { last_ports[p] = (uint32_t)get_le(ports + 4 * p, 4); }
                    if (have_prev)
                    {
                        int fresh[4], nf = 0;
                        for (int p = 0; p < 4; ++p) { if (last_ports[p] != prev_ports[p]) { fresh[nf++] = p; } }
                        std::sort(fresh, fresh + nf, [&](int x, int y) { return (int32_t)(last_ports[x] - last_ports[y]) < 0; });
                        if (nf > 0)
                        {
                            ++entry_hits[fresh[0]];
                            uint32_t ecat_lo = (uint32_t)get_le(ecat, 4);
                            proc.add((int32_t)(ecat_lo - last_ports[fresh[0]]));
                            for (int k = 1; k < nf; ++k) { fwd.add((int32_t)(last_ports[fresh[k]] - last_ports[fresh[k - 1]])); }
                            ++latched;
                        }
                    }
                    std::memcpy(prev_ports, last_ports, sizeof(prev_ports));
                    have_prev = true;
                    busy_until_ns(now_ns() + 500000ULL);
                }
                int entry = (int)(std::max_element(entry_hits, entry_hits + 4) - entry_hits);
                kc_put("[TIME] DC latched="); kc_put_dec(latched); kc_put("/"); kc_put_dec(TIMING_DC_SAMPLES);
                kc_put(" entry port="); kc_put_dec((uint32_t)entry); kc_put(" (hits p0..p3=");
                for (int p = 0; p < 4; ++p) { if (p) { kc_put("/"); } kc_put_dec(entry_hits[p]); }
                kc_put(")\n");
                kc_put("[TIME] DC last receive times p0="); kc_put_hex(last_ports[0]); kc_put(" p1="); kc_put_hex(last_ports[1]);
                kc_put(" p2="); kc_put_hex(last_ports[2]); kc_put(" p3="); kc_put_hex(last_ports[3]); kc_put(" ns (local clock, low 32 bits)\n");
                proc.print("DC entry->ECAT unit", true);
                if (fwd.v.empty()) { kc_put("[TIME] DC port forwarding delay: one port in use (single slave, frame loops back inside the ESC)\n"); }
                else               { fwd.print("DC port fwd delay", true); }

                // slave clock against the CR52 generic timer: read 0x0910 twice, TIMING_DRIFT_MS apart
                auto read_systime = [&](uint64_t& host, uint64_t& st)
                {
                    uint8_t b[8] = {};
                    uint64_t t0 = now_ns();
                    bool ok = transact(Command::FPRD, reg::DC_SYSTEM_TIME, nullptr, sizeof(b), b, 1);
                    uint64_t t1 = now_ns();
                    host = t0 + (t1 - t0) / 2;
                    st = get_le(b, dc64 ? 8 : 4);
                    return ok;
                };
                uint64_t h0 = 0, h1 = 0, s0 = 0, s1 = 0;
                if (read_systime(h0, s0))
                {
                    busy_until_ns(now_ns() + (uint64_t)TIMING_DRIFT_MS * 1000000ULL);
                    if (read_systime(h1, s1))
                    {
                        int64_t dh = (int64_t)(h1 - h0);
                        int64_t ds = dc64 ? (int64_t)(s1 - s0) : (int64_t)(uint32_t)((uint32_t)s1 - (uint32_t)s0);
                        int64_t ppm10 = (ds - dh) * 10000000LL / dh;   // ppm x 10
                        kc_put("[TIME] DC slave clock: over "); kc_put_fix(dh / 1000000, 1000); kc_put(" s master time the slave counted ");
                        kc_put_fix(ds / 1000000, 1000); kc_put(" s, drift="); if (ppm10 >= 0) { kc_put("+"); } kc_put_fix(ppm10, 10); kc_put(" ppm\n");
                    }
                }
            }
        }

        // ---- phase 3: cyclic process data in OP ----
        {
            auto cyclic = [&]()
            {
                auto noop = [](DatagramState const&) {};
                bus->processDataRead(noop);
                bus->processDataWrite(noop);
            };
            link->setTimeout(20ms);
            bus->createMapping(io_buffer, sizeof(io_buffer));
            bus->requestState(State::SAFE_OP);
            bus->waitForState(State::SAFE_OP, 1s, cyclic);
            std::memset(slave->output.data, 0, slave->output.bsize);
            cyclic();
            bus->requestState(State::OPERATIONAL);
            bus->waitForState(State::OPERATIONAL, 1s, cyclic);
            kc_put("[TIME] OP: input "); kc_put_dec((uint32_t)slave->input.bsize); kc_put(" bytes, output ");
            kc_put_dec((uint32_t)slave->output.bsize); kc_put(" bytes\n");

            uint32_t to_us = TIMING_CYCLE_US > 300U ? TIMING_CYCLE_US - 100U : 200U;
            link->setTimeout(std::chrono::microseconds(to_us));
            Stats late(TIMING_CYCLES), jitter(TIMING_CYCLES), exch(TIMING_CYCLES);
            uint64_t const period = (uint64_t)TIMING_CYCLE_US * 1000ULL;
            bool wkc_bad = false;
            auto on_wkc = [&](DatagramState const&) { wkc_bad = true; };

            uint64_t target = now_ns() + period, prev_wake = 0;
            uint32_t counter = 0, w_lost = 0, w_wkc = 0;
            // i < TIMING_WARMUP: warm-up cycles, same exchange, not measured
            for (uint32_t i = 0; i < TIMING_WARMUP + TIMING_CYCLES; ++i)
            {
                busy_until_ns(target);
                uint64_t wake = now_ns();
                bool const measure = (i >= TIMING_WARMUP);
                if (measure)
                {
                    late.add((int64_t)(wake - target));
                    if (prev_wake != 0) { jitter.add((int64_t)(wake - prev_wake) - (int64_t)period); }
                }
                prev_wake = wake;

                ++counter;
                for (int b = 0; b < slave->output.bsize && b < 4; ++b) { slave->output.data[b] = (uint8_t)(counter >> (8 * b)); }

                wkc_bad = false;
                try
                {
                    bus->sendLogicalRead(on_wkc);
                    bus->sendLogicalWrite(on_wkc);
                    bus->sendRefreshErrorCounters(on_wkc);
                    bus->finalizeDatagrams();
                    bus->processAwaitingFrames();
                }
                catch (std::exception const&) { if (measure) { ++c_lost; } else { ++w_lost; } }
                uint64_t done = now_ns();
                if (!measure)
                {
                    if (wkc_bad) { ++w_wkc; }
                }
                else
                {
                    exch.add((int64_t)(done - wake));
                    if (wkc_bad)
                    {
                        // the first few, with their cycle number, to tell start-up from mid-run errors
                        if (c_wkc < 5U) { kc_put("[TIME] CYCLIC wkc error at cycle "); kc_put_dec(i - TIMING_WARMUP); kc_put("\n"); }
                        ++c_wkc;
                    }
                    if (done > target + period) { ++c_miss; }
                }

                target += period;
                if (wake > target) { target = wake + period; }   // overran a whole cycle: restart the grid
            }

            int64_t jmax = 0;
            for (auto j : jitter.v) { jmax = std::max<int64_t>(jmax, j < 0 ? -j : j); }
            kc_put("[TIME] WARMUP N="); kc_put_dec(TIMING_WARMUP); kc_put(" lost="); kc_put_dec(w_lost);
            kc_put(" wkc_err="); kc_put_dec(w_wkc); kc_put(" (not measured, does not fail the run)\n");
            late.print("CYCLIC wake lateness");
            jitter.print("CYCLIC period jitter");
            exch.print("CYCLIC exchange time");
            exch_max = exch.max_ns();
            late_max = late.max_ns();
            kc_put("[TIME] CYCLIC N="); kc_put_dec((uint32_t)exch.v.size()); kc_put(" period_us="); kc_put_dec(TIMING_CYCLE_US);
            kc_put(" lost="); kc_put_dec(c_lost); kc_put(" wkc_err="); kc_put_dec(c_wkc); kc_put(" deadline_miss="); kc_put_dec(c_miss);
            kc_put(" jitter_abs_max="); kc_put_fix(jmax, 1000); kc_put(" us\n");
            if (c_lost > 0 || c_wkc > 0 || c_miss > 0) { ++fails; }

            // ---- shutdown: zero outputs, back to INIT ----
            link->setTimeout(20ms);
            std::memset(slave->output.data, 0, slave->output.bsize);
            for (int k = 0; k < 10; ++k) { cyclic(); kos_sleep_ns(1000000ULL); }
            bus->requestState(State::INIT);
            try { bus->waitForState(State::INIT, 3000ms); kc_put("[TIME] slave back to INIT\n"); }
            catch (std::exception const&) { kc_put("[TIME] INIT wait timeout\n"); }
        }
    }
    catch (std::exception const& e)
    {
        kc_put("[KC] EXCEPTION "); kc_put(e.what()); kc_put("\n");
        exc = "std::exception";
        ++fails;
    }
    catch (...)
    {
        kc_put("[KC] EXCEPTION unknown\n");
        exc = "unknown";
        ++fails;
    }
    kc_put(fails ? "[TIME] RESULT: FAIL" : "[TIME] RESULT: PASS");
    kc_put(" rtt_p50="); kc_put_fix(rtt_p50, 1000); kc_put(" rtt_max="); kc_put_fix(rtt_max, 1000);
    kc_put(" exchange_max="); kc_put_fix(exch_max, 1000); kc_put(" wake_late_max="); kc_put_fix(late_max, 1000);
    kc_put(" us lost="); kc_put_dec(c_lost); kc_put(" wkc_err="); kc_put_dec(c_wkc); kc_put(" deadline_miss="); kc_put_dec(c_miss);
    kc_put(" tx="); kc_put_hex(g_tx_frames); kc_put(" rx="); kc_put_hex(g_rx_frames); kc_put(" rx_to="); kc_put_hex(g_rx_timeouts);
    kc_put(" exception="); kc_put(exc); kc_put("\n");

    mac_rollback_t r;
    mac_close(&r);
    kc_put("[KC] ROLLBACK ECMR="); kc_put_hex(r.ecmr); kc_put(" TE_RE="); kc_put_hex(r.te_re); kc_put("\n");
    return fails;
}
}

/*
 * Copyright (c) 2026 Renesas Electronics Corporation
 *
 * SPDX-License-Identifier: MIT
 *
 * This file uses the KickCAT EtherCAT master stack (https://github.com/leducp/KickCAT),
 * which is licensed separately under the CeCILL-C Free Software License Agreement v1.0.
 * KickCAT is not part of this file; see libraries/ethercat_kickcat/LICENSE_KickCAT.
 */

// KickCAT master (Link + Bus) on CR52/FreeRTOS over a polling AVB0 AbstractSocket: ESM bring-up, DC enableDC, per-cycle FRMW 0x0910 reference, cyclic loop with statistics.
#include <cstdio>
#include <cstring>
#include <cerrno>
#include <memory>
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
#include "kickcat/Frame.h"
#include "kickcat/protocol.h"
#include "kickcat/OS/Time.h"
#include "ethercat_kickcat/ethercat_kickcat_mac.h"
#include "ethercat_kickcat/cr52_link.h"

#include MARKER_H

using namespace kickcat;

#ifndef PERIOD_US
#define PERIOD_US 2000U
#endif
#define NCYC 1000U
// Demo phase after the timing run (0 = off): DEMO_CYCLES cycles at PERIOD_US, output +1 every DEMO_STEP_CYCLES.
#ifndef DEMO_CYCLES
#define DEMO_CYCLES 5000U          // 10 s at 2 ms
#endif
#ifndef DEMO_STEP_CYCLES
#define DEMO_STEP_CYCLES 250U      // +1 every 0.5 s
#endif
namespace {
    // KickCAT Bus exposes the expected cyclic LRW WKC only as protected state
    struct KBus : kickcat::Bus {
        using kickcat::Bus::Bus;
        uint16_t expectedLrwWkc() const { return pi_frames_.empty() ? 0 : pi_frames_[0].expected_lrw_wkc; }
        uint64_t refTime() const { return last_ref_system_time_; }
        bool refValid() const { return last_ref_time_valid_; }
        void refClear() { last_ref_time_valid_ = false; }
    };
    uint32_t g_lat[NCYC], g_ex[NCYC];
    uint64_t g_ref[NCYC], g_a[NCYC];
    uint8_t g_rv[NCYC];
    uint8_t g_flag[NCYC];
    void kc_put_dec(uint32_t v) { char b[11]; int n = 10; b[n] = 0; do { b[--n] = '0' + v % 10; v /= 10; } while (v); kc_put(b + n); }
    void kc_put_dec64(uint64_t v) { char b[21]; int n = 20; b[n] = 0; do { b[--n] = (char)(48 + v % 10); v /= 10; } while (v); kc_put(b + n); }
    void kc_put_sdec64(int64_t v) { if (v < 0) { kc_put("-"); kc_put_dec64((uint64_t)(-v)); } else { kc_put_dec64((uint64_t)v); } }
    // value ticks -> ns; prints min/p50(idx N/2)/p99(idx N*99/100)/max
    void stats(const char* name, const uint32_t* v, uint64_t f)
    {
        static uint32_t s[NCYC];
        memcpy(s, v, sizeof(s));
        std::sort(s, s + NCYC);
        kc_put("[KC] STAT "); kc_put(name); kc_put("_ns min="); kc_put_dec((uint32_t)(s[0] * 1000000000ULL / f));
        kc_put(" p50="); kc_put_dec((uint32_t)(s[NCYC / 2] * 1000000000ULL / f));
        kc_put(" p99="); kc_put_dec((uint32_t)(s[NCYC * 99 / 100] * 1000000000ULL / f));
        kc_put(" max="); kc_put_dec((uint32_t)(s[NCYC - 1] * 1000000000ULL / f)); kc_put("\n");
    }
}

namespace
{
    uint32_t g_tx_frames = 0, g_rx_frames = 0, g_rx_timeouts = 0, g_rx_foreign = 0;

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
}

extern "C" {
extern void __real___cxa_throw(void*, void*, void (*)(void*));
void __wrap___cxa_throw(void* obj, void* tinfo, void (*dest)(void*))
{
    const char* nm = static_cast<std::type_info*>(tinfo)->name();
    kc_put("[KC] THROW type="); kc_put(nm);
    if (strncmp(nm, "N7kickcat", 9) == 0) { kc_put(" what="); kc_put(static_cast<std::exception*>(obj)->what()); }
    if (strcmp(nm, "N7kickcat13ErrorDatagramE") == 0) { kc_put(" dgstate="); kc_put_hex((uint32_t)static_cast<kickcat::ErrorDatagram*>(obj)->state()); }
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
    kc_put("[KC] link psr="); kc_put_hex(mac_psr()); kc_put(" ecmr="); kc_put_hex(mac_ecmr());
    kc_put(" ticks_hi="); kc_put_hex((uint32_t)(mac_ticks() >> 32)); kc_put(" ticks_lo="); kc_put_hex((uint32_t)mac_ticks()); kc_put("\n");
    std::set_terminate([]() { kc_put("[KC] TERMINATE called\n"); mac_rollback_t rr; mac_close(&rr); kc_put("[KC] TERMINATE rollback done\n"); for (;;) {} });
    kos_sleep_ns(2000000000ULL);

    int32_t slaves = -1;
    uint32_t wkc = 0xFFFF, val = 0xFFFF;
    const char *exc = "none";
    try
    {
        auto nominal = std::make_shared<Cr52Socket>();
        auto redundancy = std::make_shared<SocketNull>();
        // INIT -> PRE_OP, up to 3 attempts with a new link and bus each time: the RZ/T2N slave
        // sometimes answers the first init with a wrong working counter.
        std::shared_ptr<Link> link;
        std::unique_ptr<KBus> busp;
        for (int attempt = 1; attempt <= 3; ++attempt)
        {
            try
            {
                link = std::make_shared<Link>(nominal, redundancy, []() {});
                link->setTimeout(100ms);
                busp = std::make_unique<KBus>(link);
                busp->init();
                break;
            }
            catch (std::exception const& e)
            {
                kc_put("[KC] init attempt "); kc_put_dec((uint32_t)attempt); kc_put(" failed: "); kc_put(e.what()); kc_put("\n");
                busp.reset();
                if (attempt == 3) { throw; }
                kos_sleep_ns(500000000ULL);
            }
        }
        KBus& bus = *busp;
        slaves = (int32_t)bus.slaves().size();
        kc_put("[KC] KICKCAT init done slaves="); kc_put_hex((uint32_t)slaves);
        kc_put(" tx="); kc_put_hex(g_tx_frames); kc_put(" rx="); kc_put_hex(g_rx_frames); kc_put("\n");
       
        auto al = [&](const char* req, uint8_t want) {
            Slave& s = bus.slaves()[0];
            State st = bus.getCurrentState(s);
            kc_put("[KC] AL req="); kc_put(req); kc_put(" reached="); kc_put_hex((uint32_t)st);
            kc_put(" al_status="); kc_put_hex(s.al_status); kc_put(" al_code="); kc_put_hex(s.al_status_code);
            kc_put(st == want ? " OK\n" : " MISMATCH\n");
        };
        al("after bus.init (Bus.cc:103 req INIT, :109 req PRE_OP)", State::PRE_OP);

#ifndef KC_USE_DC
#define KC_USE_DC 0   /* RZ/T2N SOES demo runs free-run: SYNC0 makes it refuse SAFE_OP */
#endif
#if KC_USE_DC
        // ---- KickCAT own DC setup (Bus::enableDC, dc.cc:29) in PRE_OP, then read back the DC registers ----
        {
            nanoseconds tdc = now();
            nanoseconds st = bus.enableDC(2000us, 500us, 100ms);
            kc_put("[KC] DC enableDC done ms="); kc_put_dec((uint32_t)((now() - tdc).count() / 1000000)); kc_put(" st_ns="); kc_put_dec64((uint64_t)st.count());
            kc_put(" tx="); kc_put_hex(g_tx_frames); kc_put(" rx="); kc_put_hex(g_rx_frames); kc_put("\n");
            const uint16_t adr = bus.slaves()[0].address;
            struct { uint16_t reg; uint16_t n; const char* nm; } rr[] = {{0x910, 8, "SYSTIME_0910"}, {0x920, 8, "OFFSET_0920"}, {0x928, 4, "DELAY_0928"}, {0x981, 1, "SYNCACT_0981"}, {0x9A0, 4, "SYNC0CYC_09A0"}, {0x92C, 4, "TDIFF_092C"}};
            for (auto& r : rr)
            {
                uint64_t v = 0; bool ok = false;
                auto pr = [&](DatagramHeader const*, uint8_t const* d, uint16_t w) { if (w != 1) { return DatagramState::INVALID_WKC; } memcpy(&v, d, r.n); ok = true; return DatagramState::OK; };
                link->addDatagram(Command::FPRD, createAddress(adr, r.reg), nullptr, r.n, pr, [](DatagramState const&) {});
                link->processDatagrams();
                kc_put("[KC] DCREG "); kc_put(r.nm); kc_put(ok ? " val=" : " READ_FAIL val="); kc_put_dec64(v); kc_put("\n");
            }
        }
#else
        kc_put("[KC] DC disabled (free-run)\n");
#endif

        static uint8_t iomap[256] __attribute__((aligned(8)));
        bus.createMapping(iomap, sizeof(iomap));
        Slave& s0 = bus.slaves()[0];
        kc_put("[KC] PDO input_bytes="); kc_put_hex((uint32_t)s0.input.bsize);
        kc_put(" output_bytes="); kc_put_hex((uint32_t)s0.output.bsize); kc_put("\n");

        auto err = [](DatagramState const&) {};
        kc_put("[KC] REQ SAFE_OP\n");
        bus.requestState(State::SAFE_OP);
        bus.waitForState(State::SAFE_OP, 3000ms);
        al("SAFE_OP", State::SAFE_OP);

        // prime outputs, then request OP while exchanging process data (ESM needs valid PD in SAFE_OP->OP)
        kc_put("[KC] REQ OP\n");
        bus.processDataReadWrite(err);
        bus.requestState(State::OPERATIONAL);
        {
            nanoseconds t0 = now();
            State st = State::INVALID;
            while (elapsed_time(t0) < 3000ms)
            {
                bus.processDataReadWrite(err);
                st = bus.getCurrentState(s0);
                if (st == State::OPERATIONAL) { break; }
            }
            al("OP", State::OPERATIONAL);
        }

        const uint16_t ewkc = bus.expectedLrwWkc();
        const uint64_t f = mac_cntfrq();
        const uint64_t P = (uint64_t)PERIOD_US * f / 1000000ULL;  // period in CNTVCT ticks
        uint32_t lost = 0, wkc_bad = 0, miss = 0;
        uint32_t tx0 = g_tx_frames, rx0 = g_rx_frames, to0 = g_rx_timeouts;
        kc_put("[KC] CFG period_us="); kc_put_dec(PERIOD_US); kc_put(" N="); kc_put_dec(NCYC);
        kc_put(" cntfrq="); kc_put_dec((uint32_t)f); kc_put(" period_ticks="); kc_put_dec((uint32_t)P);
        kc_put(" expected_wkc="); kc_put_dec(ewkc); kc_put("\n");
        const uint64_t t0 = mac_ticks() + P;  // ideal release of cycle 0; ideal_k = t0 + k*P (no drift accumulation)
        for (uint32_t i = 0; i < NCYC; i++)
        {
            const uint64_t ideal = t0 + (uint64_t)i * P;
            while (mac_ticks() < ideal) {}                       // busy-wait on CNTVCT
            const uint64_t a = mac_ticks();
            g_lat[i] = (a > ideal) ? (uint32_t)(a - ideal) : 0;  // release lateness
            uint32_t to_before = g_rx_timeouts;
            bool bad = false;
            bus.refClear();
            bus.processDataReadWrite([&](DatagramState const&) { bad = true; });
            g_rv[i] = bus.refValid() ? 1 : 0; g_ref[i] = bus.refTime(); g_a[i] = BASE_NS + t2ns(a);
            const uint64_t e = mac_ticks();
            g_ex[i] = (uint32_t)(e - a);
            g_flag[i] = (bad ? 1 : 0) | ((g_rx_timeouts != to_before) ? 2 : 0) | ((e > ideal + P) ? 4 : 0);
            if (bad) { wkc_bad++; }
            if (g_rx_timeouts != to_before) { lost++; }
            if (e > ideal + P) { miss++; }
        }
        // statistics and raw dump AFTER the loop (printing inside would distort timing)
        stats("lateness", g_lat, f);
        stats("exchange", g_ex, f);
        kc_put("[KC] CYCLIC N="); kc_put_dec(NCYC); kc_put(" period_us="); kc_put_dec(PERIOD_US);
        kc_put(" expected_wkc="); kc_put_dec(ewkc);
        kc_put(" wkc_mismatch="); kc_put_dec(wkc_bad); kc_put(" lost_timeout="); kc_put_dec(lost);
        kc_put(" deadline_miss="); kc_put_dec(miss);
        kc_put(" tx="); kc_put_dec(g_tx_frames - tx0); kc_put(" rx="); kc_put_dec(g_rx_frames - rx0);
        kc_put(" rx_to="); kc_put_dec(g_rx_timeouts - to0); kc_put("\n");
#ifndef KC_RAW_DUMP
#define KC_RAW_DUMP 0   /* ~5 s of UART output with no process data trips the slave SM watchdog (OP -> SAFE_OP 0x14) */
#endif
#if KC_RAW_DUMP
        kc_put("[KC] RAWHDR cntfrq="); kc_put_dec((uint32_t)f); kc_put(" fields=i lat_ticks ex_ticks flag(1=wkc_bad,2=lost,4=miss) expected_wkc ref_valid ref_0910_ns cr52_cycle_start_ns(ecat epoch)\n");
        for (uint32_t i = 0; i < NCYC; i++)
        {
            kc_put("C "); kc_put_dec(i); kc_put(" "); kc_put_dec(g_lat[i]); kc_put(" "); kc_put_dec(g_ex[i]);
            kc_put(" "); kc_put_dec(g_flag[i]); kc_put(" "); kc_put_dec(ewkc); kc_put(" "); kc_put_dec(g_rv[i]); kc_put(" "); kc_put_dec64(g_ref[i]); kc_put(" "); kc_put_dec64(g_a[i]); kc_put("\n");
        }
        kc_put("[KC] RAWEND\n");
#endif

#if DEMO_CYCLES > 0
        // ---- RZ/T2N demo phase: drive the 4 output bytes, print outputs and inputs on change ----
        // Output = counter, +1 every DEMO_STEP_CYCLES cycles (low 4 bits = LED0..3 on the SOES demo);
        // input  = DIP switches. Printing happens only on a change, between cycles; a late cycle is
        // re-scheduled from now instead of bursting to catch up.
        {
            auto put32 = [](uint8_t* p, int32_t n, uint32_t v) { for (int32_t k = 0; k < n && k < 4; k++) { p[k] = (uint8_t)(v >> (8 * k)); } };
            auto get32 = [](uint8_t const* p, int32_t n) { uint32_t v = 0; for (int32_t k = 0; k < n && k < 4; k++) { v |= (uint32_t)p[k] << (8 * k); } return v; };
            uint32_t out = 0, last_out = 0xFFFFFFFFu, last_in = 0xFFFFFFFFu;
            uint32_t d_bad = 0, d_lost = 0, d_late = 0;
            uint32_t dtx0 = g_tx_frames, drx0 = g_rx_frames;
            kc_put("[KC] DEMO begin cycles="); kc_put_dec(DEMO_CYCLES); kc_put(" period_us="); kc_put_dec(PERIOD_US);
            kc_put(" step_cycles="); kc_put_dec(DEMO_STEP_CYCLES); kc_put(" out_bytes="); kc_put_dec((uint32_t)s0.output.bsize);
            kc_put(" in_bytes="); kc_put_dec((uint32_t)s0.input.bsize); kc_put("\n");
            uint64_t next = mac_ticks() + P;
            for (uint32_t i = 0; i < DEMO_CYCLES; i++)
            {
                while (mac_ticks() < next) {}
                if (i != 0 && (i % DEMO_STEP_CYCLES) == 0) { out++; }
                put32(s0.output.data, s0.output.bsize, out);
                uint32_t to_before = g_rx_timeouts;
                bool bad = false;
                bus.processDataReadWrite([&](DatagramState const&) { bad = true; });
                if (bad) { d_bad++; }
                if (g_rx_timeouts != to_before) { d_lost++; }
                const uint32_t in = get32(s0.input.data, s0.input.bsize);
                if (out != last_out || in != last_in)
                {
                    kc_put("[KC] PD cycle="); kc_put_dec(i); kc_put(" out="); kc_put_hex(out);
                    kc_put(" in="); kc_put_hex(in); kc_put(" LED3..0=");
                    kc_put((out & 8) ? "1" : "0"); kc_put((out & 4) ? "1" : "0"); kc_put((out & 2) ? "1" : "0"); kc_put((out & 1) ? "1" : "0");
                    kc_put(bad ? " wkc_bad\n" : "\n");
                    last_out = out; last_in = in;
                }
                next += P;
                const uint64_t t = mac_ticks();
                if (t > next) { d_late++; next = t + P; }
            }
            // outputs back to 0 before leaving OP
            put32(s0.output.data, s0.output.bsize, 0);
            for (uint32_t k = 0; k < 10; k++) { bus.processDataReadWrite([](DatagramState const&) {}); kos_sleep_ns((uint64_t)PERIOD_US * 1000ULL); }
            kc_put("[KC] DEMO end cycles="); kc_put_dec(DEMO_CYCLES); kc_put(" last_out="); kc_put_hex(out);
            kc_put(" wkc_mismatch="); kc_put_dec(d_bad); kc_put(" lost_timeout="); kc_put_dec(d_lost);
            kc_put(" late="); kc_put_dec(d_late); kc_put(" tx="); kc_put_dec(g_tx_frames - dtx0);
            kc_put(" rx="); kc_put_dec(g_rx_frames - drx0); kc_put(" outputs=0\n");
        }
#endif
        al("OP_END", State::OPERATIONAL);
        wkc = 0;
        val = 0;
        bus.requestState(State::INIT);
        // The slave needs time for OP -> INIT; reading AL status right away still shows OP.
        // A timeout must not become a run exception: al() then reports MISMATCH.
        try { bus.waitForState(State::INIT, 3000ms); }
        catch (std::exception const&) { kc_put("[KC] INIT_END wait timeout\n"); }
        al("INIT_END", State::INIT);
    }
    catch (std::exception const& e)
    {
        kc_put("[KC] EXCEPTION "); kc_put(e.what()); kc_put("\n");
        exc = "std::exception";
    }
    catch (...)
    {
        kc_put("[KC] EXCEPTION unknown\n");
        exc = "unknown";
    }
    kc_put("[KC] RESULT marker=" KC_MARKER " slaves="); kc_put_hex((uint32_t)slaves);
    kc_put(" wkc="); kc_put_hex(wkc); kc_put(" value="); kc_put_hex(val);
    kc_put(" tx="); kc_put_hex(g_tx_frames); kc_put(" rx="); kc_put_hex(g_rx_frames);
    kc_put(" exception="); kc_put(exc); kc_put("\n");

    mac_rollback_t r;
    mac_close(&r);
    kc_put("[KC] ROLLBACK ECMR="); kc_put_hex(r.ecmr); kc_put(" TE_RE="); kc_put_hex(r.te_re);
    kc_put(" CCC="); kc_put_hex(r.ccc); kc_put(" CSR_OPS="); kc_put_hex(r.csr_ops);
    kc_put(" DBAT="); kc_put_hex(r.dbat); kc_put(" CSR0="); kc_put_hex(r.csr0); kc_put("\n");

    // C++ exception self-test AFTER rollback (MAC already safe): proves throw/catch/unwind works on CR52.
    kc_put("[KC] EXC_SELFTEST begin\n");
    try { throw std::runtime_error("selftest"); }
    catch (std::exception const& e) { kc_put("[KC] EXC_SELFTEST caught: "); kc_put(e.what()); kc_put("\n"); }
    kc_put("[KC] EXC_SELFTEST ok\n");
    return 0;
}
}

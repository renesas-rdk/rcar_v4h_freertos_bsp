/*
 * Copyright (c) 2026 Renesas Electronics Corporation
 *
 * SPDX-License-Identifier: MIT
 *
 * This file uses the KickCAT EtherCAT master stack (https://github.com/leducp/KickCAT),
 * which is licensed separately under the CeCILL-C Free Software License Agreement v1.0.
 * KickCAT is not part of this file; see libraries/ethercat_kickcat/LICENSE_KickCAT.
 */

// KickCAT FoE (File access over EtherCAT) sample on CR52/FreeRTOS over the polling AVB0 socket,
// for the RZ/T2N SOES FoE slave (rzt2n_soes_foe).
//
// Brings the slave to PRE_OP (mailbox only, no process data), then:
//   1. writes FOE_SIZE bytes of generated data to FOE_NAME (FoE WRQ; the slave stores it in /tmp/foe/<name>)
//   2. reads it back (FoE RRQ) and compares: size, CRC32, byte by byte
//   3. FOE_CHECK_ERRORS: the slave must refuse secret.bin with a wrong password and an unknown name,
//      and accept secret.bin with password 0x1234
//   4. slave back to INIT
// Each transfer reports bytes, time and throughput. A transfer that fails for a link reason (lost or
// late mailbox frame) re-creates the bus (through INIT, which resets the mailbox) and is retried from
// the start, FOE_XFER_RETRIES times; an FoE error from the slave is not retried.
#include <cstdio>
#include <cstring>
#include <cerrno>
#include <memory>
#include <vector>
#include <string>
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
#include "kickcat/FoE/protocol.h"
#include "kickcat/OS/Time.h"
#include "ethercat_kickcat/ethercat_kickcat_mac.h"
#include "ethercat_kickcat/cr52_link.h"

#include MARKER_H

using namespace kickcat;

// RAM use is about 3 x FOE_SIZE of the 1 MiB newlib heap (data, the copy writeFoE takes, read-back buffer).
#ifndef FOE_SIZE
#define FOE_SIZE 65536U
#endif
#ifndef FOE_NAME
#define FOE_NAME "data.bin"
#endif
#ifndef FOE_PASSWORD
#define FOE_PASSWORD 0U
#endif
#ifndef FOE_TIMEOUT_MS
#define FOE_TIMEOUT_MS 5000
#endif
#ifndef FOE_XFER_RETRIES
#define FOE_XFER_RETRIES 3
#endif
#ifndef FOE_CHECK_ERRORS
#define FOE_CHECK_ERRORS 1
#endif

static_assert(FOE_SIZE <= 262144U, "FOE_SIZE: keep 3 x FOE_SIZE within the 1 MiB heap");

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

    uint32_t crc32(std::vector<uint8_t> const& v)
    {
        uint32_t c = 0xFFFFFFFFu;
        for (uint8_t b : v)
        {
            c ^= b;
            for (int k = 0; k < 8; ++k) { c = (c >> 1) ^ (0xEDB88320u & (0u - (c & 1u))); }
        }
        return ~c;
    }

    uint32_t ms_since(uint64_t t0) { return (uint32_t)((mac_ticks() - t0) * 1000ULL / mac_cntfrq()); }

    uint32_t kib_per_s(size_t bytes, uint32_t ms) { return ms ? (uint32_t)((uint64_t)bytes * 1000ULL / 1024ULL / ms) : 0U; }

    // speed of each finished transfer, for the RESULT line (0 = not done)
    uint32_t g_write_kibs = 0, g_read_kibs = 0;

    // "<what> <bytes> bytes in <ms> ms = <KiB/s> KiB/s"
    uint32_t report(const char* what, size_t bytes, uint32_t ms)
    {
        const uint32_t kibs = kib_per_s(bytes, ms);
        kc_put("[FoE] "); kc_put(what); kc_put(" "); kc_put_dec((uint32_t)bytes); kc_put(" bytes in ");
        kc_put_dec(ms); kc_put(" ms = "); kc_put_dec(kibs); kc_put(" KiB/s\n");
        return kibs;
    }

    // one line every 10 %: bytes done, time since the transfer started, average speed so far.
    // Each line takes ~5 ms on the 115200-baud UART, inside the time measured.
    Bus::FoEProgress make_progress(const char* what, uint32_t total)
    {
        auto next = std::make_shared<uint32_t>(10);
        const uint64_t t0 = mac_ticks();
        return [=](uint32_t done)
        {
            if (total == 0) { return; }
            uint32_t pct = (uint32_t)((uint64_t)done * 100U / total);
            while (pct >= *next && *next <= 100)
            {
                const uint32_t ms = ms_since(t0);
                kc_put("[FoE]   "); kc_put(what); kc_put(" "); kc_put_dec(*next); kc_put("% (");
                kc_put_dec(done); kc_put(" / "); kc_put_dec(total); kc_put(" bytes) t=");
                kc_put_dec(ms); kc_put(" ms avg="); kc_put_dec(kib_per_s(done, ms)); kc_put(" KiB/s\n");
                *next += 10;
            }
        };
    }

    void put_error(std::exception const& e)
    {
        kc_put(e.what());
        if (auto const* f = dynamic_cast<ErrorFoE const*>(&e)) { kc_put(": "); kc_put(FoE::errorToString(f->code())); }
    }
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

    int fail = 0;
    const char* exc = "none";
    try
    {
        auto nominal = std::make_shared<Cr52Socket>();
        auto redundancy = std::make_shared<SocketNull>();
        std::shared_ptr<Link> link;
        std::unique_ptr<Bus> bus;
        Slave* slave = nullptr;
        const nanoseconds timeout = std::chrono::milliseconds(FOE_TIMEOUT_MS);

        // INIT -> PRE_OP (mailbox only). Also used between transfer retries: going through INIT resets
        // the mailbox SyncManagers, so no stale FoE frame of an aborted transfer survives.
        auto bring_up = [&]() -> bool
        {
            slave = nullptr;
            for (int attempt = 1; attempt <= 3 && slave == nullptr; ++attempt)
            {
                try
                {
                    bus.reset();
                    link = std::make_shared<Link>(nominal, redundancy, []() {});
                    link->setTimeout(20ms);   // KickCAT's 2 ms default aborts a transfer on one late reply
                    bus = std::make_unique<Bus>(link);
                    bus->init(100ms);         // ends in PRE_OP
                    for (auto& s : bus->slaves())
                    {
                        if (s.sii.info.vendor_id == RZT2_VENDOR && s.sii.info.product_code == RZT2_PRODUCT) { slave = &s; break; }
                    }
                    if (slave == nullptr) { kc_put("[FoE] no RZ/T2 slave found\n"); return false; }
                }
                catch (std::exception const& e)
                {
                    kc_put("[FoE] init attempt "); kc_put_dec((uint32_t)attempt); kc_put(" failed: "); put_error(e); kc_put("\n");
                    kos_sleep_ns(500000000ULL);
                }
            }
            return slave != nullptr;
        };

        if (!bring_up()) { throw std::runtime_error("could not reach PRE_OP"); }
        kc_put("[FoE] PRE_OP slave="); kc_put_dec(slave->address);
        kc_put(" mailbox rx="); kc_put_dec(slave->sii.info.standard_recv_mbx_size);
        kc_put(" tx="); kc_put_dec(slave->sii.info.standard_send_mbx_size);
        kc_put(" file=" FOE_NAME " password="); kc_put_hex(FOE_PASSWORD); kc_put("\n");

        // generated data: fixed LCG, so every run sends the same bytes
        std::vector<uint8_t> data(FOE_SIZE);
        uint32_t x = 0xC0FFEEu;
        for (auto& b : data) { x = x * 1664525u + 1013904223u; b = (uint8_t)(x >> 24); }
        const uint32_t crc_sent = crc32(data);

        // ---- write ----
        kc_put("[FoE] write MST->SLV " FOE_NAME " "); kc_put_dec((uint32_t)data.size()); kc_put(" bytes crc32="); kc_put_hex(crc_sent); kc_put("\n");
        bool written = false;
        for (int a = 1; a <= FOE_XFER_RETRIES && !written; ++a)
        {
            const uint64_t t0 = mac_ticks();
            try
            {
                bus->writeFoE(*slave, FOE_NAME, FOE_PASSWORD, data, timeout, make_progress("write MST->SLV", (uint32_t)data.size()));
                g_write_kibs = report("write MST->SLV done:", data.size(), ms_since(t0));
                written = true;
            }
            catch (ErrorFoE const& e)   // refused by the slave: retrying will not help
            {
                kc_put("[FoE] write FAILED: "); put_error(e); kc_put("\n");
                break;
            }
            catch (std::exception const& e)
            {
                kc_put("[FoE] write attempt "); kc_put_dec((uint32_t)a); kc_put(" failed: "); put_error(e); kc_put(" -> re-init bus, retry\n");
                if (!bring_up()) { break; }
            }
        }
        if (!written) { fail = 1; }

        // ---- read back and verify ----
        if (written)
        {
            std::vector<uint8_t> back;
            bool read_ok = false;
            for (int a = 1; a <= FOE_XFER_RETRIES && !read_ok; ++a)
            {
                const uint64_t t0 = mac_ticks();
                try
                {
                    back.clear();
                    bus->readFoE(*slave, FOE_NAME, FOE_PASSWORD, back, timeout, make_progress("read  SLV->MST", (uint32_t)data.size()));
                    g_read_kibs = report("read  SLV->MST done:", back.size(), ms_since(t0));
                    read_ok = true;
                }
                catch (ErrorFoE const& e)
                {
                    kc_put("[FoE] read FAILED: "); put_error(e); kc_put("\n");
                    break;
                }
                catch (std::exception const& e)
                {
                    kc_put("[FoE] read attempt "); kc_put_dec((uint32_t)a); kc_put(" failed: "); put_error(e); kc_put(" -> re-init bus, retry\n");
                    if (!bring_up()) { break; }
                }
            }
            if (!read_ok) { fail = 1; }
            else
            {
                kc_put("[FoE] read  SLV->MST " FOE_NAME " "); kc_put_dec((uint32_t)back.size()); kc_put(" bytes crc32="); kc_put_hex(crc32(back)); kc_put("\n");
                if (back == data)
                {
                    kc_put("[FoE] VERIFY OK: "); kc_put_dec((uint32_t)back.size()); kc_put(" bytes identical\n");
                }
                else
                {
                    size_t n = back.size() < data.size() ? back.size() : data.size(), i = 0;
                    while (i < n && back[i] == data[i]) { ++i; }
                    kc_put("[FoE] VERIFY FAILED: sent "); kc_put_dec((uint32_t)data.size()); kc_put(" bytes, got ");
                    kc_put_dec((uint32_t)back.size()); kc_put(", first difference at offset "); kc_put_dec((uint32_t)i); kc_put("\n");
                    fail = 1;
                }
            }
        }

#if FOE_CHECK_ERRORS
        // ---- negative tests: the slave must refuse ----
        {
            auto expect_fail = [&](const char* label, const char* name, uint32_t pw)
            {
                std::vector<uint8_t> small(16, 0xA5);
                try
                {
                    bus->writeFoE(*slave, name, pw, small, timeout);
                    kc_put("[FoE] NEG MST->SLV "); kc_put(label); kc_put(": UNEXPECTED SUCCESS\n");
                    fail = 1;
                }
                catch (std::exception const& e)
                {
                    kc_put("[FoE] NEG MST->SLV "); kc_put(label); kc_put(": refused as expected: "); put_error(e); kc_put("\n");
                }
            };
            expect_fail("secret.bin, wrong password", "secret.bin", 0x0);
            expect_fail("unknown file name", "nofile.bin", 0x0);
            try
            {
                std::vector<uint8_t> ok(16, 0x5A);
                bus->writeFoE(*slave, "secret.bin", 0x1234, ok, timeout);
                kc_put("[FoE] POS MST->SLV secret.bin, password 0x1234: accepted\n");
            }
            catch (std::exception const& e)
            {
                kc_put("[FoE] POS MST->SLV secret.bin, password 0x1234: FAILED: "); put_error(e); kc_put("\n");
                fail = 1;
            }
        }
#endif

        bus->requestState(State::INIT);
        try { bus->waitForState(State::INIT, 3000ms); kc_put("[FoE] slave back to INIT\n"); }
        catch (std::exception const&) { kc_put("[FoE] INIT wait timeout\n"); }
    }
    catch (std::exception const& e)
    {
        kc_put("[KC] EXCEPTION "); put_error(e); kc_put("\n");
        exc = "std::exception";
        fail = 1;
    }
    catch (...)
    {
        kc_put("[KC] EXCEPTION unknown\n");
        exc = "unknown";
        fail = 1;
    }
    kc_put(fail ? "[FoE] RESULT: FAIL" : "[FoE] RESULT: PASS");
    kc_put(" write_kibs="); kc_put_dec(g_write_kibs); kc_put(" read_kibs="); kc_put_dec(g_read_kibs);
    kc_put(" tx="); kc_put_hex(g_tx_frames); kc_put(" rx="); kc_put_hex(g_rx_frames);
    kc_put(" rx_to="); kc_put_hex(g_rx_timeouts); kc_put(" exception="); kc_put(exc); kc_put("\n");

    mac_rollback_t r;
    mac_close(&r);
    kc_put("[KC] ROLLBACK ECMR="); kc_put_hex(r.ecmr); kc_put(" TE_RE="); kc_put_hex(r.te_re); kc_put("\n");
    return fail;
}
}

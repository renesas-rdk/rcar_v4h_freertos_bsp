/*
 * Copyright (c) 2026 Renesas Electronics Corporation
 *
 * SPDX-License-Identifier: MIT
 *
 * Ethernet port (AVB0) used by the KickCAT EtherCAT master stack (https://github.com/leducp/KickCAT),
 * which is licensed separately under the CeCILL-C Free Software License Agreement v1.0.
 * KickCAT is not part of this file; see libraries/ethercat_kickcat/LICENSE_KickCAT.
 */

#ifndef ETHERCAT_KICKCAT_MAC_H
#define ETHERCAT_KICKCAT_MAC_H
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
typedef struct { uint32_t ecmr, te_re, ccc, csr_ops, dbat, csr0; } mac_rollback_t;
int mac_open(void);
int mac_tx(const uint8_t *data, int len);
int mac_rx(uint8_t *out, int max, uint64_t timeout_ticks);
void mac_close(mac_rollback_t *r);
void mac_link_report(void);   /* prints the LINK line */
void mac_rx_report(void);     /* prints the RXSTAT line (AVB0 RX error / frame counters) */
uint64_t mac_ticks(void);
uint32_t mac_psr(void);
uint32_t mac_ecmr(void);
uint32_t mac_cntfrq(void);
extern uint8_t g_mac[6];
void kc_put(const char *s);
void kc_put_hex(uint32_t v);
void kc_marker(void);
int kc_run(void);
#ifdef __cplusplus
}
#endif
#endif

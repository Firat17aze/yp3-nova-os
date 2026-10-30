/* nova_bt — Bluetooth control abstraction (device backend provided by the port;
 * the simulator supplies a stub). All data is caller-owned; no allocation. */
#ifndef NOVA_BT_H
#define NOVA_BT_H

#include <stdint.h>

#define NOVA_BT_NAME 32
#define NOVA_BT_MAX  12   /* devices shown per list (stock keeps up to 30) */
#define NOVA_BT_CONNECTED 3   /* entry state set by the a2dp-src-open event (0xCF9176) */

typedef struct {
	uint8_t state;             /* stock per-entry state byte (+0); connected ~ 4 [STATIC] */
	uint8_t bdaddr[6];
	uint32_t cod;
	char name[NOVA_BT_NAME];
} nova_bt_dev_t;

typedef struct {
	void *ctx;
	int  (*enabled)(void *ctx);                 /* BT powered on */
	void (*set_enabled)(void *ctx, int on);     /* bt_open(2) / bt_close */
	int  (*routing)(void *ctx);                 /* audio currently routed to BT */
	/* Fills up to cap entries from the paired (1) or inquiry (0) list; returns count. */
	int  (*list)(void *ctx, int paired, nova_bt_dev_t *out, int cap);
	void (*inquiry)(void *ctx, int start);
	void (*connect)(void *ctx, int paired, int idx);
	void (*disconnect)(void *ctx);
	void (*forget)(void *ctx, int idx);         /* unpair paired[idx] */
} nova_bt_t;

static uint8_t bt_snap_addr[2][30][6] __attribute__((unused));
static uint8_t bt_conn_addr[6] __attribute__((unused));
static int bt_snap_cnt[2] __attribute__((unused));
static uint8_t bt_conn_valid __attribute__((unused));

#define NOVA_BT_KEY_FORGET     2    /* LV_KEY_HOME (raw 0x25 long-press 0xA1) */
#define NOVA_BT_KEY_FORGET_ALT 0x16 /* NOVA_KEY_HOLD_RIGHT (raw 0x43 long-press 0x88/0x8A) */

#endif

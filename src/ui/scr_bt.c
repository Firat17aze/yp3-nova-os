/* Bluetooth screen: power toggle, paired devices, scan, found devices.
 * All device actions go through nova_app.bt; without a backend it shows a notice. */
#include "nova_ui.h"
#include <string.h>

static nova_vlist_t list;
static nova_bt_dev_t paired[NOVA_BT_MAX], found[NOVA_BT_MAX];
static int n_paired, n_found, scanning;
static uint32_t next_poll;

enum { ROW_TOGGLE = 0 };   /* then paired[0..n_paired-1], SCAN, found[0..n_found-1] */

static int bt_on(void) {
	return nova_app.bt && nova_app.bt->enabled(nova_app.bt->ctx);
}

static void poll(void) {
	const nova_bt_t *bt = nova_app.bt;
	if (!bt || !bt_on()) { n_paired = n_found = 0; return; }
	n_paired = bt->list(bt->ctx, 1, paired, NOVA_BT_MAX);
	n_found = scanning ? bt->list(bt->ctx, 0, found, NOVA_BT_MAX) : 0;
	if (n_paired < 0) n_paired = 0;
	if (n_found < 0) n_found = 0;
}

static int row_count(void) {
	if (!nova_app.bt) return 1;      /* just the notice */
	if (!bt_on()) return 1;          /* just the toggle */
	return 1 + n_paired + 1 + n_found;
}

/* kind: 0 toggle, 1 paired, 2 scan, 3 found; sets *k to list index */
static int classify(int idx, int *k) {
	if (idx == ROW_TOGGLE) return 0;
	idx -= 1;
	if (idx < n_paired) { *k = idx; return 1; }
	idx -= n_paired;
	if (idx == 0) return 2;
	*k = idx - 1;
	return 3;
}

static void addr_tail(const nova_bt_dev_t *d, char *dst, size_t cap) {
	lv_snprintf(dst, cap, "%02X:%02X", d->bdaddr[4], d->bdaddr[5]);
}

static void row(nova_entry_t *e, int idx, char *l1, char *l2, size_t cap, const char **icon) {
	int k = 0, kind = classify(idx, &k);
	if (kind == 0) {
		*icon = LV_SYMBOL_BLUETOOTH;
		lv_snprintf(l1, cap, "Bluetooth");
		lv_snprintf(l2, cap, nova_app.bt ? (bt_on() ? "Ligado" : "Desligado") : "Indisponível");
		return;
	}
	if (kind == 2) {
		*icon = LV_SYMBOL_REFRESH;
		lv_snprintf(l1, cap, scanning ? "Buscando…" : "Buscar dispositivos");
		lv_snprintf(l2, cap, scanning ? "Toque para parar" : "%d encontrados", n_found);
		return;
	}
	const nova_bt_dev_t *d = kind == 1 ? &paired[k] : &found[k];
	char tail[16];
	addr_tail(d, tail, sizeof tail);
	*icon = LV_SYMBOL_BLUETOOTH;
	lv_snprintf(l1, cap, "%s", d->name[0] ? d->name : tail);
	if (kind == 1) {
		int conn = d->state == NOVA_BT_CONNECTED;
		lv_snprintf(l2, cap, conn ? "Conectado · OK para desconectar" : "Pareado · %s", tail);
	} else {
		lv_snprintf(l2, cap, "Novo · %s", tail);
	}
}

static void build(nova_entry_t *e, lv_obj_t *root) {
	e->state[2] = 1;
	nova_ui_status(root, "Bluetooth");
	poll();
	nova_vlist_create(&list, e, root, NOVA_STATUS_H + 1, NOVA_H - NOVA_STATUS_H - 1, 1, row_count(), row);
	next_poll = lv_tick_get() + 500;
}

static int key(nova_entry_t *e, uint32_t k) {
	const nova_bt_t *bt = nova_app.bt;
	int idx = e->state[0], i = 0, kind;
	if (!bt) return nova_vlist_key(&list, k);
	if (k == LV_KEY_ENTER) {
		kind = classify(idx, &i);
		if (kind == 0) {
			bt->set_enabled(bt->ctx, !bt_on());
			scanning = 0;
		} else if (kind == 2) {
			scanning = !scanning;
			bt->inquiry(bt->ctx, scanning);
		} else if (kind == 1) {
			if (bt->routing(bt->ctx) && paired[i].state == NOVA_BT_CONNECTED) bt->disconnect(bt->ctx);
			else bt->connect(bt->ctx, 1, i);
		} else {
			bt->connect(bt->ctx, 0, i);
		}
		poll();
		nova_vlist_set_count(&list, row_count());
		return 1;
	}
	if (k == NOVA_BT_KEY_FORGET || k == NOVA_BT_KEY_FORGET_ALT || (k == LV_KEY_RIGHT && !e->state[2])) {   /* forget a paired device */
		kind = classify(idx, &i);
		if (kind == 1) {
			bt->forget(bt->ctx, i);
			poll();
			nova_vlist_set_count(&list, row_count());
			return 1;
		}
	}
	return nova_vlist_key(&list, k);
}

static void tick(nova_entry_t *e) {
	if (!nova_app.bt || !bt_on()) return;
	if ((int32_t)(lv_tick_get() - next_poll) < 0) return;
	next_poll = lv_tick_get() + 500;
	int op = n_paired, of = n_found;
	poll();
	if (op != n_paired || of != n_found) nova_vlist_set_count(&list, row_count());
	else nova_vlist_refresh(&list);
}

const nova_screen_t nova_scr_bt = { build, key, tick, NULL };

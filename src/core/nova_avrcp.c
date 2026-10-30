#include "nova_avrcp.h"

/* Bluetooth SIG company id, big-endian. */
static const uint8_t BT_SIG[3] = { 0x00, 0x19, 0x58 };

uint8_t nova_avrcp_vol_from_pct(int pct) {
	if (pct <= 0) return 0;
	if (pct >= 100) return NOVA_AVRCP_VOL_MAX;
	return (uint8_t)((pct * NOVA_AVRCP_VOL_MAX + 50) / 100);
}

int nova_avrcp_vol_to_pct(uint8_t v) {
	if (v >= NOVA_AVRCP_VOL_MAX) return 100;
	return (v * 100 + NOVA_AVRCP_VOL_MAX / 2) / NOVA_AVRCP_VOL_MAX;
}

static size_t avc_header(uint8_t *b, uint8_t label, uint8_t ctype) {
	b[0] = (uint8_t)(label << 4);   /* AVCTP: label, packet single, C/R=command, IPID=0 */
	b[1] = 0x11; b[2] = 0x0E;       /* PID 0x110E (A/V Remote Control) */
	b[3] = ctype;                   /* AV/C command type */
	b[4] = 0x48;                    /* subunit: PANEL (0x09<<3) | id 0 */
	b[5] = 0x00;                    /* opcode VENDOR DEPENDENT */
	b[6] = BT_SIG[0]; b[7] = BT_SIG[1]; b[8] = BT_SIG[2];
	return 9;
}

size_t nova_avrcp_build_setvol(uint8_t *buf, uint8_t label, uint8_t vol) {
	size_t n = avc_header(buf, label, 0x00 /*CONTROL*/);
	if (vol > NOVA_AVRCP_VOL_MAX) vol = NOVA_AVRCP_VOL_MAX;
	buf[n++] = NOVA_AVRCP_PDU_SET_ABS_VOL;
	buf[n++] = 0x00;                /* packet type */
	buf[n++] = 0x00; buf[n++] = 0x01;   /* parameter length */
	buf[n++] = vol;                 /* 0..127 */
	return n;                       /* 14 */
}

size_t nova_avrcp_build_reg_volume(uint8_t *buf, uint8_t label) {
	size_t n = avc_header(buf, label, 0x03 /*NOTIFY*/);
	buf[n++] = NOVA_AVRCP_PDU_REGISTER_NOTE;
	buf[n++] = 0x00;
	buf[n++] = 0x00; buf[n++] = 0x05;   /* param length */
	buf[n++] = NOVA_AVRCP_EVENT_VOLUME_CHANGED;
	buf[n++] = 0x00; buf[n++] = 0x00; buf[n++] = 0x00; buf[n++] = 0x00;  /* interval */
	return n;                       /* 18 */
}

int nova_avrcp_parse_volume(const uint8_t *buf, size_t len, uint8_t *vol_out) {
	size_t i;
	if (len < 13) return 0;
	/* AVCTP(1)+PID(2)=3; AV/C ctype/subunit/opcode(3)+company(3)=6; then PDU */
	if (buf[1] != 0x11 || buf[2] != 0x0E) return 0;
	if (buf[6] != BT_SIG[0] || buf[7] != BT_SIG[1] || buf[8] != BT_SIG[2]) return 0;
	/* Accept SetAbsoluteVolume response (PDU 0x50) or RegisterNotification volume (0x31/event 0x0D). */
	if (buf[9] == NOVA_AVRCP_PDU_SET_ABS_VOL) {
		if (len >= 14) { *vol_out = buf[13] & NOVA_AVRCP_VOL_MAX; return 1; }
		return 0;
	}
	if (buf[9] == NOVA_AVRCP_PDU_REGISTER_NOTE) {
		for (i = 12; i + 1 < len; i++)
			if (buf[i] == NOVA_AVRCP_EVENT_VOLUME_CHANGED) { *vol_out = buf[i + 1] & NOVA_AVRCP_VOL_MAX; return 1; }
	}
	return 0;
}

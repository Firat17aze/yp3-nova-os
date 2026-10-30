/* nova_avrcp — AVRCP Controller frames for absolute volume (AVRCP 1.4).
 *
 * The SL6801 firmware ships only an AVRCP Target. To control a Bluetooth sink's
 * internal volume the MP3 must act as Controller and send, over the existing
 * AV/C AVCTP channel (L2CAP PSM 0x17), a vendor-dependent CONTROL command:
 *   AVCTP header | PID 0x110E | AV/C(CONTROL, PANEL, VENDOR-DEPENDENT,
 *   company 0x001958, PDU 0x50 SetAbsoluteVolume, len 1, volume 0..127)
 * These builders/parsers are transport-agnostic and unit-tested on the host.
 * Binding to the stock L2CAP send is done by the port only when that primitive
 * and the AV/C channel id are proven; otherwise A2DP attenuation stays the path.
 */
#ifndef NOVA_AVRCP_H
#define NOVA_AVRCP_H

#include <stdint.h>
#include <stddef.h>

#define NOVA_AVRCP_PDU_SET_ABS_VOL   0x50
#define NOVA_AVRCP_PDU_REGISTER_NOTE 0x31
#define NOVA_AVRCP_EVENT_VOLUME_CHANGED 0x0D
#define NOVA_AVRCP_VOL_MAX 0x7F

/* NOVA 0..100 <-> AVRCP 0..127 (rounded). */
uint8_t nova_avrcp_vol_from_pct(int pct);
int     nova_avrcp_vol_to_pct(uint8_t v);

/* Build a SetAbsoluteVolume CONTROL frame into buf (>=14 B); returns length. */
size_t nova_avrcp_build_setvol(uint8_t *buf, uint8_t label, uint8_t vol);
/* Build a RegisterNotification(VOLUME_CHANGED) NOTIFY frame (>=18 B); returns length. */
size_t nova_avrcp_build_reg_volume(uint8_t *buf, uint8_t label);
/* Parse an AVCTP frame; if it carries a VOLUME_CHANGED value, store it and return 1. */
int nova_avrcp_parse_volume(const uint8_t *buf, size_t len, uint8_t *vol_out);

#endif

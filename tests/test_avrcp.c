#include "nova_test.h"
#include "../src/core/nova_avrcp.h"
#include <string.h>

static void test_mapping(void) {
	CHECK_EQ(nova_avrcp_vol_from_pct(0), 0);
	CHECK_EQ(nova_avrcp_vol_from_pct(100), 0x7F);
	CHECK_EQ(nova_avrcp_vol_from_pct(50), 64);        /* 50*127/100 +0.5 */
	CHECK_EQ(nova_avrcp_vol_to_pct(0x7F), 100);
	CHECK_EQ(nova_avrcp_vol_to_pct(0), 0);
	CHECK(nova_avrcp_vol_to_pct(64) >= 49 && nova_avrcp_vol_to_pct(64) <= 51);
}

static void test_setvol_frame(void) {
	uint8_t b[32];
	size_t n = nova_avrcp_build_setvol(b, 5, 100);
	CHECK_EQ(n, 14);
	CHECK_EQ(b[0], 5 << 4);                /* AVCTP label 5, command, single */
	CHECK_EQ(b[1], 0x11); CHECK_EQ(b[2], 0x0E);   /* PID 0x110E */
	CHECK_EQ(b[3], 0x00);                  /* CONTROL */
	CHECK_EQ(b[4], 0x48);                  /* PANEL subunit */
	CHECK_EQ(b[5], 0x00);                  /* VENDOR DEPENDENT */
	CHECK_EQ(b[6], 0x00); CHECK_EQ(b[7], 0x19); CHECK_EQ(b[8], 0x58);  /* BT SIG */
	CHECK_EQ(b[9], 0x50);                  /* SetAbsoluteVolume */
	CHECK_EQ(b[10], 0x00);
	CHECK_EQ(b[11], 0x00); CHECK_EQ(b[12], 0x01);   /* len 1 */
	CHECK_EQ(b[13], 100);                  /* clamped <=127 */
	/* clamp */
	nova_avrcp_build_setvol(b, 0, 200);
	CHECK_EQ(b[13], 0x7F);
}

static void test_reg_frame(void) {
	uint8_t b[32];
	size_t n = nova_avrcp_build_reg_volume(b, 1);
	CHECK_EQ(n, 18);
	CHECK_EQ(b[3], 0x03);                  /* NOTIFY */
	CHECK_EQ(b[9], 0x31);                  /* RegisterNotification */
	CHECK_EQ(b[13], 0x0D);                 /* VOLUME_CHANGED */
}

static void test_parse(void) {
	uint8_t resp[14], got;
	nova_avrcp_build_setvol(resp, 5, 90);
	resp[0] |= 0x02;                       /* mark as response (C/R bit) */
	CHECK_EQ(nova_avrcp_parse_volume(resp, 14, &got), 1);
	CHECK_EQ(got, 90);
	/* a VOLUME_CHANGED notification */
	uint8_t note[20];
	size_t n = nova_avrcp_build_reg_volume(note, 2);
	note[13] = 0x0D; note[14] = 77;        /* event + volume */
	CHECK_EQ(nova_avrcp_parse_volume(note, n, &got), 1);
	CHECK_EQ(got, 77);
	/* non-AVRCP frame rejected */
	uint8_t junk[14] = { 0 };
	CHECK_EQ(nova_avrcp_parse_volume(junk, 14, &got), 0);
}

int main(void) {
	RUN(test_mapping);
	RUN(test_setvol_frame);
	RUN(test_reg_frame);
	RUN(test_parse);
	return nova_test_report();
}

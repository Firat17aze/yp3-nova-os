/* nova_player against the real DBROOT copy (simulated clock). Usage: test_player <dbroot dir> */
#include "nova_test.h"
#include "../src/app/nova_player.h"
#include <stdlib.h>
#include <string.h>

static nova_lib_t lib;
static nova_player_t p;
static uint16_t queue[4096];
static nova_track_t order[4096];

static void test_linear(void) {
	nova_player_init(&p, &lib, NULL, queue, order);
	CHECK_EQ(nova_player_track(&p), NOVA_NO_TRACK);
	nova_player_set_queue(&p, lib.by_title, lib.track_count, 10);
	CHECK_EQ(nova_player_track(&p), lib.by_title[10]);
	CHECK(p.playing);
	CHECK(p.dur_ms >= 150000 && p.dur_ms < 300000);
	nova_player_next(&p);
	CHECK_EQ(p.q_pos, 11);
	nova_player_prev(&p);
	CHECK_EQ(p.q_pos, 10);
	nova_player_tick(&p, 5000);
	nova_player_prev(&p);              /* > 3 s in: restart */
	CHECK_EQ(p.q_pos, 10);
	CHECK_EQ(p.pos_ms, 0);
	nova_player_tick(&p, p.dur_ms);    /* end: auto-advance */
	CHECK_EQ(p.q_pos, 11);
	nova_player_toggle(&p);
	CHECK(!p.playing);
	nova_player_tick(&p, 10000);
	CHECK_EQ(p.pos_ms, 0);
}

static void test_end_of_queue(void) {
	nova_player_init(&p, &lib, NULL, queue, order);
	nova_player_set_queue(&p, lib.by_title, 3, 2);
	nova_player_next(&p);
	CHECK_EQ(p.q_pos, 0);
	CHECK(!p.playing);                 /* repeat off stops */
	nova_player_cycle_repeat(&p);
	CHECK_EQ(p.repeat, NOVA_REPEAT_ALL);
	nova_player_play_pos(&p, 2);
	nova_player_next(&p);
	CHECK(p.playing);
	nova_player_cycle_repeat(&p);      /* ONE */
	nova_player_tick(&p, p.dur_ms);
	CHECK_EQ(p.q_pos, 0);
	CHECK(p.playing);
}

static void test_shuffle(void) {
	static uint8_t seen[4096];
	uint16_t hist[50];
	nova_player_init(&p, &lib, NULL, queue, order);
	nova_player_set_shuffle(&p, 1);
	nova_player_set_queue(&p, lib.by_title, lib.track_count, 0);
	memset(seen, 0, sizeof seen);
	seen[p.q_pos] = 1;
	hist[0] = p.q_pos;
	/* a shuffle cycle visits each track once, so only check uniqueness within one cycle */
	int steps = lib.track_count < 50 ? lib.track_count : 50;
	for (int i = 1; i < steps; i++) {
		nova_player_next(&p);
		CHECK(!seen[p.q_pos]);
		seen[p.q_pos] = 1;
		hist[i] = p.q_pos;
	}
	for (int i = steps - 2; i >= steps - 10; i--) {   /* prev walks back through exact history */
		nova_player_prev(&p);
		CHECK_EQ(p.q_pos, hist[i]);
	}
	nova_player_set_shuffle(&p, 0);
	uint16_t at = p.q_pos;
	nova_player_next(&p);
	CHECK_EQ(p.q_pos, at + 1);
}

int main(int argc, char **argv) {
	static uint8_t storage[1 << 20];
	char path[512];
	FILE *f;
	long len;
	uint8_t *db;
	if (argc < 2) return 2;
	snprintf(path, sizeof path, "%s/db_audio.db", argv[1]);
	if (!(f = fopen(path, "rb"))) return 2;
	fseek(f, 0, SEEK_END);
	len = ftell(f);
	fseek(f, 0, SEEK_SET);
	db = malloc((size_t)len);
	if (fread(db, 1, (size_t)len, f) != (size_t)len) return 2;
	fclose(f);
	CHECK_EQ(nova_lib_build(&lib, db, (size_t)len, storage, sizeof storage), 0);
	RUN(test_linear);
	RUN(test_end_of_queue);
	RUN(test_shuffle);
	return nova_test_report();
}

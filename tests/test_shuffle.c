#include "nova_test.h"
#include "../src/core/nova_shuffle.h"
#include <string.h>

static nova_track_t order[1000];

static void test_empty_and_single(void) {
	nova_shuffle_t s;
	nova_shuffle_init(&s, order, 0, 1);
	CHECK_EQ(nova_shuffle_next(&s), NOVA_NO_TRACK);
	CHECK_EQ(nova_shuffle_prev(&s), NOVA_NO_TRACK);
	CHECK_EQ(nova_shuffle_current(&s), NOVA_NO_TRACK);

	nova_shuffle_init(&s, order, 1, 1);
	for (int i = 0; i < 5; i++) CHECK_EQ(nova_shuffle_next(&s), 0);
	CHECK_EQ(nova_shuffle_prev(&s), 0);
}

/* Every cycle is a permutation, and a cycle never starts with the track that ended the last. */
static void check_cycles(uint16_t n, uint64_t seed) {
	nova_shuffle_t s;
	uint8_t seen[1000];
	nova_track_t last = NOVA_NO_TRACK;
	nova_shuffle_init(&s, order, n, seed);
	for (int c = 0; c < 20; c++) {
		memset(seen, 0, n);
		for (uint16_t i = 0; i < n; i++) {
			nova_track_t t = nova_shuffle_next(&s);
			CHECK(t < n);
			CHECK(!seen[t]);
			seen[t] = 1;
			if (i == 0 && n > 1) CHECK(t != last);
			last = t;
		}
	}
}

static void test_cycles(void) {
	check_cycles(2, 7);
	check_cycles(3, 7);
	check_cycles(50, 123);
	check_cycles(1000, 99);
}

static void test_history_navigation(void) {
	nova_shuffle_t s;
	nova_track_t played[10];
	nova_shuffle_init(&s, order, 100, 42);
	for (int i = 0; i < 10; i++) played[i] = nova_shuffle_next(&s);
	CHECK_EQ(nova_shuffle_prev(&s), played[8]);
	CHECK_EQ(nova_shuffle_prev(&s), played[7]);
	CHECK_EQ(nova_shuffle_prev(&s), played[6]);
	CHECK_EQ(nova_shuffle_next(&s), played[7]);
	CHECK_EQ(nova_shuffle_next(&s), played[8]);
	CHECK_EQ(nova_shuffle_next(&s), played[9]);
	nova_track_t fresh = nova_shuffle_next(&s);
	for (int i = 0; i < 10; i++) CHECK(fresh != played[i]);
	/* At the oldest entry prev stays put. */
	for (int i = 0; i < 20; i++) nova_shuffle_prev(&s);
	CHECK_EQ(nova_shuffle_current(&s), played[0]);
}

static void test_select_after_back(void) {
	nova_shuffle_t s;
	nova_track_t p[6];
	nova_shuffle_init(&s, order, 100, 5);
	for (int i = 0; i < 6; i++) p[i] = nova_shuffle_next(&s);
	nova_shuffle_prev(&s);
	nova_shuffle_prev(&s); /* cursor on p[3] */
	nova_track_t pick = NOVA_NO_TRACK;
	for (nova_track_t t = 0; t < 100; t++) {
		int used = 0;
		for (int i = 0; i < 6; i++) used |= p[i] == t;
		if (!used) { pick = t; break; }
	}
	CHECK_EQ(nova_shuffle_select(&s, pick), pick);
	CHECK_EQ(nova_shuffle_prev(&s), p[3]);   /* history before the cursor kept */
	CHECK_EQ(nova_shuffle_next(&s), pick);   /* forward branch was p[4],p[5]; now dropped */
	/* Rest of the cycle never draws pick, p[0..5] again. */
	for (int i = 0; i < 100 - 7; i++) {
		nova_track_t t = nova_shuffle_next(&s);
		CHECK(t != pick);
		for (int j = 0; j < 6; j++) CHECK(t != p[j]);
	}
}

static void test_determinism(void) {
	nova_shuffle_t a, b;
	static nova_track_t order_b[300];
	nova_shuffle_init(&a, order, 300, 2024);
	nova_shuffle_init(&b, order_b, 300, 2024);
	for (int i = 0; i < 1000; i++) CHECK_EQ(nova_shuffle_next(&a), nova_shuffle_next(&b));
}

/* Reference model: plain array history, no ring limit within the run length used. */
static void test_random_ops(void) {
	enum { N = 37, OPS = 10000 };
	nova_shuffle_t s;
	nova_pcg32_t rng;
	nova_track_t model[OPS + 1];
	int len = 0, cur = -1;
	nova_shuffle_init(&s, order, N, 777);
	nova_pcg32_seed(&rng, 1, 2);
	for (int i = 0; i < OPS; i++) {
		uint32_t op = nova_pcg32_bounded(&rng, 10);
		nova_track_t got;
		if (op < 6) {
			got = nova_shuffle_next(&s);
			if (cur + 1 < len) CHECK_EQ(got, model[++cur]);
			else { model[len++] = got; cur = len - 1; }
		} else if (op < 9) {
			got = nova_shuffle_prev(&s);
			int oldest = len > NOVA_SHUFFLE_HISTORY ? len - NOVA_SHUFFLE_HISTORY : 0;
			if (cur > oldest) cur--;
			if (cur >= 0) CHECK_EQ(got, model[cur]);
		} else {
			nova_track_t t = (nova_track_t)nova_pcg32_bounded(&rng, N);
			got = nova_shuffle_select(&s, t);
			CHECK_EQ(got, t);
			len = cur + 1;
			model[len++] = t;
			cur = len - 1;
		}
		if (cur < 0) {
			CHECK_EQ(nova_shuffle_current(&s), NOVA_NO_TRACK);
			continue;
		}
		CHECK(nova_shuffle_current(&s) < N);
		CHECK_EQ(nova_shuffle_current(&s), model[cur]);
	}
}

static void test_persistence(void) {
	nova_shuffle_t a, b;
	static nova_track_t order_b[200];
	static uint8_t blob[4096];
	nova_shuffle_init(&a, order, 200, 9);
	for (int i = 0; i < 150; i++) nova_shuffle_next(&a);
	nova_shuffle_prev(&a);
	nova_shuffle_prev(&a);
	size_t n = nova_shuffle_save(&a, blob, sizeof blob);
	CHECK(n == nova_shuffle_blob_size(&a));
	nova_shuffle_init(&b, order_b, 200, 0);
	CHECK_EQ(nova_shuffle_load(&b, blob, n), 0);
	CHECK_EQ(nova_shuffle_current(&b), nova_shuffle_current(&a));
	for (int i = 0; i < 500; i++) CHECK_EQ(nova_shuffle_next(&a), nova_shuffle_next(&b));
	/* Corruption is rejected. */
	blob[50] ^= 0xFF;
	blob[51] ^= 0xFF;
	CHECK(nova_shuffle_load(&b, blob, n) != 0);
	CHECK(nova_shuffle_load(&b, blob, 10) != 0);
}

static void test_removed(void) {
	nova_shuffle_t s;
	uint8_t removed[2] = { 0x0F, 0x00 }; /* tracks 0..3 gone */
	nova_shuffle_init(&s, order, 10, 3);
	nova_shuffle_set_removed(&s, removed);
	for (int i = 0; i < 60; i++) CHECK(nova_shuffle_next(&s) >= 4);
	removed[0] = removed[1] = 0xFF;
	CHECK_EQ(nova_shuffle_next(&s), NOVA_NO_TRACK);
}

static void test_history_ring(void) {
	nova_shuffle_t s;
	nova_shuffle_init(&s, order, 1000, 11);
	for (int i = 0; i < NOVA_SHUFFLE_HISTORY + 50; i++) nova_shuffle_next(&s);
	int steps = 0;
	nova_track_t before;
	do { before = nova_shuffle_current(&s); nova_shuffle_prev(&s); steps++; }
	while (nova_shuffle_current(&s) != before && steps < 10000);
	CHECK_EQ(steps, NOVA_SHUFFLE_HISTORY);
}

int main(void) {
	RUN(test_empty_and_single);
	RUN(test_cycles);
	RUN(test_history_navigation);
	RUN(test_select_after_back);
	RUN(test_determinism);
	RUN(test_random_ops);
	RUN(test_persistence);
	RUN(test_removed);
	RUN(test_history_ring);
	return nova_test_report();
}

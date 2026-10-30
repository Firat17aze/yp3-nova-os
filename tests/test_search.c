/* nova_search unit tests; with a DBROOT dir argument also tests nova_libsearch on real data. */
#include "nova_test.h"
#include "fixture_dataset.h"
#include "../src/core/nova_search.h"
#include "../src/app/nova_libsearch.h"
#include <stdlib.h>
#include <string.h>
#include <time.h>

static int norm_is(const char *src, const char *want) {
	char b[64];
	nova_normalize(b, sizeof b, src, strlen(src));
	if (strcmp(b, want)) printf("  norm(\"%s\") = \"%s\"\n", src, b);
	return !strcmp(b, want);
}

static void test_normalize(void) {
	CHECK(norm_is("Hello World", "hello world"));
	CHECK(norm_is("  Açaí  Coração!! ", "acai coracao"));
	CHECK(norm_is("ÉDITH Piaf", "edith piaf"));
	CHECK(norm_is("AC/DC - Back_in Black", "ac dc back in black"));
	CHECK(norm_is("Beyoncé", "beyonce"));
	CHECK(norm_is("\xE2\x80\x99Til", "til"));   /* U+2019 dropped */
	CHECK(norm_is("", ""));
	char small[4];
	CHECK_EQ(nova_normalize(small, sizeof small, "abcdef", 6), 3);
	CHECK(!strcmp(small, "abc"));
	/* truncated UTF-8 lead byte at end must not overrun */
	CHECK(norm_is("caf\xC3", "caf"));
}

static void test_rank(void) {
	CHECK_EQ(nova_match_rank("aurora boreal", "aur"), 3);
	CHECK_EQ(nova_match_rank("aurora boreal", "bor"), 2);
	CHECK_EQ(nova_match_rank("aurora boreal", "real"), 1);
	CHECK_EQ(nova_match_rank("aurora boreal", "xyz"), 0);
	CHECK_EQ(nova_match_rank("aurora boreal", ""), 0);
	CHECK_EQ(nova_match_rank("", "a"), 0);
}

static void test_hits(void) {
	nova_hit_t h[3];
	size_t n = 0;
	nova_hit_t a = { 5, 1, 0 }, b = { 2, 3, 0 }, c = { 9, 2, 0 }, d = { 1, 1, 0 }, z = { 0, 0, 0 };
	n = nova_hits_insert(h, n, 3, a);
	n = nova_hits_insert(h, n, 3, b);
	n = nova_hits_insert(h, n, 3, c);
	n = nova_hits_insert(h, n, 3, d);   /* rank 1 idx 1 beats rank 1 idx 5 */
	n = nova_hits_insert(h, n, 3, z);   /* rank 0 ignored */
	CHECK_EQ(n, 3);
	CHECK_EQ(h[0].index, 2);
	CHECK_EQ(h[1].index, 9);
	CHECK_EQ(h[2].index, 1);
}

static nova_lib_t lib;

static void test_lib_search(void) {
	nova_hit_t hits[32];
	char t[NOVA_LIB_TEXT];
	clock_t t0 = clock();
	size_t n = nova_lib_search_tracks(&lib, FIX_TITLE_QUERY, hits, 32);
	printf("  track search: %zu hits, %.1f ms\n", n, (clock() - t0) * 1000.0 / CLOCKS_PER_SEC);
	CHECK(n >= 1);
	if (n) {
		nova_lib_title(&lib, hits[0].index, t, sizeof t);
		CHECK(!strcmp(t, FIX_PROBE_TITLE));
		CHECK_EQ(hits[0].rank, 3);
	}
	n = nova_lib_search_tracks(&lib, FIX_ARTIST_QUERY, hits, 32);
	CHECK(n >= 1);
	for (size_t i = 0; i < n; i++) CHECK_EQ(hits[i].field, 1);
	n = nova_lib_search_artists(&lib, FIX_ARTIST_PART, hits, 32);
	CHECK(n >= 1);
	if (n) {
		nova_lib_artist(&lib, lib.artists[hits[0].index].sample, t, sizeof t);
		printf("  artist hit: %s\n", t);
		CHECK_EQ(hits[0].rank, 2);
	}
	CHECK_EQ(nova_lib_search_tracks(&lib, "   ", hits, 32), 0);
	CHECK_EQ(nova_lib_search_tracks(&lib, "zzqqxx", hits, 32), 0);
}

int main(int argc, char **argv) {
	RUN(test_normalize);
	RUN(test_rank);
	RUN(test_hits);
	if (argc > 1) {
		static uint8_t storage[1 << 20];
		char path[512];
		FILE *f;
		long len;
		uint8_t *db;
		snprintf(path, sizeof path, "%s/db_audio.db", argv[1]);
		if (!(f = fopen(path, "rb"))) return 2;
		fseek(f, 0, SEEK_END);
		len = ftell(f);
		fseek(f, 0, SEEK_SET);
		db = malloc((size_t)len);
		if (fread(db, 1, (size_t)len, f) != (size_t)len) return 2;
		fclose(f);
		CHECK_EQ(nova_lib_build(&lib, db, (size_t)len, storage, sizeof storage), 0);
		RUN(test_lib_search);
	}
	return nova_test_report();
}

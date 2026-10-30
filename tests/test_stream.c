/* nova_lib streaming mode against the real db_audio.db read through a callback.
 * Usage: test_stream <dbroot dir> */
#include "nova_test.h"
#include "fixture_dataset.h"
#include "../src/app/nova_lib.h"
#include "../src/app/nova_libsearch.h"
#include <stdlib.h>
#include <string.h>
#include <time.h>

static FILE *f;
static unsigned long reads, bytes;

static int rd(void *ctx, uint32_t off, void *buf, uint32_t len) {
	reads++;
	bytes += len;
	return fseek(f, (long)off, SEEK_SET) || fread(buf, 1, len, f) != len;
}

static nova_lib_t s, m;   /* streaming, in-memory reference */

static void norm(const char *src, char *dst) {
	nova_normalize(dst, NOVA_LIB_TEXT, src, NOVA_LIB_TEXT);
}

static void test_counts(void) {
	CHECK_EQ(s.track_count, FIX_TRACKS);
	printf("  stream: %u artists, %u albums (memory: %u, %u)\n", s.artist_count, s.album_count,
		m.artist_count, m.album_count);
	/* folding accents/punctuation can only merge groups, never split them */
	CHECK(s.artist_count <= m.artist_count && s.artist_count > m.artist_count * 9 / 10);
	CHECK(s.album_count <= m.album_count && s.album_count > m.album_count * 9 / 10);
}

static void check_groups(const nova_group_t *g, uint16_t n, const uint16_t *ids,
		void (*tag)(const nova_lib_t *, uint16_t, char *, size_t)) {
	char a[NOVA_LIB_TEXT], b[NOVA_LIB_TEXT], na[NOVA_LIB_TEXT], nb[NOVA_LIB_TEXT];
	uint32_t total = 0, bad = 0;
	for (uint16_t i = 0; i < n; i++) {
		tag(&s, g[i].sample, a, sizeof a);
		norm(a, na);
		for (uint16_t k = 0; k < g[i].count; k++) {
			tag(&s, ids[g[i].first + k], b, sizeof b);
			norm(b, nb);
			bad += strcmp(na, nb) != 0;
		}
		total += g[i].count;
	}
	CHECK_EQ(bad, 0);   /* a hash collision would show up here */
	CHECK_EQ(total, s.track_count);
}

static void test_groups(void) {
	check_groups(s.artists, s.artist_count, s.by_artist, nova_lib_artist);
	check_groups(s.albums, s.album_count, s.by_album, nova_lib_album);
}

static void test_title_order(void) {
	char a[NOVA_LIB_TEXT], b[NOVA_LIB_TEXT], na[NOVA_LIB_TEXT], nb[NOVA_LIB_TEXT];
	for (uint16_t i = 1; i < s.track_count; i++) {
		nova_lib_title(&s, s.by_title[i - 1], a, sizeof a);
		nova_lib_title(&s, s.by_title[i], b, sizeof b);
		norm(a, na);
		norm(b, nb);
		CHECK(strncmp(na, nb, 4) <= 0);   /* ordered by the 4-char key */
	}
}

static void test_search_streaming(void) {
	nova_hit_t hits[8];
	char t[NOVA_LIB_TEXT];
	unsigned long r0 = reads;
	clock_t c0 = clock();
	size_t n = nova_lib_search_tracks(&s, FIX_TITLE_QUERY, hits, 8);
	printf("  search: %lu record reads, %.0f ms\n", reads - r0, (clock() - c0) * 1000.0 / CLOCKS_PER_SEC);
	CHECK(n >= 1);
	if (n) {
		nova_lib_title(&s, hits[0].index, t, sizeof t);
		CHECK(!strcmp(t, FIX_PROBE_TITLE));
	}
}

int main(int argc, char **argv) {
	static uint8_t mem_storage[1 << 20], storage[1 << 20];
	static uint32_t scratch[4096];
	char path[512];
	long len;
	uint8_t *db;
	clock_t c0;
	if (argc < 2) return 2;
	snprintf(path, sizeof path, "%s/db_audio.db", argv[1]);
	if (!(f = fopen(path, "rb"))) return 2;
	fseek(f, 0, SEEK_END);
	len = ftell(f);
	db = malloc((size_t)len);
	fseek(f, 0, SEEK_SET);
	if (fread(db, 1, (size_t)len, f) != (size_t)len) return 2;
	CHECK_EQ(nova_lib_build(&m, db, (size_t)len, mem_storage, sizeof mem_storage), 0);
	c0 = clock();
	CHECK_EQ(nova_lib_build_stream(&s, (uint16_t)(len / 542), rd, NULL, storage, sizeof storage,
		scratch, sizeof scratch), 0);
	printf("  stream build: %lu reads, %lu KB, %.0f ms, storage %zu B, scratch %zu B\n", reads, bytes / 1024,
		(clock() - c0) * 1000.0 / CLOCKS_PER_SEC, nova_lib_stream_storage_size(s.track_count),
		(size_t)s.track_count * 4);
	RUN(test_counts);
	RUN(test_groups);
	RUN(test_title_order);
	RUN(test_search_streaming);
	return nova_test_report();
}

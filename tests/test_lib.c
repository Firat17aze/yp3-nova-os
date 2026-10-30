/* nova_lib against a DBROOT directory (CI: the fictional fixture). Usage: test_lib <dbroot dir> */
#include "nova_test.h"
#include "fixture_dataset.h"
#include "../src/app/nova_lib.h"
#include <stdlib.h>
#include <string.h>
#include <time.h>

static nova_lib_t lib;

static int ci(const char *a, const char *b) {
	for (;; a++, b++) {
		int x = (*a >= 'A' && *a <= 'Z') ? *a + 32 : *a, y = (*b >= 'A' && *b <= 'Z') ? *b + 32 : *b;
		if (x != y || !x) return (unsigned char)x - (unsigned char)y;
	}
}

static void test_counts(void) {
	CHECK_EQ(lib.track_count, FIX_TRACKS);
	CHECK(lib.artist_count >= FIX_MIN_GROUPS && lib.artist_count < FIX_TRACKS);
	CHECK(lib.album_count >= FIX_MIN_GROUPS && lib.album_count < FIX_TRACKS);
	printf("  %u tracks, %u artists, %u albums\n", lib.track_count, lib.artist_count, lib.album_count);
}

static void test_sorted_and_grouped(void) {
	char a[NOVA_LIB_TEXT], b[NOVA_LIB_TEXT];
	uint32_t total = 0;
	for (uint16_t i = 1; i < lib.track_count; i++) {
		nova_lib_title(&lib, lib.by_title[i - 1], a, sizeof a);
		nova_lib_title(&lib, lib.by_title[i], b, sizeof b);
		CHECK(ci(a, b) <= 0);
	}
	for (uint16_t g = 0; g < lib.artist_count; g++) {
		nova_lib_artist(&lib, lib.artists[g].sample, a, sizeof a);
		for (uint16_t k = 0; k < lib.artists[g].count; k++) {
			nova_lib_artist(&lib, lib.by_artist[lib.artists[g].first + k], b, sizeof b);
			CHECK_EQ(ci(a, b), 0);
		}
		total += lib.artists[g].count;
	}
	CHECK_EQ(total, lib.track_count);
}

static void test_title_strips_artist(void) {
	char t[NOVA_LIB_TEXT];
	nova_lib_title(&lib, FIX_PROBE, t, sizeof t);   /* "<artist> - <title>.mp3" */
	CHECK(!strcmp(t, FIX_PROBE_TITLE));
}

int main(int argc, char **argv) {
	static uint8_t storage[1 << 20];
	char path[512];
	FILE *f;
	uint8_t *db;
	long len;
	clock_t t0;
	if (argc < 2) return 2;
	snprintf(path, sizeof path, "%s/db_audio.db", argv[1]);
	f = fopen(path, "rb");
	if (!f) return 2;
	fseek(f, 0, SEEK_END);
	len = ftell(f);
	fseek(f, 0, SEEK_SET);
	db = malloc((size_t)len);
	if (fread(db, 1, (size_t)len, f) != (size_t)len) return 2;
	fclose(f);
	t0 = clock();
	CHECK_EQ(nova_lib_build(&lib, db, (size_t)len, storage, sizeof storage), 0);
	printf("  build: %.0f ms, storage %zu bytes\n", (clock() - t0) * 1000.0 / CLOCKS_PER_SEC,
		nova_lib_storage_size(lib.track_count));
	RUN(test_counts);
	RUN(test_sorted_and_grouped);
	RUN(test_title_strips_artist);
	return nova_test_report();
}

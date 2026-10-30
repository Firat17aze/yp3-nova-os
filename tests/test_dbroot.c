/* Validates nova_dbroot against a DBROOT directory (CI: the fictional fixture).
 * Usage: test_dbroot <dir with db_audio.db, db_artist.db, db_album.db> */
#include "nova_test.h"
#include "fixture_dataset.h"
#include "../src/core/nova_dbroot.h"
#include <stdlib.h>
#include <string.h>

static uint8_t *load(const char *dir, const char *name, size_t *len) {
	char path[512];
	FILE *f;
	uint8_t *buf;
	snprintf(path, sizeof path, "%s/%s", dir, name);
	f = fopen(path, "rb");
	if (!f) { printf("cannot open %s\n", path); exit(2); }
	fseek(f, 0, SEEK_END);
	*len = (size_t)ftell(f);
	fseek(f, 0, SEEK_SET);
	buf = malloc(*len);
	if (fread(buf, 1, *len, f) != *len) exit(2);
	fclose(f);
	return buf;
}

static const char *dir;
static uint8_t *audio;
static size_t audio_len;

static void test_audio_records(void) {
	nova_db_audio_t a;
	char buf[256];
	CHECK_EQ(audio_len % NOVA_DB_AUDIO_REC, 0);
	CHECK_EQ(nova_db_audio_count(audio_len), FIX_TRACKS);
	for (uint32_t i = 0; i < nova_db_audio_count(audio_len); i++) {
		CHECK_EQ(nova_db_audio_get(audio, audio_len, i, &a), 0);
		CHECK(!memcmp(a.path, "0:\\", 3));
		nova_db_field(buf, sizeof buf, a.name, NOVA_DB_NAME_LEN);
		size_t pl = strnlen(a.path, NOVA_DB_PATH_LEN), nl = strlen(buf);
		/* The name field is the path's last component. */
		CHECK(pl >= nl && !memcmp(a.path + pl - nl, buf, nl));
	}
	CHECK_EQ(nova_db_audio_get(audio, audio_len, FIX_TRACKS, &a), -1);
	nova_db_audio_get(audio, audio_len, FIX_PROBE, &a);
	nova_db_field(buf, sizeof buf, a.artist, NOVA_DB_TAG_LEN);
	CHECK(!strcmp(buf, FIX_PROBE_ARTIST));
}

/* Every track must be reachable from the group index, and each member's tag must equal the group name. */
static void check_groups(const char *file, size_t tag_off) {
	size_t len;
	uint8_t *db = load(dir, file, &len);
	uint8_t *seen = calloc(nova_db_audio_count(audio_len), 1);
	uint32_t groups = 0, members = 0, mismatched = 0, covered = 0;
	nova_db_group_t g;
	for (uint32_t i = 0; nova_db_group_get(db, len, i, &g) == 0; i++) {
		static const uint8_t zero[NOVA_DB_GROUP_REC];
		if (!memcmp(db + i * NOVA_DB_GROUP_REC, zero, NOVA_DB_GROUP_REC)) break;
		groups++;
		for (uint32_t j = 0; j < g.count; j++) {
			int32_t t = nova_db_group_member(db, len, &g, j, audio_len);
			if (t < 0) { mismatched++; continue; }
			const char *tag = (const char *)audio + (size_t)t * NOVA_DB_AUDIO_REC + tag_off;
			if (strncmp(tag, g.name, NOVA_DB_TAG_LEN)) { mismatched++; continue; }
			members++;
			if (!seen[t]) { seen[t] = 1; covered++; }
		}
	}
	printf("  %s: %u groups, %u verified members, %u unverified, %u/%u tracks covered\n",
		file, groups, members, mismatched, covered, nova_db_audio_count(audio_len));
	CHECK_EQ(covered, nova_db_audio_count(audio_len));
	free(seen);
	free(db);
}

static void test_artist_index(void) { check_groups("db_artist.db", 526); }
static void test_album_index(void) { check_groups("db_album.db", 510); }

int main(int argc, char **argv) {
	if (argc < 2) { printf("usage: %s <dbroot dir>\n", argv[0]); return 2; }
	dir = argv[1];
	audio = load(dir, "db_audio.db", &audio_len);
	RUN(test_audio_records);
	RUN(test_artist_index);
	RUN(test_album_index);
	return nova_test_report();
}

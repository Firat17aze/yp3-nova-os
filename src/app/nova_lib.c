#include "nova_lib.h"
#include "../core/nova_dbroot.h"
#include "../core/nova_search.h"
#include <string.h>

static char lower(char c) {
	return (c >= 'A' && c <= 'Z') ? (char)(c - 'A' + 'a') : c;
}

static int cmp_ci(const char *a, const char *b) {
	for (;; a++, b++) {
		char x = lower(*a), y = lower(*b);
		if (x != y || !x) return (unsigned char)x - (unsigned char)y;
	}
}

static const uint8_t *record(const nova_lib_t *lib, uint16_t t) {
	nova_lib_t *m = (nova_lib_t *)lib;   /* the cache is mutable state behind a const view */
	unsigned slot = t % NOVA_LIB_CACHE;
	uint8_t *r;
	if (lib->db) return lib->db + (size_t)t * NOVA_DB_AUDIO_REC;
	r = m->cache + slot * NOVA_DB_AUDIO_REC;
	if (m->cache_tag[slot] != t) {
		if (m->read(m->read_ctx, (uint32_t)t * NOVA_DB_AUDIO_REC, r, NOVA_DB_AUDIO_REC)) memset(r, 0, NOVA_DB_AUDIO_REC);
		m->cache_tag[slot] = t;
	}
	return r;
}

static const char *field(const nova_lib_t *lib, uint16_t t, size_t off) {
	return (const char *)record(lib, t) + off;
}

/* Stock firmware writes "unknow" for missing tags. */
static void tag(const nova_lib_t *lib, uint16_t t, size_t off, char *dst, size_t cap) {
	nova_db_field(dst, cap, field(lib, t, off), NOVA_DB_TAG_LEN);
	if (!dst[0] || !strcmp(dst, "unknow")) {
		dst[0] = 0;
	}
}

void nova_lib_artist(const nova_lib_t *lib, uint16_t t, char *dst, size_t cap) {
	tag(lib, t, 526, dst, cap);
}

void nova_lib_album(const nova_lib_t *lib, uint16_t t, char *dst, size_t cap) {
	tag(lib, t, 510, dst, cap);
}

void nova_lib_path(const nova_lib_t *lib, uint16_t t, char *dst, size_t cap) {
	nova_db_field(dst, cap, field(lib, t, 0), NOVA_DB_PATH_LEN);
}

void nova_lib_title(const nova_lib_t *lib, uint16_t t, char *dst, size_t cap) {
	char artist[NOVA_DB_TAG_LEN + 1];
	char *dot, *sep;
	size_t n, al;
	nova_db_field(dst, cap, field(lib, t, 255), NOVA_DB_NAME_LEN);
	dot = strrchr(dst, '.');
	if (dot && dot != dst) *dot = 0;
	/* "Artist - Title": drop the artist part when it matches the (truncated) tag. */
	sep = strstr(dst, " - ");
	nova_lib_artist(lib, t, artist, sizeof artist);
	al = strlen(artist);
	if (sep && al && (size_t)(sep - dst) >= al) {
		size_t i;
		for (i = 0; i < al && lower(dst[i]) == lower(artist[i]); i++) {}
		if (i == al) {
			n = strlen(sep + 3);
			memmove(dst, sep + 3, n + 1);
		}
	}
}

/* ---- sorting without libc qsort context: shell sort with a key function ---- */

typedef struct {
	const nova_lib_t *lib;
	int key;              /* 0 title, 1 artist, 2 album */
} sort_ctx_t;

static int cmp_tracks(const sort_ctx_t *c, uint16_t a, uint16_t b) {
	char x[NOVA_LIB_TEXT], y[NOVA_LIB_TEXT];
	int r = 0;
	if (c->key == 1) {
		nova_lib_artist(c->lib, a, x, sizeof x);
		nova_lib_artist(c->lib, b, y, sizeof y);
		r = cmp_ci(x, y);
	} else if (c->key == 2) {
		nova_lib_album(c->lib, a, x, sizeof x);
		nova_lib_album(c->lib, b, y, sizeof y);
		r = cmp_ci(x, y);
	}
	if (r) return r;
	nova_lib_title(c->lib, a, x, sizeof x);
	nova_lib_title(c->lib, b, y, sizeof y);
	r = cmp_ci(x, y);
	return r ? r : (int)a - (int)b;
}

static void sort_ids(uint16_t *ids, uint16_t n, const sort_ctx_t *c) {
	uint16_t gap, i, j, v;
	for (gap = n / 2; gap > 0; gap /= 2) {
		for (i = gap; i < n; i++) {
			v = ids[i];
			for (j = i; j >= gap && cmp_tracks(c, ids[j - gap], v) > 0; j -= gap)
				ids[j] = ids[j - gap];
			ids[j] = v;
		}
	}
}

static uint16_t group(const nova_lib_t *lib, const uint16_t *ids, uint16_t n, size_t off, nova_group_t *out) {
	char prev[NOVA_LIB_TEXT] = "", cur[NOVA_LIB_TEXT];
	uint16_t i, g = 0;
	for (i = 0; i < n; i++) {
		tag(lib, ids[i], off, cur, sizeof cur);
		if (i == 0 || cmp_ci(prev, cur)) {
			out[g].first = i;
			out[g].count = 0;
			out[g].sample = ids[i];
			g++;
			memcpy(prev, cur, sizeof cur);
		}
		out[g - 1].count++;
	}
	return g;
}

size_t nova_lib_storage_size(uint16_t n) {
	return (size_t)n * (3 * sizeof(uint16_t) + 2 * sizeof(nova_group_t));
}

int nova_lib_build(nova_lib_t *lib, const uint8_t *db, size_t db_len, void *storage, size_t storage_len) {
	uint32_t count = nova_db_audio_count(db_len);
	uint8_t *p = storage;
	uint16_t i;
	sort_ctx_t c;
	if (count > 0xFFFE || storage_len < nova_lib_storage_size((uint16_t)count)) return -1;
	memset(lib, 0, sizeof *lib);
	lib->db = db;
	lib->db_len = db_len;
	lib->track_count = (uint16_t)count;
	lib->by_title = (uint16_t *)p;  p += count * sizeof(uint16_t);
	lib->by_artist = (uint16_t *)p; p += count * sizeof(uint16_t);
	lib->by_album = (uint16_t *)p;  p += count * sizeof(uint16_t);
	lib->artists = (nova_group_t *)p; p += count * sizeof(nova_group_t);
	lib->albums = (nova_group_t *)p;
	for (i = 0; i < count; i++) lib->by_title[i] = lib->by_artist[i] = lib->by_album[i] = i;
	c.lib = lib;
	c.key = 0; sort_ids(lib->by_title, lib->track_count, &c);
	c.key = 1; sort_ids(lib->by_artist, lib->track_count, &c);
	c.key = 2; sort_ids(lib->by_album, lib->track_count, &c);
	lib->artist_count = group(lib, lib->by_artist, lib->track_count, 526, lib->artists);
	lib->album_count = group(lib, lib->by_album, lib->track_count, 510, lib->albums);
	return 0;
}

/* ---- streaming build ---- */

static uint32_t text_key(const char *raw, size_t raw_len, int prefix_only) {
	char n[NOVA_LIB_TEXT];
	uint32_t h = 2166136261u, k;
	size_t len = nova_normalize(n, sizeof n, raw, raw_len), i;
	if (prefix_only)   /* 4 chars, big-endian so integer order == text order */
		return (uint32_t)(uint8_t)n[0] << 24 | (uint32_t)(uint8_t)(len > 1 ? n[1] : 0) << 16 |
			(uint32_t)(uint8_t)(len > 2 ? n[2] : 0) << 8 | (uint8_t)(len > 3 ? n[3] : 0);
	/* grouping key: first char + 24-bit hash; display order is fixed later by sort_groups() */
	for (i = 0; i < len; i++) h = (h ^ (uint8_t)n[i]) * 16777619u;
	k = (uint32_t)(uint8_t)n[0] << 24;
	return k | ((h ^ (h >> 24)) & 0xFFFFFF);
}

static void sort_by_key(uint16_t *ids, uint16_t n, const uint32_t *key) {
	uint16_t gap, i, j, v;
	for (i = 0; i < n; i++) ids[i] = i;
	for (gap = n / 2; gap > 0; gap /= 2)
		for (i = gap; i < n; i++) {
			v = ids[i];
			for (j = i; j >= gap && (key[ids[j - gap]] > key[v] ||
					(key[ids[j - gap]] == key[v] && ids[j - gap] > v)); j -= gap)
				ids[j] = ids[j - gap];
			ids[j] = v;
		}
}

static uint16_t group_by_key(const uint16_t *ids, uint16_t n, const uint32_t *key, nova_group_t *out) {
	uint16_t i, g = 0;
	for (i = 0; i < n; i++) {
		if (i == 0 || key[ids[i]] != key[ids[i - 1]]) {
			out[g].first = i;
			out[g].count = 0;
			out[g].sample = ids[i];
			g++;
		}
		out[g - 1].count++;
	}
	return g;
}

/* Orders groups by the 4-char prefix of their name; key[] is reused as scratch. */
static void sort_groups(nova_lib_t *lib, nova_group_t *g, uint16_t n, uint32_t *key, int kind) {
	char b[NOVA_LIB_TEXT];
	uint16_t gap, i, j;
	for (i = 0; i < n; i++) {
		if (kind == 1) nova_lib_artist(lib, g[i].sample, b, sizeof b);
		else nova_lib_album(lib, g[i].sample, b, sizeof b);
		key[i] = text_key(b, sizeof b, 1);
	}
	for (gap = n / 2; gap > 0; gap /= 2)
		for (i = gap; i < n; i++) {
			nova_group_t gv = g[i];
			uint32_t kv = key[i];
			for (j = i; j >= gap && (key[j - gap] > kv || (key[j - gap] == kv && g[j - gap].first > gv.first)); j -= gap) {
				g[j] = g[j - gap];
				key[j] = key[j - gap];
			}
			g[j] = gv;
			key[j] = kv;
		}
}

/* kind: 0 title, 1 artist, 2 album */
static void stream_keys(nova_lib_t *lib, uint32_t *key, int kind) {
	char b[NOVA_LIB_TEXT];
	for (uint16_t t = 0; t < lib->track_count; t++) {
		if (kind == 0) nova_lib_title(lib, t, b, sizeof b);
		else if (kind == 1) nova_lib_artist(lib, t, b, sizeof b);
		else nova_lib_album(lib, t, b, sizeof b);
		key[t] = text_key(b, sizeof b, kind == 0);
	}
}

size_t nova_lib_stream_storage_size(uint16_t n) {
	return nova_lib_storage_size(n) + NOVA_LIB_CACHE * NOVA_DB_AUDIO_REC;
}

int nova_lib_build_stream(nova_lib_t *lib, uint16_t count, nova_read_fn read, void *ctx,
		void *storage, size_t storage_len, void *scratch, size_t scratch_len) {
	uint8_t *p = storage;
	uint32_t *key = scratch;
	if (count > 0xFFFE || storage_len < nova_lib_stream_storage_size(count) ||
			scratch_len < (size_t)count * sizeof(uint32_t) || !read) return -1;
	memset(lib, 0, sizeof *lib);
	lib->track_count = count;
	lib->read = read;
	lib->read_ctx = ctx;
	lib->by_title = (uint16_t *)p;  p += count * sizeof(uint16_t);
	lib->by_artist = (uint16_t *)p; p += count * sizeof(uint16_t);
	lib->by_album = (uint16_t *)p;  p += count * sizeof(uint16_t);
	lib->artists = (nova_group_t *)p; p += count * sizeof(nova_group_t);
	lib->albums = (nova_group_t *)p;  p += count * sizeof(nova_group_t);
	lib->cache = p;
	memset(lib->cache_tag, 0xFF, sizeof lib->cache_tag);
	stream_keys(lib, key, 0);
	sort_by_key(lib->by_title, count, key);
	stream_keys(lib, key, 1);
	sort_by_key(lib->by_artist, count, key);
	lib->artist_count = group_by_key(lib->by_artist, count, key, lib->artists);
	sort_groups(lib, lib->artists, lib->artist_count, key, 1);
	stream_keys(lib, key, 2);
	sort_by_key(lib->by_album, count, key);
	lib->album_count = group_by_key(lib->by_album, count, key, lib->albums);
	sort_groups(lib, lib->albums, lib->album_count, key, 2);
	return 0;
}

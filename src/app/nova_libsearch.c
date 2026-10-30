#include "nova_libsearch.h"
#include <string.h>

typedef void (*text_fn)(const nova_lib_t *, uint16_t, char *, size_t);

static int rank_of(const nova_lib_t *lib, text_fn fn, uint16_t t, const char *q) {
	char raw[NOVA_LIB_TEXT], norm[NOVA_LIB_TEXT];
	fn(lib, t, raw, sizeof raw);
	nova_normalize(norm, sizeof norm, raw, sizeof raw);
	return nova_match_rank(norm, q);
}

size_t nova_lib_search_tracks(const nova_lib_t *lib, const char *query, nova_hit_t *hits, size_t cap) {
	static const text_fn fns[3] = { nova_lib_title, nova_lib_artist, nova_lib_album };
	char q[NOVA_LIB_TEXT];
	size_t n = 0;
	if (!nova_normalize(q, sizeof q, query, strlen(query))) return 0;
	for (uint16_t t = 0; t < lib->track_count; t++) {
		nova_hit_t h = { t, 0, 0 };
		for (uint8_t f = 0; f < 3; f++) {
			int r = rank_of(lib, fns[f], t, q);
			if (r > h.rank) h.rank = (uint8_t)r, h.field = f;
		}
		n = nova_hits_insert(hits, n, cap, h);
	}
	return n;
}

size_t nova_lib_search_artists(const nova_lib_t *lib, const char *query, nova_hit_t *hits, size_t cap) {
	char q[NOVA_LIB_TEXT];
	size_t n = 0;
	if (!nova_normalize(q, sizeof q, query, strlen(query))) return 0;
	for (uint16_t g = 0; g < lib->artist_count; g++) {
		nova_hit_t h = { g, 0, 1 };
		h.rank = (uint8_t)rank_of(lib, nova_lib_artist, lib->artists[g].sample, q);
		n = nova_hits_insert(hits, n, cap, h);
	}
	return n;
}

/* nova_search — accent/case-insensitive matching for typed search on small MCUs.
 *
 * Normalisation folds UTF-8 Latin-1 letters (À..ÿ) to ASCII, lowercases, turns
 * punctuation into spaces and collapses runs of spaces. Matching ranks:
 *   3  haystack starts with the query
 *   2  some word in the haystack starts with the query
 *   1  query occurs anywhere
 *   0  no match
 * No allocation; all buffers are caller-owned.
 */
#ifndef NOVA_SEARCH_H
#define NOVA_SEARCH_H

#include <stddef.h>
#include <stdint.h>

/* Writes a NUL-terminated normalised copy of src (at most cap-1 bytes); returns its length. */
size_t nova_normalize(char *dst, size_t cap, const char *src, size_t src_len);
int nova_match_rank(const char *norm_haystack, const char *norm_query);

typedef struct {
	uint16_t index;   /* caller's item index */
	uint8_t rank;     /* best rank across fields */
	uint8_t field;    /* which field produced it (0 title, 1 artist, 2 album) */
} nova_hit_t;

/* Keeps the best `cap` hits ordered by rank desc, then index asc. Returns new count. */
size_t nova_hits_insert(nova_hit_t *hits, size_t count, size_t cap, nova_hit_t h);

#endif

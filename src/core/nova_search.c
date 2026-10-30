#include "nova_search.h"

/* Latin-1 Supplement U+00C0..U+00FF folded to ASCII ('\0' = treat as space). */
static const char fold_c0[64] = {
	'a','a','a','a','a','a','a','c','e','e','e','e','i','i','i','i',
	'd','n','o','o','o','o','o', 0 ,'o','u','u','u','u','y', 0 ,'s',
	'a','a','a','a','a','a','a','c','e','e','e','e','i','i','i','i',
	'd','n','o','o','o','o','o', 0 ,'o','u','u','u','u','y', 0 ,'y',
};

static int is_alnum(char c) {
	return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9');
}

size_t nova_normalize(char *dst, size_t cap, const char *src, size_t src_len) {
	size_t i = 0, n = 0;
	int space = 1;   /* suppress leading spaces */
	if (!cap) return 0;
	while (i < src_len && src[i] && n + 1 < cap) {
		unsigned char c = (unsigned char)src[i];
		char o;
		if (c < 0x80) {
			o = (c >= 'A' && c <= 'Z') ? (char)(c + 32) : (char)c;
			i++;
		} else if (c == 0xC3 && i + 1 < src_len && ((unsigned char)src[i + 1] & 0xC0) == 0x80) {
			o = fold_c0[((unsigned char)src[i + 1] & 0x3F)];
			i += 2;
		} else {
			/* other multi-byte sequence: skip it whole, acts as a separator */
			i++;
			while (i < src_len && ((unsigned char)src[i] & 0xC0) == 0x80) i++;
			o = 0;
		}
		if (o && is_alnum(o)) {
			dst[n++] = o;
			space = 0;
		} else if (!space) {
			dst[n++] = ' ';
			space = 1;
		}
	}
	if (n && dst[n - 1] == ' ') n--;
	dst[n] = 0;
	return n;
}

static int starts(const char *h, const char *q) {
	while (*q && *h == *q) h++, q++;
	return !*q;
}

int nova_match_rank(const char *h, const char *q) {
	const char *p;
	if (!*q) return 0;
	if (starts(h, q)) return 3;
	for (p = h + (*h != 0); *p; p++)
		if (p[-1] == ' ' && starts(p, q)) return 2;
	for (p = h; *p; p++)
		if (starts(p, q)) return 1;
	return 0;
}

size_t nova_hits_insert(nova_hit_t *hits, size_t count, size_t cap, nova_hit_t h) {
	size_t i;
	if (!cap || !h.rank) return count;
	/* find first slot that h should precede */
	for (i = 0; i < count; i++)
		if (h.rank > hits[i].rank || (h.rank == hits[i].rank && h.index < hits[i].index)) break;
	if (i >= cap) return count;
	if (count < cap) count++;
	for (size_t j = count - 1; j > i; j--) hits[j] = hits[j - 1];
	hits[i] = h;
	return count;
}

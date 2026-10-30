#include "nova_shuffle.h"

void nova_pcg32_seed(nova_pcg32_t *rng, uint64_t seed, uint64_t seq) {
	rng->state = 0;
	rng->inc = (seq << 1) | 1u;
	nova_pcg32_next(rng);
	rng->state += seed;
	nova_pcg32_next(rng);
}

uint32_t nova_pcg32_next(nova_pcg32_t *rng) {
	uint64_t old = rng->state;
	uint32_t xs, rot;
	rng->state = old * 6364136223846793005ull + rng->inc;
	xs = (uint32_t)(((old >> 18) ^ old) >> 27);
	rot = (uint32_t)(old >> 59);
	return (xs >> rot) | (xs << ((0u - rot) & 31));
}

uint32_t nova_pcg32_bounded(nova_pcg32_t *rng, uint32_t bound) {
	uint32_t threshold = (0u - bound) % bound, r;
	do r = nova_pcg32_next(rng); while (r < threshold);
	return r % bound;
}

static int is_removed(const nova_shuffle_t *s, nova_track_t t) {
	return s->removed && (s->removed[t >> 3] >> (t & 7) & 1);
}

static nova_track_t hist_at(const nova_shuffle_t *s, uint16_t i) {
	return s->hist[(s->hist_start + i) % NOVA_SHUFFLE_HISTORY];
}

static void hist_push(nova_shuffle_t *s, nova_track_t t) {
	if (s->hist_len == NOVA_SHUFFLE_HISTORY) {
		s->hist_start = (uint16_t)((s->hist_start + 1) % NOVA_SHUFFLE_HISTORY);
		s->hist_len--;
	}
	s->hist[(s->hist_start + s->hist_len) % NOVA_SHUFFLE_HISTORY] = t;
	s->cursor = s->hist_len++;
}

static void new_cycle(nova_shuffle_t *s) {
	nova_track_t last = nova_shuffle_current(s), tmp;
	uint32_t i, j;
	for (i = s->count - 1u; i > 0; i--) {
		j = nova_pcg32_bounded(&s->rng, i + 1);
		tmp = s->order[i]; s->order[i] = s->order[j]; s->order[j] = tmp;
	}
	/* Never start a cycle with the track that just ended the previous one. */
	if (s->count > 1 && s->order[0] == last) {
		j = 1 + nova_pcg32_bounded(&s->rng, s->count - 1u);
		tmp = s->order[0]; s->order[0] = s->order[j]; s->order[j] = tmp;
	}
	s->cycle++;
	s->pos = -1;
}

static nova_track_t draw(nova_shuffle_t *s) {
	if (s->pos + 1 >= (int32_t)s->count) new_cycle(s);
	return s->order[++s->pos];
}

void nova_shuffle_init(nova_shuffle_t *s, nova_track_t *order_storage,
		uint16_t count, uint64_t seed) {
	uint16_t i;
	s->order = order_storage;
	s->count = count;
	s->cycle = 0;
	s->hist_start = s->hist_len = s->cursor = 0;
	s->removed = NULL;
	nova_pcg32_seed(&s->rng, seed, 0x4e4f5641u); /* "NOVA" */
	for (i = 0; i < count; i++) s->order[i] = i;
	s->pos = (int32_t)count; /* forces a shuffle on the first draw */
}

nova_track_t nova_shuffle_current(const nova_shuffle_t *s) {
	return s->hist_len ? hist_at(s, s->cursor) : NOVA_NO_TRACK;
}

nova_track_t nova_shuffle_next(nova_shuffle_t *s) {
	nova_track_t t;
	uint32_t tries;
	if (!s->count) return NOVA_NO_TRACK;
	while (s->hist_len && s->cursor + 1u < s->hist_len) {
		t = hist_at(s, ++s->cursor);
		if (!is_removed(s, t)) return t;
	}
	for (tries = 0; tries < 2u * s->count; tries++) {
		t = draw(s);
		if (!is_removed(s, t)) {
			hist_push(s, t);
			return t;
		}
	}
	return NOVA_NO_TRACK;
}

nova_track_t nova_shuffle_prev(nova_shuffle_t *s) {
	uint16_t c = s->cursor;
	nova_track_t t;
	if (!s->hist_len) return NOVA_NO_TRACK;
	while (c > 0) {
		t = hist_at(s, --c);
		if (!is_removed(s, t)) {
			s->cursor = c;
			return t;
		}
	}
	return nova_shuffle_current(s);
}

nova_track_t nova_shuffle_select(nova_shuffle_t *s, nova_track_t track) {
	uint32_t i;
	nova_track_t tmp;
	if (track >= s->count) return nova_shuffle_current(s);
	if (s->hist_len) s->hist_len = (uint16_t)(s->cursor + 1u);
	hist_push(s, track);
	/* Consume the pick from the rest of this cycle (start one if none is active). */
	if (s->pos >= (int32_t)s->count) new_cycle(s);
	for (i = (uint32_t)(s->pos + 1); i < s->count; i++) {
		if (s->order[i] != track) continue;
		s->pos++;
		tmp = s->order[s->pos]; s->order[s->pos] = s->order[i]; s->order[i] = tmp;
		break;
	}
	return track;
}

void nova_shuffle_set_removed(nova_shuffle_t *s, const uint8_t *bitmap) {
	s->removed = bitmap;
}

/* ---- persistence ---- */

#define HDR_SIZE 44

static void put16(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }
static void put32(uint8_t *p, uint32_t v) { put16(p, v); put16(p + 2, v >> 16); }
static void put64(uint8_t *p, uint64_t v) { put32(p, (uint32_t)v); put32(p + 4, (uint32_t)(v >> 32)); }
static uint32_t get16(const uint8_t *p) { return p[0] | (uint32_t)p[1] << 8; }
static uint32_t get32(const uint8_t *p) { return get16(p) | get16(p + 2) << 16; }
static uint64_t get64(const uint8_t *p) { return get32(p) | (uint64_t)get32(p + 4) << 32; }

size_t nova_shuffle_blob_size(const nova_shuffle_t *s) {
	return HDR_SIZE + 2u * (s->hist_len + (size_t)s->count);
}

size_t nova_shuffle_save(const nova_shuffle_t *s, uint8_t *buf, size_t cap) {
	size_t n = nova_shuffle_blob_size(s), i;
	uint8_t *p = buf;
	if (cap < n) return 0;
	put32(p, 0x46485353u); /* "SSHF" */
	put32(p + 4, NOVA_SHUFFLE_BLOB_VERSION);
	put32(p + 8, s->count);
	put32(p + 12, (uint32_t)s->pos);
	put32(p + 16, s->cycle);
	put64(p + 20, s->rng.state);
	put64(p + 28, s->rng.inc);
	put32(p + 36, s->hist_len);
	put32(p + 40, s->cursor);
	p += HDR_SIZE;
	for (i = 0; i < s->hist_len; i++, p += 2) put16(p, hist_at(s, (uint16_t)i));
	for (i = 0; i < s->count; i++, p += 2) put16(p, s->order[i]);
	return n;
}

int nova_shuffle_load(nova_shuffle_t *s, const uint8_t *buf, size_t len) {
	uint32_t count, hist_len, cursor, i;
	int32_t pos;
	const uint8_t *p = buf;
	if (len < HDR_SIZE || get32(p) != 0x46485353u || get32(p + 4) != NOVA_SHUFFLE_BLOB_VERSION)
		return -1;
	count = get32(p + 8);
	pos = (int32_t)get32(p + 12);
	hist_len = get32(p + 36);
	cursor = get32(p + 40);
	if (count != s->count || hist_len > NOVA_SHUFFLE_HISTORY ||
			(hist_len && cursor >= hist_len) || (!hist_len && cursor) ||
			pos < -1 || pos > (int32_t)count ||
			len < HDR_SIZE + 2u * (hist_len + count))
		return -1;
	p += HDR_SIZE;
	for (i = 0; i < hist_len; i++)
		if (get16(p + 2 * i) >= count) return -1;
	/* order[] must be a permutation; checked with a scratch pass over itself. */
	for (i = 0; i < count; i++) s->order[i] = NOVA_NO_TRACK;
	for (i = 0; i < count; i++) {
		uint32_t t = get16(p + 2 * (hist_len + i));
		if (t >= count || s->order[t] != NOVA_NO_TRACK) {
			nova_shuffle_init(s, s->order, s->count, get64(buf + 20));
			return -1;
		}
		s->order[t] = 0;
	}
	for (i = 0; i < count; i++) s->order[i] = (nova_track_t)get16(p + 2 * (hist_len + i));
	for (i = 0; i < hist_len; i++) s->hist[i] = (nova_track_t)get16(p + 2 * i);
	s->hist_start = 0;
	s->hist_len = (uint16_t)hist_len;
	s->cursor = (uint16_t)cursor;
	s->pos = pos;
	s->cycle = get32(buf + 16);
	s->rng.state = get64(buf + 20);
	s->rng.inc = get64(buf + 28);
	return 0;
}

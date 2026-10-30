/* nova_shuffle — shuffle with a true play history and navigation cursor.
 *
 * Model:
 *   order[]   one Fisher–Yates permutation per cycle; order[0..pos] already drawn.
 *   history   ring of tracks actually played, with a cursor.
 *   prev()    moves the cursor back: exactly the track heard before.
 *   next()    replays forward through history while the cursor is behind the
 *             head; only at the head does it draw a new track from order[].
 *   select()  user picks a track: the forward branch is dropped, history before
 *             the cursor is kept, and the pick is consumed from this cycle so it
 *             is not drawn again until the next cycle.
 * No allocation: the caller supplies storage for order[].
 */
#ifndef NOVA_SHUFFLE_H
#define NOVA_SHUFFLE_H

#include <stdint.h>
#include <stddef.h>

#ifndef NOVA_SHUFFLE_HISTORY
#define NOVA_SHUFFLE_HISTORY 256
#endif

#define NOVA_NO_TRACK 0xFFFFu

typedef uint16_t nova_track_t;

typedef struct {
	uint64_t state, inc;
} nova_pcg32_t;

void nova_pcg32_seed(nova_pcg32_t *rng, uint64_t seed, uint64_t seq);
uint32_t nova_pcg32_next(nova_pcg32_t *rng);
/* Unbiased value in [0, bound). bound must be > 0. */
uint32_t nova_pcg32_bounded(nova_pcg32_t *rng, uint32_t bound);

typedef struct {
	nova_track_t *order;          /* caller storage, capacity >= count */
	uint16_t count;
	int32_t pos;                  /* index of last drawn entry in order[], -1 = none */
	uint32_t cycle;
	nova_pcg32_t rng;

	nova_track_t hist[NOVA_SHUFFLE_HISTORY];
	uint16_t hist_start;          /* ring start */
	uint16_t hist_len;
	uint16_t cursor;              /* 0..hist_len-1, logical index */

	const uint8_t *removed;       /* optional bitmap, 1 bit per track; NULL = none */
} nova_shuffle_t;

void nova_shuffle_init(nova_shuffle_t *s, nova_track_t *order_storage,
		uint16_t count, uint64_t seed);

/* Current track, or NOVA_NO_TRACK before the first next()/select(). */
nova_track_t nova_shuffle_current(const nova_shuffle_t *s);
nova_track_t nova_shuffle_next(nova_shuffle_t *s);
/* Returns the previous track, or the current one when already at the oldest entry. */
nova_track_t nova_shuffle_prev(nova_shuffle_t *s);
nova_track_t nova_shuffle_select(nova_shuffle_t *s, nova_track_t track);

/* Tracks marked here are skipped by next() and prev(). */
void nova_shuffle_set_removed(nova_shuffle_t *s, const uint8_t *bitmap);

/* Persistence. Layout is versioned and little-endian; returns bytes used or 0. */
#define NOVA_SHUFFLE_BLOB_VERSION 1
size_t nova_shuffle_blob_size(const nova_shuffle_t *s);
size_t nova_shuffle_save(const nova_shuffle_t *s, uint8_t *buf, size_t cap);
/* Restores into an initialised shuffle with the same count; returns 0 on success. */
int nova_shuffle_load(nova_shuffle_t *s, const uint8_t *buf, size_t len);

#endif

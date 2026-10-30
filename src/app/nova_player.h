/* nova_player — play queue, transport and shuffle over a nova_lib_t.
 *
 * The queue is a copy of track ids (all songs, an artist, an album, search
 * results). With shuffle on, nova_shuffle permutes queue positions, so prev()
 * returns exactly what was heard before. Audio output goes through an
 * optional backend; without one (or when a file fails to open) a simulated
 * clock advances in nova_player_tick(), so the UI behaves the same.
 */
#ifndef NOVA_PLAYER_H
#define NOVA_PLAYER_H

#include "nova_lib.h"
#include "../core/nova_shuffle.h"

typedef enum { NOVA_REPEAT_OFF, NOVA_REPEAT_ALL, NOVA_REPEAT_ONE } nova_repeat_t;

typedef struct {
	void *ctx;
	/* Returns 0 and the duration (0 if unknown) when the file can be played. */
	int (*open)(void *ctx, const char *device_path, uint32_t *dur_ms);
	void (*run)(void *ctx, int playing);
	uint32_t (*position)(void *ctx);   /* ms */
	void (*seek)(void *ctx, uint32_t ms);
	void (*close)(void *ctx);
	/* Optional: start by db_audio record number instead of path (device: the stock
	 * MediaTask resolves the file itself), and a late duration once decoding began. */
	int (*open_track)(void *ctx, uint16_t track, uint32_t *dur_ms);
	uint32_t (*duration)(void *ctx);   /* ms, 0 while unknown */
} nova_audio_t;

typedef struct {
	const nova_lib_t *lib;
	const nova_audio_t *audio;

	uint16_t *queue;          /* caller storage, lib->track_count entries */
	uint16_t q_len, q_pos;
	nova_shuffle_t shuf;      /* over queue positions */
	nova_track_t *order;      /* caller storage, lib->track_count entries */

	uint8_t shuffle, repeat, playing, real_audio;
	uint32_t pos_ms, dur_ms;
	uint32_t seed;
} nova_player_t;

void nova_player_init(nova_player_t *p, const nova_lib_t *lib, const nova_audio_t *audio,
		uint16_t *queue_storage, nova_track_t *order_storage);
/* Replaces the queue and starts playing ids[start]. */
void nova_player_set_queue(nova_player_t *p, const uint16_t *ids, uint16_t n, uint16_t start);
void nova_player_play_pos(nova_player_t *p, uint16_t q_pos);
void nova_player_next(nova_player_t *p);
/* Restarts the track when more than 3 s in, otherwise goes back. */
void nova_player_prev(nova_player_t *p);
void nova_player_toggle(nova_player_t *p);
void nova_player_seek(nova_player_t *p, int32_t delta_ms);
void nova_player_set_shuffle(nova_player_t *p, int on);
void nova_player_cycle_repeat(nova_player_t *p);
/* Advances the clock; moves to the next track at the end. */
void nova_player_tick(nova_player_t *p, uint32_t elapsed_ms);

/* Current track id or NOVA_NO_TRACK. */
uint16_t nova_player_track(const nova_player_t *p);

#endif

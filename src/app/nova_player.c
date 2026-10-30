#include "nova_player.h"
#include <string.h>

/* Stable fake duration (2:30..5:00) when the backend cannot tell. */
static uint32_t fake_duration(uint16_t t) {
	uint32_t h = t * 2654435761u;
	return 150000 + (h >> 8) % 150000;
}

uint16_t nova_player_track(const nova_player_t *p) {
	return p->q_len ? p->queue[p->q_pos] : NOVA_NO_TRACK;
}

static void load(nova_player_t *p) {
	char path[256];
	uint16_t t = nova_player_track(p);
	uint32_t dur = 0;
	p->pos_ms = 0;
	if (t == NOVA_NO_TRACK) return;
	if (p->real_audio) p->audio->close(p->audio->ctx);
	p->real_audio = 0;
	if (p->audio && p->audio->open_track) {
		p->real_audio = p->audio->open_track(p->audio->ctx, t, &dur) == 0;
	} else if (p->audio) {
		nova_lib_path(p->lib, t, path, sizeof path);
		p->real_audio = p->audio->open(p->audio->ctx, path, &dur) == 0;
	}
	p->dur_ms = dur ? dur : fake_duration(t);
	if (p->real_audio) p->audio->run(p->audio->ctx, p->playing);
}

void nova_player_init(nova_player_t *p, const nova_lib_t *lib, const nova_audio_t *audio,
		uint16_t *queue_storage, nova_track_t *order_storage) {
	memset(p, 0, sizeof *p);
	p->lib = lib;
	p->audio = audio;
	p->queue = queue_storage;
	p->order = order_storage;
	p->seed = 0x4E4F5641u;   /* "NOVA" */
}

static void reshuffle(nova_player_t *p) {
	nova_shuffle_init(&p->shuf, p->order, p->q_len, p->seed++);
	if (p->q_len) nova_shuffle_select(&p->shuf, p->q_pos);
}

void nova_player_play_pos(nova_player_t *p, uint16_t q_pos) {
	if (q_pos >= p->q_len) return;
	p->q_pos = q_pos;
	if (p->shuffle) nova_shuffle_select(&p->shuf, q_pos);
	p->playing = 1;
	load(p);
}

void nova_player_set_queue(nova_player_t *p, const uint16_t *ids, uint16_t n, uint16_t start) {
	if (n > p->lib->track_count) n = p->lib->track_count;
	memmove(p->queue, ids, n * sizeof *ids);
	p->q_len = n;
	p->q_pos = start < n ? start : 0;
	if (p->shuffle) reshuffle(p);
	p->playing = n != 0;
	load(p);
}

void nova_player_next(nova_player_t *p) {
	if (!p->q_len) return;
	if (p->shuffle) {
		p->q_pos = nova_shuffle_next(&p->shuf);
	} else if (p->q_pos + 1 < p->q_len) {
		p->q_pos++;
	} else {
		p->q_pos = 0;
		if (p->repeat == NOVA_REPEAT_OFF) p->playing = 0;
	}
	load(p);
}

void nova_player_prev(nova_player_t *p) {
	uint32_t pos = p->real_audio ? p->audio->position(p->audio->ctx) : p->pos_ms;
	if (!p->q_len) return;
	if (pos > 3000) {
		nova_player_seek(p, -(int32_t)pos);
		return;
	}
	if (p->shuffle) p->q_pos = nova_shuffle_prev(&p->shuf);
	else p->q_pos = p->q_pos ? p->q_pos - 1 : (p->repeat == NOVA_REPEAT_ALL ? p->q_len - 1 : 0);
	load(p);
}

void nova_player_toggle(nova_player_t *p) {
	if (!p->q_len) return;
	p->playing = !p->playing;
	if (p->real_audio) p->audio->run(p->audio->ctx, p->playing);
}

void nova_player_seek(nova_player_t *p, int32_t delta_ms) {
	int64_t t = (int64_t)p->pos_ms + delta_ms;
	if (t < 0) t = 0;
	if (t >= p->dur_ms) t = p->dur_ms ? p->dur_ms - 1 : 0;
	p->pos_ms = (uint32_t)t;
	if (p->real_audio) {
		p->audio->seek(p->audio->ctx, p->pos_ms);
		p->audio->run(p->audio->ctx, p->playing);
	}
}

void nova_player_set_shuffle(nova_player_t *p, int on) {
	p->shuffle = on != 0;
	if (p->shuffle) reshuffle(p);
}

void nova_player_cycle_repeat(nova_player_t *p) {
	p->repeat = (uint8_t)((p->repeat + 1) % 3);
}

void nova_player_tick(nova_player_t *p, uint32_t elapsed_ms) {
	if (!p->playing || !p->q_len) return;
	if (p->real_audio) {
		if (p->audio->duration) {
			uint32_t d = p->audio->duration(p->audio->ctx);
			if (!d) {
				p->pos_ms = 0;
				return;   /* never end a real track on the placeholder duration */
			}
			p->dur_ms = d;
		}
		p->pos_ms = p->audio->position(p->audio->ctx);
	} else {
		p->pos_ms += elapsed_ms;
	}
	if (p->pos_ms + 50 < p->dur_ms) return;
	if (p->repeat == NOVA_REPEAT_ONE) load(p);
	else nova_player_next(p);
}

#include "nova_dbroot.h"

static uint32_t rd32(const uint8_t *p) {
	return p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

uint32_t nova_db_audio_count(size_t file_len) {
	return (uint32_t)(file_len / NOVA_DB_AUDIO_REC);
}

int nova_db_audio_get(const uint8_t *db, size_t len, uint32_t index, nova_db_audio_t *out) {
	const uint8_t *r;
	if (index >= nova_db_audio_count(len)) return -1;
	r = db + (size_t)index * NOVA_DB_AUDIO_REC;
	out->path = (const char *)r;
	out->name = (const char *)r + 255;
	out->album = (const char *)r + 510;
	out->artist = (const char *)r + 526;
	return 0;
}

size_t nova_db_field(char *dst, size_t cap, const char *field, size_t width) {
	size_t n = 0;
	if (!cap) return 0;
	while (n < width && n + 1 < cap && field[n]) {
		dst[n] = field[n];
		n++;
	}
	dst[n] = 0;
	return n;
}

int nova_db_group_get(const uint8_t *db, size_t len, uint32_t index, nova_db_group_t *out) {
	const uint8_t *e;
	size_t pos = (size_t)index * NOVA_DB_GROUP_REC;
	if (pos + NOVA_DB_GROUP_REC > len) return -1;
	e = db + pos;
	out->name = (const char *)e;
	out->count = rd32(e + 16);
	out->offset = rd32(e + 20);
	if (out->offset > len || out->count > (len - out->offset) / 4) return -1;
	return 0;
}

int32_t nova_db_group_member(const uint8_t *db, size_t len, const nova_db_group_t *g,
		uint32_t j, size_t audio_len) {
	uint32_t byte_off;
	if (j >= g->count || g->offset + 4 * (size_t)j + 4 > len) return -1;
	byte_off = rd32(db + g->offset + 4 * (size_t)j);
	if (byte_off % NOVA_DB_AUDIO_REC || byte_off / NOVA_DB_AUDIO_REC >= nova_db_audio_count(audio_len))
		return -1;
	return (int32_t)(byte_off / NOVA_DB_AUDIO_REC);
}

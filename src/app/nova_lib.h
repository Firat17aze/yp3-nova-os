/* nova_lib — music library model built over the stock DBROOT db_audio.db.
 *
 * Tracks keep their db_audio record number as id. Artists and albums are
 * derived by grouping the (15-byte) tag fields, sorted case-insensitively.
 * Storage is caller-provided so the same code runs on the PC and the device.
 */
#ifndef NOVA_LIB_H
#define NOVA_LIB_H

#include <stddef.h>
#include <stdint.h>

#define NOVA_LIB_TEXT 64

typedef struct {
	uint16_t first;   /* index into nova_lib_t.by_group order[] */
	uint16_t count;
	uint16_t sample;  /* a track id carrying the group's name */
} nova_group_t;

/* Streaming source: reads len bytes at byte offset off of db_audio.db; returns 0 on success. */
typedef int (*nova_read_fn)(void *ctx, uint32_t off, void *buf, uint32_t len);

#define NOVA_LIB_CACHE 8          /* records cached in streaming mode (direct-mapped) */

typedef struct {
	const uint8_t *db;        /* whole db_audio.db in memory, or NULL when streaming */
	size_t db_len;
	uint16_t track_count;

	nova_read_fn read;        /* streaming mode */
	void *read_ctx;
	uint8_t *cache;           /* NOVA_LIB_CACHE records */
	uint16_t cache_tag[NOVA_LIB_CACHE];

	uint16_t *by_title;       /* track ids sorted by title */
	uint16_t *by_artist;      /* track ids sorted by artist, then title */
	uint16_t *by_album;       /* track ids sorted by album, then title */
	nova_group_t *artists;
	nova_group_t *albums;
	uint16_t artist_count, album_count;
} nova_lib_t;

/* Bytes of scratch storage required for a db of `track_count` tracks. */
size_t nova_lib_storage_size(uint16_t track_count);
/* Builds indexes into `storage`; returns 0 on success. */
int nova_lib_build(nova_lib_t *lib, const uint8_t *db, size_t db_len, void *storage, size_t storage_len);

/* Streaming build: the db is never held in RAM. One sequential pass per index
 * computes compact keys (first char + 24-bit hash of the folded tag to group
 * artists/albums, 4-char prefix to order titles and groups); groups are exact
 * up to a hash collision within the same initial. `scratch` (>= 4 * track_count bytes) is
 * only used during the build. */
size_t nova_lib_stream_storage_size(uint16_t track_count);
int nova_lib_build_stream(nova_lib_t *lib, uint16_t track_count, nova_read_fn read, void *ctx,
		void *storage, size_t storage_len, void *scratch, size_t scratch_len);

/* Text accessors write NUL-terminated UTF-8 into dst. */
void nova_lib_title(const nova_lib_t *lib, uint16_t track, char *dst, size_t cap);
void nova_lib_artist(const nova_lib_t *lib, uint16_t track, char *dst, size_t cap);
void nova_lib_album(const nova_lib_t *lib, uint16_t track, char *dst, size_t cap);
void nova_lib_path(const nova_lib_t *lib, uint16_t track, char *dst, size_t cap);

#endif

/* nova_dbroot — reader for the stock firmware's DBROOT library files.
 *
 * Layout recovered from the device's own files (a private copy of the card's DBROOT, not published):
 *   db_audio.db   fixed 542-byte records, one per audio file:
 *                   +0   path[255]   "0:\MUSICAS\...", UTF-8, NUL-terminated
 *                   +255 name[255]   file name
 *                   +510 album[16]   truncated to 15 bytes by the stock firmware
 *                   +526 artist[16]  truncated to 15 bytes
 *   db_artist.db / db_album.db
 *                 24-byte entries { name[16], u32 count, u32 offset }, sorted
 *                 by name; `offset` is a byte position in the same file of
 *                 `count` u32 values, each a byte offset into db_audio.db.
 * Pure functions over caller-provided buffers; no I/O, no allocation.
 */
#ifndef NOVA_DBROOT_H
#define NOVA_DBROOT_H

#include <stdint.h>
#include <stddef.h>

#define NOVA_DB_AUDIO_REC 542
#define NOVA_DB_PATH_LEN 255
#define NOVA_DB_NAME_LEN 255
#define NOVA_DB_TAG_LEN 16
#define NOVA_DB_GROUP_REC 24

typedef struct {
	const char *path;   /* each points into the record; may lack NUL at field end */
	const char *name;
	const char *album;
	const char *artist;
} nova_db_audio_t;

typedef struct {
	const char *name;   /* up to 16 bytes, not always NUL-terminated */
	uint32_t count;
	uint32_t offset;
} nova_db_group_t;

uint32_t nova_db_audio_count(size_t file_len);
/* Returns 0 on success, -1 if index is out of range. */
int nova_db_audio_get(const uint8_t *db, size_t len, uint32_t index, nova_db_audio_t *out);
/* Copies a fixed-width field into dst as a NUL-terminated string. */
size_t nova_db_field(char *dst, size_t cap, const char *field, size_t width);

/* Group entries are validated: count/offset must stay inside the file. */
int nova_db_group_get(const uint8_t *db, size_t len, uint32_t index, nova_db_group_t *out);
/* Track index (db_audio record number) of member j, or -1 if malformed. */
int32_t nova_db_group_member(const uint8_t *db, size_t len, const nova_db_group_t *g,
		uint32_t j, size_t audio_len);

#endif

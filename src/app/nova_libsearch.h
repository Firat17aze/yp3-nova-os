/* nova_libsearch — search over a built nova_lib_t.
 *
 * Tracks are matched on title, artist and album; hit.index is a track id and
 * hit.field says which field matched best. Artists are matched on name;
 * hit.index is an index into lib->artists[].
 */
#ifndef NOVA_LIBSEARCH_H
#define NOVA_LIBSEARCH_H

#include "nova_lib.h"
#include "../core/nova_search.h"

size_t nova_lib_search_tracks(const nova_lib_t *lib, const char *query, nova_hit_t *hits, size_t cap);
size_t nova_lib_search_artists(const nova_lib_t *lib, const char *query, nova_hit_t *hits, size_t cap);

#endif

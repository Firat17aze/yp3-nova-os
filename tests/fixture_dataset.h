/* Expected values for the fictional fixture DBROOT built by
 * tests/make_fixture_dbroot.py (36 tracks, 12 artists, 12 albums).
 * The original project ran these tests against a private copy of the
 * device's music database; that data is not published. */
#ifndef FIXTURE_DATASET_H
#define FIXTURE_DATASET_H
#define FIX_TRACKS        36
#define FIX_MIN_GROUPS    2
#define FIX_PROBE         6                 /* record index used for spot checks */
#define FIX_PROBE_ARTIST  "\xC3\x8D" "caro Neves"   /* "Ícaro Neves" (UTF-8) */
#define FIX_PROBE_TITLE   "Asas de Papel"   /* file "Ícaro Neves - Asas de Papel.mp3" */
#define FIX_TITLE_QUERY   "asas"            /* prefix of the title: rank 3 */
#define FIX_ARTIST_QUERY  "ICARO NEVES"     /* accent/case folded: artist field */
#define FIX_ARTIST_PART   "neve"            /* word prefix inside the artist: rank 2 */
#endif

/* png_write — minimal PNG writer (stored deflate) for simulator screenshots. */
#ifndef PNG_WRITE_H
#define PNG_WRITE_H

#include <stdint.h>

/* px is 0x00RRGGBB, row-major; each pixel is written as a scale x scale block. */
int png_write_rgb32(const char *path, const uint32_t *px, int w, int h, int scale);

#endif

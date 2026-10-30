#include "png_write.h"
#include <stdio.h>
#include <stdlib.h>

static uint32_t crc_table[256];

static uint32_t crc(uint32_t c, const uint8_t *p, size_t n) {
	if (!crc_table[1])
		for (uint32_t i = 0; i < 256; i++) {
			uint32_t v = i;
			for (int k = 0; k < 8; k++) v = v & 1 ? 0xEDB88320u ^ (v >> 1) : v >> 1;
			crc_table[i] = v;
		}
	c = ~c;
	while (n--) c = crc_table[(c ^ *p++) & 0xFF] ^ (c >> 8);
	return ~c;
}

static void be32(uint8_t *p, uint32_t v) {
	p[0] = v >> 24; p[1] = v >> 16; p[2] = v >> 8; p[3] = v;
}

static void chunk(FILE *f, const char *type, const uint8_t *data, uint32_t len) {
	uint8_t b[4];
	uint32_t c;
	be32(b, len);
	fwrite(b, 1, 4, f);
	fwrite(type, 1, 4, f);
	fwrite(data, 1, len, f);
	c = crc(0, (const uint8_t *)type, 4);
	c = crc(c, data, len);
	be32(b, c);
	fwrite(b, 1, 4, f);
}

int png_write_rgb32(const char *path, const uint32_t *px, int w, int h, int scale) {
	int W = w * scale, H = h * scale;
	size_t row = 1 + (size_t)W * 3, raw_len = row * H;
	size_t nblk = (raw_len + 65534) / 65535, z_len = 2 + raw_len + nblk * 5 + 4;
	uint8_t *raw = malloc(raw_len), *z = malloc(z_len), hdr[13];
	uint32_t a = 1, b = 0;
	size_t o = 0;
	FILE *f;
	if (!raw || !z) return -1;
	for (int y = 0; y < H; y++) {
		uint8_t *r = raw + row * y;
		*r++ = 0;
		for (int x = 0; x < W; x++) {
			uint32_t v = px[(y / scale) * w + x / scale];
			*r++ = v >> 16; *r++ = v >> 8; *r++ = v;
		}
	}
	z[o++] = 0x78; z[o++] = 0x01;
	for (size_t i = 0; i < raw_len; i += 65535) {
		size_t n = raw_len - i < 65535 ? raw_len - i : 65535;
		z[o++] = i + n == raw_len;
		z[o++] = n; z[o++] = n >> 8; z[o++] = ~n; z[o++] = ~n >> 8;
		for (size_t k = 0; k < n; k++) {
			z[o++] = raw[i + k];
			a = (a + raw[i + k]) % 65521;
			b = (b + a) % 65521;
		}
	}
	be32(z + o, b << 16 | a);
	o += 4;
	if (!(f = fopen(path, "wb"))) return -1;
	fwrite("\x89PNG\r\n\x1a\n", 1, 8, f);
	be32(hdr, W); be32(hdr + 4, H);
	hdr[8] = 8; hdr[9] = 2; hdr[10] = hdr[11] = hdr[12] = 0;
	chunk(f, "IHDR", hdr, 13);
	chunk(f, "IDAT", z, (uint32_t)o);
	chunk(f, "IEND", NULL, 0);
	fclose(f);
	free(raw);
	free(z);
	return 0;
}

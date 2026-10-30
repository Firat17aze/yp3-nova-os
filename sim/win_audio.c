#include "win_audio.h"
#include <windows.h>
#include <stdio.h>
#include <wchar.h>
#include <string.h>

#define MAX_ROOTS 4
static wchar_t roots[MAX_ROOTS][MAX_PATH];
static int nroots, is_open, volume = 70;
static char last_err[512] = "none";

const char *win_audio_last_error(void) {
	return last_err;
}

static int mci(const wchar_t *cmd, wchar_t *ret, int cap) {
	return (int)mciSendStringW(cmd, ret, cap, NULL);
}

static void a_close(void *ctx) {
	if (is_open) mci(L"close nova", NULL, 0);
	is_open = 0;
}

static int a_open(void *ctx, const char *dev_path, uint32_t *dur_ms) {
	wchar_t rel[512], cmd[1024], ret[32];
	const char *p = dev_path;
	a_close(ctx);
	if (p[0] && p[1] == ':') p += 2;   /* drop "0:" */
	MultiByteToWideChar(CP_UTF8, 0, p, -1, rel, 512);
	/* first root holding the file wins: the local backup may be partial */
	for (int i = 0; i < nroots && !is_open; i++) {
		swprintf(cmd, 1024, L"%ls%ls", roots[i], rel);
		if (GetFileAttributesW(cmd) == INVALID_FILE_ATTRIBUTES) continue;
		swprintf(cmd, 1024, L"open \"%ls%ls\" type mpegvideo alias nova", roots[i], rel);
		{
			int rc = mci(cmd, NULL, 0);
			wchar_t w[128];
			is_open = rc == 0;
			mciGetErrorStringW(rc, w, 128);
			snprintf(last_err, sizeof last_err, "mci rc=%d %.120ls | %.150ls", rc, w, cmd);
		}
	}
	if (!is_open) {
		if (!strstr(last_err, "mci")) snprintf(last_err, sizeof last_err, "file not found in %d roots", nroots);
		return -1;
	}
	mci(L"set nova time format milliseconds", NULL, 0);
	*dur_ms = mci(L"status nova length", ret, 32) ? 0 : (uint32_t)_wtoi(ret);
	win_audio_volume(volume);
	return 0;
}

static void a_run(void *ctx, int playing) {
	if (is_open) mci(playing ? L"play nova" : L"pause nova", NULL, 0);
}

static uint32_t a_position(void *ctx) {
	wchar_t ret[32];
	return is_open && !mci(L"status nova position", ret, 32) ? (uint32_t)_wtoi(ret) : 0;
}

static void a_seek(void *ctx, uint32_t ms) {
	wchar_t cmd[64];
	if (!is_open) return;
	swprintf(cmd, 64, L"seek nova to %u", ms);
	mci(cmd, NULL, 0);
}

void win_audio_volume(int percent) {
	wchar_t cmd[64];
	volume = percent;
	if (!is_open) return;
	swprintf(cmd, 64, L"setaudio nova volume to %d", percent * 10);
	mci(cmd, NULL, 0);
}

const nova_audio_t *win_audio(const char *media_roots) {
	static nova_audio_t a = { NULL, a_open, a_run, a_position, a_seek, a_close, NULL, NULL };
	wchar_t all[MAX_PATH * MAX_ROOTS], *tok, *save;
	if (!media_roots) return NULL;
	MultiByteToWideChar(CP_UTF8, 0, media_roots, -1, all, MAX_PATH * MAX_ROOTS);
	nroots = 0;
	for (tok = wcstok(all, L";", &save); tok && nroots < MAX_ROOTS; tok = wcstok(NULL, L";", &save)) {
		size_t n;
		GetFullPathNameW(tok, MAX_PATH, roots[nroots], NULL);
		n = wcslen(roots[nroots]);
		if (n && (roots[nroots][n - 1] == L'\\' || roots[nroots][n - 1] == L'/')) roots[nroots][n - 1] = 0;
		nroots++;
	}
	return nroots ? &a : NULL;
}

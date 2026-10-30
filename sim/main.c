/* NOVA OS Windows simulator entry point.
 *
 *   "NOVA_OS_DEMO.exe" [--demo full|empty|nomedia] [--dbroot DIR] [--media DIR]
 *                      [--mute] [--scale N] [--theme 0..2]
 *                      [--script "keys..."] [--log FILE]
 *
 * Demo modes:
 *   full    (default) 36 fictional tracks in data\DBROOT_FULL
 *   empty              an empty library in data\DBROOT_EMPTY
 *   nomedia            full library, audio files deliberately absent:
 *                      playback advances on the simulated clock
 *
 * Only read-only library access happens here. Nothing is written to any MP3
 * or removable device; favourites and the clock live in RAM for the session.
 */
#include "win_hal.h"
#include "win_audio.h"
#include "ui/nova_ui.h"
#include "ui/nova_theme.h"
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

enum { DEMO_FULL, DEMO_EMPTY, DEMO_NOMEDIA };
static int demo_mode = DEMO_FULL;

/* ---- Bluetooth stub: fictional devices so the screen renders in the demo ---- */
static int bt_power, bt_routing;
static nova_bt_dev_t bt_paired[2] = {
	{ 3, {0,0,0,0,0x3A,0x7C}, 0x240404, "Demo Earbuds" },
	{ 0, {0,0,0,0,0x11,0x22}, 0x240404, "Demo Speaker" },
};
static nova_bt_dev_t bt_found[2] = {
	{ 0, {0,0,0,0,0xAB,0xCD}, 0, "Demo Headset" },
	{ 0, {0,0,0,0,0xEF,0x01}, 0, "Demo Headphones" },
};
static int bt_enabled(void *c) { (void)c; return bt_power; }
static void bt_set(void *c, int on) { (void)c; bt_power = on; if (!on) bt_routing = 0; }
static int bt_route(void *c) { (void)c; return bt_routing; }
static int bt_list(void *c, int paired, nova_bt_dev_t *o, int cap) {
	(void)c;
	nova_bt_dev_t *s = paired ? bt_paired : bt_found;
	int n = 2;
	if (n > cap) n = cap;
	for (int i = 0; i < n; i++) o[i] = s[i];
	return n;
}
static void bt_inq(void *c, int start) { (void)c; (void)start; }
static void bt_conn(void *c, int paired, int idx) {
	(void)c;
	if (paired && idx >= 0 && idx < 2) {
		for (int i = 0; i < 2; i++) bt_paired[i].state = 0;
		bt_paired[idx].state = 3;
		bt_routing = 1;
	}
}
static void bt_disc(void *c) { (void)c; for (int i = 0; i < 2; i++) bt_paired[i].state = 0; bt_routing = 0; }
static void bt_forget(void *c, int idx) { (void)c; (void)idx; }
static const nova_bt_t sim_bt = { NULL, bt_enabled, bt_set, bt_route, bt_list, bt_inq, bt_conn, bt_disc, bt_forget };

/* ---- Favourites + EQ stubs (session only, clearly simulated) ---- */
static uint8_t sim_fav[4096];
static nova_player_t *sim_player_ref;
static nova_lib_t *sim_lib_ref;
static int sim_eq_preset_applied;

static int fav_get(void) {
	uint16_t t = sim_player_ref ? nova_player_track(sim_player_ref) : NOVA_NO_TRACK;
	return t != NOVA_NO_TRACK && t < 4096 && sim_fav[t];
}
static void fav_toggle(void) {
	uint16_t t = sim_player_ref ? nova_player_track(sim_player_ref) : NOVA_NO_TRACK;
	if (t != NOVA_NO_TRACK && t < 4096) sim_fav[t] ^= 1;
}
static int fav_list(uint16_t *out, int cap) {
	int k = 0;
	uint16_t n = sim_lib_ref ? sim_lib_ref->track_count : 0;
	for (uint16_t t = 0; t < n && k < cap; t++)
		if (sim_fav[t]) out[k++] = t;
	return k;
}
static void eq_set(int p) { sim_eq_preset_applied = p; }

/* ---- Software clock (no RTC in the demo; adjust via Ajustes > Relogio) ---- */
static int clock_offset;
static int clock_minutes(void) {
	time_t t = time(NULL);
	struct tm *lt = localtime(&t);
	int host = lt->tm_hour * 60 + lt->tm_min;
	int v = (host + clock_offset) % (24 * 60);
	return v < 0 ? v + 24 * 60 : v;
}
static void clock_set(int minutes) {
	time_t t = time(NULL);
	struct tm *lt = localtime(&t);
	int host = lt->tm_hour * 60 + lt->tm_min;
	clock_offset = minutes - host;
}

static char exe_dir[MAX_PATH];

static int exists(const char *p) {
	return GetFileAttributesA(p) != INVALID_FILE_ATTRIBUTES;
}

static int join(char *out, size_t cap, const char *dir, const char *name) {
	return snprintf(out, cap, "%s\\%s", dir, name) > 0;
}

static int has_file(const char *dir, const char *name) {
	char t[MAX_PATH];
	join(t, sizeof t, dir, name);
	return exists(t);
}

/* Resolves a demo directory relative to the executable; absolute args win. */
static const char *pick_dir(const char *arg, const char *const *rel, const char *probe, char *out, size_t cap) {
	if (arg) return arg;
	for (; *rel; rel++) {
		if ((*rel)[1] == ':') snprintf(out, cap, "%s", *rel);
		else join(out, cap, exe_dir, *rel);
		if (has_file(out, probe)) return out;
	}
	return NULL;
}

static uint8_t *load_db(const char *dir, size_t *len) {
	char path[MAX_PATH];
	FILE *f;
	uint8_t *b;
	if (!dir) return NULL;
	join(path, sizeof path, dir, "db_audio.db");
	if (!(f = fopen(path, "rb"))) return NULL;
	fseek(f, 0, SEEK_END);
	*len = (size_t)ftell(f);
	fseek(f, 0, SEEK_SET);
	b = malloc(*len ? *len : 1);
	if (b && *len && fread(b, 1, *len, f) != *len) { free(b); b = NULL; }
	fclose(f);
	return b;
}

/* ---- HUD text ---- */
static const char *screen_name(const nova_screen_t *s) {
	if (s == &nova_scr_home) return "Inicio";
	if (s == &nova_scr_tracks) return "Musicas";
	if (s == &nova_scr_groups) return "Artistas/Albuns";
	if (s == &nova_scr_now) return "Tocando agora";
	if (s == &nova_scr_favorites) return "Favoritos";
	if (s == &nova_scr_search) return "Buscar";
	if (s == &nova_scr_settings) return "Ajustes";
	if (s == &nova_scr_bt) return "Bluetooth";
	if (s == &nova_scr_clock) return "Relogio";
	return "?";
}

static int screen_index(const nova_screen_t *s) {
	if (s == &nova_scr_home) return 0;
	if (s == &nova_scr_tracks) return 1;
	if (s == &nova_scr_groups) return 2;
	if (s == &nova_scr_now) return 3;
	if (s == &nova_scr_favorites) return 4;
	if (s == &nova_scr_search) return 5;
	if (s == &nova_scr_settings) return 6;
	if (s == &nova_scr_bt) return 7;
	if (s == &nova_scr_clock) return 8;
	return -1;
}

static void theme_next(int dir) {
	int id = (nova_theme_id() + (dir >= 0 ? 1 : NOVA_THEME_COUNT - 1)) % NOVA_THEME_COUNT;
	nova_theme_set((nova_theme_id_t)id);
	nova_ui_rebuild();
}

static void request_exit(void) {
	hal_quit();
}

int main(int argc, char **argv) {
	static const char *const db_full[] = { "data\\DBROOT_FULL", "DBROOT", "data\\DBROOT",
		"..\\..\\data\\DBROOT_FULL", NULL };
	static const char *const db_empty[] = { "data\\DBROOT_EMPTY", "DBROOT_EMPTY",
		"..\\..\\data\\DBROOT_EMPTY", NULL };
	static nova_lib_t lib;
	static nova_player_t player;
	nova_app_t app = { 0 };
	const char *db_arg = NULL, *media_arg = NULL, *script = NULL, *log_path = NULL;
	const char *demo_name = "full";
	char db_buf[1024], media_buf[1024], expected[1024];
	int mute = 0, scale = 4, theme = 0;
	uint8_t *db = NULL;
	size_t db_len = 0;
	uint32_t frames = 0, t_sum = 0, t_max = 0, t_build, mem_peak = 0;
	int max_depth = 0, visited = 0;

	/* Resolve the executable folder before anything reads relative data paths;
	 * hal_init() repeats this for the screenshot folder. */
	GetModuleFileNameA(NULL, exe_dir, MAX_PATH);
	{
		char *slash = strrchr(exe_dir, '\\');
		if (slash) *slash = 0;
	}

	for (int i = 1; i < argc; i++) {
		const char *v = i + 1 < argc ? argv[i + 1] : NULL;
		if (!strcmp(argv[i], "--dbroot") && v) db_arg = v, i++;
		else if (!strcmp(argv[i], "--media") && v) media_arg = v, i++;
		else if (!strcmp(argv[i], "--script") && v) script = v, i++;
		else if (!strcmp(argv[i], "--log") && v) log_path = v, i++;
		else if (!strcmp(argv[i], "--scale") && v) scale = atoi(v), i++;
		else if (!strcmp(argv[i], "--theme") && v) theme = atoi(v), i++;
		else if (!strcmp(argv[i], "--demo") && v) {
			if (!strcmp(v, "full")) demo_mode = DEMO_FULL;
			else if (!strcmp(v, "empty")) demo_mode = DEMO_EMPTY;
			else if (!strcmp(v, "nomedia")) demo_mode = DEMO_NOMEDIA;
			else {
				if (!script) MessageBoxA(NULL, "--demo accepts full, empty or nomedia.", "NOVA OS", MB_ICONERROR);
				else fprintf(stderr, "ERRO: --demo accepts full, empty or nomedia\n");
				return 2;
			}
			demo_name = v;
			i++;
		}
		else if (!strcmp(argv[i], "--mute")) mute = 1;
		else if (!strcmp(argv[i], "--help") || !strcmp(argv[i], "-h")) {
			fprintf(stderr, "usage: %s [--demo full|empty|nomedia] [--dbroot DIR] [--media DIR]\n"
				"          [--mute] [--scale 2..6] [--theme 0..2] [--script \"...\"] [--log FILE]\n", argv[0]);
			return 0;
		}
	}
	if (demo_mode == DEMO_EMPTY) db_arg = pick_dir(db_arg, db_empty, "db_audio.db", db_buf, sizeof db_buf);
	else db_arg = pick_dir(db_arg, db_full, "db_audio.db", db_buf, sizeof db_buf);

	if (!db_arg || !(db = load_db(db_arg, &db_len))) {
		snprintf(expected, sizeof expected, "%s\\%s\\db_audio.db", exe_dir,
			demo_mode == DEMO_EMPTY ? "data\\DBROOT_EMPTY" : "data\\DBROOT_FULL");
		char msg[1400];
		snprintf(msg, sizeof msg,
			"Biblioteca demonstrativa nao encontrada.\n\n"
			"Procurei: %s\\db_audio.db\n\n"
			"Use --dbroot <pasta> ou --demo full|empty.\n"
			"A distribuicao inclui a pasta data\\DBROOT_FULL.", expected);
		if (script) fprintf(stderr, "ERRO: biblioteca ausente (%s)\n", expected);
		else MessageBoxA(NULL, msg, "NOVA OS - biblioteca ausente", MB_ICONERROR | MB_OK);
		return 2;
	}

	t_build = GetTickCount();
	{
		uint16_t count = (uint16_t)(db_len / 542);
		size_t need = nova_lib_storage_size(count);
		void *storage = malloc(need ? need : 1);
		if (!storage || nova_lib_build(&lib, db, db_len, storage, need)) return 1;
	}
	t_build = GetTickCount() - t_build;

	lv_init();
	if (hal_init(scale, script)) return 1;
	hal_set_theme_cb(theme_next);
	nova_theme_set((nova_theme_id_t)theme);

	if (!media_arg) {
		char one[1024], probe[1300];
		media_buf[0] = 0;
		static const char *const media_dirs[] = { "media", "data\\media", NULL };
		for (const char *const *r = media_dirs; *r; r++) {
			join(one, sizeof one, exe_dir, *r);
			join(probe, sizeof probe, one, "MUSICAS");
			if (!exists(probe)) continue;
			if (media_buf[0]) strncat(media_buf, ";", sizeof media_buf - strlen(media_buf) - 1);
			strncat(media_buf, one, sizeof media_buf - strlen(media_buf) - 1);
		}
		if (media_buf[0]) media_arg = media_buf;
	}
	if (demo_mode == DEMO_NOMEDIA) {   /* deliberately point at a folder that does not exist */
		join(media_buf, sizeof media_buf, exe_dir, "data\\MEDIA_AUSENTE");
		media_arg = media_buf;
	}

	{
		uint16_t cap = lib.track_count ? lib.track_count : 1;
		nova_player_init(&player, &lib, mute ? NULL : win_audio(media_arg),
			malloc(cap * sizeof(uint16_t)), malloc(cap * sizeof(nova_track_t)));
	}
	app.lib = &lib;
	app.player = &player;
	app.volume = 70;
	app.set_volume = win_audio_volume;
	app.clock_minutes = clock_minutes;
	app.clock_set = clock_set;
	app.bt = &sim_bt;
	app.fav_get = fav_get;
	app.fav_toggle = fav_toggle;
	app.eq_set = eq_set;
	app.fav_list = fav_list;
	app.exit_request = request_exit;
	sim_player_ref = &player;
	sim_lib_ref = &lib;
	if (demo_mode == DEMO_FULL) {   /* a few pre-liked fictional tracks */
		static const uint16_t seed[] = { 2, 7, 12, 20 };
		for (unsigned i = 0; i < sizeof seed / sizeof seed[0]; i++)
			if (seed[i] < lib.track_count) sim_fav[seed[i]] = 1;
	}
	nova_ui_init(&app);

	LARGE_INTEGER qpf;
	QueryPerformanceFrequency(&qpf);
	uint32_t last = hal_ms();
	while (hal_poll()) {
		uint32_t now = hal_ms(), t0;
		LARGE_INTEGER a, b;
		lv_tick_inc(now - last);
		last = now;
		QueryPerformanceCounter(&a);
		lv_timer_handler();
		nova_ui_process();
		QueryPerformanceCounter(&b);
		t0 = (uint32_t)((b.QuadPart - a.QuadPart) * 1000000 / qpf.QuadPart);   /* us */
		frames++;
		if ((frames & 7) == 0) {
			lv_mem_monitor_t mm;
			lv_mem_monitor(&mm);
			if (mm.total_size - mm.free_size > mem_peak) mem_peak = mm.total_size - mm.free_size;
		}
		t_sum += t0;
		if (t0 > t_max) t_max = t0;

		{	/* HUD: current screen, theme, audio honesty, transport state */
			const nova_screen_t *top = nova_ui_top_screen();
			char l1[256], l2[320];
			const char *audio = player.real_audio ? "AUDIO REAL" :
				(demo_mode == DEMO_NOMEDIA ? "MIDIA AUSENTE: SIMULADO" :
				(nova_player_track(&player) != NOVA_NO_TRACK ? "REPRODUCAO SIMULADA" : "SEM AUDIO: SIMULADO"));
			snprintf(l1, sizeof l1, "Tela: %s  |  Tema: %s  |  %s", screen_name(top),
				nova_theme()->name, audio);
			if (top == &nova_scr_bt)
				snprintf(l2, sizeof l2, "Bluetooth: DEMONSTRACAO (dispositivos ficticios)  |  Vol %d%%", nova_app.volume);
			else if (lib.track_count)
				snprintf(l2, sizeof l2, "Vol %d%%  |  Aleatorio: %s  |  Repetir: %s  |  Faixa %u/%u",
					nova_app.volume, player.shuffle ? "on" : "off",
					player.repeat == NOVA_REPEAT_ONE ? "uma" : player.repeat == NOVA_REPEAT_ALL ? "todas" : "off",
					player.q_len ? (unsigned)(player.q_pos + 1) : 0u, (unsigned)player.q_len);
			else
				snprintf(l2, sizeof l2, "Vol %d%%  |  Biblioteca VAZIA (demonstracao)", nova_app.volume);
			hal_set_status(l1, l2);
		}
		if (nova_ui_depth() > max_depth) max_depth = nova_ui_depth();
		{
			int si = screen_index(nova_ui_top_screen());
			if (si >= 0) visited |= 1 << si;
		}
		Sleep(5);
	}
	if (player.real_audio && player.audio) player.audio->close(player.audio->ctx);

	if (log_path) {
		FILE *f = fopen(log_path, "w");
		lv_mem_monitor_t m;
		unsigned ks = 0, kl = 0;
		hal_key_stats(&ks, &kl);
		lv_mem_monitor(&m);
		if (f) {
			fprintf(f, "demo=%s\ndbroot=%s\ntracks=%u artists=%u albums=%u db_bytes=%u\nlib_build_ms=%u\n",
				demo_name, db_arg, lib.track_count, lib.artist_count, lib.album_count,
				(unsigned)db_len, t_build);
			fprintf(f, "loops=%u handler_avg_us=%.1f handler_max_us=%u\n", frames,
				frames ? (double)t_sum / frames : 0.0, t_max);
			fprintf(f, "lv_mem_total=%u used_pct=%u max_used=%u frag_pct=%u\n", (unsigned)m.total_size,
				m.used_pct, (unsigned)mem_peak, m.frag_pct);
			fprintf(f, "theme=%s volume=%d shuffle=%u repeat=%u depth_max=%d screens_seen=0x%03X\n",
				nova_theme()->name, nova_app.volume, player.shuffle, player.repeat, max_depth, visited);
			fprintf(f, "keys_short=%u keys_long=%u window_scale=%d\n", ks, kl, hal_scale());
			fprintf(f, "last_track=%u playing=%u real_audio=%u pos_ms=%u dur_ms=%u\n",
				nova_player_track(&player), player.playing, player.real_audio,
				player.pos_ms, player.dur_ms);
			fprintf(f, "media=%s\naudio_last=%s\n", media_arg ? media_arg : "(none)", win_audio_last_error());
			fclose(f);
		}
	}
	return 0;
}

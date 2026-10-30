/* win_audio — nova_audio_t backend over Windows MCI (MP3/WAV/WMA).
 * Device paths "0:\MUSICAS\..." are resolved against media_root
 * (the robocopy backup, or the player's drive letter). Read-only. */
#ifndef WIN_AUDIO_H
#define WIN_AUDIO_H

#include "app/nova_player.h"

/* Returns NULL when media_root is NULL (simulated clock only). */
const nova_audio_t *win_audio(const char *media_root);
void win_audio_volume(int percent);
const char *win_audio_last_error(void);

#endif

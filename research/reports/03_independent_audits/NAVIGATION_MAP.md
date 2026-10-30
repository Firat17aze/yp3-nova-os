# NAVIGATION MAP — NOVA OS

Derived from `src/ui/nova_ui.c`, the nine `scr_*` handlers and the stock key
translation in `nova_ui.h`. “Depth” is the entry count in the fixed 12-slot
stack; only the top screen exists as LVGL objects.

---

## 1. Screen tree

```
Home (depth 1, root)
├─ Tocando agora ───────────────► Now Playing (2)      [tile hidden with no track]
├─ Músicas ─────────────────────► Tracks — all (2)
├─ Artistas ────────────────────► Groups — artists (2)
│                                  └─ Enter on artist ─► Tracks — artist (3)
├─ Álbuns ──────────────────────► Groups — albums (2)
│                                  └─ Enter on album ──► Tracks — album (3)
├─ Favoritos ───────────────────► Favorites (2)
│                                  └─ Enter on track ──► Now Playing (3)
├─ Buscar ──────────────────────► Search (2)
│                                  ├─ Enter on artist ─► Tracks — artist (3) ─► Now (4)
│                                  └─ Enter on track ──► Now Playing (3)
├─ Aleatório ───────────────────► Now Playing (2)      [starts playback immediately]
└─ Ajustes ─────────────────────► Settings (2)
                                   ├─ Bluetooth ───────► Bluetooth (3)
                                   └─ Relógio ─────────► Clock (3)  [if clock_set]

Now Playing (any depth) ── ESC ─► previous screen
Tracks ── ESC ─► previous (Home, Groups or Search)
Groups ── ESC ─► Home
Favorites ── ESC ─► Home
Search ── ESC ─► Home (query is lost when the entry is popped)
Settings ── ESC ─► Home
Bluetooth ── ESC ─► Settings (cursor preserved)
Clock ── ESC ─► Settings (saves time, cursor preserved)
```

`nova_ui_push()` calls `leave_top()`, memsets the new entry, increments depth
and rebuilds. `nova_ui_pop()` leaves the top entry, decrements and rebuilds the
previous screen **from its saved `state[0..3]`**. This is why the cursor and
scroll position survive back navigation, and why only one screen’s objects
exist at a time (important for the 49 KB LVGL pool).

Stack maximum is 12. The deepest normal path is
`Home → Search → Tracks(artist) → Now Playing` = 4.

---

## 2. Key matrix — physical stock keys (device translation)

Stock codes and translation are from `nova_ui.h` / `nova_key_translate_stock()`
(keypad agent’s work, unchanged here). There is **no physical Up/Down**: those
exist only as simulator keys. Short left/right are navigation; hold/repeat
left/right are `NOVA_KEY_HOLD_LEFT/RIGHT` (0x15/0x16); hold action is
`LV_KEY_HOME`; short action is `LV_KEY_ENTER`.

| Context | Short Left (0x14) | Short Right (0x13) | Hold Left (0x85/0x87) | Hold Right (0x88/0x8A) | Short Action (0xA0) | Hold Action (0xA1) | Back (0x81) |
|---|---|---|---|---|---|---|---|
| Home | prev tile | next tile | prev tile | next tile | open tile | play/pause | no-op at root |
| Tracks / Groups / Favorites | prev row | next row | page up (4) | page down (4) | play/open | play/pause* | pop |
| Settings | prev row | next row | value −1 step | value +1 step | change value | value −1 step | pop |
| Search (picker) | prev letter | next letter | page letters −6 | page letters +6 | insert token / open | toggle results mode | pop or delete |
| Search (results) | prev row | next row | page up | page down | play/open | toggle picker mode | pop |
| Bluetooth | prev row | next row | page up | **forget paired** | toggle/scan/connect | **forget paired** | pop |
| Now (normal) | previous track | next track | volume −5 | volume +5 | play/pause | options + **toggle favorite** | pop |
| Now (options) | seek −10 s | seek +10 s | shuffle on/off | repeat cycle | play/pause | back to normal + **toggle favorite** | pop |
| Clock | value −1 | value +1 | hour −4 / minute −5 | hour +4 / minute +5 | toggle field | save + pop | save + pop |

\* Tracks/Groups/Favorites do not consume HOME, so the global fallback in
`nova_ui_process()` toggles playback if a track exists.

**The same hold action means six different things** depending on screen:
options/favorite (Now), unpair (Bluetooth), results/picker toggle (Search),
save+exit (Clock), decrement (Settings), and play/pause (lists). This is the
single largest consistency risk in the interaction model.

**Destructive pairing:** `NOVA_BT_KEY_FORGET` is `2` (`LV_KEY_HOME`) and
`NOVA_BT_KEY_FORGET_ALT` is `0x16` (`NOVA_KEY_HOLD_RIGHT`). On a paired row both
remove the device immediately, with no confirmation. This was confirmed with
the instrumented harness for both keys (`47_bt_forget_home.png`,
`48_bt_forget_holdright.png`, `reports/test_results.json`).

---

## 3. Key matrix — simulator window

| Window key | LVGL key | Notes |
|---|---|---|
| ↑ / ↓ | `LV_KEY_UP` / `LV_KEY_DOWN` | no physical equivalent; used widely |
| ← / → | `LV_KEY_LEFT` / `LV_KEY_RIGHT` | same as physical short keys |
| Enter | `LV_KEY_ENTER` | short action |
| Esc / Backspace | `LV_KEY_ESC` / `LV_KEY_BACKSPACE` | pop / delete |
| Home | `LV_KEY_HOME` | options (hold action) |
| Delete | `LV_KEY_DEL` | unused by screens |
| End | `LV_KEY_END` | list end (vlist) |
| Space | `' '` | play/pause |
| F12 | — | saves the framebuffer PNG |
| Mouse wheel | up/down | scroll surrogate |

The shipped `--script` parser supports `up/down/left/right/enter/esc/bs/space/
text:.../wait:.../shot:.../quit`. It does **not** expose hold keys, Home, End or
Prev/Next. The workspace instrumentation adds `home`, `holdleft`, `holdright`,
`prev`, `next`, `end`, `state[:tag]`, and a clock_set stub; see
`experimental_patches/0001-sim-test-instrumentation.patch`.

---

## 4. Return / back semantics

| From | Back key | Result | State preserved |
|---|---|---|---|
| Tracks (from Home) | ESC | Home | Home tile selection |
| Tracks (from artist) | ESC | Groups | Group cursor/top |
| Tracks (from Search) | ESC | Search | Query, cursor, results (`state[2]=1`) |
| Now Playing | ESC | launcher | Launcher cursor/scroll |
| Search with query | ESC | Home | Query **lost** (entry popped) |
| Search with query | Backspace | delete last codepoint | Query/results updated |
| Search empty | Backspace | Home | — |
| Settings | ESC | Home | Settings cursor/top **lost** on re-entry |
| Bluetooth | ESC | Settings | Settings cursor/top preserved |
| Clock | ESC | Settings | Clock time saved; Settings cursor preserved |
| Home (root) | ESC | no-op in simulator | — (device may call `exit_request`) |

Notes:
- Back on Now does not stop playback; the queue keeps playing and the Home mini
  player/status icon reflects it.
- Back on Clock **saves** rather than cancels. There is no cancel gesture.
- `LV_KEY_HOME` on Clock also saves+pops; the hint does not mention it.
- If Search is pushed and then Now is opened from it, the Search entry remains on
  the stack, so ESC returns with the query and results intact. This was tested
  (`59_search_restored.png`). Returning all the way to Home and re-entering
  Search starts a fresh query.

---

## 5. Mode / focus model

- **Lists:** one visible selection (gradient row). Up/down or short left/right
  moves; hold left/right pages. There is no separate focus ring.
- **Now Playing:** no selection. Keys act on the player; `state[0]` switches
  between normal and options. The mode is shown only by a 1.2 s pill; after that
  the screen looks identical while left/right mean seek instead of track change.
- **Search:** two modes (picker/results). Mode is not labelled; only the field
  content changes (`[a]` vs cursor).
- **Clock:** two fields; active field is accent-coloured, no other marker.
- **Settings:** rows are both navigation and value editing; there is no visual
  affordance that Enter/long-right changes the value.
- **Bluetooth:** rows are actions; no selection detail view, no confirmation.

---

## 6. Simulator vs device differences

| Topic | Shipped simulator | Device / integration |
|---|---|---|
| Clock | `app.clock_set = NULL`; Relógio row is dead; Clock screen unreachable | port may supply `clock_set`; then screen is reachable |
| Exit at root | `exit_request` not set; ESC does nothing | can return to stock UI |
| Bluetooth | static stub (2 paired, 2 found, forget no-op) | real backend; **forget is destructive** |
| Favorites | 3 demo tracks if none liked; memory only | `db_like.db` backend |
| EQ | applied to stub variable | real DSP |
| Audio | muted / no decode; simulated tick | real MediaTask |
| Up/Down | real keyboard keys | no physical buttons |
| Holds | injected directly by harness; no 740 ms timer | firmware emits short/hold/repeat/long-release codes |
| F12 / screenshots | only simulator | none |

The keypad translation layer itself was **not** modified or audited here; the
tests inject the LVGL keys that the translation is documented to emit.

---

## 7. Reachability evidence

| Route | Instrumented state | Screenshot |
|---|---|---|
| boot → Home | depth 1, `home` | `01_home_songs.png` |
| Home → Músicas | depth 2, `tracks` | `08_tracks_top.png` |
| Home → Artistas | depth 2, `groups` | `22_artists_top.png` |
| Home → Álbuns | depth 2, `groups` | `25_albums_top.png` |
| Home → Tocando agora / Aleatório → Now | depth 2, `now` | `58`, `11` |
| Tracks → Enter → Now | depth 3, `now` | `11` |
| Home → Buscar | depth 2, `search` | `29` |
| Search → artist → Tracks | depth 3, `tracks` | `24` |
| Search → Now | depth 3–4, `now` | `59` |
| Home → Ajustes | depth 2, `settings` | `15` |
| Ajustes → Bluetooth | depth 3, `bt` | `18` |
| Ajustes → Relógio | depth 3, `clock` | `39` (instrumented only) |
| Ajustes → Favoritos | depth 2, `favorites` | `27`, `49` |

The 22/22 test result in `REGRESSION_TEST_RESULTS.md` includes a direct
assertion that all nine screen structs are reachable in the instrumented build.

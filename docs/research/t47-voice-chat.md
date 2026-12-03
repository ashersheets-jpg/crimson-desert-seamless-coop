# T47: voice chat, the plan (2026-12-02, not built)

ROADMAP T47 (P3, low priority: friends usually talk on Discord). The plan, from what the layer already has:

- **Capture and codec: Steam's own voice.** The layer already loads Steam's flat API at run time
  (`net/steam_transport.cpp`: GetProcAddress on steam_api64, SteamAPI_SteamUser_v023, the networking messages). Voice
  adds four entry points from the same interface: `SteamAPI_ISteamUser_StartVoiceRecording`, `..._StopVoiceRecording`,
  `..._GetAvailableVoice`, `..._GetVoice` (compressed Opus-like frames, ~1-2 kB/s), and on the listener
  `..._DecompressVoice` with `..._GetVoiceOptimalSampleRate` (16-bit mono PCM). No audio library of ours, nothing
  bundled; Steam's own settings (the input device, its volume) apply.
- **Transport:** its own channel next to the game data (Steam networking messages channel 3 between two PCs; the
  UDP link for the test copies), unreliable, dropped when the link is busy (the data first).
- **Playback:** XAudio2 (in Windows since 8) with one source voice at the decompressed rate; volume by distance to the
  friend's character (full within 10 m, silent past 60 m) plus a "voice volume" setting; while either player is in a
  cutscene, full volume.
- **Controls:** open mic with Steam's own voice detection ("on: when I speak": GetVoice hands out nothing while it is
  quiet) or push to talk ("on: while I hold my push-to-talk key"). The push-to-talk key starts UNBOUND
  (`[keys] PushToTalk=CapsLock`, or `PushToTalk_pad=...` with the chord): the game's own keyboard keys are not known
  well enough here to pick a free one, and the shared-world build binds no co-op chord by default (2026-12-02, mine to
  decide: small). A "talking" mark in the friend's party frame.
- **Off by default** (a Co-op Settings line), because most groups use Discord; without Steam (a non-Steam copy) the
  line says why it is unavailable.
- **Test:** one PC cannot hear two copies apart; the test is a log of frames sent / received / played and the
  loudness of the listening copy's audio (the B20 / cs42a way), then a two-PC tester check.

Order: after the shared-world release (the ship rule is about the B tasks; T47 is P3).

## The code (2026-12-02, written during chain g; applied after the release pass)

- `net/coop_voice.h/.cpp` (new): Steam's voice exports by GetProcAddress on the game's steam_api64 (every call under
  SEH: an exception turns voice off, never the game), recording / GetVoice each loop while on and linked, frames out
  as `EventKind::Voice` (17; `kMaxEventKind` 17: an older peer counts and drops them), DecompressVoice straight to
  24 kHz mono, XAudio2 (xaudio2_9.dll by LoadLibrary: nothing new to link) with a 60 ms jitter buffer, late frames
  (u16 seq) dropped, at most 40 buffers queued, a 30 s report line ("sent N frames; from X: N frames, M ms played,
  late / over the queue / bad").
- Wiring: `coop.cpp` on_event (also inside the prologue hold: talking is not world state), `mod.cpp` (start values,
  `voice_tick` after the weather tick, `voice_shutdown` before join_shutdown), config `[coop] voice` / `voice_volume`,
  `[dev] voice_test_tone` / `voice_mode`, two Co-op Settings rows (Session), the PushToTalk action, "talking" in the
  party frame.
- A frame arriving where voice is off is not played (only the dev test tone is).
- Test: `build/native/cs158a.sh` (the host's test tone, the joined player plays it: its report must show > 100 frames
  and > 2 s played), then a two-PC tester check with real voices.

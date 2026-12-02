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
- **Controls:** push to talk (a key in Co-op Settings, default V; pad: hold the View button + D-pad Down) or open mic
  with Steam's own voice detection; a "talking" mark next to the friend's name tag and in the partner frame.
- **Off by default** (a Co-op Settings line), because most groups use Discord; without Steam (a non-Steam copy) the
  line says why it is unavailable.
- **Test:** one PC cannot hear two copies apart; the test is a log of frames sent / received / played and the
  loudness of the listening copy's audio (the B20 / cs42a way), then a two-PC tester check.

Order: after the shared-world release (the ship rule is about the B tasks; T47 is P3).

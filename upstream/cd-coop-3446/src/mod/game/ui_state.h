#pragma once
// Co-op+: is the game showing a full-screen menu (map, inventory, journal, pause...)?

#include <optional>
#include <string>

namespace cdmp::game {

// True while the game's "gameplay input" flag is off. False when not known (the code that
// owns the flag did not match this build), so callers keep drawing as before.
bool ui_menu_open();

// Co-op+ (B16, 2026-11-16): true while the game's Photo Mode is open (the pause menu, Others, Photo Mode). The
// game keeps gameplay input on there, so ui_menu_open() is false; our overlay hides for the photo with this.
// False when not known.
bool photo_mode_active();
// Co-op+ dev ([dev] watch_bytes): set the exe offsets to watch; the tick logs each change (present thread).
void dev_watch_bytes_set(const std::string& list);
void dev_watch_bytes_tick();

// Co-op+: true while a cutscene (sequencer) plays; nullopt when the flag cannot be read.
std::optional<bool> cutscene_playing();

// Co-op+: address of the minigame strength gauge (float, 0..100), 0 when it cannot be found.
uintptr_t minigame_gauge_address();

// Co-op+ research (B13, 2026-12-02, [dev] minigame_probe): one line naming every holder-like object (a gauge in
// (0, 100] at +0xD30 and a character key 0xA01000xx inside) that the minigame root points to, directly or through one
// array of pointers, with the character keys inside each: whose match each holder is.
std::string minigame_root_survey();


}  // namespace cdmp::game

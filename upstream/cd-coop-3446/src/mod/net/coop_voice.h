#pragma once
// Co-op+ (T47): voice chat over the co-op link (docs/research/t47-voice-chat.md).
//
// Steam's own voice: the game's steam_api64 records and compresses (ISteamUser StartVoiceRecording / GetVoice, Steam's
// own input device, volume and voice detection), the frames ride the layer link as EventKind::Voice (unreliable, one
// copy: a lost frame is a short gap), the listener's Steam decompresses (DecompressVoice) and XAudio2 plays them, at
// full volume within 10 m of the friend's character and silent past 60 m (full while either position is unknown: a
// cutscene, a menu, a minigame). Off by default ([coop] voice=0): most groups talk on Discord.
//
// Modes ([coop] voice): 0 off, 1 when I speak (Steam's voice detection: nothing goes out while quiet), 2 while the
// PushToTalk key is held ([keys] PushToTalk=..., unbound by default: the game's own keys are not known well enough to
// pick a free one). [coop] voice_volume 0-100 (the friend's voice), default 100.
//
// Wire (EventKind::Voice payload): u16 seq | u8 flags | data (Steam's compressed voice). Flag 1 = a test tone (data:
// 16-bit mono PCM at 8000 Hz, [dev] voice_test_tone=1: the link and the playback without a microphone, the one-PC
// test; played also where voice is off). Other flag bits: reserved (0).

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <string>

namespace cdmp::net {

void voice_set_mode(int mode);  // 0 off, 1 when I speak, 2 push to talk
int voice_mode();
void voice_set_volume(int percent);
void voice_set_test_tone(bool on);  // [dev] voice_test_tone

struct VoiceTick {
    bool we_talk = false;    // our frames went out in the last 300 ms
    bool they_talk = false;  // the friend's frames played in the last 300 ms
};

// The network loop, every pass: records while on (and linked), emits our frames, plays the friend's at the volume
// their distance gives. `focused`: the game window is in front (the push-to-talk key).
VoiceTick voice_tick(bool linked, bool focused, std::optional<std::array<float, 3>> me,
                     std::optional<std::array<float, 3>> partner, const std::string& who, uint32_t now);

// The friend's frame (coop.cpp on_event). Any thread.
void voice_on_event(std::span<const uint8_t> payload, uint32_t now);

// Stops recording and playback (the mod unloading).
void voice_shutdown();

// The talking marks (hud.cpp: the friend's name tag and the party frame).
bool voice_partner_talking();
bool voice_self_talking();

}  // namespace cdmp::net

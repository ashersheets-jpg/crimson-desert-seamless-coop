#include "mod/net/coop_voice.h"

#include <windows.h>
#include <xaudio2.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstring>
#include <deque>
#include <mutex>
#include <numbers>
#include <type_traits>
#include <vector>

#include "common/clock.h"
#include "common/protocol.h"
#include "mod/input/actions.h"
#include "mod/log.h"
#include "mod/net/local_capture.h"

namespace cdmp::net {
namespace {

// ---------------------------------------------------------------- Steam's voice (steam_api_flat.h)
// Resolved from the game's own steam_api64 (it is linked statically: never a second copy), like steam_transport.cpp.
constexpr int32_t kVoiceOK = 0;
constexpr int32_t kVoiceNoData = 3;
constexpr int32_t kVoiceBufferTooSmall = 4;
constexpr int32_t kVoiceRestricted = 6;

struct SteamVoice {
    int32_t (*hsteam_user)() = nullptr;
    void* (*user)() = nullptr;
    void (*start)(void*) = nullptr;
    void (*stop)(void*) = nullptr;
    int32_t (*available)(void*, uint32_t*, uint32_t*, uint32_t) = nullptr;
    int32_t (*get)(void*, bool, void*, uint32_t, uint32_t*, bool, void*, uint32_t, uint32_t*, uint32_t) = nullptr;
    int32_t (*decompress)(void*, const void*, uint32_t, void*, uint32_t, uint32_t*, uint32_t) = nullptr;
    void* usr = nullptr;
    bool resolved = false;  // the exports were looked up (once)
    bool missing = false;   // not there (a copy without Steam): voice cannot record or decode
    bool failed = false;    // an exception in Steam: voice off until the next start
};

// The last exception caught around a Steam call (steam_fail logs it). Under g_mu like every Steam call.
DWORD g_exc_code = 0;
uintptr_t g_exc_addr = 0;
int keep_exception(EXCEPTION_POINTERS* ep) {
    const EXCEPTION_RECORD* r = ep ? ep->ExceptionRecord : nullptr;
    g_exc_code = r ? r->ExceptionCode : 0;
    g_exc_addr = r ? reinterpret_cast<uintptr_t>(r->ExceptionAddress) : 0;
    return EXCEPTION_EXECUTE_HANDLER;
}

// Every call into Steam goes through these (steam_transport.cpp): an exception in there pauses voice instead of
// crashing the game.
template <class R, class... P, class... A>
bool call(R& out, R (*fn)(P...), A... args) {
    if (!fn) return false;
    __try {
        out = fn(args...);
        return true;
    } __except (keep_exception(GetExceptionInformation())) {
        return false;
    }
}
template <class... P, class... A>
bool call_void(void (*fn)(P...), A... args) {
    if (!fn) return false;
    __try {
        fn(args...);
        return true;
    } __except (keep_exception(GetExceptionInformation())) {
        return false;
    }
}

// ---------------------------------------------------------------- state
constexpr uint32_t kRate = 24000;          // playback; Steam decompresses straight to it (11025-48000 allowed)
constexpr uint32_t kToneRate = 8000;       // the test tone's own rate (3x up to kRate)
constexpr uint32_t kJitterMs = 60;         // a burst starts playing once this much is in hand ...
constexpr uint32_t kJitterWaitMs = 120;    // ... or this long after its first frame
constexpr uint32_t kMaxQueued = 40;        // XAudio2 holds 64; past this the link is behind: frames dropped
constexpr uint32_t kTalkingMs = 300;       // the talking marks stay this long after the last frame
constexpr float kFullM = 10.0f, kSilentM = 60.0f;
constexpr size_t kMaxData = proto::kMaxEventPayload - 3;

std::atomic<int> g_mode{0};
std::atomic<int> g_volume{100};
std::atomic<bool> g_tone{false};
std::atomic<uint32_t> g_self_until{0}, g_partner_until{0};

std::mutex g_mu;  // everything below
SteamVoice g_steam;
bool g_recording = false;
uint32_t g_drain_until = 0;  // after StopVoiceRecording Steam still hands out the last of it
uint16_t g_seq_out = 0;
uint32_t g_sent = 0, g_sent_bytes = 0, g_dropped_big = 0;
uint32_t g_tone_next = 0, g_tone_burst_end = 0, g_tone_phase = 0;

struct Player {
    bool tried = false, failed = false;
    IXAudio2* xa = nullptr;
    IXAudio2MasteringVoice* master = nullptr;
    IXAudio2SourceVoice* src = nullptr;
    std::deque<std::vector<int16_t>> queued;   // submitted: kept alive until XAudio2 has played them
    std::deque<std::vector<int16_t>> waiting;  // the jitter buffer
    uint32_t waiting_since = 0;
    float volume = -1.0f;
} g_play;
bool g_have_seq = false;
uint16_t g_last_seq = 0;
uint32_t g_last_frame_ms = 0;
uint32_t g_received = 0, g_played_samples = 0, g_dropped_late = 0, g_dropped_full = 0, g_bad = 0;
uint32_t g_report_at = 0;

// An exception in Steam: voice pauses and tries again kRetryMs later, at most kMaxRetries times per start (cs158a:
// one GetAvailableVoice exception 0.8 s after recording began, none in the next launch).
constexpr uint32_t kRetryMs = 10000;
constexpr int kMaxRetries = 3;
uint32_t g_failed_at = 0;
int g_failures = 0;

void steam_fail(const char* what) {
    g_steam.failed = true;
    g_recording = false;
    g_failed_at = now_ms();
    ++g_failures;
    const uintptr_t base = reinterpret_cast<uintptr_t>(GetModuleHandleW(L"steam_api64.dll"));
    log::error("Voice: exception 0x{:08X} in Steam's {} at 0x{:X} (steam_api64 at 0x{:X}){}", static_cast<uint32_t>(g_exc_code),
               what, g_exc_addr, base,
               g_failures <= kMaxRetries ? "; voice tries again in 10 s" : "; voice off until the next start");
}

bool steam_ready() {
    SteamVoice& s = g_steam;
    if (s.failed && !s.missing && g_failures <= kMaxRetries &&
        static_cast<int32_t>(now_ms() - g_failed_at) >= static_cast<int32_t>(kRetryMs)) {
        s.failed = false;
        s.usr = nullptr;  // asked for again
        log::info("Voice: trying Steam's voice again ({} of {})", g_failures, kMaxRetries);
    }
    if (s.failed || s.missing) return false;
    if (!s.resolved) {
        s.resolved = true;
        HMODULE dll = GetModuleHandleW(L"steam_api64.dll");
        if (!dll) {
            s.missing = true;
            log::info("Voice: steam_api64.dll is not loaded in this game: our voice cannot be recorded or heard "
                      "(Steam's voice is used)");
            return false;
        }
        auto get = [&](auto& fn, const char* name) {
            fn = reinterpret_cast<std::remove_reference_t<decltype(fn)>>(GetProcAddress(dll, name));
            if (!fn) {
                log::error("Voice: Steam export {} not found", name);
                s.missing = true;
            }
        };
        get(s.hsteam_user, "SteamAPI_GetHSteamUser");
        get(s.user, "SteamAPI_SteamUser_v023");
        get(s.start, "SteamAPI_ISteamUser_StartVoiceRecording");
        get(s.stop, "SteamAPI_ISteamUser_StopVoiceRecording");
        get(s.available, "SteamAPI_ISteamUser_GetAvailableVoice");
        get(s.get, "SteamAPI_ISteamUser_GetVoice");
        get(s.decompress, "SteamAPI_ISteamUser_DecompressVoice");
        if (s.missing) return false;
    }
    if (!s.usr) {
        int32_t hu = 0;
        if (!call(hu, s.hsteam_user)) {
            steam_fail("GetHSteamUser");
            return false;
        }
        if (hu == 0) return false;  // the game has not started Steam yet
        void* u = nullptr;
        if (!call(u, s.user)) {
            steam_fail("SteamUser()");
            return false;
        }
        if (!u) return false;
        s.usr = u;
    }
    return true;
}


// ---------------------------------------------------------------- playback
bool player_ready() {
    Player& p = g_play;
    if (p.src) return true;
    if (p.tried) return false;
    p.tried = true;
    const HRESULT co = CoInitializeEx(nullptr, COINIT_MULTITHREADED);  // our own thread; RPC_E_CHANGED_MODE is fine
    (void)co;
    HMODULE dll = LoadLibraryW(L"xaudio2_9.dll");  // Windows 10+, in System32
    if (!dll) {
        p.failed = true;
        log::error("Voice: xaudio2_9.dll not found: the friend's voice cannot be played");
        return false;
    }
    // Both exports exist on Windows 10+; the SDK's own XAudio2Create is an inline wrapper (not linked: nothing new in
    // the build). NTDDI_WIN10_RS5 = 0x0A000006.
    using CreateFn = HRESULT(__stdcall*)(IXAudio2**, UINT32, XAUDIO2_PROCESSOR);
    using CreateVerFn = HRESULT(__stdcall*)(IXAudio2**, UINT32, XAUDIO2_PROCESSOR, DWORD);
    auto create = reinterpret_cast<CreateFn>(GetProcAddress(dll, "XAudio2Create"));
    auto create_ver = reinterpret_cast<CreateVerFn>(GetProcAddress(dll, "XAudio2CreateWithVersionInfo"));
    HRESULT hr = create_ver ? create_ver(&p.xa, 0, XAUDIO2_DEFAULT_PROCESSOR, 0x0A000006)
                 : create   ? create(&p.xa, 0, XAUDIO2_DEFAULT_PROCESSOR)
                            : E_NOINTERFACE;
    if (SUCCEEDED(hr)) hr = p.xa->CreateMasteringVoice(&p.master);
    WAVEFORMATEX wfx{};
    wfx.wFormatTag = WAVE_FORMAT_PCM;
    wfx.nChannels = 1;
    wfx.nSamplesPerSec = kRate;
    wfx.wBitsPerSample = 16;
    wfx.nBlockAlign = 2;
    wfx.nAvgBytesPerSec = kRate * 2;
    if (SUCCEEDED(hr)) hr = p.xa->CreateSourceVoice(&p.src, &wfx);
    if (SUCCEEDED(hr)) hr = p.src->Start(0);
    if (FAILED(hr)) {
        p.failed = true;
        log::error("Voice: XAudio2 could not start (0x{:08X}): the friend's voice cannot be played",
                   static_cast<uint32_t>(hr));
        if (p.src) p.src->DestroyVoice();
        if (p.master) p.master->DestroyVoice();
        if (p.xa) p.xa->Release();
        p.src = nullptr;
        p.master = nullptr;
        p.xa = nullptr;
        return false;
    }
    log::info("Voice: playback ready (XAudio2, {} Hz mono)", kRate);
    return true;
}

void pump(uint32_t now) {
    Player& p = g_play;
    if (!p.src) return;
    XAUDIO2_VOICE_STATE st{};
    p.src->GetState(&st, XAUDIO2_VOICE_NOSAMPLESPLAYED);
    while (p.queued.size() > st.BuffersQueued) p.queued.pop_front();  // played in order: the oldest are done
    if (p.waiting.empty()) return;
    size_t have = 0;
    for (const auto& w : p.waiting) have += w.size();
    const bool starved = st.BuffersQueued == 0;
    if (starved && have < kRate * kJitterMs / 1000 && now - p.waiting_since < kJitterWaitMs) return;
    while (!p.waiting.empty()) {
        if (p.queued.size() >= kMaxQueued) {  // far behind: the rest is dropped
            g_dropped_full += static_cast<uint32_t>(p.waiting.size());
            p.waiting.clear();
            break;
        }
        p.queued.push_back(std::move(p.waiting.front()));
        p.waiting.pop_front();
        const auto& b = p.queued.back();
        XAUDIO2_BUFFER xb{};
        xb.AudioBytes = static_cast<UINT32>(b.size() * 2);
        xb.pAudioData = reinterpret_cast<const BYTE*>(b.data());
        if (FAILED(p.src->SubmitSourceBuffer(&xb))) {
            p.queued.pop_back();
            ++g_bad;
            continue;
        }
        g_played_samples += static_cast<uint32_t>(b.size());
    }
    p.waiting_since = 0;
}

void set_volume(float v) {
    Player& p = g_play;
    if (!p.src || std::fabs(v - p.volume) < 0.01f) return;
    p.volume = v;
    p.src->SetVolume(v);
}

float distance_gain(const std::optional<std::array<float, 3>>& me, const std::optional<std::array<float, 3>>& partner) {
    if (!me || !partner) return 1.0f;  // a cutscene, a menu, a minigame: full
    const float dx = (*me)[0] - (*partner)[0], dy = (*me)[1] - (*partner)[1], dz = (*me)[2] - (*partner)[2];
    const float d = std::sqrt(dx * dx + dy * dy + dz * dz);
    if (d <= kFullM) return 1.0f;
    if (d >= kSilentM) return 0.0f;
    return 1.0f - (d - kFullM) / (kSilentM - kFullM);
}

// ---------------------------------------------------------------- sending
void send_frame(uint8_t flags, const uint8_t* data, size_t n, uint32_t now) {
    if (n > kMaxData) {
        if (g_dropped_big++ % 50 == 0) log::warn("Voice: a frame of {} bytes is too large for the link; dropped", n);
        return;
    }
    std::vector<uint8_t> payload(3 + n);
    const uint16_t seq = g_seq_out++;
    std::memcpy(payload.data(), &seq, 2);
    payload[2] = flags;
    if (n) std::memcpy(payload.data() + 3, data, n);
    capture_emit_voice(std::move(payload));
    ++g_sent;
    g_sent_bytes += static_cast<uint32_t>(n);
    g_self_until = now + kTalkingMs;
}

void record(bool want, uint32_t now) {
    if (!steam_ready()) return;
    SteamVoice& s = g_steam;
    if (want != g_recording) {
        if (!call_void(want ? s.start : s.stop, s.usr)) return steam_fail(want ? "StartVoiceRecording" : "StopVoiceRecording");
        g_recording = want;
        if (!want) g_drain_until = now + 500;
        log::info("Voice: recording {}", want ? "on" : "off");
    }
    if (!g_recording && now > g_drain_until) return;
    uint32_t avail = 0, unused = 0;
    int32_t r = 0;
    if (!call(r, s.available, s.usr, &avail, &unused, uint32_t{0})) return steam_fail("GetAvailableVoice");
    if (r == kVoiceRestricted) {
        static bool said = false;
        if (!said) {
            said = true;
            log::warn("Voice: Steam says this account may not use voice chat (a limited account)");
        }
        return;
    }
    if (r == kVoiceNoData || r != kVoiceOK || avail == 0) return;  // quiet (Steam's voice detection) or not yet
    uint8_t buf[8 * 1024];
    uint32_t n = 0;
    if (!call(r, s.get, s.usr, true, static_cast<void*>(buf), static_cast<uint32_t>(sizeof buf), &n, false,
              static_cast<void*>(nullptr), uint32_t{0}, static_cast<uint32_t*>(nullptr), uint32_t{0})) {
        return steam_fail("GetVoice");
    }
    if (r == kVoiceOK && n > 0) send_frame(0, buf, n, now);
}

// [dev] voice_test_tone: 1.5 s of a 440 Hz tone every 8 s, in 20 ms frames of 16-bit PCM at 8 kHz (320 bytes, about
// what Steam's voice sends): the link and the playback without a microphone.
void test_tone(uint32_t now) {
    if (!g_tone_next) g_tone_next = now + 3000;
    if (now >= g_tone_next && !g_tone_burst_end) {
        g_tone_burst_end = now + 1500;
        log::info("Voice: test tone: 1.5 s to the other player");
    }
    if (!g_tone_burst_end) return;
    if (now >= g_tone_burst_end) {
        g_tone_burst_end = 0;
        g_tone_next = now + 8000;
        return;
    }
    // Every 20 ms of the burst gets its frame, also when the loop runs slower than 50 Hz (no gaps in the tone).
    for (int i = 0; i < 5 && static_cast<int32_t>(now - g_tone_next) >= 0; ++i) {
        g_tone_next += 20;
        int16_t pcm[kToneRate / 50];
        for (auto& v : pcm) {
            v = static_cast<int16_t>(6000.0 * std::sin(2.0 * std::numbers::pi * 440.0 * g_tone_phase++ / kToneRate));
        }
        send_frame(1, reinterpret_cast<const uint8_t*>(pcm), sizeof pcm, now);
    }
}

}  // namespace

void voice_set_mode(int mode) {
    g_mode = std::clamp(mode, 0, 2);
    log::info("Voice: {}", mode == 0 ? "off" : mode == 1 ? "on, when I speak" : "on, while the push-to-talk key is held");
}
int voice_mode() { return g_mode.load(); }
void voice_set_volume(int percent) { g_volume = std::clamp(percent, 0, 100); }
void voice_set_test_tone(bool on) {
    g_tone = on;
    if (on) log::info("Voice: [dev] voice_test_tone=1: a test tone goes to the other player every 8 s");
}

VoiceTick voice_tick(bool linked, bool focused, std::optional<std::array<float, 3>> me,
                     std::optional<std::array<float, 3>> partner, const std::string& who, uint32_t now) {
    VoiceTick out;
    std::lock_guard lock(g_mu);
    const int mode = g_mode.load();
    bool want = false;  // push to talk is a hold, not an edge
    if (linked && mode == 1) want = true;
    if (linked && mode == 2) want = input::action_down(input::Action::PushToTalk, focused);
    if (mode != 0 || g_recording) record(want, now);
    if (linked && g_tone.load()) test_tone(now);
    if (mode != 0 || g_tone.load() || !g_play.waiting.empty() || !g_play.queued.empty()) {
        if (player_ready()) {
            pump(now);
            set_volume(distance_gain(me, partner) * static_cast<float>(g_volume.load()) / 100.0f);
        }
    }
    if (linked && (g_sent || g_received) && now >= g_report_at) {
        if (g_report_at) {
            log::info("Voice: sent {} frames ({} bytes); from {}: {} frames, {} ms played, {} late, {} over the queue, "
                      "{} bad",
                      g_sent, g_sent_bytes, who, g_received, g_played_samples * 1000ull / kRate, g_dropped_late,
                      g_dropped_full, g_bad);
        }
        g_report_at = now + 30000;
    }
    out.we_talk = now < g_self_until.load();
    out.they_talk = now < g_partner_until.load();
    return out;
}

void voice_on_event(std::span<const uint8_t> payload, uint32_t now) {
    if (payload.size() < 3) return;
    uint16_t seq = 0;
    std::memcpy(&seq, payload.data(), 2);
    const uint8_t flags = payload[2];
    const auto data = payload.subspan(3);
    std::lock_guard lock(g_mu);
    if (g_mode.load() == 0 && !(flags & 1)) return;  // voice off here: the friend's voice is not played
    ++g_received;
    // Late or repeated (the lossy channel may reorder): dropped. A long pause starts afresh.
    if (g_have_seq && now - g_last_frame_ms < 2000 && static_cast<int16_t>(seq - g_last_seq) <= 0) {
        ++g_dropped_late;
        return;
    }
    g_have_seq = true;
    g_last_seq = seq;
    g_last_frame_ms = now;
    std::vector<int16_t> pcm;
    if (flags & 1) {  // the test tone: 8 kHz PCM, 3x up to kRate (linear)
        const size_t n = data.size() / 2;
        if (!n) return;
        std::vector<int16_t> in(n);
        std::memcpy(in.data(), data.data(), n * 2);
        pcm.resize(n * 3);
        for (size_t i = 0; i < n; ++i) {
            const int a = in[i], b = i + 1 < n ? in[i + 1] : in[i];
            pcm[i * 3] = static_cast<int16_t>(a);
            pcm[i * 3 + 1] = static_cast<int16_t>(a + (b - a) / 3);
            pcm[i * 3 + 2] = static_cast<int16_t>(a + 2 * (b - a) / 3);
        }
    } else {
        if (!steam_ready()) return;
        pcm.resize(kRate / 2);  // 500 ms; one frame is ~20-100 ms
        uint32_t written = 0;
        int32_t r = 0;
        for (int attempt = 0; attempt < 2; ++attempt) {
            if (!call(r, g_steam.decompress, g_steam.usr, static_cast<const void*>(data.data()),
                      static_cast<uint32_t>(data.size()), static_cast<void*>(pcm.data()),
                      static_cast<uint32_t>(pcm.size() * 2), &written, kRate)) {
                return steam_fail("DecompressVoice");
            }
            if (r != kVoiceBufferTooSmall) break;
            pcm.resize(pcm.size() * 4);
        }
        if (r != kVoiceOK || written < 2) {
            ++g_bad;
            return;
        }
        pcm.resize(written / 2);
    }
    if (!g_play.waiting_since) g_play.waiting_since = now ? now : 1;
    g_play.waiting.push_back(std::move(pcm));
    g_partner_until = now + kTalkingMs;
}

void voice_shutdown() {
    std::lock_guard lock(g_mu);
    if (g_recording && g_steam.usr) call_void(g_steam.stop, g_steam.usr);
    g_recording = false;
    Player& p = g_play;
    if (p.src) {
        p.src->Stop(0);
        p.src->DestroyVoice();
    }
    if (p.master) p.master->DestroyVoice();
    if (p.xa) p.xa->Release();
    p.src = nullptr;
    p.master = nullptr;
    p.xa = nullptr;
    p.queued.clear();
    p.waiting.clear();
}

bool voice_partner_talking() { return static_cast<int32_t>(g_partner_until.load() - now_ms()) > 0; }
bool voice_self_talking() { return static_cast<int32_t>(g_self_until.load() - now_ms()) > 0; }

}  // namespace cdmp::net

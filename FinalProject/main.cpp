#include "raylib.h"
#include "config.h"
#include "bullet.h"
#include "player.h"
#include "enemy.h"
#include "pickup.h"
#include "ultimate.h"
#include <vector>
#include <cmath>
#include <algorithm>
#include <cstdint>

// ============================================================
// 1. 零外部檔程式合成背景音樂（主選單＋戰鬥雙軌）與音效系統
// ============================================================
struct SynthAudio {
    bool ready = false;
    bool inBattleMusic = false;
    Sound bgmMenu{};
    Sound bgmBattle{};
    Sound sfxUiClick{};
    Sound sfxShoot{};
    Sound sfxDash{};
    Sound sfxHit{};
    Sound sfxShieldBlock{};
    Sound sfxShieldBreak{};
    Sound sfxExplosion{};
    Sound sfxBossExplosion{};
    Sound sfxPickup{};
    Sound sfxUltimate{};
    Sound sfxAlert{};
    Sound sfxChronoTick{};
    Sound sfxChronoTock{};
    Sound sfxShockwave{};
    Sound sfxLaserLoop{};
};

static Sound BuildToneSound(float durationSec, float startFreq, float endFreq,
    int waveType, float noiseMix, float volume) {
    const int sampleRate = 44100;
    int frameCount = static_cast<int>(durationSec * sampleRate);
    if (frameCount < 1) frameCount = 1;

    int16_t* samples = static_cast<int16_t*>(MemAlloc(frameCount * sizeof(int16_t)));
    float phase = 0.0f;
    uint32_t rng = 0x12345678u;

    for (int i = 0; i < frameCount; ++i) {
        float t = static_cast<float>(i) / static_cast<float>(frameCount);
        float freq = startFreq + (endFreq - startFreq) * t;
        phase += freq / static_cast<float>(sampleRate);
        if (phase >= 1.0f) phase -= 1.0f;

        float osc = 0.0f;
        if (waveType == 0) {
            osc = std::sin(2.0f * PI * phase);
        }
        else if (waveType == 1) {
            osc = (phase < 0.5f) ? 1.0f : -1.0f;
        }
        else {
            osc = 1.0f - 4.0f * std::fabs(phase - 0.5f);
        }

        rng = rng * 1664525u + 1013904223u;
        float noise = (static_cast<float>((rng >> 16) & 0xFFFF) / 32767.5f) - 1.0f;
        float signal = osc * (1.0f - noiseMix) + noise * noiseMix;

        float attack = (t < 0.04f) ? (t / 0.04f) : 1.0f;
        float decay = std::exp(-3.8f * t);
        float amp = signal * attack * decay * volume;

        if (amp > 1.0f) amp = 1.0f;
        if (amp < -1.0f) amp = -1.0f;
        samples[i] = static_cast<int16_t>(amp * 32000.0f);
    }

    Wave w{};
    w.frameCount = static_cast<unsigned int>(frameCount);
    w.sampleRate = sampleRate;
    w.sampleSize = 16;
    w.channels = 1;
    w.data = samples;

    Sound snd = LoadSoundFromWave(w);
    UnloadWave(w);
    return snd;
}

// 大招 1（Chrono Aegis）專用：量子計時器（極簡科幻電子拍）
static Sound BuildClockTickSound(float baseFreq, float volume) {
    const int sampleRate = 44100;
    const float durationSec = 0.075f;
    int frameCount = static_cast<int>(durationSec * sampleRate);
    int16_t* samples = static_cast<int16_t*>(MemAlloc(frameCount * sizeof(int16_t)));

    for (int i = 0; i < frameCount; ++i) {
        float t = static_cast<float>(i) / static_cast<float>(sampleRate);
        float twoPi = 2.0f * PI;

        float attack = (t < 0.002f) ? (t / 0.002f) : 1.0f;
        float mainEnv = std::exp(-52.0f * t);
        float overtoneEnv = std::exp(-110.0f * t);

        float fm = 0.35f * std::sin(twoPi * baseFreq * 2.0f * t) * overtoneEnv;
        float core = std::sin(twoPi * baseFreq * t + fm) * mainEnv;
        float ping = std::sin(twoPi * baseFreq * 2.0f * t) * overtoneEnv * 0.25f;

        float amp = (core * 0.85f + ping) * attack * volume;
        if (amp > 1.0f) amp = 1.0f;
        if (amp < -1.0f) amp = -1.0f;
        samples[i] = static_cast<int16_t>(amp * 32000.0f);
    }

    Wave w{};
    w.frameCount = static_cast<unsigned int>(frameCount);
    w.sampleRate = sampleRate;
    w.sampleSize = 16;
    w.channels = 1;
    w.data = samples;

    Sound snd = LoadSoundFromWave(w);
    UnloadWave(w);
    return snd;
}

// 大招 2（Nova Pulse）與 Boss 二階衝擊波專用：深沉擴散震波音效
static Sound BuildShockwaveSound(float volume) {
    const int sampleRate = 44100;
    const float durationSec = 0.90f;
    int frameCount = static_cast<int>(durationSec * sampleRate);
    int16_t* samples = static_cast<int16_t*>(MemAlloc(frameCount * sizeof(int16_t)));

    double subPhase = 0.0;
    double midPhase = 0.0;
    double lpNoise = 0.0;
    uint32_t rng = 0x7F4A7C15u;
    const double twoPi = 2.0 * static_cast<double>(PI);

    for (int i = 0; i < frameCount; ++i) {
        double t = static_cast<double>(i) / static_cast<double>(sampleRate);
        double normT = t / static_cast<double>(durationSec);

        // 1. 深沉低頻震波下潛（190Hz -> 30Hz）
        double subFreq = 30.0 + 160.0 * std::exp(-5.2 * t);
        subPhase += subFreq / static_cast<double>(sampleRate);
        double subEnv = (t < 0.012 ? t / 0.012 : 1.0) * std::exp(-2.8 * t);
        double subWave = (std::sin(twoPi * subPhase) * 0.78 + std::sin(twoPi * subPhase * 2.0) * 0.22) * subEnv;

        // 2. 共振能量波掃頻（帶微幅顫動）
        double midFreq = 75.0 + 460.0 * std::exp(-6.5 * t);
        midPhase += midFreq / static_cast<double>(sampleRate);
        double wobble = 0.72 + 0.28 * std::sin(twoPi * 22.0 * t);
        double midEnv = (t < 0.010 ? t / 0.010 : 1.0) * std::exp(-3.9 * t);
        double midWave = std::sin(twoPi * midPhase) * wobble * midEnv;

        // 3. 低通氣流衝擊雜訊
        rng = rng * 1664525u + 1013904223u;
        double rawNoise = (static_cast<double>((rng >> 16) & 0xFFFF) / 32767.5) - 1.0;
        lpNoise = lpNoise * 0.86 + rawNoise * 0.14;
        double whooshEnv = (t < 0.04 ? t / 0.04 : 1.0) * std::exp(-3.1 * t);
        double whoosh = lpNoise * whooshEnv * 1.4;

        double amp = (subWave * 0.60 + midWave * 0.25 + whoosh * 0.35) * volume;
        if (normT > 0.88) {
            amp *= (1.0 - normT) / 0.12;
        }
        if (amp > 1.0) amp = 1.0;
        if (amp < -1.0) amp = -1.0;
        samples[i] = static_cast<int16_t>(amp * 32000.0);
    }

    Wave w{};
    w.frameCount = static_cast<unsigned int>(frameCount);
    w.sampleRate = sampleRate;
    w.sampleSize = 16;
    w.channels = 1;
    w.data = samples;

    Sound snd = LoadSoundFromWave(w);
    UnloadWave(w);
    return snd;
}

// 大招 4（Hyper Laser）專用：持續高壓電漿滋滋聲（無縫循環）
static Sound BuildLaserSizzleSound(float volume) {
    const int sampleRate = 44100;
    const double durationSec = 0.60;
    int frameCount = static_cast<int>(sampleRate * durationSec);
    int16_t* samples = static_cast<int16_t*>(MemAlloc(frameCount * sizeof(int16_t)));

    double prevNoise = 0.0;
    uint32_t rng = 0xA5A5C3C3u;
    const double twoPi = 2.0 * static_cast<double>(PI);

    for (int i = 0; i < frameCount; ++i) {
        double t = static_cast<double>(i) / static_cast<double>(sampleRate);

        // 1. 高通電流滋滋雜訊（含高頻微脈衝調變）
        rng = rng * 1664525u + 1013904223u;
        double rawNoise = (static_cast<double>((rng >> 16) & 0xFFFF) / 32767.5) - 1.0;
        double hpNoise = (rawNoise - prevNoise) * 0.5;
        prevNoise = rawNoise;

        double crackleMod = 0.62 + 0.38 * std::sin(twoPi * 65.0 * t) * std::sin(twoPi * 15.0 * t);
        double sizzle = hpNoise * crackleMod;

        // 2. 電漿電流嗡鳴（110Hz / 220Hz / 330Hz）
        double p110 = std::fmod(110.0 * t, 1.0);
        double sawBuzz = (2.0 * p110 - 1.0) * 0.45
            + std::sin(twoPi * 220.0 * t) * 0.35
            + std::sin(twoPi * 330.0 * t) * 0.20;

        // 3. 光束高頻嘶鳴
        double beamWhine = std::sin(twoPi * 880.0 * t + 1.8 * std::sin(twoPi * 30.0 * t)) * 0.14;

        double amp = (sizzle * 0.58 + sawBuzz * 0.30 + beamWhine) * volume;

        if (t < 0.008) amp *= (t / 0.008);
        else if (t > durationSec - 0.008) amp *= ((durationSec - t) / 0.008);

        if (amp > 1.0) amp = 1.0;
        if (amp < -1.0) amp = -1.0;
        samples[i] = static_cast<int16_t>(amp * 32000.0);
    }

    Wave w{};
    w.frameCount = static_cast<unsigned int>(frameCount);
    w.sampleRate = sampleRate;
    w.sampleSize = 16;
    w.channels = 1;
    w.data = samples;

    Sound snd = LoadSoundFromWave(w);
    UnloadWave(w);
    return snd;
}

// 主選單專用：8 秒平靜深空環境配樂
static Sound BuildAmbientSpaceBGM() {
    const int sampleRate = 44100;
    const int durationSec = 8;
    const int frameCount = sampleRate * durationSec;
    int16_t* samples = static_cast<int16_t*>(MemAlloc(frameCount * sizeof(int16_t)));

    for (int i = 0; i < frameCount; ++i) {
        double t = static_cast<double>(i) / static_cast<double>(sampleRate);
        double twoPi = 2.0 * static_cast<double>(PI);

        double padLow = 0.34 * std::sin(twoPi * 110.0 * t)
            + 0.20 * std::sin(twoPi * 165.0 * t);

        double lfo1 = 0.55 + 0.45 * std::sin(twoPi * 0.25 * t);
        double lfo2 = 0.50 + 0.50 * std::sin(twoPi * 0.50 * t + 1.1);
        double padMid = lfo1 * (0.18 * std::sin(twoPi * 220.0 * t)
            + 0.12 * std::sin(twoPi * 261.25 * t))
            + lfo2 * (0.10 * std::sin(twoPi * 330.0 * t));

        double pulseEnv = 0.5 + 0.5 * std::sin(twoPi * 2.0 * t - 1.5707963);
        pulseEnv = pulseEnv * pulseEnv;
        double bassPulse = 0.16 * pulseEnv * std::sin(twoPi * 55.0 * t);

        double mixed = (padLow + padMid + bassPulse) * 0.42;
        if (mixed > 1.0) mixed = 1.0;
        if (mixed < -1.0) mixed = -1.0;
        samples[i] = static_cast<int16_t>(mixed * 32000.0);
    }

    Wave w{};
    w.frameCount = static_cast<unsigned int>(frameCount);
    w.sampleRate = sampleRate;
    w.sampleSize = 16;
    w.channels = 1;
    w.data = samples;

    Sound snd = LoadSoundFromWave(w);
    UnloadWave(w);
    return snd;
}

// 戰鬥專用：12.8 秒（150 BPM、8 小節）深空高速合成戰鬥配樂
static Sound BuildBattleBGM() {
    const int sampleRate = 44100;
    const double totalDur = 12.8;
    const int frameCount = static_cast<int>(sampleRate * totalDur);
    int16_t* samples = static_cast<int16_t*>(MemAlloc(frameCount * sizeof(int16_t)));

    const double bassRoots[8] = { 55.00, 55.00, 43.65, 49.00, 55.00, 43.65, 73.42, 41.20 };
    const double arpChords[8][4] = {
        { 220.00, 261.63, 329.63, 440.00 },
        { 220.00, 261.63, 329.63, 392.00 },
        { 174.61, 220.00, 261.63, 349.23 },
        { 196.00, 246.94, 293.66, 392.00 },
        { 220.00, 261.63, 329.63, 440.00 },
        { 174.61, 220.00, 261.63, 329.63 },
        { 146.83, 174.61, 220.00, 293.66 },
        { 164.81, 207.65, 246.94, 329.63 }
    };
    const int arpPattern[16] = { 0, 1, 2, 3, 2, 1, 3, 2, 0, 2, 3, 1, 2, 3, 2, 1 };

    const double leadNotes[8][4] = {
        { 440.00, 523.25, 659.25, 587.33 },
        { 523.25, 493.88, 440.00, 392.00 },
        { 349.23, 440.00, 523.25, 440.00 },
        { 392.00, 493.88, 587.33, 493.88 },
        { 440.00, 659.25, 587.33, 523.25 },
        { 523.25, 440.00, 349.23, 440.00 },
        { 587.33, 523.25, 440.00, 349.23 },
        { 329.63, 415.30, 493.88, 659.25 }
    };

    const double twoPi = 2.0 * static_cast<double>(PI);
    double bassPhase = 0.0;
    double arpPhase = 0.0;
    double leadPhase = 0.0;
    double padPhase1 = 0.0;
    double padPhase2 = 0.0;
    double kickPhase = 0.0;
    uint32_t rng = 0x51A7BEEFu;
    int prevBeat = -1;

    for (int i = 0; i < frameCount; ++i) {
        double t = static_cast<double>(i) / static_cast<double>(sampleRate);
        int bar = static_cast<int>(t / 1.6);
        if (bar > 7) bar = 7;

        double beatF = t / 0.4;
        int beat = static_cast<int>(beatF);
        int beatInBar = beat % 4;
        double beatPos = (beatF - static_cast<double>(beat)) * 0.4;

        double stepF = t / 0.1;
        int step = static_cast<int>(stepF);
        int stepInBar = step % 16;
        double stepPos = (stepF - static_cast<double>(step)) * 0.1;

        if (beat != prevBeat) {
            kickPhase = 0.0;
            prevBeat = beat;
        }

        double kickFreq = 44.0 + 105.0 * std::exp(-38.0 * beatPos);
        kickPhase += kickFreq / static_cast<double>(sampleRate);
        double kickEnv = std::exp(-13.5 * beatPos);
        double kick = std::sin(twoPi * kickPhase) * kickEnv * 0.42;

        rng = rng * 1664525u + 1013904223u;
        double noise = (static_cast<double>((rng >> 16) & 0xFFFF) / 32767.5) - 1.0;

        double snare = 0.0;
        if (beatInBar == 1 || beatInBar == 3) {
            double snareEnv = std::exp(-22.0 * beatPos);
            double snareBody = std::sin(twoPi * 185.0 * beatPos) * std::exp(-30.0 * beatPos);
            snare = (noise * 0.24 * snareEnv) + (snareBody * 0.16);
        }

        double hatAccent = (stepInBar % 4 == 2) ? 0.11 : ((stepInBar % 2 == 1) ? 0.055 : 0.025);
        double hat = noise * hatAccent * std::exp(-58.0 * stepPos);

        double bassFreq = bassRoots[bar] * ((stepInBar % 4 == 2 || stepInBar % 4 == 3) ? 2.0 : 1.0);
        bassPhase += bassFreq / static_cast<double>(sampleRate);
        if (bassPhase >= 1.0) bassPhase -= 1.0;
        double bassWave = 0.62 * std::sin(twoPi * bassPhase)
            + 0.28 * std::sin(twoPi * 2.0 * bassPhase)
            + 0.14 * std::sin(twoPi * 3.0 * bassPhase);
        double bassEnv = (stepPos < 0.006 ? stepPos / 0.006 : 1.0) * std::exp(-15.0 * stepPos);
        double bass = bassWave * bassEnv * 0.30;

        double arpFreq = arpChords[bar][arpPattern[stepInBar]];
        arpPhase += arpFreq / static_cast<double>(sampleRate);
        if (arpPhase >= 1.0) arpPhase -= 1.0;
        double arpTri = 1.0 - 4.0 * std::fabs(arpPhase - 0.5);
        double arpWave = 0.65 * arpTri + 0.35 * std::sin(twoPi * arpPhase);
        double arpEnv = (stepPos < 0.005 ? stepPos / 0.005 : 1.0) * std::exp(-18.0 * stepPos);
        double arp = arpWave * arpEnv * 0.16;

        double lead = 0.0;
        if (bar >= 4) {
            double leadFreq = leadNotes[bar][beatInBar];
            leadPhase += leadFreq / static_cast<double>(sampleRate);
            if (leadPhase >= 1.0) leadPhase -= 1.0;
            double leadWave = 0.55 * std::sin(twoPi * leadPhase)
                + 0.25 * (1.0 - 4.0 * std::fabs(leadPhase - 0.5))
                + 0.15 * std::sin(twoPi * 2.0 * leadPhase);
            double leadEnv = (beatPos < 0.015 ? beatPos / 0.015 : 1.0) * std::exp(-4.2 * beatPos);
            lead = leadWave * leadEnv * 0.16;
        }

        padPhase1 += arpChords[bar][0] * 0.5 / static_cast<double>(sampleRate);
        padPhase2 += arpChords[bar][2] * 0.5 / static_cast<double>(sampleRate);
        if (padPhase1 >= 1.0) padPhase1 -= 1.0;
        if (padPhase2 >= 1.0) padPhase2 -= 1.0;
        double pad = (std::sin(twoPi * padPhase1) + 0.7 * std::sin(twoPi * padPhase2)) * 0.065;

        double mixed = (kick + snare + hat + bass + arp + lead + pad) * 0.72;

        if (t < 0.012) mixed *= (t / 0.012);
        else if (t > totalDur - 0.012) mixed *= ((totalDur - t) / 0.012);

        if (mixed > 1.0) mixed = 1.0;
        if (mixed < -1.0) mixed = -1.0;
        samples[i] = static_cast<int16_t>(mixed * 32000.0);
    }

    Wave w{};
    w.frameCount = static_cast<unsigned int>(frameCount);
    w.sampleRate = sampleRate;
    w.sampleSize = 16;
    w.channels = 1;
    w.data = samples;

    Sound snd = LoadSoundFromWave(w);
    UnloadWave(w);
    return snd;
}

static void ApplyAudioVolumes(const SynthAudio& audio, const GameSettings& settings) {
    if (!audio.ready) return;

    SetMasterVolume(settings.muted ? 0.0f : settings.masterVolume);
    SetSoundVolume(audio.bgmMenu, settings.musicVolume * 0.65f);
    SetSoundVolume(audio.bgmBattle, settings.musicVolume * 0.55f);

    float sv = settings.sfxVolume;
    SetSoundVolume(audio.sfxUiClick, sv);
    SetSoundVolume(audio.sfxShoot, sv);
    SetSoundVolume(audio.sfxDash, sv);
    SetSoundVolume(audio.sfxHit, sv);
    SetSoundVolume(audio.sfxShieldBlock, sv);
    SetSoundVolume(audio.sfxShieldBreak, sv);
    SetSoundVolume(audio.sfxExplosion, sv);
    SetSoundVolume(audio.sfxBossExplosion, sv);
    SetSoundVolume(audio.sfxPickup, sv);
    SetSoundVolume(audio.sfxUltimate, sv);
    SetSoundVolume(audio.sfxAlert, sv);
    SetSoundVolume(audio.sfxChronoTick, sv);
    SetSoundVolume(audio.sfxChronoTock, sv);
    SetSoundVolume(audio.sfxShockwave, sv);
    SetSoundVolume(audio.sfxLaserLoop, sv);
}

static void UpdateMusicTrack(SynthAudio& audio, bool wantBattleTrack) {
    if (!audio.ready) return;

    if (wantBattleTrack != audio.inBattleMusic) {
        audio.inBattleMusic = wantBattleTrack;
        if (wantBattleTrack) {
            StopSound(audio.bgmMenu);
            PlaySound(audio.bgmBattle);
        }
        else {
            StopSound(audio.bgmBattle);
            PlaySound(audio.bgmMenu);
        }
        return;
    }

    if (audio.inBattleMusic) {
        if (!IsSoundPlaying(audio.bgmBattle)) PlaySound(audio.bgmBattle);
    }
    else {
        if (!IsSoundPlaying(audio.bgmMenu)) PlaySound(audio.bgmMenu);
    }
}

static void InitSynthAudio(SynthAudio& audio, const GameSettings& settings) {
    InitAudioDevice();
    if (!IsAudioDeviceReady()) {
        audio.ready = false;
        return;
    }

    audio.ready = true;
    audio.inBattleMusic = false;
    audio.bgmMenu = BuildAmbientSpaceBGM();
    audio.bgmBattle = BuildBattleBGM();
    audio.sfxUiClick = BuildToneSound(0.055f, 760.0f, 1120.0f, 2, 0.00f, 0.22f);
    audio.sfxShoot = BuildToneSound(0.055f, 880.0f, 340.0f, 2, 0.04f, 0.14f);
    audio.sfxDash = BuildToneSound(0.15f, 600.0f, 180.0f, 0, 0.40f, 0.25f);
    audio.sfxHit = BuildToneSound(0.040f, 400.0f, 210.0f, 2, 0.20f, 0.14f);
    audio.sfxShieldBlock = BuildToneSound(0.085f, 1200.0f, 920.0f, 0, 0.05f, 0.22f);
    audio.sfxShieldBreak = BuildToneSound(0.30f, 760.0f, 110.0f, 1, 0.50f, 0.34f);
    audio.sfxExplosion = BuildToneSound(0.26f, 230.0f, 55.0f, 1, 0.70f, 0.30f);
    audio.sfxBossExplosion = BuildToneSound(0.75f, 185.0f, 35.0f, 1, 0.75f, 0.42f);
    audio.sfxPickup = BuildToneSound(0.17f, 520.0f, 1080.0f, 2, 0.00f, 0.24f);
    audio.sfxUltimate = BuildToneSound(0.36f, 260.0f, 880.0f, 2, 0.14f, 0.32f);
    audio.sfxAlert = BuildToneSound(0.40f, 440.0f, 660.0f, 1, 0.10f, 0.28f);
    audio.sfxChronoTick = BuildClockTickSound(1046.5f, 0.38f);
    audio.sfxChronoTock = BuildClockTickSound(784.0f, 0.34f);
    audio.sfxShockwave = BuildShockwaveSound(0.55f);
    audio.sfxLaserLoop = BuildLaserSizzleSound(0.28f);

    ApplyAudioVolumes(audio, settings);
    PlaySound(audio.bgmMenu);
}

static void PlaySfx(const SynthAudio& audio, const GameSettings& settings, Sound snd) {
    if (audio.ready && !settings.muted && settings.masterVolume > 0.001f && settings.sfxVolume > 0.001f) {
        PlaySound(snd);
    }
}

static void UnloadSynthAudio(SynthAudio& audio) {
    if (!audio.ready) return;
    UnloadSound(audio.bgmMenu);
    UnloadSound(audio.bgmBattle);
    UnloadSound(audio.sfxUiClick);
    UnloadSound(audio.sfxShoot);
    UnloadSound(audio.sfxDash);
    UnloadSound(audio.sfxHit);
    UnloadSound(audio.sfxShieldBlock);
    UnloadSound(audio.sfxShieldBreak);
    UnloadSound(audio.sfxExplosion);
    UnloadSound(audio.sfxBossExplosion);
    UnloadSound(audio.sfxPickup);
    UnloadSound(audio.sfxUltimate);
    UnloadSound(audio.sfxAlert);
    UnloadSound(audio.sfxChronoTick);
    UnloadSound(audio.sfxChronoTock);
    UnloadSound(audio.sfxShockwave);
    UnloadSound(audio.sfxLaserLoop);
    CloseAudioDevice();
    audio.ready = false;
}

// ============================================================
// 2. 粒子系統與微幅螢幕震動
// ============================================================
struct Particle {
    Vector2 pos{};
    Vector2 vel{};
    float radius = 2.0f;
    float life = 0.0f;
    float maxLife = 1.0f;
    Color color = WHITE;
};

struct ScreenShake {
    float timer = 0.0f;
    float duration = 0.0f;
    float intensity = 0.0f;
};

static void TriggerShake(ScreenShake& shake, float intensity, float duration) {
    if (intensity >= shake.intensity || shake.timer <= 0.0f) {
        shake.intensity = intensity;
        shake.duration = duration;
        shake.timer = duration;
    }
}

static Vector2 UpdateAndGetShakeOffset(ScreenShake& shake, float dt) {
    if (shake.timer <= 0.0f) return { 0.0f, 0.0f };
    shake.timer -= dt;
    if (shake.timer <= 0.0f) {
        shake.timer = 0.0f;
        shake.intensity = 0.0f;
        return { 0.0f, 0.0f };
    }
    float ratio = shake.timer / shake.duration;
    float mag = shake.intensity * ratio;
    float ox = (static_cast<float>(GetRandomValue(-100, 100)) / 100.0f) * mag;
    float oy = (static_cast<float>(GetRandomValue(-100, 100)) / 100.0f) * mag;
    return { ox, oy };
}

static void SpawnParticles(std::vector<Particle>& particles, Vector2 pos, int count,
    float minSpeed, float maxSpeed, float minSize, float maxSize,
    float minLife, float maxLife, Color color) {
    for (int i = 0; i < count; ++i) {
        float angle = static_cast<float>(GetRandomValue(0, 3599)) * 0.1f * DEG2RAD;
        float speed = minSpeed + (static_cast<float>(GetRandomValue(0, 1000)) / 1000.0f) * (maxSpeed - minSpeed);
        float size = minSize + (static_cast<float>(GetRandomValue(0, 1000)) / 1000.0f) * (maxSize - minSize);
        float life = minLife + (static_cast<float>(GetRandomValue(0, 1000)) / 1000.0f) * (maxLife - minLife);

        Particle p{};
        p.pos = pos;
        p.vel = { std::cos(angle) * speed, std::sin(angle) * speed };
        p.radius = size;
        p.life = life;
        p.maxLife = life;
        p.color = color;
        particles.push_back(p);
    }
}

static void SpawnEnemyDeathParticles(std::vector<Particle>& particles, ScreenShake& shake, const Enemy& e) {
    Color boomCol = (e.type == EnemyType::CHASER) ? RED
        : ((e.type == EnemyType::SNIPER) ? MAGENTA : ORANGE);
    SpawnParticles(particles, e.pos, 22, 80.0f, 310.0f, 3.0f, 6.2f, 0.28f, 0.58f, boomCol);
    SpawnParticles(particles, e.pos, 8, 50.0f, 170.0f, 2.0f, 4.0f, 0.18f, 0.38f, GOLD);
    TriggerShake(shake, 3.8f, 0.14f);
}

static void UpdateParticles(std::vector<Particle>& particles, float dt) {
    if (dt <= 0.0f) return;
    for (auto& p : particles) {
        p.life -= dt;
        p.pos.x += p.vel.x * dt;
        p.pos.y += p.vel.y * dt;
        float damp = std::exp(-4.5f * dt);
        p.vel.x *= damp;
        p.vel.y *= damp;
    }
    particles.erase(
        std::remove_if(particles.begin(), particles.end(),
            [](const Particle& p) { return p.life <= 0.0f; }),
        particles.end()
    );
}

static void DrawParticles(const std::vector<Particle>& particles) {
    for (const auto& p : particles) {
        if (p.life <= 0.0f) continue;
        float ratio = p.life / p.maxLife;
        float r = p.radius * (0.35f + 0.65f * ratio);
        DrawCircleV(p.pos, r, Fade(p.color, ratio));
    }
}

static void ClearFrozenVisualEffects(UltimateSystem& ult, Player& player) {
    ult.wheelOpen = false;
    ult.wheelHoverIndex = -1;
    ult.chronoTimer = 0.0f;
    ult.novaActive = false;
    ult.novaFlashTimer = 0.0f;
    ult.restoreTimer = 0.0f;
    ult.restoreVisualTimer = 0.0f;
    ult.laserTimer = 0.0f;
    ult.laserTickTimer = 0.0f;
    player.ultInvulnTimer = 0.0f;
    player.shieldBreakWaveTimer = 0.0f;
    player.ghosts.clear();
}

// ============================================================
// 3. 深空視差星空背景
// ============================================================
struct Star {
    Vector2 pos{};
    float speed = 0.0f;
    float radius = 1.0f;
    float twinklePhase = 0.0f;
    float twinkleSpeed = 1.0f;
    int layer = 0;
    Color color = WHITE;
};

struct NebulaCloud {
    Vector2 pos{};
    float radius = 200.0f;
    float speedY = 5.0f;
    Color normalColor = WHITE;
    Color phase2Color = WHITE;
};

struct SpaceBackground {
    std::vector<Star> stars;
    std::vector<NebulaCloud> nebulae;
    float phase2Blend = 0.0f;
};

static void InitSpaceBackground(SpaceBackground& bg) {
    bg.stars.clear();
    bg.nebulae.clear();
    bg.phase2Blend = 0.0f;

    const Color starPalette[4] = {
        Color{ 225, 238, 255, 255 },
        Color{ 170, 215, 255, 255 },
        Color{ 255, 240, 215, 255 },
        Color{ 210, 190, 255, 255 }
    };

    const int counts[3] = { 75, 45, 24 };
    for (int layer = 0; layer < 3; ++layer) {
        for (int i = 0; i < counts[layer]; ++i) {
            Star s{};
            s.pos = {
                static_cast<float>(GetRandomValue(0, SCREEN_WIDTH)),
                static_cast<float>(GetRandomValue(0, SCREEN_HEIGHT))
            };
            s.layer = layer;
            if (layer == 0) {
                s.speed = static_cast<float>(GetRandomValue(12, 24));
                s.radius = 1.0f;
            }
            else if (layer == 1) {
                s.speed = static_cast<float>(GetRandomValue(34, 58));
                s.radius = 1.5f;
            }
            else {
                s.speed = static_cast<float>(GetRandomValue(78, 125));
                s.radius = 2.1f;
            }
            s.twinklePhase = static_cast<float>(GetRandomValue(0, 628)) / 100.0f;
            s.twinkleSpeed = static_cast<float>(GetRandomValue(18, 45)) / 10.0f;
            s.color = starPalette[GetRandomValue(0, 3)];
            bg.stars.push_back(s);
        }
    }

    bg.nebulae.push_back({ { 230.0f, 190.0f }, 280.0f, 5.5f,
                           Color{ 65, 35, 130, 52 }, Color{ 130, 25, 55, 62 } });
    bg.nebulae.push_back({ { 1030.0f, 260.0f }, 310.0f, 4.5f,
                           Color{ 22, 75, 128, 46 }, Color{ 115, 28, 65, 55 } });
    bg.nebulae.push_back({ { 640.0f, 520.0f }, 340.0f, 3.8f,
                           Color{ 48, 30, 105, 40 }, Color{ 95, 20, 48, 52 } });
    bg.nebulae.push_back({ { 320.0f, 640.0f }, 240.0f, 6.2f,
                           Color{ 25, 88, 118, 36 }, Color{ 110, 32, 42, 46 } });
}

static Color LerpColorRGBA(Color a, Color b, float t) {
    return Color{
        static_cast<unsigned char>(a.r + (b.r - a.r) * t),
        static_cast<unsigned char>(a.g + (b.g - a.g) * t),
        static_cast<unsigned char>(a.b + (b.b - a.b) * t),
        static_cast<unsigned char>(a.a + (b.a - a.a) * t)
    };
}

static void UpdateSpaceBackground(SpaceBackground& bg, float dt, bool bossPhase2) {
    float targetBlend = bossPhase2 ? 1.0f : 0.0f;
    bg.phase2Blend += (targetBlend - bg.phase2Blend) * (2.5f * dt);
    if (bg.phase2Blend < 0.0f) bg.phase2Blend = 0.0f;
    if (bg.phase2Blend > 1.0f) bg.phase2Blend = 1.0f;

    float speedBoost = 1.0f + bg.phase2Blend * 0.55f;

    for (auto& n : bg.nebulae) {
        n.pos.y += n.speedY * speedBoost * dt;
        if (n.pos.y - n.radius > SCREEN_HEIGHT) {
            n.pos.y = -n.radius;
            n.pos.x = static_cast<float>(GetRandomValue(120, SCREEN_WIDTH - 120));
        }
    }

    for (auto& s : bg.stars) {
        s.pos.y += s.speed * speedBoost * dt;
        s.twinklePhase += s.twinkleSpeed * dt;
        if (s.pos.y > SCREEN_HEIGHT + 12.0f) {
            s.pos.y = -12.0f;
            s.pos.x = static_cast<float>(GetRandomValue(0, SCREEN_WIDTH));
        }
    }
}

static void DrawSpaceBackground(const SpaceBackground& bg) {
    Color topCol = LerpColorRGBA(Color{ 6, 9, 22, 255 }, Color{ 22, 6, 18, 255 }, bg.phase2Blend);
    Color botCol = LerpColorRGBA(Color{ 12, 18, 38, 255 }, Color{ 16, 10, 26, 255 }, bg.phase2Blend);
    DrawRectangleGradientV(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, topCol, botCol);

    for (const auto& n : bg.nebulae) {
        Color c = LerpColorRGBA(n.normalColor, n.phase2Color, bg.phase2Blend);
        DrawCircleGradient(n.pos, n.radius, c, Color{ c.r, c.g, c.b, 0 });
    }

    for (const auto& s : bg.stars) {
        float twinkle = 0.55f + 0.45f * std::sin(s.twinklePhase);
        float baseAlpha = (s.layer == 0) ? 0.38f : ((s.layer == 1) ? 0.68f : 0.92f);
        Color col = Fade(s.color, baseAlpha * twinkle);

        if (s.layer == 2) {
            float trail = 4.0f + bg.phase2Blend * 5.0f;
            DrawLineEx({ s.pos.x, s.pos.y - trail }, s.pos, 1.4f, Fade(s.color, 0.35f * twinkle));
        }
        DrawCircleV(s.pos, s.radius, col);
    }
}

// ============================================================
// 4. 科技感 UI 元件（面板、按鈕、滑桿、捲軸、說明卡片與綁定工具）
// ============================================================
static void DrawTechPanel(int x, int y, int w, int h, Color fill, Color border) {
    DrawRectangle(x, y, w, h, fill);
    DrawRectangleLinesEx({ static_cast<float>(x), static_cast<float>(y),
                           static_cast<float>(w), static_cast<float>(h) }, 1.5f, Fade(border, 0.55f));
    const float cLen = 14.0f;
    float fx = static_cast<float>(x);
    float fy = static_cast<float>(y);
    float fw = static_cast<float>(w);
    float fh = static_cast<float>(h);
    DrawLineEx({ fx, fy }, { fx + cLen, fy }, 3.0f, border);
    DrawLineEx({ fx, fy }, { fx, fy + cLen }, 3.0f, border);
    DrawLineEx({ fx + fw - cLen, fy }, { fx + fw, fy }, 3.0f, border);
    DrawLineEx({ fx + fw, fy }, { fx + fw, fy + cLen }, 3.0f, border);
    DrawLineEx({ fx, fy + fh - cLen }, { fx, fy + fh }, 3.0f, border);
    DrawLineEx({ fx, fy + fh }, { fx + cLen, fy + fh }, 3.0f, border);
    DrawLineEx({ fx + fw - cLen, fy + fh }, { fx + fw, fy + fh }, 3.0f, border);
    DrawLineEx({ fx + fw, fy + fh - cLen }, { fx + fw, fy + fh }, 3.0f, border);
}

static bool DrawTechButton(Rectangle rect, const char* label, int fontSize,
    Color accent, bool highlighted = false, bool canInteract = true) {
    Vector2 m = GetMousePosition();
    bool hovered = canInteract && CheckCollisionPointRec(m, rect);
    bool clicked = hovered && IsMouseButtonPressed(MOUSE_BUTTON_LEFT);

    Color fill = highlighted
        ? Fade(accent, hovered ? 0.42f : 0.30f)
        : (hovered ? Fade(accent, 0.28f) : Fade(Color{ 14, 20, 38, 255 }, 0.88f));
    Color border = (hovered || highlighted) ? WHITE : accent;

    DrawRectangleRec(rect, fill);
    DrawRectangleLinesEx(rect, (hovered || highlighted) ? 2.4f : 1.5f, border);

    DrawRectangle(static_cast<int>(rect.x), static_cast<int>(rect.y),
        4, static_cast<int>(rect.height), (hovered || highlighted) ? accent : Fade(accent, 0.6f));

    int tw = MeasureGameText(label, fontSize);
    int tx = static_cast<int>(rect.x + (rect.width - tw) * 0.5f);
    int ty = static_cast<int>(rect.y + (rect.height - fontSize) * 0.5f);
    DrawGameText(label, tx, ty, fontSize, (hovered || highlighted) ? WHITE : Color{ 220, 232, 248, 255 });

    return clicked;
}

static bool DrawVolumeSlider(int sliderId, int& activeSlider, const char* label,
    float x, float y, float width, float& value, Color fillCol) {
    DrawGameText(label, static_cast<int>(x), static_cast<int>(y - 24), 17, WHITE);
    const char* pct = TextFormat("%d%%", static_cast<int>(std::round(value * 100.0f)));
    int pctW = MeasureGameText(pct, 17);
    DrawGameText(pct, static_cast<int>(x + width - pctW), static_cast<int>(y - 24), 17, fillCol);

    Rectangle track = { x, y, width, 16.0f };
    Rectangle hitBox = { x - 8.0f, y - 10.0f, width + 16.0f, 36.0f };
    Vector2 m = GetMousePosition();

    bool changed = false;
    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && CheckCollisionPointRec(m, hitBox)) {
        activeSlider = sliderId;
    }
    if (activeSlider == sliderId) {
        if (IsMouseButtonDown(MOUSE_BUTTON_LEFT)) {
            float v = (m.x - x) / width;
            if (v < 0.0f) v = 0.0f;
            if (v > 1.0f) v = 1.0f;
            if (std::fabs(v - value) > 0.001f) {
                value = v;
                changed = true;
            }
        }
        else {
            activeSlider = -1;
        }
    }

    DrawRectangleRec(track, Color{ 28, 36, 56, 255 });
    DrawRectangle(static_cast<int>(x), static_cast<int>(y),
        static_cast<int>(width * value), 16, fillCol);
    DrawRectangleLinesEx(track, 1.5f, Fade(WHITE, 0.7f));

    float knobX = x + width * value;
    float knobY = y + 8.0f;
    DrawCircleV({ knobX, knobY }, (activeSlider == sliderId) ? 11.0f : 9.0f, WHITE);
    DrawCircleLines(static_cast<int>(knobX), static_cast<int>(knobY),
        (activeSlider == sliderId) ? 11.0f : 9.0f, fillCol);

    return changed;
}

static void DrawVerticalScrollbar(int scrollbarId, int& activeSlider, Rectangle track,
    float contentHeight, float& scrollY, Color accent, bool canInteract) {
    float maxScroll = contentHeight - track.height;
    if (maxScroll <= 0.0f) {
        scrollY = 0.0f;
        return;
    }

    float thumbH = track.height * (track.height / contentHeight);
    if (thumbH < 36.0f) thumbH = 36.0f;
    if (thumbH > track.height) thumbH = track.height;

    Vector2 m = GetMousePosition();
    Rectangle hitRect = { track.x - 6.0f, track.y, track.width + 12.0f, track.height };

    if (canInteract && IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && CheckCollisionPointRec(m, hitRect)) {
        activeSlider = scrollbarId;
    }
    if (activeSlider == scrollbarId) {
        if (IsMouseButtonDown(MOUSE_BUTTON_LEFT)) {
            float movable = track.height - thumbH;
            if (movable > 0.0f) {
                float ratio = (m.y - track.y - thumbH * 0.5f) / movable;
                if (ratio < 0.0f) ratio = 0.0f;
                if (ratio > 1.0f) ratio = 1.0f;
                scrollY = ratio * maxScroll;
            }
        }
        else {
            activeSlider = -1;
        }
    }

    if (scrollY < 0.0f) scrollY = 0.0f;
    if (scrollY > maxScroll) scrollY = maxScroll;

    float thumbY = track.y + (scrollY / maxScroll) * (track.height - thumbH);
    bool dragging = (activeSlider == scrollbarId);
    bool hovered = canInteract && CheckCollisionPointRec(m, hitRect);

    DrawRectangleRec(track, Color{ 20, 28, 46, 255 });
    DrawRectangleLinesEx(track, 1.0f, Fade(accent, 0.35f));
    DrawRectangleRounded({ track.x + 2.0f, thumbY + 1.0f, track.width - 4.0f, thumbH - 2.0f },
        0.5f, 6, (dragging || hovered) ? WHITE : accent);
}

static void DrawGuideSectionHeader(float x, float y, float width, const char* title, Color accent, Rectangle clip) {
    if (y + 44.0f < clip.y || y > clip.y + clip.height) return;
    DrawRectangle(static_cast<int>(x), static_cast<int>(y + 8), 5, 24, accent);
    DrawGameText(title, static_cast<int>(x + 15), static_cast<int>(y + 9), 22, accent);
    DrawLineEx({ x, y + 38.0f }, { x + width, y + 38.0f }, 1.5f, Fade(accent, 0.42f));
}

static void DrawGuideKeyCard(float x, float y, float width, float height,
    const char* keyBadge, const char* title, const char* desc,
    Color accent, Rectangle clip) {
    if (y + height < clip.y || y > clip.y + clip.height) return;

    Rectangle card = { x, y, width, height };
    DrawRectangleRec(card, Fade(Color{ 16, 24, 44, 255 }, 0.85f));
    DrawRectangleLinesEx(card, 1.2f, Fade(accent, 0.35f));
    DrawRectangle(static_cast<int>(x), static_cast<int>(y), 4, static_cast<int>(height), accent);

    Rectangle badge = { x + 16.0f, y + (height - 38.0f) * 0.5f, 178.0f, 38.0f };
    DrawRectangleRec(badge, Fade(accent, 0.16f));
    DrawRectangleLinesEx(badge, 1.5f, accent);

    int fs = 18;
    while (fs > 11 && MeasureGameText(keyBadge, fs) > static_cast<int>(badge.width) - 14) {
        --fs;
    }
    int kw = MeasureGameText(keyBadge, fs);
    DrawGameText(keyBadge,
        static_cast<int>(badge.x + (badge.width - kw) * 0.5f),
        static_cast<int>(badge.y + (badge.height - fs) * 0.5f),
        fs, WHITE);

    float textX = x + 212.0f;
    int maxTextW = static_cast<int>(width) - 226;
    int descFs = 17;
    while (descFs > 12 && MeasureGameText(desc, descFs) > maxTextW) {
        --descFs;
    }
    DrawGameText(title, static_cast<int>(textX), static_cast<int>(y + 10), 20, WHITE);
    DrawGameText(desc, static_cast<int>(textX), static_cast<int>(y + 37), descFs, Color{ 195, 210, 230, 255 });
}

static void DrawGuidePickupCard(float x, float y, float width, float height,
    int pickupKind, const char* title, const char* desc,
    Color accent, Rectangle clip) {
    if (y + height < clip.y || y > clip.y + clip.height) return;

    Rectangle card = { x, y, width, height };
    DrawRectangleRec(card, Fade(Color{ 16, 24, 44, 255 }, 0.85f));
    DrawRectangleLinesEx(card, 1.2f, Fade(accent, 0.35f));
    DrawRectangle(static_cast<int>(x), static_cast<int>(y), 4, static_cast<int>(height), accent);

    Vector2 ic = { x + 46.0f, y + height * 0.5f };
    const float r = 17.0f;
    DrawCircleV(ic, r + 6.0f, Fade(accent, 0.18f));
    if (pickupKind == 0) {
        DrawCircleV(ic, r, Color{ 16, 36, 26, 255 });
        DrawCircleLines(static_cast<int>(ic.x), static_cast<int>(ic.y), r, GREEN);
        DrawRectangle(static_cast<int>(ic.x - 4), static_cast<int>(ic.y - 10), 8, 20, GREEN);
        DrawRectangle(static_cast<int>(ic.x - 10), static_cast<int>(ic.y - 4), 20, 8, GREEN);
    }
    else if (pickupKind == 1) {
        DrawPoly(ic, 6, r + 1.0f, 30.0f, Color{ 14, 34, 52, 255 });
        DrawPolyLinesEx(ic, 6, r + 1.0f, 30.0f, 2.4f, SKYBLUE);
        int tw = MeasureGameText("S", 16);
        DrawGameText("S", static_cast<int>(ic.x) - tw / 2, static_cast<int>(ic.y) - 8, 16, WHITE);
    }
    else if (pickupKind == 2) {
        DrawPoly(ic, 4, r + 2.0f, 0.0f, Color{ 52, 26, 12, 255 });
        DrawPolyLinesEx(ic, 4, r + 2.0f, 0.0f, 2.4f, ORANGE);
        int tw = MeasureGameText("R", 16);
        DrawGameText("R", static_cast<int>(ic.x) - tw / 2, static_cast<int>(ic.y) - 8, 16, YELLOW);
    }
    else {
        DrawPoly(ic, 8, r + 1.0f, 22.5f, Color{ 52, 40, 12, 255 });
        DrawPolyLinesEx(ic, 8, r + 1.0f, 22.5f, 2.4f, GOLD);
        int tw = MeasureGameText("2X", 14);
        DrawGameText("2X", static_cast<int>(ic.x) - tw / 2, static_cast<int>(ic.y) - 7, 14, WHITE);
    }

    float textX = x + 90.0f;
    DrawGameText(title, static_cast<int>(textX), static_cast<int>(y + 10), 20, accent);
    DrawGameText(desc, static_cast<int>(textX), static_cast<int>(y + 36), 18, Color{ 210, 222, 238, 255 });
}

static void DrawGuideMechanicCard(float x, float y, float width, float height,
    const char* title, const char* line1, const char* line2,
    Color accent, Rectangle clip) {
    if (y + height < clip.y || y > clip.y + clip.height) return;

    Rectangle card = { x, y, width, height };
    DrawRectangleRec(card, Fade(Color{ 16, 24, 44, 255 }, 0.85f));
    DrawRectangleLinesEx(card, 1.2f, Fade(accent, 0.38f));
    DrawRectangle(static_cast<int>(x), static_cast<int>(y), 5, static_cast<int>(height), accent);

    int maxW = static_cast<int>(width) - 36;
    int fs1 = 17;
    int fs2 = 17;
    while (fs1 > 12 && MeasureGameText(line1, fs1) > maxW) --fs1;
    while (fs2 > 12 && MeasureGameText(line2, fs2) > maxW) --fs2;

    DrawGameText(title, static_cast<int>(x + 20), static_cast<int>(y + 10), 20, accent);
    DrawGameText(line1, static_cast<int>(x + 20), static_cast<int>(y + 38), fs1, WHITE);
    DrawGameText(line2, static_cast<int>(x + 20), static_cast<int>(y + 62), fs2, Color{ 195, 210, 230, 255 });
}

static int* GetKeyBindingSlot(KeyBindings& keys, int index) {
    switch (index) {
    case 0:  return &keys.moveUp;
    case 1:  return &keys.moveDown;
    case 2:  return &keys.moveLeft;
    case 3:  return &keys.moveRight;
    case 4:  return &keys.shoot;
    case 5:  return &keys.dash;
    case 6:  return &keys.ultWheel;
    case 7:  return &keys.ultCastPrimary;
    case 8:  return &keys.ultCastAlt;
    case 9:  return &keys.ult1;
    case 10: return &keys.ult2;
    case 11: return &keys.ult3;
    case 12: return &keys.ult4;
    case 13: return &keys.mute;
    case 14: return &keys.debug;
    case 15: return &keys.demoSpawnChaser;
    case 16: return &keys.demoGodMode;
    case 17: return &keys.demoSpawnSniper;
    case 18: return &keys.demoSpawnGuard;
    case 19: return &keys.demoBossPhase2;
    case 20: return &keys.demoFullHealOrGuard;
    case 21: return &keys.demoSpawnPickups;
    case 22: return &keys.demoFullUlt;
    case 23: return &keys.demoClearArena;
    default: return nullptr;
    }
}

static const char* GetKeyBindingLabel(int index) {
    switch (index) {
    case 0:  return "Move Up";
    case 1:  return "Move Down";
    case 2:  return "Move Left";
    case 3:  return "Move Right";
    case 4:  return "Fire / Shoot";
    case 5:  return "Phantom Dash";
    case 6:  return "Tactical Wheel (Hold)";
    case 7:  return "Cast Ultimate (Primary)";
    case 8:  return "Cast Ultimate (Alt)";
    case 9:  return "Ult 1: Chrono Aegis";
    case 10: return "Ult 2: Nova Pulse";
    case 11: return "Ult 3: Aegis Restore";
    case 12: return "Ult 4: Hyper Laser";
    case 13: return "Quick Mute Audio";
    case 14: return "Telemetry & Hitboxes";
    case 15: return "Sandbox: Spawn Chaser";
    case 16: return "Toggle God Mode";
    case 17: return "Sandbox: Spawn Sniper";
    case 18: return "Sandbox: Spawn Guard";
    case 19: return "Spawn Boss / Phase 2";
    case 20: return "Full Heal (SB) / Guard";
    case 21: return "Spawn All 4 Drops";
    case 22: return "Instant Full Ult Energy";
    case 23: return "Sandbox: Clear Arena";
    default: return "Action";
    }
}

static int CaptureAnyPressedInputForRebind() {
    const int mouseButtons[5] = {
        MOUSE_BUTTON_LEFT, MOUSE_BUTTON_RIGHT, MOUSE_BUTTON_MIDDLE,
        MOUSE_BUTTON_SIDE, MOUSE_BUTTON_EXTRA
    };
    for (int btn : mouseButtons) {
        if (IsMouseButtonPressed(btn)) {
            return INPUT_MOUSE_BASE + btn;
        }
    }

    int k = GetKeyPressed();
    if (k == 0) {
        const int extraKeys[] = {
            KEY_LEFT_SHIFT, KEY_RIGHT_SHIFT,
            KEY_LEFT_CONTROL, KEY_RIGHT_CONTROL,
            KEY_LEFT_ALT, KEY_RIGHT_ALT,
            KEY_TAB, KEY_SPACE, KEY_ENTER, KEY_BACKSPACE,
            KEY_CAPS_LOCK, KEY_INSERT, KEY_DELETE, KEY_HOME, KEY_END,
            KEY_PAGE_UP, KEY_PAGE_DOWN,
            KEY_UP, KEY_DOWN, KEY_LEFT, KEY_RIGHT,
            KEY_F1, KEY_F2, KEY_F3, KEY_F4, KEY_F5, KEY_F6,
            KEY_F7, KEY_F8, KEY_F9, KEY_F10, KEY_F11, KEY_F12
        };
        for (int candidate : extraKeys) {
            if (IsKeyPressed(candidate)) {
                k = candidate;
                break;
            }
        }
    }
    if (k == KEY_ESCAPE) return 0;
    return k;
}

static void DrawSciFiCrosshair(Vector2 m, bool ultReady) {
    Color c = ultReady ? GOLD : Color{ 140, 235, 255, 255 };
    float r = ultReady ? 11.0f : 9.0f;
    DrawCircleLines(static_cast<int>(m.x), static_cast<int>(m.y), r, Fade(c, 0.9f));
    DrawLineEx({ m.x - r - 5.0f, m.y }, { m.x - r + 2.0f, m.y }, 1.8f, c);
    DrawLineEx({ m.x + r - 2.0f, m.y }, { m.x + r + 5.0f, m.y }, 1.8f, c);
    DrawLineEx({ m.x, m.y - r - 5.0f }, { m.x, m.y - r + 2.0f }, 1.8f, c);
    DrawLineEx({ m.x, m.y + r - 2.0f }, { m.x, m.y + r + 5.0f }, 1.8f, c);
    DrawCircleV(m, 2.0f, WHITE);
}

static void DrawDebugHitboxes(const Player& player, bool hidePlayer,
    const std::vector<Bullet>& bullets,
    const std::vector<Enemy>& enemies,
    const std::vector<Pickup>& pickups) {
    if (!hidePlayer) {
        DrawCircleLines(static_cast<int>(player.pos.x), static_cast<int>(player.pos.y), player.radius, GREEN);
    }
    for (const auto& e : enemies) {
        if (!e.active) continue;
        DrawCircleLines(static_cast<int>(e.pos.x), static_cast<int>(e.pos.y), e.radius, RED);
        if (e.type == EnemyType::SHIELDED_GUARD && e.shieldHp > 0) {
            DrawCircleLines(static_cast<int>(e.pos.x), static_cast<int>(e.pos.y), e.radius + 22.0f, SKYBLUE);
        }
    }
    for (const auto& b : bullets) {
        if (!b.active) continue;
        DrawCircleLines(static_cast<int>(b.pos.x), static_cast<int>(b.pos.y), b.radius,
            b.fromPlayer ? SKYBLUE : ORANGE);
    }
    for (const auto& p : pickups) {
        if (!p.active) continue;
        DrawCircleLines(static_cast<int>(p.pos.x), static_cast<int>(p.pos.y), p.radius, YELLOW);
    }
}

static void DrawDebugTelemetryPanel(const std::vector<Bullet>& bullets,
    const std::vector<Enemy>& enemies,
    const std::vector<Particle>& particles,
    const KeyBindings& keys) {
    int px = SCREEN_WIDTH - 235;
    int py = 58;
    DrawTechPanel(px, py, 215, 114, Fade(Color{ 10, 15, 28, 255 }, 0.84f), GREEN);
    DrawGameText(TextFormat("TELEMETRY [%s]", GetInputDisplayName(keys.debug)), px + 10, py + 8, 13, GREEN);
    DrawGameText(TextFormat("FPS: %d  (%.2f ms)", GetFPS(), GetFrameTime() * 1000.0f),
        px + 10, py + 30, 13, WHITE);
    DrawGameText(TextFormat("Bullets:   %d", static_cast<int>(bullets.size())), px + 10, py + 50, 13, SKYBLUE);
    DrawGameText(TextFormat("Enemies:   %d", static_cast<int>(enemies.size())), px + 10, py + 68, 13, ORANGE);
    DrawGameText(TextFormat("Particles: %d", static_cast<int>(particles.size())), px + 10, py + 86, 13, GOLD);
}

// ============================================================
// 5. 競技場與死亡／過場演出狀態
// ============================================================
struct ArenaManager {
    float summonTimer = 0.0f;
    bool phase2Announced = false;
    int nextBossDropHp = 0;

    float bannerTimer = 0.0f;
    float bannerMaxTime = 2.6f;
    const char* bannerText = nullptr;
    const char* bannerSubText = nullptr;
    Color bannerColor = WHITE;

    float elapsedTime = 0.0f;
    int enemiesDefeated = 0;

    // 大招 1 滴答音效計時
    float chronoTickTimer = 0.0f;
    bool chronoTickToggle = false;

    bool bossDying = false;
    float bossDeathTimer = 0.0f;
    float bossExplosionTick = 0.0f;

    bool playerDying = false;
    float playerDeathTimer = 0.0f;
    bool playerSecondBlastDone = false;

    bool bossShockwaveActive = false;
    float bossShockwaveRadius = 0.0f;
    bool bossShockwaveHitPlayer = false;
};

static void SetArenaBanner(ArenaManager& arena, const char* title, const char* sub,
    Color color, float duration) {
    arena.bannerText = title;
    arena.bannerSubText = sub;
    arena.bannerColor = color;
    arena.bannerTimer = duration;
    arena.bannerMaxTime = duration;
}

static void ResetGame(Player& player, UltimateSystem& ult, std::vector<Bullet>& bullets,
    std::vector<Enemy>& enemies, std::vector<Pickup>& pickups,
    std::vector<Particle>& particles, ScreenShake& shake,
    ArenaManager& arena, int& score, bool sandboxMode, bool& godMode) {
    InitPlayer(player);
    InitUltimate(ult);
    bullets.clear();
    enemies.clear();
    pickups.clear();
    particles.clear();
    shake = ScreenShake{};
    score = 0;
    godMode = false;

    arena.summonTimer = 2.8f;
    arena.phase2Announced = false;
    arena.nextBossDropHp = BOSS_MAX_HP - BOSS_DROP_HP_STEP;
    arena.elapsedTime = 0.0f;
    arena.enemiesDefeated = 0;
    arena.chronoTickTimer = 0.0f;
    arena.chronoTickToggle = false;
    arena.bossDying = false;
    arena.bossDeathTimer = 0.0f;
    arena.bossExplosionTick = 0.0f;
    arena.playerDying = false;
    arena.playerDeathTimer = 0.0f;
    arena.playerSecondBlastDone = false;
    arena.bossShockwaveActive = false;
    arena.bossShockwaveRadius = 0.0f;
    arena.bossShockwaveHitPlayer = false;

    if (sandboxMode) {
        RefillUltimateForTest(ult);
        SetArenaBanner(arena, "DEMO SANDBOX", "TESTING & SHOWCASE ARENA", GOLD, 2.6f);
    }
    else {
        SpawnBoss(enemies);
        SetArenaBanner(arena, "BOSS BATTLE - PHASE 1", "ENGAGE THE APEX CORE", SKYBLUE, 2.6f);
    }
}

static int CountActiveMinions(const std::vector<Enemy>& enemies) {
    int count = 0;
    for (const auto& e : enemies) {
        if (e.active && e.type != EnemyType::BOSS) ++count;
    }
    return count;
}

static int CountActiveGuards(const std::vector<Enemy>& enemies) {
    int count = 0;
    for (const auto& e : enemies) {
        if (e.active && e.type == EnemyType::SHIELDED_GUARD) ++count;
    }
    return count;
}

static void TriggerShieldBreakBlast(Vector2 origin, std::vector<Bullet>& bullets,
    std::vector<Enemy>& enemies,
    std::vector<Particle>& particles, ScreenShake& shake,
    const SynthAudio& audio, const GameSettings& settings) {
    const float rSq = PLAYER_SHIELD_BREAK_RADIUS * PLAYER_SHIELD_BREAK_RADIUS;

    for (auto& b : bullets) {
        if (!b.active || b.fromPlayer) continue;
        float dx = b.pos.x - origin.x;
        float dy = b.pos.y - origin.y;
        if (dx * dx + dy * dy <= rSq) {
            SpawnParticles(particles, b.pos, 4, 60.0f, 175.0f, 2.0f, 3.8f, 0.18f, 0.36f, SKYBLUE);
            b.active = false;
        }
    }

    for (auto& e : enemies) {
        if (!e.active) continue;
        float dx = e.pos.x - origin.x;
        float dy = e.pos.y - origin.y;
        float dist = std::sqrt(dx * dx + dy * dy);
        if (dist <= PLAYER_SHIELD_BREAK_RADIUS + e.radius) {
            ApplyEnemyKnockback(e, origin, PLAYER_SHIELD_BREAK_KNOCKBACK, PLAYER_SHIELD_BREAK_KNOCK_TIME);
        }
    }

    SpawnParticles(particles, origin, 34, 140.0f, 400.0f, 3.0f, 6.2f, 0.32f, 0.62f, Color{ 110, 235, 255, 255 });
    TriggerShake(shake, 8.0f, 0.25f);
    PlaySfx(audio, settings, audio.sfxShieldBreak);
}

static void UpdateArena(ArenaManager& arena, std::vector<Enemy>& enemies,
    std::vector<Pickup>& pickups, std::vector<Particle>& particles,
    ScreenShake& shake, const SynthAudio& audio, const GameSettings& settings,
    bool sandboxMode, float arenaDt, float realDt) {
    if (arena.bannerTimer > 0.0f) {
        arena.bannerTimer -= realDt;
        if (arena.bannerTimer < 0.0f) arena.bannerTimer = 0.0f;
    }

    if (arena.bossDying || arena.playerDying) return;

    const Enemy* boss = FindActiveBoss(enemies);
    if (boss == nullptr) return;

    if (boss->bossPhase == 2 && !arena.phase2Announced) {
        arena.phase2Announced = true;
        SetArenaBanner(arena, "BOSS PHASE 2: OVERDRIVE!", "WARNING: HIGH-INTENSITY BARRAGE", RED, 2.8f);
        arena.summonTimer = 2.2f;
        SpawnParticles(particles, boss->pos, 50, 140.0f, 440.0f, 4.0f, 8.0f, 0.45f, 0.85f, RED);
        SpawnParticles(particles, boss->pos, 26, 100.0f, 340.0f, 3.0f, 6.5f, 0.35f, 0.70f, GOLD);
        TriggerShake(shake, 9.5f, 0.35f);
        PlaySfx(audio, settings, audio.sfxAlert);
    }

    if (sandboxMode) return;

    while (boss->hp <= arena.nextBossDropHp && arena.nextBossDropHp > 0) {
        Vector2 dropPos = {
            BOSS_POS_X + static_cast<float>(GetRandomValue(-200, 200)),
            BOSS_POS_Y + BOSS_RADIUS + 70.0f
        };
        SpawnRandomPickup(pickups, dropPos);
        arena.nextBossDropHp -= BOSS_DROP_HP_STEP;
    }

    float hpRatio = static_cast<float>(boss->hp) / static_cast<float>(boss->maxHp);
    arena.summonTimer -= arenaDt;
    if (arena.summonTimer <= 0.0f) {
        if (CountActiveMinions(enemies) < 5) {
            int activeGuards = CountActiveGuards(enemies);
            bool canSpawnGuard = (activeGuards < GUARD_MAX_ACTIVE);

            if (hpRatio > 0.75f) {
                int roll = GetRandomValue(0, 99);
                SpawnEnemyAtEdge(enemies, (roll < 70) ? EnemyType::CHASER : EnemyType::SNIPER);
                arena.summonTimer = 3.2f;
            }
            else if (hpRatio > 0.50f) {
                int roll = GetRandomValue(0, 99);
                if (roll < 40) SpawnEnemyAtEdge(enemies, EnemyType::CHASER);
                else if (roll < 70 || !canSpawnGuard) SpawnEnemyAtEdge(enemies, EnemyType::SNIPER);
                else if (activeGuards == 0 || GetRandomValue(0, 99) < 40) SpawnBossGuard(enemies);
                else SpawnEnemyAtEdge(enemies, EnemyType::SNIPER);
                arena.summonTimer = 2.8f;
            }
            else {
                int roll = GetRandomValue(0, 99);
                if (roll < 30) SpawnEnemyAtEdge(enemies, EnemyType::CHASER);
                else if (roll < 65 || !canSpawnGuard) SpawnEnemyAtEdge(enemies, EnemyType::SNIPER);
                else if (activeGuards == 0 || GetRandomValue(0, 99) < 40) SpawnBossGuard(enemies);
                else SpawnEnemyAtEdge(enemies, EnemyType::SNIPER);
                arena.summonTimer = 2.3f;
            }
        }
        else {
            arena.summonTimer = 1.2f;
        }
    }
}

static void DrawStageBanner(const ArenaManager& arena) {
    if (arena.bannerTimer <= 0.0f || arena.bannerText == nullptr) return;

    float elapsed = arena.bannerMaxTime - arena.bannerTimer;
    float fadeIn = (elapsed < 0.25f) ? (elapsed / 0.25f) : 1.0f;
    float fadeOut = (arena.bannerTimer < 0.50f) ? (arena.bannerTimer / 0.50f) : 1.0f;
    float alpha = std::min(fadeIn, fadeOut);
    if (alpha < 0.0f) alpha = 0.0f;

    float expand = (elapsed < 0.28f) ? (elapsed / 0.28f) : 1.0f;
    expand = 1.0f - (1.0f - expand) * (1.0f - expand);

    const float bandY = 232.0f;
    const float bandH = 104.0f;
    const float centerX = SCREEN_WIDTH * 0.5f;
    const float halfLineW = (SCREEN_WIDTH * 0.42f) * expand;

    DrawRectangle(0, static_cast<int>(bandY), SCREEN_WIDTH, static_cast<int>(bandH),
        Fade(Color{ 6, 10, 24, 255 }, 0.72f * alpha));

    DrawLineEx({ centerX - halfLineW, bandY }, { centerX + halfLineW, bandY },
        3.0f, Fade(arena.bannerColor, 0.92f * alpha));
    DrawLineEx({ centerX - halfLineW, bandY + bandH }, { centerX + halfLineW, bandY + bandH },
        3.0f, Fade(arena.bannerColor, 0.92f * alpha));

    if (expand > 0.3f) {
        DrawCircleV({ centerX - halfLineW, bandY }, 4.0f, Fade(WHITE, alpha));
        DrawCircleV({ centerX + halfLineW, bandY }, 4.0f, Fade(WHITE, alpha));
        DrawCircleV({ centerX - halfLineW, bandY + bandH }, 4.0f, Fade(WHITE, alpha));
        DrawCircleV({ centerX + halfLineW, bandY + bandH }, 4.0f, Fade(WHITE, alpha));
    }

    const int titleSize = 48;
    int titleW = MeasureGameText(arena.bannerText, titleSize);
    int tx = (SCREEN_WIDTH - titleW) / 2;
    int ty = static_cast<int>(bandY + 14.0f);
    DrawGameText(arena.bannerText, tx + 3, ty + 3, titleSize, Fade(BLACK, 0.75f * alpha));
    DrawGameText(arena.bannerText, tx, ty, titleSize, Fade(arena.bannerColor, alpha));

    if (arena.bannerSubText != nullptr) {
        const int subSize = 18;
        int subW = MeasureGameText(arena.bannerSubText, subSize);
        DrawGameText(arena.bannerSubText, (SCREEN_WIDTH - subW) / 2,
            static_cast<int>(bandY + 70.0f), subSize, Fade(WHITE, 0.88f * alpha));
    }
}

static void DrawCenteredBarText(const char* text, int barX, int barY, int barW, int barH,
    int fontSize, Color color, bool shadow = false) {
    int tw = MeasureGameText(text, fontSize);
    int tx = barX + (barW - tw) / 2;
    int ty = barY + (barH - fontSize) / 2;
    if (shadow) {
        DrawGameText(text, tx + 1, ty + 1, fontSize, Fade(BLACK, 0.8f));
    }
    DrawGameText(text, tx, ty, fontSize, color);
}

static void DrawHUD(const Player& player, const ArenaManager& arena,
    const std::vector<Enemy>& enemies, int score,
    const GameSettings& settings, bool sandboxMode,
    bool godMode, bool showDebug) {
    const KeyBindings& k = settings.keys;

    const int barX = 20;
    const int barW = 220;

    // 1. 血條
    const int hpY = 20;
    const int hpH = 22;
    DrawRectangle(barX, hpY, barW, hpH, DARKGRAY);
    float hpRatio = static_cast<float>(player.hp) / static_cast<float>(player.maxHp);
    DrawRectangle(barX, hpY, static_cast<int>(barW * hpRatio), hpH, GREEN);
    DrawRectangleLines(barX, hpY, barW, hpH, WHITE);
    DrawCenteredBarText(TextFormat("HP %d / %d", player.hp, player.maxHp),
        barX, hpY, barW, hpH, 15, (hpRatio > 0.35f) ? BLACK : WHITE, hpRatio <= 0.35f);

    // 2. 護盾條
    const int shY = 48;
    const int shH = 18;
    DrawRectangle(barX, shY, barW, shH, DARKGRAY);
    if (player.shieldLayers > 0) {
        DrawRectangle(barX, shY, barW, shH, Color{ 90, 225, 255, 255 });
    }
    DrawRectangleLines(barX, shY, barW, shH, WHITE);
    DrawCenteredBarText("SHIELD", barX, shY, barW, shH, 13,
        (player.shieldLayers > 0) ? BLACK : LIGHTGRAY);

    // 3. Dash 冷卻條
    const int dsY = 72;
    const int dsH = 18;
    float dashReady = 1.0f - (player.dashCooldownTimer / DASH_COOLDOWN);
    if (dashReady < 0.0f) dashReady = 0.0f;
    if (dashReady > 1.0f) dashReady = 1.0f;
    DrawRectangle(barX, dsY, barW, dsH, DARKGRAY);
    DrawRectangle(barX, dsY, static_cast<int>(barW * dashReady), dsH,
        (dashReady >= 1.0f) ? YELLOW : ORANGE);
    DrawRectangleLines(barX, dsY, barW, dsH, WHITE);
    DrawCenteredBarText("DASH", barX, dsY, barW, dsH, 13,
        (dashReady >= 1.0f) ? BLACK : WHITE, dashReady < 1.0f);

    // 4. 限時道具 Buff 條
    int buffY = 98;
    if (player.twinShotTimer > 0.0f) {
        float r = player.twinShotTimer / PICKUP_BUFF_DURATION;
        DrawRectangle(barX, buffY, barW, 17, DARKGRAY);
        DrawRectangle(barX, buffY, static_cast<int>(barW * r), 17, GOLD);
        DrawRectangleLines(barX, buffY, barW, 17, WHITE);
        DrawCenteredBarText(TextFormat("TWIN BARREL  %.1fs", player.twinShotTimer),
            barX, buffY, barW, 17, 12, (r > 0.4f) ? BLACK : WHITE, r <= 0.4f);
        buffY += 22;
    }
    if (player.rapidFireTimer > 0.0f) {
        float r = player.rapidFireTimer / PICKUP_BUFF_DURATION;
        DrawRectangle(barX, buffY, barW, 17, DARKGRAY);
        DrawRectangle(barX, buffY, static_cast<int>(barW * r), 17, ORANGE);
        DrawRectangleLines(barX, buffY, barW, 17, WHITE);
        DrawCenteredBarText(TextFormat("RAPID FIRE   %.1fs", player.rapidFireTimer),
            barX, buffY, barW, 17, 12, (r > 0.4f) ? BLACK : WHITE, r <= 0.4f);
    }

    // 右上角分數
    const char* scoreStr = TextFormat("SCORE: %d", score);
    int scoreW = MeasureGameText(scoreStr, 26);
    DrawGameText(scoreStr, SCREEN_WIDTH - scoreW - 22, 18, 26, WHITE);

    // Boss 頂部大血條
    const Enemy* boss = FindActiveBoss(enemies);
    if (boss != nullptr) {
        int barW_b = 540;
        int barH_b = 22;
        int bx = (SCREEN_WIDTH - barW_b) / 2;
        int by = 14;
        float ratio = static_cast<float>(boss->hp) / static_cast<float>(boss->maxHp);
        bool phase2 = (boss->bossPhase == 2);

        DrawRectangle(bx, by, barW_b, barH_b, DARKGRAY);
        DrawRectangle(bx, by, static_cast<int>(barW_b * ratio), barH_b, phase2 ? RED : MAGENTA);
        DrawLine(bx + barW_b / 2, by, bx + barW_b / 2, by + barH_b, YELLOW);
        DrawRectangleLines(bx, by, barW_b, barH_b, WHITE);

        const char* bossLabel = TextFormat(phase2 ? "APEX CORE [PHASE 2]  %d / %d" : "APEX CORE [PHASE 1]  %d / %d",
            boss->hp, boss->maxHp);
        DrawGameText(bossLabel, bx + 12, by + 3, 15, WHITE);
    }

    // 階段切換大型橫幅
    DrawStageBanner(arena);

    // 展示快捷鍵清單
    if (sandboxMode) {
        int panelX = 16;
        int panelY = SCREEN_HEIGHT - 224;
        DrawTechPanel(panelX, panelY, 304, 208, Fade(Color{ 10, 14, 26, 255 }, 0.80f), GOLD);
        DrawGameText("SANDBOX SHOWCASE KEYS", panelX + 10, panelY + 8, 14, GOLD);
        DrawGameText(TextFormat("[%s] Spawn Chaser", GetInputDisplayName(k.demoSpawnChaser)),
            panelX + 10, panelY + 30, 13, LIGHTGRAY);
        DrawGameText(TextFormat("[%s] Toggle God Mode", GetInputDisplayName(k.demoGodMode)),
            panelX + 10, panelY + 48, 13, godMode ? GOLD : YELLOW);
        DrawGameText(TextFormat("[%s] Spawn Sniper", GetInputDisplayName(k.demoSpawnSniper)),
            panelX + 10, panelY + 66, 13, LIGHTGRAY);
        DrawGameText(TextFormat("[%s] Spawn Shielded Guard", GetInputDisplayName(k.demoSpawnGuard)),
            panelX + 10, panelY + 84, 13, LIGHTGRAY);
        DrawGameText(TextFormat("[%s] Spawn Boss / Boss Phase 2", GetInputDisplayName(k.demoBossPhase2)),
            panelX + 10, panelY + 102, 13, LIGHTGRAY);
        DrawGameText(TextFormat("[%s] Full HP & Shield", GetInputDisplayName(k.demoFullHealOrGuard)),
            panelX + 10, panelY + 120, 13, SKYBLUE);
        DrawGameText(TextFormat("[%s] Spawn All 4 Drops", GetInputDisplayName(k.demoSpawnPickups)),
            panelX + 10, panelY + 138, 13, LIGHTGRAY);
        DrawGameText(TextFormat("[%s] Instant Full Ult Energy", GetInputDisplayName(k.demoFullUlt)),
            panelX + 10, panelY + 156, 13, GOLD);
        DrawGameText(TextFormat("[%s] Clear All Enemies & Bullets", GetInputDisplayName(k.demoClearArena)),
            panelX + 10, panelY + 174, 13, RED);
        DrawGameText(TextFormat("[%s] Toggle Telemetry & Hitboxes", GetInputDisplayName(k.debug)),
            panelX + 10, panelY + 190, 13, showDebug ? GREEN : LIGHTGRAY);
    }
    else {
        const char* hint = TextFormat("[%s] God  [%s] Phase2  [%s] Guard  [%s] Drops  [%s] Ult  [%s] Debug",
            GetInputDisplayName(k.demoGodMode),
            GetInputDisplayName(k.demoBossPhase2),
            GetInputDisplayName(k.demoFullHealOrGuard),
            GetInputDisplayName(k.demoSpawnPickups),
            GetInputDisplayName(k.demoFullUlt),
            GetInputDisplayName(k.debug));
        int hw = MeasureGameText(hint, 14);
        DrawGameText(hint, SCREEN_WIDTH - hw - 18, SCREEN_HEIGHT - 22, 14, GRAY);
    }
}

// ============================================================
// 6. 主選單、三頁式設定畫面與結算畫面
// ============================================================
static int DrawMainMenuUI() {
    const char* title = "PHANTOM DASH";
    int titleW = MeasureGameText(title, 62);
    DrawGameText(title, (SCREEN_WIDTH - titleW) / 2 + 4, 118, 62, Fade(BLUE, 0.55f));
    DrawGameText(title, (SCREEN_WIDTH - titleW) / 2, 114, 62, Color{ 115, 225, 255, 255 });

    const char* sub = "DEEP SPACE BULLET-HELL BOSS ARENA";
    int subW = MeasureGameText(sub, 20);
    DrawGameText(sub, (SCREEN_WIDTH - subW) / 2, 184, 20, LIGHTGRAY);

    int cardW = 420;
    int cardH = 345;
    int cardX = (SCREEN_WIDTH - cardW) / 2;
    int cardY = 248;
    DrawTechPanel(cardX, cardY, cardW, cardH, Fade(Color{ 10, 15, 30, 255 }, 0.84f), SKYBLUE);

    int action = 0;
    float btnX = static_cast<float>(cardX + 45);
    float btnW = static_cast<float>(cardW - 90);
    float btnH = 56.0f;

    if (DrawTechButton({ btnX, static_cast<float>(cardY + 34),  btnW, btnH }, "START GAME", 22, SKYBLUE)) action = 1;
    if (DrawTechButton({ btnX, static_cast<float>(cardY + 108), btnW, btnH }, "DEMO SANDBOX", 22, GOLD))    action = 2;
    if (DrawTechButton({ btnX, static_cast<float>(cardY + 182), btnW, btnH }, "SETTINGS", 22, GREEN))   action = 3;
    if (DrawTechButton({ btnX, static_cast<float>(cardY + 256), btnW, btnH }, "EXIT GAME", 22, RED))     action = 4;

    return action;
}

static bool DrawSettingsScreenUI(GameSettings& settings, const SynthAudio& audio,
    int& activeTab, int& rebindingIndex, int& activeSlider,
    float& keybindScroll, float& howToPlayScroll,
    bool suppressUiClick) {
    DrawRectangle(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, Fade(BLACK, 0.52f));

    int px = 190;
    int py = 58;
    int pw = 900;
    int ph = 604;
    DrawTechPanel(px, py, pw, ph, Fade(Color{ 10, 15, 30, 255 }, 0.94f), SKYBLUE);

    bool uiEnabled = !suppressUiClick && (rebindingIndex == -1);

    DrawGameText("SETTINGS", px + 28, py + 22, 32, Color{ 115, 225, 255, 255 });

    const char* tabLabels[3] = { "AUDIO & GAME", "KEYBINDINGS", "HOW TO PLAY" };
    const Color tabColors[3] = { SKYBLUE, GOLD, GREEN };
    for (int i = 0; i < 3; ++i) {
        Rectangle tabRect = { static_cast<float>(px + 225 + i * 212), static_cast<float>(py + 18), 198.0f, 40.0f };
        if (DrawTechButton(tabRect, tabLabels[i], 16, tabColors[i], activeTab == i, uiEnabled)) {
            PlaySfx(audio, settings, audio.sfxUiClick);
            activeTab = i;
            rebindingIndex = -1;
            activeSlider = -1;
        }
    }

    DrawLine(px + 24, py + 72, px + pw - 24, py + 72, Fade(SKYBLUE, 0.35f));

    // === 分頁 0：音量與輔助設定 ===
    if (activeTab == 0) {
        float sx = static_cast<float>(px + 90);
        float sw = 500.0f;
        bool volChanged = false;

        if (DrawVolumeSlider(0, activeSlider, "MASTER VOLUME", sx, static_cast<float>(py + 145), sw,
            settings.masterVolume, SKYBLUE)) {
            volChanged = true;
        }
        if (DrawVolumeSlider(1, activeSlider, "MUSIC VOLUME (BGM)", sx, static_cast<float>(py + 225), sw,
            settings.musicVolume, Color{ 165, 130, 255, 255 })) {
            volChanged = true;
        }
        if (DrawVolumeSlider(2, activeSlider, "SOUND EFFECTS (SFX)", sx, static_cast<float>(py + 305), sw,
            settings.sfxVolume, GOLD)) {
            volChanged = true;
        }

        if (volChanged) {
            ApplyAudioVolumes(audio, settings);
        }

        if (DrawTechButton({ sx + sw + 34.0f, static_cast<float>(py + 132), 185.0f, 44.0f },
            settings.muted ? "MUTE: ON" : "MUTE: OFF", 16,
            settings.muted ? RED : GREEN, settings.muted, uiEnabled)) {
            settings.muted = !settings.muted;
            ApplyAudioVolumes(audio, settings);
            PlaySfx(audio, settings, audio.sfxUiClick);
        }
        if (DrawTechButton({ sx + sw + 34.0f, static_cast<float>(py + 292), 185.0f, 44.0f },
            "TEST SFX", 16, GOLD, false, uiEnabled)) {
            PlaySfx(audio, settings, audio.sfxPickup);
        }

        DrawLine(px + 60, py + 362, px + pw - 60, py + 362, Fade(WHITE, 0.16f));

        DrawGameText("GAMEPLAY ASSIST", px + 90, py + 386, 18, SKYBLUE);
        DrawGameText("Auto-pull nearby drops toward your ship (recommended for Easy mode).",
            px + 90, py + 414, 15, LIGHTGRAY);

        if (DrawTechButton({ static_cast<float>(px + 90), static_cast<float>(py + 448), 320.0f, 44.0f },
            settings.magnetAssist ? "PICKUP MAGNET: ON (EASY)" : "PICKUP MAGNET: OFF (NORMAL)",
            16, settings.magnetAssist ? SKYBLUE : ORANGE, settings.magnetAssist, uiEnabled)) {
            settings.magnetAssist = !settings.magnetAssist;
            PlaySfx(audio, settings, audio.sfxUiClick);
        }

        if (DrawTechButton({ static_cast<float>(px + 545), static_cast<float>(py + 448), 265.0f, 44.0f },
            "RESET AUDIO DEFAULTS", 15, GRAY, false, uiEnabled)) {
            settings.masterVolume = 0.80f;
            settings.musicVolume = 0.55f;
            settings.sfxVolume = 0.80f;
            settings.muted = false;
            ApplyAudioVolumes(audio, settings);
            PlaySfx(audio, settings, audio.sfxUiClick);
        }
    }
    // === 分頁 1：可滾輪捲動的全按鍵自訂清單 ===
    else if (activeTab == 1) {
        struct KeySection {
            const char* title;
            Color color;
            int startIdx;
            int endIdx;
        };
        const KeySection sections[4] = {
            { "MOVEMENT & COMBAT  (Aim is fixed to Mouse)", SKYBLUE, 0,  6 },
            { "ULTIMATE SKILLS",                            GOLD,    6,  13 },
            { "SYSTEM  (Pause / Back is fixed to ESC)",     GREEN,   13, 15 },
            { "DEMO & SANDBOX KEYS",                        ORANGE,  15, 24 }
        };

        if (rebindingIndex != -1) {
            DrawRectangle(px + 34, py + 82, pw - 68, 30, Fade(GOLD, 0.20f));
            DrawRectangleLines(px + 34, py + 82, pw - 68, 30, GOLD);
            const char* prompt = TextFormat("BINDING [%s]: Press any Key or Mouse Button  (ESC to Cancel)",
                GetKeyBindingLabel(rebindingIndex));
            int pwTxt = MeasureGameText(prompt, 16);
            DrawGameText(prompt, px + (pw - pwTxt) / 2, py + 89, 16, YELLOW);
        }
        else {
            DrawGameText("Click any binding to assign a Keyboard Key or Mouse Button.  Use Mouse Wheel to scroll.",
                px + 36, py + 88, 16, LIGHTGRAY);
        }

        Rectangle viewRect = {
            static_cast<float>(px + 34),
            static_cast<float>(py + 122),
            static_cast<float>(pw - 94),
            382.0f
        };
        const float headerH = 38.0f;
        const float rowH = 52.0f;
        const float contentHeight = 4.0f * headerH + KEYBIND_COUNT * rowH + 22.0f;
        float maxScroll = contentHeight - viewRect.height;
        if (maxScroll < 0.0f) maxScroll = 0.0f;

        Vector2 m = GetMousePosition();
        if (rebindingIndex == -1 && CheckCollisionPointRec(m, { static_cast<float>(px), static_cast<float>(py),
                                                                static_cast<float>(pw), static_cast<float>(ph) })) {
            float wheel = GetMouseWheelMove();
            if (wheel != 0.0f) {
                keybindScroll -= wheel * 48.0f;
            }
        }
        if (keybindScroll < 0.0f) keybindScroll = 0.0f;
        if (keybindScroll > maxScroll) keybindScroll = maxScroll;

        DrawRectangleRec(viewRect, Fade(Color{ 6, 10, 22, 255 }, 0.72f));
        DrawRectangleLinesEx(viewRect, 1.2f, Fade(SKYBLUE, 0.35f));

        bool mouseInsideView = CheckCollisionPointRec(m, viewRect);

        BeginScissorMode(static_cast<int>(viewRect.x), static_cast<int>(viewRect.y),
            static_cast<int>(viewRect.width), static_cast<int>(viewRect.height));

        float curY = viewRect.y + 10.0f - keybindScroll;
        for (int s = 0; s < 4; ++s) {
            if (curY + headerH >= viewRect.y && curY <= viewRect.y + viewRect.height) {
                DrawGameText(sections[s].title, static_cast<int>(viewRect.x + 18), static_cast<int>(curY + 8),
                    16, sections[s].color);
                DrawLine(static_cast<int>(viewRect.x + 16), static_cast<int>(curY + 30),
                    static_cast<int>(viewRect.x + viewRect.width - 16), static_cast<int>(curY + 30),
                    Fade(sections[s].color, 0.35f));
            }
            curY += headerH;

            for (int i = sections[s].startIdx; i < sections[s].endIdx; ++i) {
                if (curY + rowH >= viewRect.y && curY <= viewRect.y + viewRect.height) {
                    Rectangle rowBg = { viewRect.x + 14.0f, curY + 2.0f, viewRect.width - 28.0f, 44.0f };
                    bool listening = (rebindingIndex == i);
                    bool rowHover = uiEnabled && mouseInsideView && CheckCollisionPointRec(m, rowBg);

                    DrawRectangleRec(rowBg, listening ? Fade(GOLD, 0.16f)
                        : (rowHover ? Fade(SKYBLUE, 0.10f) : Fade(Color{ 18, 25, 44, 255 }, 0.65f)));

                    DrawGameText(GetKeyBindingLabel(i), static_cast<int>(rowBg.x + 18), static_cast<int>(rowBg.y + 12),
                        18, WHITE);

                    int* slot = GetKeyBindingSlot(settings.keys, i);
                    const char* keyLabel = listening ? "PRESS KEY / MOUSE..." : GetInputDisplayName(*slot);
                    Rectangle btnRect = { rowBg.x + rowBg.width - 245.0f, rowBg.y + 3.0f, 232.0f, 38.0f };

                    if (DrawTechButton(btnRect, keyLabel, 16, listening ? YELLOW : sections[s].color,
                        listening, uiEnabled && mouseInsideView)) {
                        PlaySfx(audio, settings, audio.sfxUiClick);
                        rebindingIndex = i;
                    }
                }
                curY += rowH;
            }
        }

        EndScissorMode();

        Rectangle sbTrack = { viewRect.x + viewRect.width + 12.0f, viewRect.y, 14.0f, viewRect.height };
        DrawVerticalScrollbar(10, activeSlider, sbTrack, contentHeight, keybindScroll, GOLD, uiEnabled);

        if (DrawTechButton({ static_cast<float>(px + 34), static_cast<float>(py + ph - 66), 235.0f, 44.0f },
            "RESET DEFAULT KEYS", 15, ORANGE, false, uiEnabled)) {
            settings.keys = KeyBindings{};
            rebindingIndex = -1;
            PlaySfx(audio, settings, audio.sfxUiClick);
        }

        DrawGameText("Fixed Controls: Mouse = Aim  |  ESC = Pause / Back", px + 292, py + ph - 51, 14, GRAY);
    }
    // === 分頁 2：放大、滾輪捲動式 HOW TO PLAY ===
    else {
        const KeyBindings& k = settings.keys;

        DrawGameText("Scroll with Mouse Wheel or drag the scrollbar to view all controls & mechanics.",
            px + 36, py + 86, 17, LIGHTGRAY);

        Rectangle viewRect = {
            static_cast<float>(px + 34),
            static_cast<float>(py + 116),
            static_cast<float>(pw - 94),
            406.0f
        };

        const float secHeaderH = 46.0f;
        const float keyCardH = 64.0f;
        const float keyStep = 72.0f;
        const float pickupCardH = 66.0f;
        const float pickupStep = 74.0f;
        const float mechCardH = 88.0f;
        const float mechStep = 96.0f;
        const float secGap = 18.0f;
        const float contentHeight =
            14.0f
            + (secHeaderH + 5.0f * keyStep + secGap)
            + (secHeaderH + 4.0f * keyStep + secGap)
            + (secHeaderH + 4.0f * pickupStep + secGap)
            + (secHeaderH + 3.0f * mechStep + secGap)
            + (secHeaderH + 4.0f * keyStep + 10.0f);

        float maxScroll = contentHeight - viewRect.height;
        if (maxScroll < 0.0f) maxScroll = 0.0f;

        Vector2 m = GetMousePosition();
        if (CheckCollisionPointRec(m, { static_cast<float>(px), static_cast<float>(py),
                                        static_cast<float>(pw), static_cast<float>(ph) })) {
            float wheel = GetMouseWheelMove();
            if (wheel != 0.0f) {
                howToPlayScroll -= wheel * 52.0f;
            }
        }
        if (howToPlayScroll < 0.0f) howToPlayScroll = 0.0f;
        if (howToPlayScroll > maxScroll) howToPlayScroll = maxScroll;

        DrawRectangleRec(viewRect, Fade(Color{ 6, 10, 22, 255 }, 0.72f));
        DrawRectangleLinesEx(viewRect, 1.2f, Fade(GREEN, 0.35f));

        const float cardX = viewRect.x + 18.0f;
        const float cardW = viewRect.width - 36.0f;

        BeginScissorMode(static_cast<int>(viewRect.x), static_cast<int>(viewRect.y),
            static_cast<int>(viewRect.width), static_cast<int>(viewRect.height));

        float curY = viewRect.y + 14.0f - howToPlayScroll;

        DrawGuideSectionHeader(cardX, curY, cardW, "1. FLIGHT & COMBAT CONTROLS", SKYBLUE, viewRect);
        curY += secHeaderH;

        DrawGuideKeyCard(cardX, curY, cardW, keyCardH,
            TextFormat("%s / %s / %s / %s",
                GetInputDisplayName(k.moveUp), GetInputDisplayName(k.moveLeft),
                GetInputDisplayName(k.moveDown), GetInputDisplayName(k.moveRight)),
            "Move Fighter",
            "Fly in 8 directions across the deep space arena.",
            SKYBLUE, viewRect);
        curY += keyStep;

        DrawGuideKeyCard(cardX, curY, cardW, keyCardH,
            TextFormat("MOUSE + %s", GetInputDisplayName(k.shoot)),
            "Aim & Fire Energy Bolts",
            "Aim with mouse cursor; hold fire button to shoot.",
            SKYBLUE, viewRect);
        curY += keyStep;

        DrawGuideKeyCard(cardX, curY, cardW, keyCardH,
            GetInputDisplayName(k.dash),
            "Phantom Dash",
            "High-speed invincible thruster burst (1.5s cooldown).",
            YELLOW, viewRect);
        curY += keyStep;

        DrawGuideKeyCard(cardX, curY, cardW, keyCardH,
            TextFormat("HOLD %s", GetInputDisplayName(k.ultWheel)),
            "Tactical Slow-Mo Wheel",
            "Hold to open the wheel and aim mouse to switch ultimates.",
            GOLD, viewRect);
        curY += keyStep;

        DrawGuideKeyCard(cardX, curY, cardW, keyCardH,
            TextFormat("%s / %s", GetInputDisplayName(k.ultCastPrimary),
                GetInputDisplayName(k.ultCastAlt)),
            "Cast Selected Ultimate",
            "Unleash your selected ultimate ability when ready.",
            GOLD, viewRect);
        curY += keyStep + secGap;

        DrawGuideSectionHeader(cardX, curY, cardW, "2. FOUR TACTICAL ULTIMATES", GOLD, viewRect);
        curY += secHeaderH;

        DrawGuideKeyCard(cardX, curY, cardW, keyCardH,
            GetInputDisplayName(k.ult1),
            "CHRONO AEGIS",
            "Slows down time and grants invulnerability for 4.5 seconds.",
            SKYBLUE, viewRect);
        curY += keyStep;

        DrawGuideKeyCard(cardX, curY, cardW, keyCardH,
            GetInputDisplayName(k.ult2),
            "NOVA PULSE",
            "Instantly clears enemy bullets, knocks foes back & breaks shields.",
            ORANGE, viewRect);
        curY += keyStep;

        DrawGuideKeyCard(cardX, curY, cardW, keyCardH,
            GetInputDisplayName(k.ult3),
            "AEGIS RESTORE",
            "Restores full HP, grants a shield, and gives 4.0s invulnerability.",
            GREEN, viewRect);
        curY += keyStep;

        DrawGuideKeyCard(cardX, curY, cardW, keyCardH,
            GetInputDisplayName(k.ult4),
            "HYPER LASER",
            "Fires a 2.2s piercing plasma beam that melts enemy shields.",
            MAGENTA, viewRect);
        curY += keyStep + secGap;

        DrawGuideSectionHeader(cardX, curY, cardW, "3. FIELD DROPS", GREEN, viewRect);
        curY += secHeaderH;

        DrawGuidePickupCard(cardX, curY, cardW, pickupCardH, 0,
            "HEALTH PACK  [HP]",
            "Restores a small amount of HP when collected.",
            GREEN, viewRect);
        curY += pickupStep;

        DrawGuidePickupCard(cardX, curY, cardW, pickupCardH, 1,
            "SHIELD CELL  [S]",
            "Grants or recharges your energy shield.",
            SKYBLUE, viewRect);
        curY += pickupStep;

        DrawGuidePickupCard(cardX, curY, cardW, pickupCardH, 2,
            "RAPID OVERCLOCK  [R]",
            "8 seconds of boosted fire rate and bullet speed.",
            ORANGE, viewRect);
        curY += pickupStep;

        DrawGuidePickupCard(cardX, curY, cardW, pickupCardH, 3,
            "TWIN BARREL  [2X]",
            "8 seconds of dual-cannon parallel fire.",
            GOLD, viewRect);
        curY += pickupStep + secGap;

        DrawGuideSectionHeader(cardX, curY, cardW, "4. COMBAT & BOSS MECHANICS", Color{ 110, 235, 255, 255 }, viewRect);
        curY += secHeaderH;

        DrawGuideMechanicCard(cardX, curY, cardW, mechCardH,
            "ENERGY SHIELD",
            "Absorbs 1 hit, clears nearby enemy bullets & knocks foes back.",
            "Grants brief invulnerability right after breaking.",
            SKYBLUE, viewRect);
        curY += mechStep;

        DrawGuideMechanicCard(cardX, curY, cardW, mechCardH,
            "APEX CORE  -  BOSS PHASE 2 OVERDRIVE",
            "At 50% HP, Boss enters a brief invulnerable energy charge.",
            "Ends in a shockwave that breaks your shield (triggers shield invuln).",
            RED, viewRect);
        curY += mechStep;

        DrawGuideMechanicCard(cardX, curY, cardW, mechCardH,
            "SHIELDED GUARDS & MERGED MEGA-SHIELD",
            "Guards orbit Boss to block fire; 2 guards link into a shared shield.",
            "Break both shields together, or cut through with Nova / Hyper Laser.",
            GOLD, viewRect);
        curY += mechStep + secGap;

        DrawGuideSectionHeader(cardX, curY, cardW, "5. SYSTEM & SHOWCASE SHORTCUTS", LIGHTGRAY, viewRect);
        curY += secHeaderH;

        DrawGuideKeyCard(cardX, curY, cardW, keyCardH,
            "ESC",
            "Pause / Back",
            "Pause combat anytime, or return to previous menu.",
            LIGHTGRAY, viewRect);
        curY += keyStep;

        DrawGuideKeyCard(cardX, curY, cardW, keyCardH,
            GetInputDisplayName(k.mute),
            "Quick Mute Audio",
            "Instantly mute or unmute background music and SFX.",
            GREEN, viewRect);
        curY += keyStep;

        DrawGuideKeyCard(cardX, curY, cardW, keyCardH,
            GetInputDisplayName(k.debug),
            "Telemetry & Hitboxes",
            "Toggle real-time FPS, entity counts, and collision hitboxes.",
            GREEN, viewRect);
        curY += keyStep;

        DrawGuideKeyCard(cardX, curY, cardW, keyCardH,
            GetInputDisplayName(k.demoGodMode),
            "God Mode",
            "Toggle invincibility for testing and demo showcase.",
            GOLD, viewRect);

        EndScissorMode();

        Rectangle sbTrack = { viewRect.x + viewRect.width + 12.0f, viewRect.y, 14.0f, viewRect.height };
        DrawVerticalScrollbar(11, activeSlider, sbTrack, contentHeight, howToPlayScroll, GREEN, uiEnabled);

        DrawGameText("Tip: All key badges above update automatically when you rebind keys.",
            px + 36, py + ph - 50, 15, GRAY);
    }

    if (DrawTechButton({ static_cast<float>(px + pw - 210), static_cast<float>(py + ph - 66), 178.0f, 44.0f },
        "BACK [ESC]", 17, SKYBLUE, false, uiEnabled)) {
        PlaySfx(audio, settings, audio.sfxUiClick);
        rebindingIndex = -1;
        activeSlider = -1;
        return true;
    }
    return false;
}

static int DrawEndScreenCardUI(bool victory, int score, const ArenaManager& arena) {
    DrawRectangle(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, Fade(BLACK, 0.65f));

    int cw = 540;
    int ch = 315;
    int cx = (SCREEN_WIDTH - cw) / 2;
    int cy = (SCREEN_HEIGHT - ch) / 2;
    Color theme = victory ? GOLD : RED;

    DrawTechPanel(cx, cy, cw, ch, Fade(Color{ 12, 16, 30, 255 }, 0.94f), theme);

    const char* heading = victory ? "VICTORY" : "MISSION FAILED";
    int headSize = victory ? 42 : 34;
    int hw = MeasureGameText(heading, headSize);
    DrawGameText(heading, (SCREEN_WIDTH - hw) / 2, cy + (victory ? 20 : 25), headSize, theme);

    DrawLine(cx + 35, cy + 74, cx + cw - 35, cy + 74, Fade(theme, 0.45f));

    int mins = static_cast<int>(arena.elapsedTime) / 60;
    int secs = static_cast<int>(arena.elapsedTime) % 60;
    DrawGameText(TextFormat("FINAL SCORE:      %d", score), cx + 95, cy + 98, 22, WHITE);
    DrawGameText(TextFormat("COMBAT TIME:      %02d:%02d", mins, secs), cx + 95, cy + 132, 22, SKYBLUE);
    DrawGameText(TextFormat("MINIONS CLEARED:  %d", arena.enemiesDefeated), cx + 95, cy + 166, 22, LIGHTGRAY);

    int action = 0;
    if (DrawTechButton({ static_cast<float>(cx + 55),  static_cast<float>(cy + 234), 205.0f, 48.0f }, "PLAY AGAIN [R]", 17, YELLOW)) action = 1;
    if (DrawTechButton({ static_cast<float>(cx + 280), static_cast<float>(cy + 234), 205.0f, 48.0f }, "MAIN MENU [B]", 17, SKYBLUE)) action = 2;
    return action;
}

// ============================================================
// 7. 主程式迴圈
// ============================================================
int main() {
    InitWindow(SCREEN_WIDTH, SCREEN_HEIGHT, "Phantom Dash - Deep Space Arena");
    SetTargetFPS(TARGET_FPS);
    SetExitKey(KEY_NULL);
    InitGameFont();

    GameSettings settings{};
    SynthAudio audio{};
    InitSynthAudio(audio, settings);

    GameState state = GameState::MENU;
    GameState settingsReturnState = GameState::MENU;
    int settingsTab = 0;
    int rebindingIndex = -1;
    int activeSlider = -1;
    float keybindScroll = 0.0f;
    float howToPlayScroll = 0.0f;
    bool shouldExit = false;

    bool sandboxMode = false;
    bool godMode = false;
    bool showDebug = false;

    SpaceBackground spaceBg;
    InitSpaceBackground(spaceBg);

    Player player{};
    UltimateSystem ult{};
    std::vector<Bullet> bullets;
    std::vector<Enemy> enemies;
    std::vector<Pickup> pickups;
    std::vector<Particle> particles;
    ScreenShake shake{};
    ArenaManager arena{};
    int score = 0;

    ResetGame(player, ult, bullets, enemies, pickups, particles, shake, arena, score, sandboxMode, godMode);

    while (!WindowShouldClose() && !shouldExit) {
        float dt = GetFrameTime();
        bool suppressSettingsClick = false;

        // 依目前狀態自動切換主選單環境配樂 / 戰鬥高速配樂
        bool wantBattleBgm = (state == GameState::PLAYING) ||
            (state == GameState::PAUSED) ||
            (state == GameState::SETTINGS && settingsReturnState == GameState::PAUSED);
        UpdateMusicTrack(audio, wantBattleBgm);

        bool muteIsMouse = (settings.keys.mute >= INPUT_MOUSE_BASE);
        if (rebindingIndex == -1 && state != GameState::SETTINGS &&
            (state == GameState::PLAYING || !muteIsMouse) &&
            IsInputPressed(settings.keys.mute)) {
            settings.muted = !settings.muted;
            ApplyAudioVolumes(audio, settings);
        }

        // --- UPDATE ---
        if (state == GameState::MENU) {
            UpdateSpaceBackground(spaceBg, dt, false);
            if (IsKeyPressed(KEY_ENTER)) {
                PlaySfx(audio, settings, audio.sfxUiClick);
                sandboxMode = false;
                ResetGame(player, ult, bullets, enemies, pickups, particles, shake, arena, score, sandboxMode, godMode);
                state = GameState::PLAYING;
            }
            else if (IsKeyPressed(KEY_TAB)) {
                PlaySfx(audio, settings, audio.sfxUiClick);
                sandboxMode = true;
                ResetGame(player, ult, bullets, enemies, pickups, particles, shake, arena, score, sandboxMode, godMode);
                state = GameState::PLAYING;
            }
        }
        else if (state == GameState::SETTINGS) {
            UpdateSpaceBackground(spaceBg, dt * 0.45f, false);

            if (rebindingIndex != -1) {
                if (IsKeyPressed(KEY_ESCAPE)) {
                    rebindingIndex = -1;
                    suppressSettingsClick = true;
                }
                else {
                    int newInput = CaptureAnyPressedInputForRebind();
                    if (newInput != 0) {
                        int* targetSlot = GetKeyBindingSlot(settings.keys, rebindingIndex);
                        int oldInput = *targetSlot;
                        for (int i = 0; i < KEYBIND_COUNT; ++i) {
                            if (i == rebindingIndex) continue;
                            int* other = GetKeyBindingSlot(settings.keys, i);
                            if (*other == newInput) {
                                *other = oldInput;
                            }
                        }
                        *targetSlot = newInput;
                        rebindingIndex = -1;
                        suppressSettingsClick = true;
                        PlaySfx(audio, settings, audio.sfxUiClick);
                    }
                }
            }
            else if (IsKeyPressed(KEY_ESCAPE)) {
                activeSlider = -1;
                PlaySfx(audio, settings, audio.sfxUiClick);
                state = settingsReturnState;
            }
        }
        else if (state == GameState::PLAYING) {
            if (IsInputPressed(settings.keys.debug)) {
                showDebug = !showDebug;
            }

            if (IsKeyPressed(KEY_ESCAPE)) {
                state = GameState::PAUSED;
            }
            else if (arena.bossDying) {
                UpdateSpaceBackground(spaceBg, dt * 0.3f, true);
                UpdateParticles(particles, dt);

                arena.bossDeathTimer -= dt;
                arena.bossExplosionTick -= dt;
                if (arena.bossExplosionTick <= 0.0f) {
                    arena.bossExplosionTick = 0.22f;
                    Vector2 blastPos = {
                        BOSS_POS_X + static_cast<float>(GetRandomValue(-85, 85)),
                        BOSS_POS_Y + static_cast<float>(GetRandomValue(-70, 70))
                    };
                    Color blastCol = (GetRandomValue(0, 1) == 0) ? GOLD : ORANGE;
                    SpawnParticles(particles, blastPos, 28, 90.0f, 360.0f, 4.0f, 9.0f, 0.35f, 0.75f, blastCol);
                    SpawnParticles(particles, blastPos, 14, 60.0f, 240.0f, 3.0f, 6.5f, 0.25f, 0.55f, WHITE);
                    TriggerShake(shake, 8.5f, 0.22f);
                    PlaySfx(audio, settings, audio.sfxExplosion);
                }

                if (arena.bossDeathTimer <= 0.0f) {
                    Enemy* boss = FindActiveBoss(enemies);
                    if (boss != nullptr) {
                        boss->active = false;
                        score += boss->scoreValue;
                    }
                    enemies.clear();

                    SpawnParticles(particles, { BOSS_POS_X, BOSS_POS_Y }, 110, 120.0f, 560.0f, 4.5f, 11.0f, 0.65f, 1.35f, GOLD);
                    SpawnParticles(particles, { BOSS_POS_X, BOSS_POS_Y }, 70, 90.0f, 420.0f, 4.0f, 9.5f, 0.55f, 1.15f, MAGENTA);
                    SpawnParticles(particles, { BOSS_POS_X, BOSS_POS_Y }, 45, 80.0f, 320.0f, 3.5f, 8.0f, 0.45f, 0.95f, WHITE);
                    TriggerShake(shake, 16.0f, 0.6f);
                    PlaySfx(audio, settings, audio.sfxBossExplosion);

                    arena.bossDying = false;
                    if (!sandboxMode) {
                        state = GameState::WIN;
                    }
                }
            }
            else if (arena.playerDying) {
                UpdateSpaceBackground(spaceBg, dt * 0.25f, false);
                UpdateParticles(particles, dt);
                UpdateBullets(bullets, dt * 0.25f);
                UpdateEnemies(enemies, player.pos, bullets, dt * 0.25f);

                arena.playerDeathTimer -= dt;
                player.invulnTimer = arena.playerDeathTimer;

                if (arena.playerDeathTimer <= 0.75f && !arena.playerSecondBlastDone) {
                    arena.playerSecondBlastDone = true;
                    SpawnParticles(particles, player.pos, 95, 130.0f, 520.0f, 4.5f, 10.5f, 0.55f, 1.25f, SKYBLUE);
                    SpawnParticles(particles, player.pos, 55, 90.0f, 380.0f, 4.0f, 8.5f, 0.45f, 1.0f, ORANGE);
                    SpawnParticles(particles, player.pos, 35, 70.0f, 260.0f, 3.0f, 7.0f, 0.35f, 0.8f, WHITE);
                    TriggerShake(shake, 15.0f, 0.5f);
                    PlaySfx(audio, settings, audio.sfxBossExplosion);
                }

                if (arena.playerDeathTimer <= 0.0f) {
                    arena.playerDying = false;
                    state = GameState::GAME_OVER;
                }
            }
            else {
                arena.elapsedTime += dt;

                if (IsInputPressed(settings.keys.demoGodMode)) {
                    godMode = !godMode;
                }
                if (IsInputPressed(settings.keys.demoSpawnPickups)) {
                    SpawnAllPickupsForTest(pickups, player.pos);
                }
                if (IsInputPressed(settings.keys.demoFullUlt)) {
                    RefillUltimateForTest(ult);
                    player.ultInvulnTimer = 0.0f;
                }

                if (sandboxMode) {
                    if (IsInputPressed(settings.keys.demoSpawnChaser)) {
                        SpawnEnemyAtEdge(enemies, EnemyType::CHASER);
                    }
                    if (IsInputPressed(settings.keys.demoSpawnSniper)) {
                        SpawnEnemyAtEdge(enemies, EnemyType::SNIPER);
                    }
                    if (IsInputPressed(settings.keys.demoSpawnGuard) && CountActiveGuards(enemies) < GUARD_MAX_ACTIVE) {
                        SpawnBossGuard(enemies);
                    }
                    if (IsInputPressed(settings.keys.demoBossPhase2)) {
                        Enemy* boss = FindActiveBoss(enemies);
                        if (boss == nullptr) {
                            SpawnBoss(enemies);
                            arena.phase2Announced = false;
                        }
                        else if (boss->hp > boss->maxHp / 2) {
                            boss->hp = boss->maxHp / 2;
                        }
                    }
                    if (IsInputPressed(settings.keys.demoFullHealOrGuard)) {
                        player.hp = player.maxHp;
                        player.shieldLayers = player.maxShieldLayers;
                    }
                    if (IsInputPressed(settings.keys.demoClearArena)) {
                        enemies.clear();
                        bullets.clear();
                        particles.clear();
                        arena.phase2Announced = false;
                        arena.bossShockwaveActive = false;
                    }
                }
                else {
                    if (IsInputPressed(settings.keys.demoBossPhase2)) {
                        Enemy* boss = FindActiveBoss(enemies);
                        if (boss != nullptr && boss->hp > boss->maxHp / 2) {
                            boss->hp = boss->maxHp / 2;
                        }
                    }
                    if (IsInputPressed(settings.keys.demoFullHealOrGuard) && CountActiveGuards(enemies) < GUARD_MAX_ACTIVE) {
                        SpawnBossGuard(enemies);
                    }
                }

                UpdateUltimateWheelInput(ult, settings.keys);
                bool wheelOpen = IsUltimateWheelOpen(ult);

                float simScale = wheelOpen ? ULT_WHEEL_TIME_SCALE : 1.0f;
                float chronoScale = GetUltimateTimeScale(ult);
                float totalSlow = simScale * chronoScale;

                float playerMoveDt = dt * simScale;
                float skillCdDt = dt * totalSlow;
                float playerRealDt = dt * simScale;
                float bulletDt = dt * totalSlow;
                float enemyDt = dt * totalSlow;
                float pickupDt = dt * simScale;
                float ultActiveDt = dt * simScale;
                float arenaDt = dt * totalSlow;

                const Enemy* bossPtr = FindActiveBoss(enemies);
                bool bossPhase2 = (bossPtr != nullptr && bossPtr->bossPhase == 2);
                UpdateSpaceBackground(spaceBg, dt * totalSlow, bossPhase2);

                bool allowShooting = !wheelOpen && !IsUltimateChannelingLaser(ult);
                bool allowUltCast = !wheelOpen;
                bool ultReady = IsUltimateReady(ult);
                Color ultColor = GetSelectedUltimateColor(ult);

                bool wasDashing = player.isDashing;
                size_t prevBullets = bullets.size();
                UpdatePlayer(player, bullets, settings.keys, playerMoveDt, skillCdDt, playerRealDt,
                    allowShooting, ultReady, ultColor);

                if (!wasDashing && player.isDashing) {
                    SpawnParticles(particles, player.pos, 14, 90.0f, 250.0f, 2.2f, 4.5f, 0.18f, 0.38f, SKYBLUE);
                    PlaySfx(audio, settings, audio.sfxDash);
                }
                if (bullets.size() > prevBullets) {
                    PlaySfx(audio, settings, audio.sfxShoot);
                }

                std::vector<bool> enemyAliveBeforeUlt(enemies.size(), false);
                for (size_t i = 0; i < enemies.size(); ++i) {
                    enemyAliveBeforeUlt[i] = enemies[i].active;
                }

                bool wasChrono = (ult.chronoTimer > 0.0f);
                bool wasNova = ult.novaActive;
                bool wasRestore = (ult.restoreTimer > 0.0f);
                bool wasLaser = (ult.laserTimer > 0.0f);
                UpdateUltimate(ult, player, bullets, enemies, pickups, settings.keys,
                    score, ultActiveDt, skillCdDt, allowUltCast);

                bool startedChrono = (!wasChrono && ult.chronoTimer > 0.0f);
                bool startedNova = (!wasNova && ult.novaActive);
                bool startedRestore = (!wasRestore && ult.restoreTimer > 0.0f);
                bool startedLaser = (!wasLaser && ult.laserTimer > 0.0f);

                if (startedChrono || startedNova || startedRestore || startedLaser) {
                    TriggerShake(shake, startedNova ? 9.5f : 6.5f, startedNova ? 0.30f : 0.22f);
                    SpawnParticles(particles, player.pos, 24, 110.0f, 320.0f, 3.0f, 5.8f, 0.28f, 0.56f, ultColor);
                    if (startedNova) {
                        PlaySfx(audio, settings, audio.sfxShockwave);
                    }
                    else if (startedChrono) {
                        PlaySfx(audio, settings, audio.sfxUltimate);
                        arena.chronoTickTimer = 0.0f;
                        arena.chronoTickToggle = false;
                    }
                    else if (startedRestore) {
                        PlaySfx(audio, settings, audio.sfxUltimate);
                    }
                }

                // 大招 1（Chrono Aegis）持續期間：每 0.45 秒交替播放「滴—答」聲
                if (ult.chronoTimer > 0.0f) {
                    arena.chronoTickTimer -= ultActiveDt;
                    if (arena.chronoTickTimer <= 0.0f) {
                        arena.chronoTickTimer = 0.45f;
                        PlaySfx(audio, settings, arena.chronoTickToggle ? audio.sfxChronoTock : audio.sfxChronoTick);
                        arena.chronoTickToggle = !arena.chronoTickToggle;
                    }
                }
                else {
                    arena.chronoTickTimer = 0.0f;
                    arena.chronoTickToggle = false;
                }

                // 大招 4（Hyper Laser）持續期間：微幅震動與連續滋滋聲
                if (IsUltimateChannelingLaser(ult)) {
                    TriggerShake(shake, 1.5f, 0.08f);
                    if (audio.ready && !settings.muted && settings.masterVolume > 0.001f && settings.sfxVolume > 0.001f) {
                        if (!IsSoundPlaying(audio.sfxLaserLoop)) {
                            PlaySound(audio.sfxLaserLoop);
                        }
                    }
                }

                for (size_t i = 0; i < enemies.size(); ++i) {
                    if (enemyAliveBeforeUlt[i] && !enemies[i].active && enemies[i].type != EnemyType::BOSS) {
                        ++arena.enemiesDefeated;
                        SpawnEnemyDeathParticles(particles, shake, enemies[i]);
                        PlaySfx(audio, settings, audio.sfxExplosion);
                    }
                }

                UpdateBullets(bullets, bulletDt);
                UpdateEnemies(enemies, player.pos, bullets, enemyDt);

                int activePickupsBefore = 0;
                for (const auto& p : pickups) {
                    if (p.active && p.lifeTimer > pickupDt) ++activePickupsBefore;
                }
                UpdatePickups(pickups, player, pickupDt, settings.magnetAssist);
                if (static_cast<int>(pickups.size()) < activePickupsBefore) {
                    SpawnParticles(particles, player.pos, 14, 80.0f, 230.0f, 2.5f, 4.8f, 0.22f, 0.44f, GOLD);
                    PlaySfx(audio, settings, audio.sfxPickup);
                }

                UpdateArena(arena, enemies, pickups, particles, shake, audio, settings, sandboxMode, arenaDt, dt);

                Enemy* activeBoss = FindActiveBoss(enemies);
                if (activeBoss != nullptr && activeBoss->phase2ShockwavePending) {
                    activeBoss->phase2ShockwavePending = false;
                    arena.bossShockwaveActive = true;
                    arena.bossShockwaveRadius = BOSS_RADIUS;
                    arena.bossShockwaveHitPlayer = false;
                    TriggerShake(shake, 11.0f, 0.38f);
                    SpawnParticles(particles, activeBoss->pos, 60, 160.0f, 480.0f, 4.0f, 8.5f, 0.45f, 0.85f, GOLD);
                    PlaySfx(audio, settings, audio.sfxShockwave);
                }
                if (arena.bossShockwaveActive) {
                    arena.bossShockwaveRadius += 1550.0f * dt * totalSlow;
                    if (!arena.bossShockwaveHitPlayer) {
                        float dx = player.pos.x - BOSS_POS_X;
                        float dy = player.pos.y - BOSS_POS_Y;
                        if (dx * dx + dy * dy <= arena.bossShockwaveRadius * arena.bossShockwaveRadius) {
                            arena.bossShockwaveHitPlayer = true;
                            if (!godMode && player.shieldLayers > 0) {
                                player.shieldLayers = 0;
                                player.invulnTimer = PLAYER_SHIELD_BREAK_INVULN;
                                player.shieldBreakWaveTimer = PLAYER_SHIELD_BREAK_WAVE_TIME;
                                player.shieldBreakOrigin = player.pos;
                                TriggerShieldBreakBlast(player.pos, bullets, enemies, particles, shake, audio, settings);
                            }
                        }
                    }
                    if (arena.bossShockwaveRadius > 1550.0f) {
                        arena.bossShockwaveActive = false;
                    }
                }

                // 碰撞判定：玩家子彈 vs 敵人
                bool mergedShield = HasMergedGuardShield(enemies);
                for (auto& b : bullets) {
                    if (!b.active || !b.fromPlayer) continue;

                    if (mergedShield && TryBlockWithMergedShield(enemies, b.pos, b.damage)) {
                        b.active = false;
                        SpawnParticles(particles, b.pos, 8, 80.0f, 230.0f, 2.2f, 4.2f, 0.16f, 0.32f, GOLD);
                        PlaySfx(audio, settings, audio.sfxShieldBlock);
                        mergedShield = HasMergedGuardShield(enemies);
                        continue;
                    }

                    for (auto& e : enemies) {
                        if (!e.active) continue;

                        if (!mergedShield && e.type == EnemyType::SHIELDED_GUARD && e.shieldHp > 0) {
                            if (TryBlockWithShield(e, b.pos, b.damage)) {
                                b.active = false;
                                SpawnParticles(particles, b.pos, 7, 70.0f, 210.0f, 2.0f, 3.8f, 0.14f, 0.30f, SKYBLUE);
                                PlaySfx(audio, settings, audio.sfxShieldBlock);
                                break;
                            }
                        }

                        if (CheckCollisionCircles(b.pos, b.radius, e.pos, e.radius)) {
                            b.active = false;
                            if (IsEnemyInvulnerable(e)) {
                                SpawnParticles(particles, b.pos, 6, 80.0f, 220.0f, 2.0f, 4.0f, 0.14f, 0.28f, GOLD);
                                PlaySfx(audio, settings, audio.sfxShieldBlock);
                                break;
                            }

                            e.hp -= b.damage;
                            e.hitFlashTimer = 0.08f;
                            AddUltimateEnergy(ult, ULT_ENERGY_ON_HIT);
                            SpawnParticles(particles, b.pos, 5, 60.0f, 180.0f, 2.0f, 3.6f, 0.14f, 0.26f, b.color);
                            PlaySfx(audio, settings, audio.sfxHit);

                            if (e.hp <= 0) {
                                if (e.type == EnemyType::BOSS) {
                                    e.hp = 0;
                                }
                                else {
                                    e.active = false;
                                    score += e.scoreValue;
                                    ++arena.enemiesDefeated;
                                    SpawnEnemyDeathParticles(particles, shake, e);
                                    PlaySfx(audio, settings, audio.sfxExplosion);
                                    AddUltimateEnergy(ult, ULT_ENERGY_ON_KILL);
                                    MaybeSpawnEnemyDrop(pickups, e.pos, e.type == EnemyType::SHIELDED_GUARD);
                                    mergedShield = HasMergedGuardShield(enemies);
                                }
                            }
                            break;
                        }
                    }
                }

                Enemy* boss = FindActiveBoss(enemies);
                if (boss != nullptr && boss->hp <= 0 && !arena.bossDying) {
                    arena.bossDying = true;
                    arena.bossDeathTimer = 2.4f;
                    arena.bossExplosionTick = 0.0f;
                    arena.bossShockwaveActive = false;
                    ClearFrozenVisualEffects(ult, player);

                    for (const auto& b : bullets) {
                        if (b.active) {
                            SpawnParticles(particles, b.pos, 3, 40.0f, 130.0f, 2.0f, 3.8f, 0.2f, 0.42f, b.color);
                        }
                    }
                    bullets.clear();

                    for (auto& e : enemies) {
                        if (e.active && e.type != EnemyType::BOSS) {
                            SpawnEnemyDeathParticles(particles, shake, e);
                            e.active = false;
                        }
                    }
                }

                // 碰撞判定：敵人子彈 vs 玩家
                if (!arena.bossDying && !godMode && !IsPlayerInvincible(player)) {
                    for (auto& b : bullets) {
                        if (!b.active || b.fromPlayer) continue;
                        if (CheckCollisionCircles(b.pos, b.radius, player.pos, player.radius)) {
                            b.active = false;
                            if (DamagePlayer(player, b.damage)) {
                                TriggerShieldBreakBlast(player.pos, bullets, enemies, particles, shake, audio, settings);
                            }
                            else {
                                SpawnParticles(particles, player.pos, 16, 90.0f, 260.0f, 2.5f, 5.2f, 0.22f, 0.45f, RED);
                                TriggerShake(shake, 6.0f, 0.20f);
                                PlaySfx(audio, settings, audio.sfxExplosion);
                            }
                            break;
                        }
                    }
                }

                // 碰撞判定：敵人本體 vs 玩家
                if (!arena.bossDying) {
                    for (auto& e : enemies) {
                        if (!e.active) continue;
                        if (CheckCollisionCircles(player.pos, player.radius, e.pos, e.radius)) {
                            if (!player.isDashing) {
                                if (godMode) {
                                    if (e.type == EnemyType::CHASER) {
                                        ApplyEnemyKnockback(e, player.pos);
                                    }
                                }
                                else if (!IsPlayerInvincible(player)) {
                                    bool shieldBroke = DamagePlayer(player, e.contactDamage);
                                    if (shieldBroke) {
                                        TriggerShieldBreakBlast(player.pos, bullets, enemies, particles, shake, audio, settings);
                                    }
                                    else {
                                        SpawnParticles(particles, player.pos, 14, 90.0f, 250.0f, 2.5f, 4.8f, 0.20f, 0.42f, RED);
                                        TriggerShake(shake, 5.5f, 0.18f);
                                        PlaySfx(audio, settings, audio.sfxExplosion);
                                        if (e.type == EnemyType::CHASER) {
                                            ApplyEnemyKnockback(e, player.pos);
                                        }
                                    }
                                }
                            }
                        }
                    }
                }

                UpdateParticles(particles, dt * totalSlow);

                if (player.hp <= 0 && !arena.playerDying) {
                    arena.playerDying = true;
                    arena.playerDeathTimer = 1.55f;
                    arena.playerSecondBlastDone = false;
                    ClearFrozenVisualEffects(ult, player);

                    SpawnParticles(particles, player.pos, 40, 80.0f, 300.0f, 3.0f, 7.0f, 0.35f, 0.75f, ORANGE);
                    SpawnParticles(particles, player.pos, 25, 60.0f, 220.0f, 2.5f, 5.5f, 0.25f, 0.6f, WHITE);
                    TriggerShake(shake, 9.5f, 0.32f);
                    PlaySfx(audio, settings, audio.sfxExplosion);
                }
            }
        }
        else if (state == GameState::PAUSED) {
            if (IsKeyPressed(KEY_ESCAPE)) {
                state = GameState::PLAYING;
            }
            else if (IsKeyPressed(KEY_R)) {
                ResetGame(player, ult, bullets, enemies, pickups, particles, shake, arena, score, sandboxMode, godMode);
                state = GameState::PLAYING;
            }
            else if (IsKeyPressed(KEY_B)) {
                state = GameState::MENU;
            }
        }
        else if (state == GameState::GAME_OVER || state == GameState::WIN) {
            UpdateSpaceBackground(spaceBg, dt * 0.35f, false);
            UpdateParticles(particles, dt * 0.6f);
            if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_R)) {
                ResetGame(player, ult, bullets, enemies, pickups, particles, shake, arena, score, sandboxMode, godMode);
                state = GameState::PLAYING;
            }
            else if (IsKeyPressed(KEY_B)) {
                state = GameState::MENU;
            }
        }

        // 確保離開雷射、暫停、靜音或進入死亡演出時，雷射滋滋聲立即停止
        bool laserShouldSound = (state == GameState::PLAYING) &&
            !arena.bossDying && !arena.playerDying &&
            IsUltimateChannelingLaser(ult) &&
            !settings.muted &&
            settings.masterVolume > 0.001f &&
            settings.sfxVolume > 0.001f;
        if (!laserShouldSound && audio.ready && IsSoundPlaying(audio.sfxLaserLoop)) {
            StopSound(audio.sfxLaserLoop);
        }

        Vector2 shakeOffset = (state == GameState::PLAYING || state == GameState::GAME_OVER || state == GameState::WIN)
            ? UpdateAndGetShakeOffset(shake, dt)
            : Vector2{ 0.0f, 0.0f };

        Camera2D camera{};
        camera.offset = shakeOffset;
        camera.target = { 0.0f, 0.0f };
        camera.rotation = 0.0f;
        camera.zoom = 1.0f;

        // --- DRAW ---
        BeginDrawing();
        DrawSpaceBackground(spaceBg);

        if (state == GameState::MENU) {
            int menuAction = DrawMainMenuUI();
            if (menuAction == 1) {
                PlaySfx(audio, settings, audio.sfxUiClick);
                sandboxMode = false;
                ResetGame(player, ult, bullets, enemies, pickups, particles, shake, arena, score, sandboxMode, godMode);
                state = GameState::PLAYING;
            }
            else if (menuAction == 2) {
                PlaySfx(audio, settings, audio.sfxUiClick);
                sandboxMode = true;
                ResetGame(player, ult, bullets, enemies, pickups, particles, shake, arena, score, sandboxMode, godMode);
                state = GameState::PLAYING;
            }
            else if (menuAction == 3) {
                PlaySfx(audio, settings, audio.sfxUiClick);
                settingsReturnState = GameState::MENU;
                state = GameState::SETTINGS;
            }
            else if (menuAction == 4) {
                shouldExit = true;
            }
        }
        else if (state == GameState::SETTINGS) {
            if (DrawSettingsScreenUI(settings, audio, settingsTab, rebindingIndex, activeSlider,
                keybindScroll, howToPlayScroll, suppressSettingsClick)) {
                state = settingsReturnState;
            }
        }
        else {
            DrawUltimateBackdrop(ult);

            bool hidePlayer = (state == GameState::GAME_OVER) || (arena.playerDying && arena.playerSecondBlastDone);

            BeginMode2D(camera);
            DrawPickups(pickups);
            DrawEnemies(enemies);
            DrawBullets(bullets);
            DrawParticles(particles);

            if (arena.bossShockwaveActive) {
                DrawCircleLines(static_cast<int>(BOSS_POS_X), static_cast<int>(BOSS_POS_Y),
                    arena.bossShockwaveRadius, RED);
                DrawCircleLines(static_cast<int>(BOSS_POS_X), static_cast<int>(BOSS_POS_Y),
                    arena.bossShockwaveRadius - 6.0f, GOLD);
                DrawCircleLines(static_cast<int>(BOSS_POS_X), static_cast<int>(BOSS_POS_Y),
                    arena.bossShockwaveRadius - 12.0f, WHITE);
            }

            if (!hidePlayer) {
                if (state != GameState::WIN) {
                    DrawUltimateEffects(ult, player);
                }
                DrawPlayer(player);
            }

            if (godMode && !hidePlayer) {
                float pulse = 2.0f * std::sin(static_cast<float>(GetTime()) * 10.0f);
                DrawCircleLines(static_cast<int>(player.pos.x), static_cast<int>(player.pos.y),
                    player.radius + 14.0f + pulse, GOLD);
            }

            if (showDebug) {
                DrawDebugHitboxes(player, hidePlayer, bullets, enemies, pickups);
            }
            EndMode2D();

            DrawHUD(player, arena, enemies, score, settings, sandboxMode, godMode, showDebug);
            DrawUltimateHUD(ult, settings.keys);
            DrawUltimateWheel(ult);

            if (showDebug) {
                DrawDebugTelemetryPanel(bullets, enemies, particles, settings.keys);
            }

            if (state == GameState::PLAYING) {
                DrawSciFiCrosshair(GetMousePosition(), IsUltimateReady(ult));
            }
            else if (state == GameState::PAUSED) {
                DrawRectangle(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, Fade(BLACK, 0.58f));
                int pw = 380;
                int ph = 320;
                int px = (SCREEN_WIDTH - pw) / 2;
                int py = (SCREEN_HEIGHT - ph) / 2;
                DrawTechPanel(px, py, pw, ph, Fade(Color{ 12, 16, 30, 255 }, 0.94f), SKYBLUE);

                int titleW = MeasureGameText("SYSTEM PAUSED", 30);
                DrawGameText("SYSTEM PAUSED", (SCREEN_WIDTH - titleW) / 2, py + 22, 30, WHITE);

                float bx = static_cast<float>(px + 45);
                float bw = static_cast<float>(pw - 90);
                if (DrawTechButton({ bx, static_cast<float>(py + 76),  bw, 46.0f }, "RESUME [ESC]", 18, SKYBLUE)) {
                    PlaySfx(audio, settings, audio.sfxUiClick);
                    state = GameState::PLAYING;
                }
                if (DrawTechButton({ bx, static_cast<float>(py + 134), bw, 46.0f }, "SETTINGS", 18, GREEN)) {
                    PlaySfx(audio, settings, audio.sfxUiClick);
                    settingsReturnState = GameState::PAUSED;
                    state = GameState::SETTINGS;
                }
                if (DrawTechButton({ bx, static_cast<float>(py + 192), bw, 46.0f }, "RESTART [R]", 18, YELLOW)) {
                    PlaySfx(audio, settings, audio.sfxUiClick);
                    ResetGame(player, ult, bullets, enemies, pickups, particles, shake, arena, score, sandboxMode, godMode);
                    state = GameState::PLAYING;
                }
                if (DrawTechButton({ bx, static_cast<float>(py + 250), bw, 46.0f }, "MAIN MENU [B]", 18, ORANGE)) {
                    PlaySfx(audio, settings, audio.sfxUiClick);
                    state = GameState::MENU;
                }
            }
            else if (state == GameState::GAME_OVER) {
                int endAct = DrawEndScreenCardUI(false, score, arena);
                if (endAct == 1) {
                    PlaySfx(audio, settings, audio.sfxUiClick);
                    ResetGame(player, ult, bullets, enemies, pickups, particles, shake, arena, score, sandboxMode, godMode);
                    state = GameState::PLAYING;
                }
                else if (endAct == 2) {
                    PlaySfx(audio, settings, audio.sfxUiClick);
                    state = GameState::MENU;
                }
            }
            else if (state == GameState::WIN) {
                int endAct = DrawEndScreenCardUI(true, score, arena);
                if (endAct == 1) {
                    PlaySfx(audio, settings, audio.sfxUiClick);
                    ResetGame(player, ult, bullets, enemies, pickups, particles, shake, arena, score, sandboxMode, godMode);
                    state = GameState::PLAYING;
                }
                else if (endAct == 2) {
                    PlaySfx(audio, settings, audio.sfxUiClick);
                    state = GameState::MENU;
                }
            }
        }

        EndDrawing();
    }

    UnloadSynthAudio(audio);
    UnloadGameFont();
    CloseWindow();
    return 0;
}
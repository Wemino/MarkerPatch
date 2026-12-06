#pragma once
#include "patch.h"
#include <algorithm>
#include <cmath>

enum class Footstep : BYTE { None, Walk, Run, Stomp };

struct FootstepAudio {
    BYTE bass = 95;
    BYTE treble = 130;
};

// Measure each stereo channel separately so out-of-phase sounds retain their texture.
// A slow envelope tracks the ambient mix and lets short transients drive the steps.
class FootstepAudioMeter {
    float lowPass[2]{};
    float previous[2]{};
    float background = 128;
    float previousLevel = 0;
    bool ready = false;

public:
    FootstepAudio measure(const short* stereo, unsigned frames, bool& onset) {
        onset = false;
        if (!frames) return {};
        float lowEnergy = 0, edgeEnergy = 0, energy = 0;
        for (unsigned frame = 0; frame < frames; ++frame) {
            for (unsigned channel = 0; channel < 2; ++channel) {
                const float sample = stereo ? float(stereo[frame * 2 + channel]) : 0.0f;
                lowPass[channel] += 0.055f * (sample - lowPass[channel]);
                const float edge = sample - previous[channel];
                previous[channel] = sample;
                lowEnergy += lowPass[channel] * lowPass[channel];
                edgeEnergy += edge * edge;
                energy += sample * sample;
            }
        }
        const float level = std::sqrt(energy / (2 * frames));
        onset = ready && level > background * 1.45f + 90 && level > previousLevel * 1.16f;
        background += 0.06f * (level - background);
        previousLevel = level;
        ready = true;
        if (level < 90) return {};

        // The motor balance follows the sound continuously, without guessing material names.
        const float bass = std::sqrt(lowEnergy / energy);
        const float treble = std::sqrt(edgeEnergy / energy);
        return {BYTE(std::clamp(45 + 150 * bass, 45.0f, 195.0f)),
                BYTE(std::clamp(30 + 390 * treble, 30.0f, 255.0f))};
    }
};

inline XINPUT_VIBRATION footstep_vibration(Footstep action, FootstepAudio sound, DWORD age) {
    constexpr unsigned duration = 150;
    if (action != Footstep::Stomp || age >= duration) return {};
    const auto decay = [](unsigned amplitude, unsigned remaining, unsigned length) {
        return WORD(amplitude * 257 * remaining * remaining / (length * length));
    };
    return {decay((sound.bass + 255) / 2, duration - age, duration),
            age < 45 ? decay(sound.treble, 45 - age, 45) : WORD(0)};
}

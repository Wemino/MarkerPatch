#pragma once
#include "patch.h"

enum class DamageFeedback : BYTE { None, Impact, Explosion, Fire };

inline DamageFeedback damage_feedback_type(DWORD flags) {
    // Player damage packet means-of-death flags at +0x54.
    if (flags & 0x8) return DamageFeedback::Explosion;
    if (flags & 0x100) return DamageFeedback::Fire;
    return DamageFeedback::Impact;
}

inline XINPUT_VIBRATION damage_vibration(DamageFeedback type, DWORD age, BYTE strength) {
    unsigned low = 0, high = 0;
    switch (type) {
    case DamageFeedback::Impact:
        if (age < 85) {
            low = 115 * (85 - age) / 85;
            high = 220 * (85 - age) / 85;
        }
        break;
    case DamageFeedback::Explosion:
        if (age < 310) {
            low = 255 * (310 - age) / 310;
            high = age < 75 ? 190 * (75 - age) / 75 : 0;
        }
        break;
    case DamageFeedback::Fire:
        if (age < 360) {
            low = 40 * (360 - age) / 360;
            const unsigned phase = age % 70;
            const unsigned rise = phase < 12 ? phase * 9 : 108;
            const unsigned fall = phase < 12 ? 108 : (70 - phase) * (70 - phase) * 108 / (58 * 58);
            high = (30 + (rise < fall ? rise : fall)) * (360 - age) / 360;
        }
        break;
    case DamageFeedback::None:
        break;
    }
    return {WORD(low * strength), WORD(high * strength)};
}

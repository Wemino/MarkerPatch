#pragma once
#include <windows.h>
#include <xinput.h>
#include <algorithm>
#include <array>

// Report ID plus the USB feedback payload. Windows may require extra padding
// up to the device's OutputReportByteLength.
using EffectReport = std::array<BYTE, 48>;

inline SHORT axis(BYTE value) {
    return static_cast<SHORT>((int(value) - 128) * (value < 128 ? 256 : 258));
}

inline bool decode(const BYTE* bytes, DWORD count, XINPUT_GAMEPAD& pad) {
    if (count != 64 || bytes[0] != 1) return false;
    constexpr WORD up = XINPUT_GAMEPAD_DPAD_UP, down = XINPUT_GAMEPAD_DPAD_DOWN;
    constexpr WORD left = XINPUT_GAMEPAD_DPAD_LEFT, right = XINPUT_GAMEPAD_DPAD_RIGHT;
    constexpr WORD hats[] = {up, up | right, right, down | right, down, down | left, left, up | left};
    const BYTE hat = bytes[8] & 15;
    pad = {};
    if (hat < 8) pad.wButtons = hats[hat];
    constexpr WORD buttons[] = {
        XINPUT_GAMEPAD_X, XINPUT_GAMEPAD_A, XINPUT_GAMEPAD_B, XINPUT_GAMEPAD_Y,
        XINPUT_GAMEPAD_LEFT_SHOULDER, XINPUT_GAMEPAD_RIGHT_SHOULDER, 0, 0,
        XINPUT_GAMEPAD_BACK, XINPUT_GAMEPAD_START,
        XINPUT_GAMEPAD_LEFT_THUMB, XINPUT_GAMEPAD_RIGHT_THUMB
    };
    const unsigned mask = (bytes[8] >> 4) | (unsigned(bytes[9]) << 4);
    for (unsigned i = 0; i < std::size(buttons); ++i)
        if (mask & (1u << i)) pad.wButtons |= buttons[i];
    pad.sThumbLX = axis(bytes[1]);
    pad.sThumbLY = static_cast<SHORT>(-1 - axis(bytes[2]));
    pad.sThumbRX = axis(bytes[3]);
    pad.sThumbRY = static_cast<SHORT>(-1 - axis(bytes[4]));
    if (bytes[2] == 128) pad.sThumbLY = 0;
    if (bytes[4] == 128) pad.sThumbRY = 0;
    pad.bLeftTrigger = bytes[5];
    pad.bRightTrigger = bytes[6];
    return true;
}

inline void trigger_vibration(BYTE* trigger, unsigned start, unsigned force, BYTE frequency) {
    trigger[0] = 0x26;
    const unsigned zones = (0x3FFu << start) & 0x3FFu;
    trigger[1] = BYTE(zones);
    trigger[2] = BYTE(zones >> 8);
    unsigned strengths = 0;
    for (unsigned zone = start; zone < 10; ++zone)
        strengths |= (force - 1) << (3 * zone);
    for (unsigned i = 0; i < 4; ++i)
        trigger[3 + i] = BYTE(strengths >> (8 * i));
    trigger[9] = frequency;
}

inline EffectReport effects(bool active, XINPUT_VIBRATION vibration,
                            XINPUT_GAMEPAD pad = {}, bool selectionPulse = false) {
    EffectReport report{};
    report[0] = 2;
    report[1] = 0x0F;
    report[3] = active ? BYTE(vibration.wRightMotorSpeed >> 8) : 0;
    report[4] = active ? BYTE(vibration.wLeftMotorSpeed >> 8) : 0;
    report[11] = report[22] = 5; // Release both triggers.
    if (active && pad.bLeftTrigger > XINPUT_GAMEPAD_TRIGGER_THRESHOLD) {
        report[22] = 1;
        report[23] = 90;
        report[24] = 48;
        report[11] = 1;
        report[12] = 110;
        report[13] = 95;
    }
    if (active && pad.bRightTrigger > XINPUT_GAMEPAD_TRIGGER_THRESHOLD)
        trigger_vibration(report.data() + 11, 2, 5, 35);
    else if (active && selectionPulse)
        trigger_vibration(report.data() + 11, 0, 3, 25);
    return report;
}

// SDL supplies the transport header and owns ordinary motor rumble.
inline std::array<BYTE, 47> sdl_trigger_effect(const EffectReport& report) {
    std::array<BYTE, 47> payload{};
    std::copy(report.begin() + 1, report.end(), payload.begin());
    payload[0] = 0x0C; // Update the two triggers only.
    return payload;
}

inline std::array<BYTE, 47> sdl_trigger_effect(bool active, XINPUT_GAMEPAD pad,
                                               bool selectionPulse) {
    return sdl_trigger_effect(effects(active, {}, pad, selectionPulse));
}

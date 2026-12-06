#include "weapon-feedback.h"
#include "damage-feedback.h"
#include "footstep-feedback.h"
#include <filesystem>

HMODULE load_patch(const std::filesystem::path& appFolder) {
    const auto built = appFolder / L"release" / L"xinput1_3.dll";
    const auto packaged = appFolder / L"xinput1_3.dll";
    return LoadLibraryW((GetFileAttributesW(built.c_str()) != INVALID_FILE_ATTRIBUTES ?
        built : packaged).c_str());
}

int verify_patch(const std::filesystem::path& appFolder) {
    const auto impact = damage_vibration(damage_feedback_type(2), 20, 255);
    const auto blast = damage_vibration(damage_feedback_type(8), 90, 255);
    const auto fire = damage_vibration(damage_feedback_type(0x100), 90, 255);
    const auto fireGap = damage_vibration(DamageFeedback::Fire, 110, 255);
    const auto expired = damage_vibration(DamageFeedback::Explosion, 310, 255);
    if (impact.wRightMotorSpeed <= impact.wLeftMotorSpeed ||
        blast.wLeftMotorSpeed <= fire.wLeftMotorSpeed || blast.wRightMotorSpeed ||
        fire.wRightMotorSpeed <= fireGap.wRightMotorSpeed ||
        expired.wLeftMotorSpeed || expired.wRightMotorSpeed) return 14;

    short lowSamples[882]{}, highSamples[882]{};
    for (unsigned frame = 0; frame < 441; ++frame) {
        lowSamples[2 * frame] = short(3000 * std::sin(frame * 0.015));
        highSamples[2 * frame] = frame % 2 ? 3000 : -3000;
        highSamples[2 * frame + 1] = -highSamples[2 * frame];
    }
    FootstepAudioMeter lowMeter, highMeter;
    bool onset = false;
    const auto silent = lowMeter.measure(nullptr, 441, onset);
    if (onset || silent.bass != FootstepAudio{}.bass) return 15;
    highMeter.measure(nullptr, 441, onset);
    const auto bass = lowMeter.measure(lowSamples, 441, onset);
    if (!onset) return 15;
    const auto treble = highMeter.measure(highSamples, 441, onset);
    if (!onset) return 15;
    highMeter.measure(highSamples, 441, onset);
    if (onset) return 15;
    const auto walk = footstep_vibration(Footstep::Walk, bass, 0);
    const auto run = footstep_vibration(Footstep::Run, bass, 0);
    const auto stomp = footstep_vibration(Footstep::Stomp, bass, 0);
    const auto brightStomp = footstep_vibration(Footstep::Stomp, treble, 0);
    const auto stompTail = footstep_vibration(Footstep::Stomp, bass, 45);
    const auto stompEnded = footstep_vibration(Footstep::Stomp, bass, 150);
    if (walk.wLeftMotorSpeed || walk.wRightMotorSpeed ||
        run.wLeftMotorSpeed || run.wRightMotorSpeed ||
        stomp.wLeftMotorSpeed <= brightStomp.wLeftMotorSpeed ||
        stomp.wRightMotorSpeed >= brightStomp.wRightMotorSpeed ||
        !stompTail.wLeftMotorSpeed || stompTail.wRightMotorSpeed ||
        stompEnded.wLeftMotorSpeed || stompEnded.wRightMotorSpeed) return 15;

    BYTE bytes[64] = {1, 128, 0, 255, 128, 60, 120, 0, 0x21, 0x21};
    XINPUT_GAMEPAD pad{};
    if (!decode(bytes, sizeof(bytes), pad) || decode(bytes, 10, pad)) return 1;
    if (pad.wButtons != (XINPUT_GAMEPAD_A | XINPUT_GAMEPAD_DPAD_UP |
        XINPUT_GAMEPAD_DPAD_RIGHT | XINPUT_GAMEPAD_LEFT_SHOULDER | XINPUT_GAMEPAD_START)) return 2;
    if (pad.bLeftTrigger != 60 || pad.bRightTrigger != 120 || pad.sThumbLX != 0 ||
        pad.sThumbLY != 32767 || pad.sThumbRX != 32766 || pad.sThumbRY != 0) return 3;

    XINPUT_GAMEPAD aiming{};
    aiming.bLeftTrigger = 120;
    const auto on = effects(true, {0x4400, 0x2200}, aiming);
    aiming.bRightTrigger = 200;
    const auto firing = effects(true, {}, aiming);
    const auto selection = effects(true, {}, {}, true);
    const auto idle = effects(true, {});
    const auto off = effects(false, {65535, 65535}, aiming, true);
    if (on[0] != 2 || on[1] != 15 || on[3] != 0x22 || on[4] != 0x44 ||
        on[11] != 1 || on[22] != 1 || on.size() != 48 ||
        firing[11] != 0x26 || firing[12] != 0xFC || firing[13] != 3 || firing[20] != 35 ||
        selection[11] != 0x26 || selection[20] != 25 || idle[11] != 5 || idle[22] != 5) return 4;
    if (off[3] || off[4] || off[11] != 5 || off[22] != 5) return 5;

    const auto sdlOn = sdl_trigger_effect(true, aiming, false);
    const auto sdlOff = sdl_trigger_effect(false, aiming, true);
    if (sdlOn.size() != 47 || sdlOn[0] != 0x0C || sdlOn[2] || sdlOn[3] ||
        sdlOn[10] != 0x26 || sdlOn[21] != 1 || sdlOff[10] != 5 || sdlOff[21] != 5)
        return 8;

    const WeaponFeedback settings((appFolder / L"ds2-dualsense.ini").c_str());
    WeaponFeedbackState weapon;
    weapon.select(settings, aiming, true, 0);
    const auto withoutRumble = weapon.report(settings, true, {}, aiming, false);
    aiming.wButtons = XINPUT_GAMEPAD_DPAD_RIGHT;
    weapon.select(settings, aiming, true, 2);
    const auto weak = weapon.report(settings, true, {0x2000, 0}, aiming, false);
    const auto strong = weapon.report(settings, true, {0, 0xFFFF}, aiming, false);
    if (!settings.gameWeapon || equipped_weapon_id() != 0 ||
        weapon.slot != 0 || withoutRumble[11] != 1 || weak[11] != 1 ||
        strong[11] != 1 || strong[3] != 255 || weak[4] != 0x20 || strong[22] != 1) return 10;
    const auto cutter = weapon.report(settings, true, {}, aiming, false, 0x8C8FA4A1);
    const auto rifle = weapon.report(settings, true, {}, aiming, false, 0x582F858F);
    const auto unknown = weapon.report(settings, true, {}, aiming, false, 0xFFFFFFFF);
    if (cutter[11] != 0x25 || cutter[12] != 0x44 || rifle[11] != 0x26 ||
        rifle[12] != 0xFE || cutter[23] != 0xFE || cutter[25] == rifle[25] ||
        unknown != withoutRumble) return 13;

    const auto javelin = weapon.report(settings, true, {}, aiming, false, 0x7B8C7D95);
    const auto force = weapon.report(settings, true, {}, aiming, false, 0x8833FCF5);
    if (javelin[11] != 0x25 || javelin[12] != 0x88 || javelin[14] != 7 ||
        force[11] != 0x25 || force[12] != 0x24 || force[14] != 7) return 16;

    const WeaponFeedback defaults(L"");
    auto alwaysOn = settings;
    alwaysOn.aimRequired = false;
    weapon.select(settings, {}, true, 0);
    for (const auto& identity : weaponIdentities) {
        const auto idleWeapon = weapon.report(settings, true, {}, {}, false, identity.id);
        const auto ready = weapon.report(alwaysOn, true, {}, {}, false, identity.id);
        weapon.select(defaults, aiming, true, 0);
        const auto fallback = weapon.report(defaults, true, {}, aiming, false, identity.id);
        weapon.select(settings, {}, true, 0);
        if (idleWeapon[11] != 5 || idleWeapon[22] == 5 || ready[11] == 5 || ready != fallback ||
            !std::equal(idleWeapon.begin() + 22, idleWeapon.begin() + 33, ready.begin() + 22))
            return 16;
    }
    XINPUT_GAMEPAD aimTravel{};
    aimTravel.bLeftTrigger = 31;
    weapon.select(settings, aimTravel, true, 0);
    if (weapon.aiming) return 16;
    aimTravel.bLeftTrigger = 32;
    weapon.select(settings, aimTravel, true, 0);
    if (!weapon.aiming) return 16;
    aimTravel.bLeftTrigger = 17;
    weapon.select(settings, aimTravel, true, 0);
    if (!weapon.aiming) return 16;
    aimTravel.bLeftTrigger = 16;
    weapon.select(settings, aimTravel, true, 0);
    if (weapon.aiming) return 16;
    const auto notAiming = weapon.report(settings, true, {0, 0xFFFF}, aiming, false);
    if (notAiming[11] != 5 || notAiming[22] != 1 || notAiming[23] != 24) return 12;
    const auto inactive = weapon.report(settings, false, {}, aiming, true);
    if (inactive[11] != 5 || inactive[22] != 5) return 11;

    HMODULE marker = LoadLibraryExW((appFolder / L"release" / L"dinput8.dll").c_str(),
        nullptr, DONT_RESOLVE_DLL_REFERENCES);
    if (!marker) return 9;
    const bool validMarker = GetProcAddress(marker, "DirectInput8Create") &&
        GetProcAddress(marker, "MarkerPatchUsesSDLFeedback");
    FreeLibrary(marker);
    if (!validMarker) return 9;

    HMODULE patch = load_patch(appFolder);
    if (!patch) return 6;
    const auto getState = reinterpret_cast<DWORD (WINAPI*)(DWORD, XINPUT_STATE*)>(
        GetProcAddress(patch, MAKEINTRESOURCEA(2)));
    const bool valid = getState && GetProcAddress(patch, MAKEINTRESOURCEA(3)) &&
        GetProcAddress(patch, MAKEINTRESOURCEA(4)) &&
        GetProcAddress(patch, "DualSenseGetPhysicalState") &&
        getState(0, nullptr) == ERROR_BAD_ARGUMENTS;
    FreeLibrary(patch);
    return valid ? 0 : 7;
}

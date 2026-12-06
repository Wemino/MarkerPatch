#pragma once
#include "patch.h"
#include <cwchar>
#include <string>

using TriggerEffect = std::array<BYTE, 11>;

using PlayerGetter = uintptr_t (__cdecl*)(int);

// Steam/EA PC build. The player getter was identified in MarkerPatch and
// checked against the executable before using the equipped-item layout.
inline PlayerGetter local_player_getter() {
    static const auto getPlayer = []() -> PlayerGetter {
        const auto base = reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr));
        // Match both the current build date and the player's equipped-item accessor.
        constexpr char date[] = "Feb 24 2011";
        constexpr BYTE accessor[] = {0x8B, 0x81, 0xEC, 0x0C, 0, 0, 0x85, 0xC0,
                                     0x74, 0x04, 0x83, 0xC0, 0xF0, 0xC3, 0x33, 0xC0, 0xC3};
        char actualDate[sizeof(date)]{};
        BYTE actualAccessor[sizeof(accessor)]{};
        const HANDLE self = GetCurrentProcess();
        if (!ReadProcessMemory(self, reinterpret_cast<void*>(base + 0x1792078),
                               actualDate, sizeof(actualDate), nullptr) ||
            !std::equal(std::begin(date), std::end(date), actualDate) ||
            !ReadProcessMemory(self, reinterpret_cast<void*>(base + 0x468F30),
                               actualAccessor, sizeof(actualAccessor), nullptr) ||
            !std::equal(std::begin(accessor), std::end(accessor), actualAccessor))
            return nullptr;
        return reinterpret_cast<PlayerGetter>(base + 0x469E60);
    }();
    return getPlayer;
}

inline DWORD equipped_weapon_id() {
    const auto getPlayer = local_player_getter();
    if (!getPlayer) return 0;
    __try {
        const uintptr_t player = getPlayer(0);
        if (!player) return 0;
        const auto itemReference = *reinterpret_cast<const uintptr_t*>(player + 0xCEC);
        if (itemReference <= 0x10) return 0;
        const auto attributes = *reinterpret_cast<const uintptr_t*>(itemReference - 0x10 + 0xC);
        return attributes ? *reinterpret_cast<const DWORD*>(attributes + 0x2E8) : 0;
    } __except (GetExceptionCode() == EXCEPTION_ACCESS_VIOLATION
                    ? EXCEPTION_EXECUTE_HANDLER : EXCEPTION_CONTINUE_SEARCH) {
        return 0;
    }
}

struct WeaponIdentity {
    DWORD id;
    const wchar_t* name;
    const wchar_t* aimMode;
    const wchar_t* aimParams;
    const wchar_t* fireMode;
    const wchar_t* fireParams;
};

// Upgrade IDs use the same hashes as the game's weapon upgrade lookup.
inline constexpr WeaponIdentity weaponIdentities[] = {
    {0x8C8FA4A1, L"plasma_cutter", L"FEEDBACK", L"1,3", L"WEAPON", L"2,6,6"},
    {0x582F858F, L"pulse_rifle", L"FEEDBACK", L"1,2", L"AUTOMATIC_GUN", L"1,6,24"},
    {0x303F092C, L"line_gun", L"FEEDBACK", L"1,4", L"SLOPE_FEEDBACK", L"1,8,2,8"},
    {0x7B8C7D95, L"javelin_gun", L"FEEDBACK", L"1,4", L"WEAPON", L"3,7,8"},
    {0x4E3D7AC4, L"ripper", L"VIBRATION", L"2,2,18", L"MACHINE", L"1,8,4,6,35,1"},
    {0x9F747EC0, L"flamethrower", L"FEEDBACK", L"1,2", L"VIBRATION", L"1,5,18"},
    {0x8833FCF5, L"force_gun", L"FEEDBACK", L"1,5", L"WEAPON", L"2,5,8"},
    {0x0669F7AD, L"detonator", L"FEEDBACK", L"1,3", L"WEAPON", L"3,7,6"},
    {0x6553D123, L"seeker_rifle", L"SLOPE_FEEDBACK", L"1,7,2,6", L"WEAPON", L"3,8,8"},
    {0xAD0C072F, L"contact_beam", L"FEEDBACK", L"1,5", L"BOW", L"1,8,3,8"},
    {0xC2773912, L"rivet_gun", L"FEEDBACK", L"1,2", L"SEMI_AUTOMATIC_GUN", L"2,7,7"},
};

// DualSense effect formats: Nielk1's TriggerEffectGenerator.
// https://gist.github.com/Nielk1/6d54cc2c00d2201ccb8c2720ad7538db
inline TriggerEffect encode_trigger(const std::wstring& mode, const std::wstring& params) {
    TriggerEffect effect{5};
    const wchar_t* cursor = params.c_str();
    std::array<unsigned, 6> values{};
    size_t count = 0;
    while (*cursor && count < values.size()) {
        wchar_t* end = nullptr;
        const long number = std::wcstol(cursor, &end, 10);
        if (end == cursor || number < 0 || number > 255) return effect;
        values[count++] = static_cast<unsigned>(number);
        while (*end == L' ' || *end == L'\t') ++end;
        if (!*end) break;
        if (*end != L',' || !end[1] || count == values.size()) return effect;
        cursor = end + 1;
    }

    const auto [start, second, third, fourth, fifth, sixth] = values;
    if (start > 9) return effect;
    if ((mode == L"VIBRATION" || mode == L"AUTOMATIC_GUN") &&
        count == 3 && second >= 1 && second <= 8 && third) {
        trigger_vibration(effect.data(), start, second, BYTE(third));
    } else if (((mode == L"FEEDBACK" || mode == L"RESISTANCE") &&
                count == 2 && second >= 1 && second <= 8) ||
               (mode == L"SLOPE_FEEDBACK" && count == 4 && second > start && second <= 9 &&
                third >= 1 && third <= 8 && fourth >= 1 && fourth <= 8)) {
        const bool slope = count == 4;
        const unsigned zones = (0x3FFu << start) & 0x3FFu;
        unsigned strengths = 0;
        for (unsigned zone = start; zone < 10; ++zone) {
            unsigned force = second;
            if (slope) {
                const unsigned width = second - start;
                const unsigned step = (std::min)(zone, second) - start;
                force = (third * (width - step) + fourth * step + width / 2) / width;
            }
            strengths |= (force - 1) << (3 * zone);
        }
        effect = {0x21, BYTE(zones), BYTE(zones >> 8), BYTE(strengths),
                  BYTE(strengths >> 8), BYTE(strengths >> 16), BYTE(strengths >> 24)};
    } else if (second > start && second <= 9) {
        const unsigned zones = (1u << start) | (1u << second);
        if ((mode == L"WEAPON" || mode == L"SEMI_AUTOMATIC_GUN") && count == 3 &&
            start >= 2 && second <= 8 && third >= 1 && third <= 8) {
            effect = {0x25, BYTE(zones), BYTE(zones >> 8), BYTE(third - 1)};
        } else if (mode == L"BOW" && count == 4 && second <= 8 &&
                   third >= 1 && third <= 8 && fourth >= 1 && fourth <= 8) {
            effect = {0x22, BYTE(zones), BYTE(zones >> 8), BYTE((third - 1) | ((fourth - 1) << 3))};
        } else if (mode == L"MACHINE" && count == 6 && third <= 7 && fourth <= 7 && fifth) {
            effect = {0x27, BYTE(zones), BYTE(zones >> 8), BYTE(third | (fourth << 3)),
                      BYTE(fifth), BYTE(sixth)};
        }
    }
    return effect;
}

struct WeaponFeedback {
    struct Profile {
        TriggerEffect aim{5};
        TriggerEffect fire{5};
        bool configured = false;
    };

    explicit WeaponFeedback(const wchar_t* path) {
        const auto get = [path](const wchar_t* section, const wchar_t* key) {
            wchar_t buffer[256]{};
            GetPrivateProfileStringW(section, key, L"", buffer, DWORD(std::size(buffer)), path);
            return std::wstring(buffer);
        };
        const auto integer = [&](const wchar_t* key, int fallback, int minimum, int maximum) {
            const auto value = get(L"app", key);
            wchar_t* end = nullptr;
            const long number = std::wcstol(value.c_str(), &end, 0);
            return end != value.c_str() && !*end && number >= minimum && number <= maximum
                ? static_cast<int>(number) : fallback;
        };

        auto enabled = get(L"app", L"adaptive_triggers");
        disabled = _wcsicmp(enabled.c_str(), L"false") == 0 || enabled == L"0";
        const auto requireAim = get(L"app", L"require_aim_for_fire");
        aimRequired = _wcsicmp(requireAim.c_str(), L"false") != 0 && requireAim != L"0";
        const auto source = get(L"app", L"trigger_source");
        manualSlots = _wcsicmp(source.c_str(), L"slots") == 0;
        gameWeapon = source.empty() || _wcsicmp(source.c_str(), L"equipped") == 0;
        aimThreshold = integer(L"aim_threshold", 32, 1, 255);
        aimRelease = integer(L"aim_release_threshold", (std::min)(16, aimThreshold - 1),
                             0, aimThreshold - 1);
        const auto loadProfile = [&](const std::wstring& name) -> Profile {
            if (name.empty()) return {};
            const auto section = L"weapon." + name;
            const auto aimMode = get(section.c_str(), L"aim_mode");
            const auto fireMode = get(section.c_str(), L"fire_mode");
            return {
                encode_trigger(aimMode, get(section.c_str(), L"aim_params")),
                encode_trigger(fireMode, get(section.c_str(), L"fire_params")),
                !aimMode.empty() || !fireMode.empty()
            };
        };
        if (gameWeapon) {
            for (size_t index = 0; index < std::size(weaponIdentities); ++index) {
                const auto& weapon = weaponIdentities[index];
                auto profile = loadProfile(weapon.name);
                if (!profile.configured)
                    profile = {encode_trigger(weapon.aimMode, weapon.aimParams),
                               encode_trigger(weapon.fireMode, weapon.fireParams), true};
                equippedProfiles[index] = profile;
            }
        }
        if (!manualSlots) return;
        constexpr const wchar_t* directionKeys[] = {
            L"dpad_up_slot", L"dpad_right_slot", L"dpad_down_slot", L"dpad_left_slot"
        };
        for (int index = 0; index < 4; ++index) {
            directions[index] = integer(directionKeys[index], index + 1, 1, 4) - 1;
            const auto slot = L"slot" + std::to_wstring(index + 1);
            keys[index] = integer((slot + L"_key").c_str(), 0, 1, 254);
            profiles[index] = loadProfile(get(L"app", slot.c_str()));
        }
    }

    static const WeaponFeedback& from_game_directory() {
        static const auto settings = [] {
            wchar_t executable[MAX_PATH]{};
            const DWORD size = GetModuleFileNameW(nullptr, executable, DWORD(std::size(executable)));
            const std::wstring path(executable, size < std::size(executable) ? size : 0);
            const auto separator = path.find_last_of(L"\\/");
            return WeaponFeedback(separator == std::wstring::npos ? L"" :
                (path.substr(0, separator + 1) + L"ds2-dualsense.ini").c_str());
        }();
        return settings;
    }

    std::array<Profile, 4> profiles{};
    std::array<Profile, std::size(weaponIdentities)> equippedProfiles{};
    std::array<int, 4> directions{};
    std::array<int, 4> keys{};
    int aimThreshold = 32;
    int aimRelease = 16;
    bool aimRequired = true;
    bool manualSlots = false;
    bool gameWeapon = false;
    bool disabled = false;
};

struct WeaponFeedbackState {
    void select(const WeaponFeedback& settings, XINPUT_GAMEPAD pad, bool active, BYTE keysDown) {
        constexpr WORD buttons[] = {XINPUT_GAMEPAD_DPAD_UP, XINPUT_GAMEPAD_DPAD_RIGHT,
                                    XINPUT_GAMEPAD_DPAD_DOWN, XINPUT_GAMEPAD_DPAD_LEFT};
        const WORD directions = pad.wButtons & 0x000F;
        const WORD pressed = directions & ~previousDirections;
        if (settings.manualSlots && active && wasActive) {
            for (int index = 0; index < 4; ++index) {
                if (pressed == buttons[index]) slot = settings.directions[index];
                if (keysDown & ~previousKeys & (1 << index)) slot = index;
            }
        }
        previousDirections = directions;
        previousKeys = keysDown;
        wasActive = active;
        aiming = active && (aiming ? pad.bLeftTrigger > settings.aimRelease :
                                     pad.bLeftTrigger >= settings.aimThreshold);
    }

    EffectReport report(const WeaponFeedback& settings, bool active, XINPUT_VIBRATION vibration,
                        XINPUT_GAMEPAD pad, bool selectionPulse, DWORD weaponId = 0) const {
        const WeaponFeedback::Profile* profile = nullptr;
        if (settings.manualSlots) {
            profile = &settings.profiles[slot];
        } else if (settings.gameWeapon && weaponId) {
            for (size_t index = 0; index < std::size(weaponIdentities); ++index) {
                if (weaponIdentities[index].id == weaponId && settings.equippedProfiles[index].configured) {
                    profile = &settings.equippedProfiles[index];
                    break;
                }
            }
        }
        if (!profile) {
            auto output = effects(active, vibration);
            if (!active || settings.disabled) return output;
            output[22] = 1;
            output[23] = 24;
            output[24] = 48;
            if (aiming || !settings.aimRequired) {
                output[11] = 1;
                output[12] = 48;
                output[13] = 95;
            }
            return output;
        }
        if (!settings.disabled && !profile->configured)
            return effects(active, vibration, pad, selectionPulse);

        auto output = effects(active, vibration);
        if (active && !settings.disabled) {
            std::copy(profile->aim.begin(), profile->aim.end(), output.begin() + 22);
            if (aiming || !settings.aimRequired)
                std::copy(profile->fire.begin(), profile->fire.end(), output.begin() + 11);
        }
        return output;
    }

    int slot = 0;
    WORD previousDirections = 0;
    BYTE previousKeys = 0;
    bool wasActive = false;
    bool aiming = false;
};

inline BYTE weapon_keys_down(const WeaponFeedback& settings, bool active) {
    BYTE pressed = 0;
    if (active) {
        for (int index = 0; index < 4; ++index)
            if (settings.keys[index] && (GetAsyncKeyState(settings.keys[index]) & 0x8000))
                pressed |= BYTE(1 << index);
    }
    return pressed;
}

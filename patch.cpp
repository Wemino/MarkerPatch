#include "weapon-feedback.h"
extern "C" {
#include <hidsdi.h>
}
#include <setupapi.h>
#include <cwchar>
#include <cstring>
#include <vector>

namespace {
INIT_ONCE systemStarted = INIT_ONCE_STATIC_INIT;
INIT_ONCE started = INIT_ONCE_STATIC_INIT;
SRWLOCK stateLock = SRWLOCK_INIT;
XINPUT_STATE state{};
XINPUT_VIBRATION motors{};
DWORD equippedWeapon{};
ULONGLONG equippedWeaponSampleTime{};
bool connected{};
HANDLE device = INVALID_HANDLE_VALUE;
DWORD inputStatus = ERROR_DEVICE_NOT_CONNECTED;
bool vibrationAvailable{};
std::vector<BYTE> outputBuffer;
using StateFn = DWORD (WINAPI*)(DWORD, XINPUT_STATE*);
using VibrationFn = DWORD (WINAPI*)(DWORD, XINPUT_VIBRATION*);
using CapsFn = DWORD (WINAPI*)(DWORD, DWORD, XINPUT_CAPABILITIES*);
StateFn realState{};
VibrationFn realVibration{};
CapsFn realCaps{};

HANDLE open_controller(bool inputOnly, DWORD& status) {
    outputBuffer.clear();
    status = ERROR_DEVICE_NOT_CONNECTED;
    GUID guid;
    HidD_GetHidGuid(&guid);
    const HDEVINFO list = SetupDiGetClassDevsW(&guid, nullptr, nullptr, DIGCF_PRESENT | DIGCF_DEVICEINTERFACE);
    if (list == INVALID_HANDLE_VALUE) return INVALID_HANDLE_VALUE;
    HANDLE result = INVALID_HANDLE_VALUE;
    for (DWORD i = 0; ; ++i) {
        SP_DEVICE_INTERFACE_DATA item{};
        item.cbSize = sizeof(item);
        if (!SetupDiEnumDeviceInterfaces(list, nullptr, &guid, i, &item)) break;
        DWORD size = 0;
        SetupDiGetDeviceInterfaceDetailW(list, &item, nullptr, 0, &size, nullptr);
        if (size < sizeof(SP_DEVICE_INTERFACE_DETAIL_DATA_W)) continue;
        auto detail = static_cast<SP_DEVICE_INTERFACE_DETAIL_DATA_W*>(HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, size));
        if (!detail) break;
        detail->cbSize = sizeof(*detail);
        if (SetupDiGetDeviceInterfaceDetailW(list, &item, detail, size, nullptr, nullptr)) {
            const auto open = [&](DWORD access) {
                return CreateFileW(detail->DevicePath, access, FILE_SHARE_READ | FILE_SHARE_WRITE,
                    nullptr, OPEN_EXISTING, FILE_FLAG_OVERLAPPED, nullptr);
            };
            HANDLE file = inputOnly ? INVALID_HANDLE_VALUE : open(GENERIC_READ | GENERIC_WRITE);
            const bool writable = file != INVALID_HANDLE_VALUE;
            if (!writable) file = open(GENERIC_READ);
            constexpr wchar_t dualSenseUsb[] = L"\\\\?\\hid#vid_054c&pid_0ce6&mi_";
            constexpr wchar_t dualSenseEdgeUsb[] = L"\\\\?\\hid#vid_054c&pid_0df2&mi_";
            if (file == INVALID_HANDLE_VALUE && GetLastError() == ERROR_ACCESS_DENIED &&
                (_wcsnicmp(detail->DevicePath, dualSenseUsb, ARRAYSIZE(dualSenseUsb) - 1) == 0 ||
                 _wcsnicmp(detail->DevicePath, dualSenseEdgeUsb, ARRAYSIZE(dualSenseEdgeUsb) - 1) == 0))
                status = ERROR_ACCESS_DENIED;
            if (file != INVALID_HANDLE_VALUE) {
                HIDD_ATTRIBUTES id{};
                id.Size = sizeof(id);
                PHIDP_PREPARSED_DATA data = nullptr;
                HIDP_CAPS caps{};
                if (HidD_GetAttributes(file, &id) && id.VendorID == 0x054C &&
                    (id.ProductID == 0x0CE6 || id.ProductID == 0x0DF2) &&
                    HidD_GetPreparsedData(file, &data)) {
                    const bool described = HidP_GetCaps(data, &caps) == HIDP_STATUS_SUCCESS;
                    HidD_FreePreparsedData(data);
                    if (described && caps.UsagePage == 1 && caps.Usage == 5 &&
                        caps.InputReportByteLength == 64) {
                        result = file;
                        outputBuffer.assign(writable && caps.OutputReportByteLength >= EffectReport{}.size()
                            ? caps.OutputReportByteLength : 0, 0);
                        status = ERROR_NOT_READY;
                    }
                }
                if (result == INVALID_HANDLE_VALUE) CloseHandle(file);
            }
        }
        HeapFree(GetProcessHeap(), 0, detail);
        if (result != INVALID_HANDLE_VALUE) break;
    }
    SetupDiDestroyDeviceInfoList(list);
    return result;
}

bool output(HANDLE file, const EffectReport& report, HANDLE event) {
    if (outputBuffer.empty()) return false;
    std::memcpy(outputBuffer.data(), report.data(), report.size());
    const auto length = static_cast<DWORD>(outputBuffer.size());
    OVERLAPPED io{};
    io.hEvent = event;
    ResetEvent(event);
    DWORD bytes = 0;
    if (!WriteFile(file, outputBuffer.data(), length, &bytes, &io)) {
        if (GetLastError() != ERROR_IO_PENDING) return false;
        if (WaitForSingleObject(event, 25) != WAIT_OBJECT_0) {
            CancelIoEx(file, &io);
            GetOverlappedResult(file, &io, &bytes, TRUE);
            return false;
        }
        if (!GetOverlappedResult(file, &io, &bytes, FALSE)) return false;
    }
    return bytes == length;
}

bool foreground() {
    DWORD pid = 0;
    GetWindowThreadProcessId(GetForegroundWindow(), &pid);
    return pid == GetCurrentProcessId();
}

struct Probe {
    HANDLE ready;
    bool inputOnly;
};

DWORD WINAPI controller_worker(void* argument) {
    const Probe probe = *static_cast<Probe*>(argument);
    HeapFree(GetProcessHeap(), 0, argument);
    HANDLE initialProbe = probe.ready;
    HANDLE inputEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    HANDLE outputEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    if (!inputEvent || !outputEvent) {
        SetEvent(initialProbe);
        CloseHandle(initialProbe);
        if (inputEvent) CloseHandle(inputEvent);
        if (outputEvent) CloseHandle(outputEvent);
        return 0;
    }
    for (;;) {
        DWORD status;
        device = open_controller(probe.inputOnly, status);
        AcquireSRWLockExclusive(&stateLock);
        inputStatus = status;
        vibrationAvailable = !outputBuffer.empty();
        ReleaseSRWLockExclusive(&stateLock);
        if (device == INVALID_HANDLE_VALUE) {
            if (initialProbe) {
                SetEvent(initialProbe);
                CloseHandle(initialProbe);
                initialProbe = nullptr;
            }
            Sleep(1000);
            continue;
        }

        BYTE bytes[64]{};
        OVERLAPPED io{};
        io.hEvent = inputEvent;
        bool pending = false;
        bool seen = false;
        const bool canOutput = !outputBuffer.empty();
        EffectReport previous{};
        WeaponFeedbackState weaponFeedback;
        const auto& settings = WeaponFeedback::from_game_directory();
        ULONGLONG selectionUntil = 0;
        ULONGLONG retryOutputAt = 0;
        ULONGLONG lastInput = GetTickCount64();
        for (;;) {
            DWORD count = 0;
            bool received = false;
            if (!pending) {
                io = {};
                io.hEvent = inputEvent;
                ResetEvent(inputEvent);
                received = ReadFile(device, bytes, sizeof(bytes), &count, &io) != FALSE;
                if (!received && GetLastError() != ERROR_IO_PENDING) break;
                pending = !received;
            }
            if (pending && WaitForSingleObject(inputEvent, 8) == WAIT_OBJECT_0) {
                pending = false;
                received = GetOverlappedResult(device, &io, &count, FALSE) != FALSE;
                if (!received) break;
            }

            XINPUT_GAMEPAD sample{};
            const bool valid = received && decode(bytes, count, sample);
            if (valid) lastInput = GetTickCount64();
            if (GetTickCount64() - lastInput > 1000) break;
            const bool focused = canOutput && foreground();
            const ULONGLONG now = GetTickCount64();
            AcquireSRWLockExclusive(&stateLock);
            if (valid) {
                const WORD directions = sample.wButtons & 0x000F; // XInput D-pad bits.
                if (settings.manualSlots && weaponFeedback.wasActive && focused &&
                    (directions & ~weaponFeedback.previousDirections))
                    selectionUntil = now + 130;
                connected = true;
                seen = true;
                if (std::memcmp(&state.Gamepad, &sample, sizeof(sample)) != 0) {
                    state.Gamepad = sample;
                    ++state.dwPacketNumber;
                }
            }
            if (!focused) {
                motors = {};
                equippedWeapon = 0;
                selectionUntil = 0;
            }
            const bool active = focused && seen;
            weaponFeedback.select(settings, state.Gamepad, active, weapon_keys_down(settings, active));
            const auto report = weaponFeedback.report(settings, active, motors, state.Gamepad,
                now < selectionUntil, now - equippedWeaponSampleTime < 250 ? equippedWeapon : 0);
            ReleaseSRWLockExclusive(&stateLock);
            if (valid && initialProbe) {
                SetEvent(initialProbe);
                CloseHandle(initialProbe);
                initialProbe = nullptr;
            }
            if (canOutput && seen && report != previous && now >= retryOutputAt) {
                const bool written = output(device, report, outputEvent);
                if (written) previous = report;
                retryOutputAt = written ? 0 : now + 100;
                AcquireSRWLockExclusive(&stateLock);
                vibrationAvailable = written;
                ReleaseSRWLockExclusive(&stateLock);
            }
            if (!pending) Sleep(1);
        }

        if (pending) {
            DWORD ignored = 0;
            CancelIoEx(device, &io);
            GetOverlappedResult(device, &io, &ignored, TRUE);
        }
        if (seen && canOutput) output(device, effects(false, {}), outputEvent);
        const HANDLE oldDevice = device;
        device = INVALID_HANDLE_VALUE;
        CloseHandle(oldDevice);
        AcquireSRWLockExclusive(&stateLock);
        connected = false;
        vibrationAvailable = false;
        inputStatus = ERROR_DEVICE_NOT_CONNECTED;
        motors = {};
        equippedWeapon = 0;
        state.Gamepad = {};
        ++state.dwPacketNumber;
        ReleaseSRWLockExclusive(&stateLock);
        if (initialProbe) {
            SetEvent(initialProbe);
            CloseHandle(initialProbe);
            initialProbe = nullptr;
        }
        Sleep(500);
    }
}

BOOL CALLBACK initialize_system(PINIT_ONCE, PVOID, PVOID*) {
    wchar_t systemDll[MAX_PATH]{};
    const UINT size = GetSystemDirectoryW(systemDll, MAX_PATH);
    if (size && size < MAX_PATH - 16) {
        wcscat_s(systemDll, L"\\xinput1_3.dll");
        if (HMODULE system = LoadLibraryW(systemDll)) {
            realState = reinterpret_cast<StateFn>(GetProcAddress(system, "XInputGetState"));
            realVibration = reinterpret_cast<VibrationFn>(GetProcAddress(system, "XInputSetState"));
            realCaps = reinterpret_cast<CapsFn>(GetProcAddress(system, "XInputGetCapabilities"));
        }
    }
    return TRUE;
}

bool marker_uses_sdl() {
    static const bool enabled = [] {
        wchar_t path[MAX_PATH]{};
        const DWORD size = GetModuleFileNameW(nullptr, path, MAX_PATH);
        if (!size || size >= MAX_PATH) return false;
        wchar_t* name = wcsrchr(path, L'\\');
        if (!name || wcscpy_s(name + 1, MAX_PATH - (name + 1 - path), L"dinput8.dll"))
            return false;
        // MarkerPatch also loads Windows' dinput8.dll, so use the game copy's full path.
        const HMODULE marker = GetModuleHandleW(path);
        const auto usesSdl = marker ? reinterpret_cast<BOOL (WINAPI*)()>(
            GetProcAddress(marker, "MarkerPatchUsesSDLFeedback")) : nullptr;
        return usesSdl && usesSdl();
    }();
    return enabled;
}

BOOL CALLBACK initialize(PINIT_ONCE, PVOID inputOnly, PVOID*) {
    InitOnceExecuteOnce(&systemStarted, initialize_system, nullptr, nullptr);
    HMODULE pinned = nullptr;
    if (GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN,
            reinterpret_cast<LPCWSTR>(&started), &pinned)) {
        HANDLE ready = CreateEventW(nullptr, TRUE, FALSE, nullptr);
        HANDLE workerReady = nullptr;
        const HANDLE process = GetCurrentProcess();
        if (ready && DuplicateHandle(process, ready, process, &workerReady, 0, FALSE,
                DUPLICATE_SAME_ACCESS)) {
            auto probe = static_cast<Probe*>(HeapAlloc(GetProcessHeap(), 0, sizeof(Probe)));
            if (probe) *probe = {workerReady, inputOnly != nullptr};
            HANDLE thread = probe ? CreateThread(nullptr, 0, controller_worker, probe, 0, nullptr) : nullptr;
            if (thread) {
                CloseHandle(thread);
                WaitForSingleObject(ready, 150);
            } else {
                if (probe) HeapFree(GetProcessHeap(), 0, probe);
                CloseHandle(workerReady);
            }
        }
        if (ready) CloseHandle(ready);
    }
    return TRUE;
}
}

extern "C" DWORD WINAPI PatchGetPhysicalState(XINPUT_STATE* value) {
    if (!value) return ERROR_BAD_ARGUMENTS;
    if (marker_uses_sdl()) return ERROR_DEVICE_NOT_CONNECTED;
    InitOnceExecuteOnce(&started, initialize, value, nullptr);
    AcquireSRWLockShared(&stateLock);
    const DWORD status = connected ? ERROR_SUCCESS : inputStatus;
    if (connected) *value = state;
    ReleaseSRWLockShared(&stateLock);
    return status;
}

extern "C" DWORD WINAPI PatchGetState(DWORD index, XINPUT_STATE* value) {
    if (!value || index >= XUSER_MAX_COUNT) return ERROR_BAD_ARGUMENTS;
    if (marker_uses_sdl()) {
        InitOnceExecuteOnce(&systemStarted, initialize_system, nullptr, nullptr);
        return realState ? realState(index, value) : ERROR_DEVICE_NOT_CONNECTED;
    }
    InitOnceExecuteOnce(&started, initialize, nullptr, nullptr);
    const auto& settings = WeaponFeedback::from_game_directory();
    AcquireSRWLockShared(&stateLock);
    const bool usePad = index == 0 && connected;
    if (usePad) *value = state;
    ReleaseSRWLockShared(&stateLock);
    if (usePad) {
        if (settings.gameWeapon && !settings.disabled && foreground()) {
            const auto weaponId = equipped_weapon_id();
            AcquireSRWLockExclusive(&stateLock);
            equippedWeapon = weaponId;
            equippedWeaponSampleTime = GetTickCount64();
            ReleaseSRWLockExclusive(&stateLock);
        }
    }
    return usePad ? ERROR_SUCCESS : realState ? realState(index, value) : ERROR_DEVICE_NOT_CONNECTED;
}

extern "C" DWORD WINAPI PatchSetState(DWORD index, XINPUT_VIBRATION* value) {
    if (!value || index >= XUSER_MAX_COUNT) return ERROR_BAD_ARGUMENTS;
    if (marker_uses_sdl()) {
        InitOnceExecuteOnce(&systemStarted, initialize_system, nullptr, nullptr);
        return realVibration ? realVibration(index, value) : ERROR_DEVICE_NOT_CONNECTED;
    }
    InitOnceExecuteOnce(&started, initialize, nullptr, nullptr);
    AcquireSRWLockExclusive(&stateLock);
    const bool usePad = index == 0 && connected;
    if (usePad && vibrationAvailable) motors = foreground() ? *value : XINPUT_VIBRATION{};
    ReleaseSRWLockExclusive(&stateLock);
    return usePad ? ERROR_SUCCESS : realVibration ? realVibration(index, value) : ERROR_DEVICE_NOT_CONNECTED;
}

extern "C" DWORD WINAPI PatchGetCapabilities(DWORD index, DWORD flags, XINPUT_CAPABILITIES* value) {
    if (!value || index >= XUSER_MAX_COUNT || (flags != 0 && flags != XINPUT_FLAG_GAMEPAD))
        return ERROR_BAD_ARGUMENTS;
    if (marker_uses_sdl()) {
        InitOnceExecuteOnce(&systemStarted, initialize_system, nullptr, nullptr);
        return realCaps ? realCaps(index, flags, value) : ERROR_DEVICE_NOT_CONNECTED;
    }
    InitOnceExecuteOnce(&started, initialize, nullptr, nullptr);
    AcquireSRWLockShared(&stateLock);
    const bool usePad = index == 0 && connected;
    const bool feedback = vibrationAvailable;
    ReleaseSRWLockShared(&stateLock);
    if (!usePad) return realCaps ? realCaps(index, flags, value) : ERROR_DEVICE_NOT_CONNECTED;
    *value = {};
    value->Type = XINPUT_DEVTYPE_GAMEPAD;
    value->SubType = XINPUT_DEVSUBTYPE_GAMEPAD;
    if (feedback) {
        value->Flags = XINPUT_CAPS_FFB_SUPPORTED;
        value->Vibration = {65535, 65535};
    }
    value->Gamepad = {0xF3FF, 255, 255, -1, -1, -1, -1};
    return ERROR_SUCCESS;
}

BOOL WINAPI DllMain(HINSTANCE self, DWORD reason, LPVOID terminating) {
    if (reason == DLL_PROCESS_ATTACH) DisableThreadLibraryCalls(self);
    if (reason == DLL_PROCESS_DETACH && terminating && device != INVALID_HANDLE_VALUE) {
        // Windows has stopped the worker during normal process termination.
        HANDLE event = CreateEventW(nullptr, TRUE, FALSE, nullptr);
        if (event) {
            output(device, effects(false, {}), event);
            CloseHandle(event);
        }
    }
    return TRUE;
}

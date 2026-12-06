#define NOMINMAX
#include <windows.h>
#include <gdiplus.h>
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>
#include <vector>
#include "patch.h"
#include "include/ControllerSpeaker.hpp"

int verify_patch(const std::filesystem::path& appFolder);
HMODULE load_patch(const std::filesystem::path& appFolder);

namespace {
constexpr int width = 650;
constexpr int height = 447;
constexpr int laneLeft = 30;
constexpr int laneRight = 620;
constexpr int laneTop = 184;
constexpr int laneBottom = 272;
constexpr int targetLeft = 354;
constexpr int targetRight = 378;
int result = 0;
constexpr DWORD missingPlugin = ERROR_MOD_NOT_FOUND;
DWORD controllerStatus = ERROR_DEVICE_NOT_CONNECTED;
XINPUT_STATE controller{};
using PhysicalStateFn = DWORD (WINAPI*)(XINPUT_STATE*);
PhysicalStateFn readController{};
constexpr int speakerButton = 100;
FootstepCapture::Speaker speakerTest;

void play_speaker_test(HWND window) {
    const HRESULT opened = speakerTest.Open(7000000);
    if (opened == HRESULT_FROM_WIN32(ERROR_NOT_FOUND)) {
        MessageBoxW(window, L"Windows could not find a DualSense playback device. Connect the controller by USB and enable it under Settings > System > Sound > Output.",
            L"Speaker test", MB_OK | MB_ICONWARNING);
        return;
    }
    HRESULT playback = opened;
    if (SUCCEEDED(opened)) {
        const int channels = speakerTest.channels;
        constexpr int frames = 22050;
        std::vector<short> tone(frames * channels, 0);
        for (int frame = 0; frame < frames; ++frame) {
            const double envelope = std::min({1.0, frame / 441.0, (frames - frame) / 882.0});
            const auto sample = short(7000 * envelope * std::sin(6.28318530718 * 880 * frame / 44100));
            tone[frame * channels] = sample;
            if (channels > 1) tone[frame * channels + 1] = sample;
        }
        playback = speakerTest.Write(tone.data(), frames);
    }
    if (FAILED(playback)) {
        speakerTest.Close();
        wchar_t detail[180]{};
        swprintf_s(detail, L"Windows could not play the DualSense test tone (0x%08lX). Check the controller's playback device in Windows Sound settings.",
            static_cast<unsigned long>(playback));
        MessageBoxW(window, detail, L"Speaker test", MB_OK | MB_ICONWARNING);
        return;
    }
    if (SetTimer(window, 2, 800, nullptr)) {
        SetDlgItemTextW(window, speakerButton, L"Playing test tone...");
    } else {
        speakerTest.Close();
    }
}

DWORD verify_usb(const std::filesystem::path& appFolder) {
    const HMODULE patch = load_patch(appFolder);
    if (!patch) return missingPlugin;
    const auto read = reinterpret_cast<PhysicalStateFn>(
        GetProcAddress(patch, "DualSenseGetPhysicalState"));
    DWORD status = ERROR_PROC_NOT_FOUND;
    if (read) {
        XINPUT_STATE state{};
        const ULONGLONG deadline = GetTickCount64() + 3000;
        do {
            status = read(&state);
            if (status == ERROR_SUCCESS) break;
            Sleep(50);
        } while (GetTickCount64() < deadline);
    }
    FreeLibrary(patch);
    return status;
}

struct Trial {
    int position = 342;
    unsigned activations = 0;
    bool triggerHeld = false;

    void update(const XINPUT_GAMEPAD& pad) {
        const int direction = (pad.sThumbLX > XINPUT_GAMEPAD_LEFT_THUMB_DEADZONE)
            - (pad.sThumbLX < -XINPUT_GAMEPAD_LEFT_THUMB_DEADZONE);
        position = std::clamp(position + direction * 12, laneLeft + 8, laneRight - 8);
        const bool pressed = pad.bRightTrigger > XINPUT_GAMEPAD_TRIGGER_THRESHOLD;
        if (pressed && !triggerHeld && position >= targetLeft && position <= targetRight)
            ++activations;
        triggerHeld = pressed;
    }
};

Trial trial;

void apply_input(Trial& state, bool left, bool right, bool trigger) {
    BYTE report[64] = {1, BYTE(left == right ? 128 : left ? 0 : 255),
        128, 128, 128, 0, BYTE(trigger ? 255 : 0), 0, 8};
    XINPUT_GAMEPAD pad{};
    if (decode(report, sizeof(report), pad)) state.update(pad);
}

void draw(Gdiplus::Graphics& graphics, const Trial& state) {
    using namespace Gdiplus;
    graphics.Clear(Color(25, 31, 42));
    graphics.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
    const Font title(L"Segoe UI", 28, FontStyleBold, UnitPixel);
    const Font body(L"Segoe UI", 19, FontStyleRegular, UnitPixel);
    const SolidBrush white(Color(246, 248, 252));
    const SolidBrush muted(Color(190, 202, 221));
    const SolidBrush status(result == 0 ? Color(123, 227, 174) : Color(255, 157, 150));
    graphics.DrawString(L"DualSense plug-in diagnostics", -1, &title, PointF(30, 28), &white);
    const auto summary = result == 0 ? std::wstring(L"Built-in checks passed") :
        L"Built-in check failed (" + std::to_wstring(result) + L")";
    graphics.DrawString(summary.c_str(), -1, &body, PointF(30, 88), &status);
    graphics.DrawString(L"USB input decoding, vibration and trigger reports, DLL loading",
        -1, &body, PointF(30, 126), &muted);
    const SolidBrush lane(Color(42, 52, 70));
    const SolidBrush target(Color(123, 227, 174));
    graphics.FillRectangle(&lane, laneLeft, laneTop, laneRight - laneLeft, laneBottom - laneTop);
    graphics.FillRectangle(&target, targetLeft, laneTop + 12, targetRight - targetLeft + 1, 64);
    graphics.FillEllipse(&white, state.position - 8, laneTop + 36, 16, 16);
    const auto hud = L"Position " + std::to_wstring(state.position - laneLeft)
        + L"    Activations " + std::to_wstring(state.activations);
    graphics.DrawString(hud.c_str(), -1, &body, PointF(30, 284), &white);
    const bool live = controllerStatus == ERROR_SUCCESS;
    const wchar_t* connection = L"Connect a DualSense with a USB data cable.";
    if (controllerStatus == missingPlugin) connection = L"Could not load the plug-in DLL.";
    if (controllerStatus == ERROR_NOT_READY) connection = L"Waiting for DualSense input...";
    if (controllerStatus == ERROR_ACCESS_DENIED) connection = L"USB access denied. Check HidHide and controller apps.";
    if (live) connection = L"USB DualSense connected. Use the left stick and R2.";
    graphics.DrawString(connection, -1, &body, PointF(30, 326), &muted);
    if (live) {
        wchar_t input[150]{};
        const auto& pad = controller.Gamepad;
        swprintf_s(input, L"Buttons %04X    L %d/%d    R %d/%d    L2 %u    R2 %u",
            unsigned(pad.wButtons), int(pad.sThumbLX), int(pad.sThumbLY),
            int(pad.sThumbRX), int(pad.sThumbRY), unsigned(pad.bLeftTrigger), unsigned(pad.bRightTrigger));
        graphics.DrawString(input, -1, &body, PointF(30, 366), &white);
    } else {
        graphics.DrawString(L"Keyboard demo: Arrow keys move, Space activates.",
            -1, &body, PointF(30, 366), &muted);
    }
}

int self_test(const std::filesystem::path& path) {
    Trial state;
    const int start = state.position;
    Gdiplus::Bitmap before(width, height, PixelFormat32bppRGB);
    Gdiplus::Bitmap after(width, height, PixelFormat32bppRGB);
    {
        Gdiplus::Graphics graphics(&before);
        draw(graphics, state);
    }
    apply_input(state, false, false, true);
    const bool outside = state.activations == 0;
    apply_input(state, false, true, false);
    const bool moved = state.position == start + 12;
    apply_input(state, false, false, true);
    apply_input(state, false, false, true);
    const bool acted = outside && state.activations == 1;
    {
        Gdiplus::Graphics graphics(&after);
        draw(graphics, state);
    }
    unsigned changed = 0;
    for (int y = 284; y < 314; ++y) {
        for (int x = 30; x < 300; ++x) {
            Gdiplus::Color oldPixel, newPixel;
            if (before.GetPixel(x, y, &oldPixel) == Gdiplus::Ok &&
                after.GetPixel(x, y, &newPixel) == Gdiplus::Ok &&
                oldPixel.GetValue() != newPixel.GetValue()) ++changed;
        }
    }
    const bool drawn = changed > 0;
    std::ofstream report(path);
    report << std::boolalpha
        << R"({"version":1,"steps":[{"step":"move","passed":)" << moved
        << R"(,"detail":"Input trial position moved from )" << start << " to " << state.position
        << R"("},{"step":"act","passed":)" << acted
        << R"(,"detail":"Target activations after an outside press and a held inside press: )"
        << state.activations << R"("},{"step":"hud","passed":)" << drawn
        << R"(,"detail":"Pixels changed in the rendered position and activation HUD: )" << changed
        << R"("},{"step":"plug-in diagnostics","passed":)" << (result == 0)
        << R"(,"detail":"Built-in diagnostics result code: )" << result << "\"}]}\n";
    report.close();
    return report ? 0 : 1;
}

LRESULT CALLBACK window_proc(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
    switch (message) {
    case WM_COMMAND:
        if (LOWORD(wParam) == speakerButton && !speakerTest) play_speaker_test(window);
        return 0;
    case WM_TIMER:
        if (wParam == 2) {
            KillTimer(window, 2);
            speakerTest.Close();
            SetDlgItemTextW(window, speakerButton, L"Test USB speaker");
            return 0;
        }
        if (readController) {
            const DWORD previous = controllerStatus;
            controllerStatus = readController(&controller);
            if (controllerStatus == ERROR_SUCCESS && GetFocus() == window) {
                if (previous != ERROR_SUCCESS) trial.triggerHeld = false;
                trial.update(controller.Gamepad);
            }
            if (previous != controllerStatus || controllerStatus == ERROR_SUCCESS)
                InvalidateRect(window, nullptr, FALSE);
        }
        return 0;
    case WM_PAINT: {
        PAINTSTRUCT paint{};
        const HDC dc = BeginPaint(window, &paint);
        {
            Gdiplus::Graphics graphics(dc);
            draw(graphics, trial);
        }
        EndPaint(window, &paint);
        return 0;
    }
    case WM_KEYDOWN:
    case WM_KEYUP:
        if (controllerStatus == ERROR_SUCCESS) break;
        if (wParam == VK_LEFT || wParam == VK_RIGHT || wParam == VK_SPACE) {
            apply_input(trial, message == WM_KEYDOWN && wParam == VK_LEFT,
                message == WM_KEYDOWN && wParam == VK_RIGHT, (GetKeyState(VK_SPACE) & 0x8000) != 0);
            InvalidateRect(window, nullptr, FALSE);
            return 0;
        }
        break;
    case WM_KILLFOCUS:
        apply_input(trial, false, false, false);
        break;
    case WM_DESTROY:
        speakerTest.Close();
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(window, message, wParam, lParam);
}
}

int wmain(int argc, wchar_t* argv[]) {
    wchar_t path[32768];
    const DWORD length = GetModuleFileNameW(nullptr, path, ARRAYSIZE(path));
    if (!length || length == ARRAYSIZE(path)) return 1;
    const auto appFolder = std::filesystem::path(path).parent_path();
    result = verify_patch(appFolder);
    if (argc == 2 && std::wstring_view(argv[1]) == L"--verify") return result;
    if (argc == 2 && std::wstring_view(argv[1]) == L"--verify-usb")
        return result == 0 ? static_cast<int>(verify_usb(appFolder)) : result;
    Gdiplus::GdiplusStartupInput startup;
    ULONG_PTR token{};
    if (Gdiplus::GdiplusStartup(&token, &startup, nullptr) != Gdiplus::Ok) return 1;

    int exitCode = 0;
    if ((argc == 2 || argc == 3) && std::wstring_view(argv[1]) == L"--self-test") {
        exitCode = self_test(argc == 3 ? argv[2] : L"self-test.json");
    } else if (argc == 3 && std::wstring_view(argv[1]) == L"--screenshot") {
        Gdiplus::Bitmap bitmap(width, height, PixelFormat32bppRGB);
        {
            Gdiplus::Graphics graphics(&bitmap);
            draw(graphics, trial);
        }
        const CLSID png = {0x557cf406, 0x1a04, 0x11d3, {0x9a, 0x73, 0, 0, 0xf8, 0x1e, 0xf3, 0x2e}};
        exitCode = bitmap.Save(argv[2], &png) == Gdiplus::Ok ? 0 : 1;
    } else {
        const HRESULT com = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
        HMODULE patch = load_patch(appFolder);
        if (patch) readController = reinterpret_cast<PhysicalStateFn>(
            GetProcAddress(patch, "DualSenseGetPhysicalState"));
        if (!readController) controllerStatus = missingPlugin;
        const auto instance = GetModuleHandleW(nullptr);
        WNDCLASSW windowClass{};
        windowClass.hInstance = instance;
        windowClass.lpfnWndProc = window_proc;
        windowClass.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));
        windowClass.lpszClassName = L"DualSenseDiagnostics";
        RegisterClassW(&windowClass);
        constexpr DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
        RECT bounds{0, 0, width, height};
        AdjustWindowRect(&bounds, style, FALSE);
        const auto window = CreateWindowW(windowClass.lpszClassName, L"DualSense diagnostics",
            style, CW_USEDEFAULT, CW_USEDEFAULT, bounds.right - bounds.left,
            bounds.bottom - bounds.top, nullptr, nullptr, instance, nullptr);
        if (window) {
            CreateWindowW(L"BUTTON", L"Test USB speaker", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
                30, 404, 175, 29, window, reinterpret_cast<HMENU>(speakerButton), instance, nullptr);
            SetTimer(window, 1, 50, nullptr);
            ShowWindow(window, SW_SHOW);
            MSG message{};
            while (GetMessageW(&message, nullptr, 0, 0) > 0) {
                TranslateMessage(&message);
                DispatchMessageW(&message);
            }
        } else {
            exitCode = 1;
        }
        if (patch) FreeLibrary(patch);
        if (SUCCEEDED(com)) CoUninitialize();
    }
    Gdiplus::GdiplusShutdown(token);
    return exitCode;
}

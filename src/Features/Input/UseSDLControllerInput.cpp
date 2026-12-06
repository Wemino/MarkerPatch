#pragma once

#include "../../Globals.cpp"

// =========================
// UseSDLControllerInput
// =========================

// The XInput proxy checks this before opening a direct HID connection.
extern "C" BOOL WINAPI MarkerPatchUsesSDLFeedback()
{
	static const bool enabled = [] {
		mINI::INIStructure config;
		mINI::INIFile(SystemHelper::GetModulePath() + "\\MarkerPatch.ini").read(config);
		try
		{
			const auto value = config.get("Input").get("UseSDLControllerInput");
			return value.empty() || std::stoi(value) == 1;
		}
		catch (const std::exception&)
		{
			return true;
		}
	}();
	return enabled;
}

safetyhook::InlineHook XInputGetStateHook;
safetyhook::InlineHook XInputSetStateHook;
safetyhook::InlineHook XInputGetCapabilitiesHook;
static safetyhook::MidHook PlayerDamageFeedbackHook;
static safetyhook::MidHook PlayerGaitHook;
static safetyhook::MidHook PlayerStompHook;
static safetyhook::MidHook PlayerAlternateStompHook;

template <size_t Size>
static safetyhook::MidHook GuardedFeedbackHook(uintptr_t rva, const BYTE (&expected)[Size],
	safetyhook::MidHookFn callback)
{
	const auto base = reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr));
	auto* site = reinterpret_cast<void*>(base + rva);
	BYTE actual[Size]{};
	if (!ReadProcessMemory(GetCurrentProcess(), site, actual, sizeof(actual), nullptr) ||
		!std::equal(std::begin(expected), std::end(expected), actual))
		return {};
	return safetyhook::create_mid(site, callback);
}

static void OnPlayerGait(safetyhook::Context& ctx)
{
	if (!ctx.esi || ctx.esi != local_player_getter()(0)) return;
	// The native locomotion update reads this mode before sending its
	// EnterPlayerWalkMode / EnterPlayerRunMode messages.
	const DWORD mode = *reinterpret_cast<const DWORD*>(ctx.esi + 0x6B8);
	if (mode == 1) ControllerHelper::RecordFootstep(Footstep::Walk);
	else if (mode == 2) ControllerHelper::RecordFootstep(Footstep::Run);
	else FootstepCapture::gait.store(0);
}

static void OnPlayerStomp(safetyhook::Context& ctx)
{
	const auto player = *reinterpret_cast<const uintptr_t*>(ctx.esi + 0x50);
	if (player && player == local_player_getter()(0))
		ControllerHelper::RecordFootstep(Footstep::Stomp);
}

static void ApplyPlayerFootstepFeedback()
{
	if (!local_player_getter()) return;
	constexpr BYTE gait[] = {0x8B, 0x86, 0xB8, 0x06, 0, 0, 0x39, 0x86, 0xBC, 0x06, 0, 0};
	constexpr BYTE stomp[] = {0xE8, 0xE6, 0x8C, 0xFE, 0xFF, 0x8A, 0x44, 0x24, 0x1B};
	constexpr BYTE alternateStomp[] = {0xE8, 0x85, 0x8B, 0xFE, 0xFF, 0x8A, 0x44, 0x24, 0x1B};
	PlayerGaitHook = GuardedFeedbackHook(0x481F2A, gait, OnPlayerGait);
	// Both branches of the stomp state action share the player in [ESI+50h].
	PlayerStompHook = GuardedFeedbackHook(0x497A95, stomp, OnPlayerStomp);
	PlayerAlternateStompHook = GuardedFeedbackHook(0x497AB6, alternateStomp, OnPlayerStomp);
	if (PlayerGaitHook || PlayerStompHook || PlayerAlternateStompHook) FootstepCapture::Start();
	FootstepCapture::eventRumble = PlayerGaitHook || PlayerStompHook || PlayerAlternateStompHook || PlayerDamageFeedbackHook;
}

static void OnPlayerDamageFeedback(safetyhook::Context& ctx)
{
	const auto getPlayer = local_player_getter();
	if (!ctx.edi || !ctx.esi || ctx.esi != getPlayer(0)) return;

	const auto* packet = reinterpret_cast<const BYTE*>(ctx.edi);
	const auto flags = *reinterpret_cast<const DWORD*>(packet + 0x54);
	const auto amount = *reinterpret_cast<const float*>(packet + 0x50);
	ControllerHelper::RecordDamage(damage_feedback_type(flags), amount);
}

static void ApplyPlayerDamageFeedback()
{
	if (!local_player_getter()) return;
	// Observe the applied damage packet before flags can skip iMsgPlayerDamaged.
	constexpr BYTE expected[] = {0x8B, 0x4F, 0x54, 0xC1, 0xE9, 0x1A, 0xF6, 0xC1, 0x01, 0x75, 0x69};
	PlayerDamageFeedbackHook = GuardedFeedbackHook(0x4930F8, expected, OnPlayerDamageFeedback);
}

static DWORD WINAPI XInputGetCapabilities_Hook(DWORD index, DWORD flags, XINPUT_CAPABILITIES* caps)
{
	if (!caps || (flags != 0 && flags != XINPUT_FLAG_GAMEPAD)) return ERROR_BAD_ARGUMENTS;
	static thread_local bool pumping = false;
	if (index != 0 || pumping)
		return XInputGetCapabilitiesHook.stdcall<DWORD>(index, flags, caps);

	if (!ControllerHelper::IsConnected())
	{
		pumping = true;
		ControllerHelper::ProcessSDLEvents();
		pumping = false;
	}
	if (!ControllerHelper::IsConnected())
		return XInputGetCapabilitiesHook.stdcall<DWORD>(index, flags, caps);

	*caps = {};
	caps->Type = XINPUT_DEVTYPE_GAMEPAD;
	caps->SubType = XINPUT_DEVSUBTYPE_GAMEPAD;
	caps->Gamepad = {0xF3FF, 255, 255, -1, -1, -1, -1};
	if (SDL_GetBooleanProperty(SDL_GetGamepadProperties(ControllerHelper::GetGamepad()),
	                          SDL_PROP_GAMEPAD_CAP_RUMBLE_BOOLEAN, false))
	{
		caps->Flags = XINPUT_CAPS_FFB_SUPPORTED;
		caps->Vibration = {65535, 65535};
	}
	return ERROR_SUCCESS;
}

static DWORD WINAPI XInputGetState_Hook(DWORD dwUserIndex, XINPUT_STATE* pState)
{
	static thread_local bool s_inHook = false;
	if (s_inHook)
	{
		return XInputGetStateHook.stdcall<DWORD>(dwUserIndex, pState);
	}

	if (!pState) return ERROR_BAD_ARGUMENTS;
	if (dwUserIndex != 0) return ERROR_DEVICE_NOT_CONNECTED;

	s_inHook = true;
	DWORD result = ControllerHelper::PollController(pState, InvertABXYButtons);
	s_inHook = false;

	if (AchievementSupport && pState)
	{
		AchievementOverlay::FeedControllerState(*pState, result == ERROR_SUCCESS);

		if (AchievementOverlay::WantCaptureController())
		{
			ZeroMemory(&pState->Gamepad, sizeof(XINPUT_GAMEPAD)); // hide input from the game
		}
	}

	return result;
}

static DWORD WINAPI XInputSetState_Hook(DWORD dwUserIndex, XINPUT_VIBRATION* pVibration)
{
	static thread_local bool s_inHook = false;
	if (s_inHook)
	{
		return XInputSetStateHook.stdcall<DWORD>(dwUserIndex, pVibration);
	}

	if (dwUserIndex != 0) return ERROR_DEVICE_NOT_CONNECTED;

	s_inHook = true;
	DWORD result = ControllerHelper::SetVibration(pVibration);
	s_inHook = false;
	return result;
}

static void ApplyUseSDLControllerInput()
{
	if (!UseSDLControllerInput) return;

	if (!ControllerHelper::InitializeSDLGamepad()) return;
	ApplyPlayerDamageFeedback();
	ApplyPlayerFootstepFeedback();
	XInputGetStateHook = HookHelper::CreateHookAPI(L"XINPUT1_3.dll", "XInputGetState", &XInputGetState_Hook);
	XInputSetStateHook = HookHelper::CreateHookAPI(L"XINPUT1_3.dll", "XInputSetState", &XInputSetState_Hook);
	XInputGetCapabilitiesHook = HookHelper::CreateHookAPI(L"XINPUT1_3.dll", "XInputGetCapabilities", &XInputGetCapabilities_Hook);
}

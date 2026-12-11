#pragma once

#include "../../Globals.cpp"

// =========================
// DisableCameraShake
// =========================

safetyhook::InlineHook ShakeCameraModifier_Update;
safetyhook::InlineHook DrunkCameraModifier_Update;
safetyhook::InlineHook RollCameraModifier_Update;

static void UpdateWithoutCameraChange(safetyhook::InlineHook& hook, uintptr_t thisp, float frameTime, float blendFraction, const uint8_t* unmodifiedData, uint8_t* currentData)
{
	if (!DisableCameraShake)
	{
		hook.unsafe_thiscall<void>(thisp, frameTime, blendFraction, unmodifiedData, currentData);
		return;
	}

	// CameraData: position (0x00), anchor (0x10), yaw/pitch/roll (0x20), fov (0x30)
	uint8_t saved[0x34];
	std::memcpy(saved, currentData, sizeof(saved));

	hook.unsafe_thiscall<void>(thisp, frameTime, blendFraction, unmodifiedData, currentData);

	std::memcpy(currentData, saved, sizeof(saved));
}

static void __fastcall ShakeCameraModifier_Update_Hook(uintptr_t thisp, int, float frameTime, float blendFraction, const uint8_t* unmodifiedData, uint8_t* currentData)
{
	UpdateWithoutCameraChange(ShakeCameraModifier_Update, thisp, frameTime, blendFraction, unmodifiedData, currentData);
}

static void __fastcall DrunkCameraModifier_Update_Hook(uintptr_t thisp, int, float frameTime, float blendFraction, const uint8_t* unmodifiedData, uint8_t* currentData)
{
	UpdateWithoutCameraChange(DrunkCameraModifier_Update, thisp, frameTime, blendFraction, unmodifiedData, currentData);
}

static void __fastcall RollCameraModifier_Update_Hook(uintptr_t thisp, int, float frameTime, float blendFraction, const uint8_t* unmodifiedData, uint8_t* currentData)
{
	UpdateWithoutCameraChange(RollCameraModifier_Update, thisp, frameTime, blendFraction, unmodifiedData, currentData);
}

static void ApplyDisableCameraShake()
{
	if (!DisableCameraShake) return;

	// Random shake of explosions, stomps, impacts, enemy attacks and scripted events
	ShakeCameraModifier_Update = HookHelper::CreateHook((void*)GetAddress(Addr::ShakeCameraModifier_Update), &ShakeCameraModifier_Update_Hook);

	// Swaying pitch, yaw, roll and FOV, used while floating in zero gravity and in scripted moments
	DrunkCameraModifier_Update = HookHelper::CreateHook((void*)GetAddress(Addr::DrunkCameraModifier_Update), &DrunkCameraModifier_Update_Hook);

	// Rocking camera roll triggered by scripted events
	RollCameraModifier_Update = HookHelper::CreateHook((void*)GetAddress(Addr::RollCameraModifier_Update), &RollCameraModifier_Update_Hook);
}

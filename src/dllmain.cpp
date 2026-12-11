#pragma once

#include "Globals.cpp"

#include "Features/Fixes/HavokPhysicsFix.cpp"
#include "Features/Fixes/HighCoreCPUFix.cpp"
#include "Features/Fixes/ThreadAffinityFix.cpp"
#include "Features/Fixes/VSyncRefreshRateFix.cpp"
#include "Features/Fixes/FixFrameLimiter.cpp"
#include "Features/Fixes/FixDifficultyRewards.cpp"
#include "Features/Fixes/FixSuitIDConflicts.cpp"
#include "Features/Fixes/FixSaveStringHandling.cpp"
#include "Features/Fixes/FixAutomaticWeaponFireRate.cpp"
#include "Features/Fixes/FixSolarArrayElevator.cpp"
#include "Features/Fixes/FixBlurResolution.cpp"
#include "Features/Fixes/FixShadowBlur.cpp"
#include "Features/Fixes/FixFlareArtifacts.cpp"
#include "Features/Fixes/FixVertexNormals.cpp"
#include "Features/Fixes/FixClothPhysics.cpp"
#include "Features/Fixes/FixMenuSpeed.cpp"
#include "Features/Fixes/FixGameClock.cpp"
#include "Features/Fixes/FixMainLoopSpin.cpp"
#include "Features/Fixes/FixStreamingBudget.cpp"
#include "Features/Fixes/FixAudioSyncStall.cpp"
#include "Features/Fixes/PreloadStreamedTextures.cpp"
#include "Features/Fixes/FixInputHistory.cpp"
#include "Features/Fixes/FixImpalingProjectiles.cpp"
#include "Features/Fixes/FixExplosionDamage.cpp"
#include "Features/Fixes/FixOffscreenEffects.cpp"
#include "Features/Fixes/FixSuitChangeTiming.cpp"
#include "Features/Fixes/FixHazardSuitIcon.cpp"
#include "Features/Fixes/FixStuckChaseCamera.cpp"
#include "Features/Fixes/FixSaveSlotDateTime.cpp"

#include "Features/General/AchievementSupport.cpp"
#include "Features/General/DisableOnlineFeatures.cpp"
#include "Features/General/IncreasedEntityPersistence.cpp"
#include "Features/General/IncreasedDecalPersistence.cpp"
#include "Features/General/SkipIntro.cpp"
#include "Features/General/SkipArtificialLoadingDelay.cpp"
#include "Features/General/AlwaysSucceedQTE.cpp"
#include "Features/General/SkipHackingMinigame.cpp"
#include "Features/General/ASILoader.cpp"

#include "Features/Display/AutoResolution.cpp"
#include "Features/Display/FontScaling.cpp"
#include "Features/Display/FOVScaling.cpp"
#include "Features/Display/DisableCameraShake.cpp"

#include "Features/Input/DisableKeyboardHook.cpp"
#include "Features/Input/ExtraMouseButtonBinding.cpp"
#include "Features/Input/AutoHideMouseCursor.cpp"
#include "Features/Input/RawMouseInput.cpp"
#include "Features/Input/FilterInputDevices.cpp"
#include "Features/Input/UseSDLControllerInput.cpp"
#include "Features/Input/DisableControllerAimAcceleration.cpp"
#include "Features/Input/PlayStationButtonIcons.cpp"

#include "Features/Graphics/TextureFiltering.cpp"
#include "Features/Graphics/DynamicShadowResolution.cpp"
#include "Features/Graphics/ImprovedAntiAliasing.cpp"

#include "Features/Modding/ArchiveDump.cpp"
#include "Features/Modding/ModFiles.cpp"
#include "Features/Modding/StreamMap.cpp"
#include "Features/Modding/ArchiveStreamHook.cpp"

#include "Features/DLC/BonusUnlocks.cpp"
#include "Features/DLC/MultiplayerSuit.cpp"

#include "Features/General/MarkerPatchMenu.cpp"

#include "Features/Misc/MainLoopHook.cpp"
#include "Features/Misc/ResolutionHook.cpp"
#include "Features/Misc/D3D9ApiMidHook.cpp"

#include "Initialization/Initialization.cpp"

BOOL APIENTRY DllMain(HMODULE hModule, DWORD ul_reason_for_call, LPVOID lpReserved)
{
	switch (ul_reason_for_call)
	{
		case DLL_PROCESS_ATTACH:
		{
			// Prevents DLL from receiving thread notifications
			DisableThreadLibraryCalls(hModule);

			// Wait for the previous instance to exit if the game was restarted by the LAA patcher
			LAAPatcher::WaitForPreviousInstance();

			g_State.isUALPresent = IsUALPresent();

			// Skip wrapper initialization when loaded as .asi
			if (!g_State.isUALPresent)
			{
				SystemHelper::LoadProxyLibrary();
			}

			regOpenKeyHook = HookHelper::CreateHookAPI(L"advapi32.dll", "RegOpenKeyExW", &RegOpenKeyExW_Hook);
			break;
		}
		case DLL_PROCESS_DETACH:
		{
			if (lpReserved == nullptr && UseSDLControllerInput)
			{
				ControllerHelper::ShutdownSDLGamepad();
			}
			break;
		}
	}
	return TRUE;
}

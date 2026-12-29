#pragma once

#include "../../Globals.cpp"

// ==========================
// IncreasedEntityPersistence
// ==========================

safetyhook::InlineHook EnemyLifetimeManager_ResetPopLimit;
safetyhook::InlineHook EnemyLifetimeManager_Ctor;

static int __fastcall EnemyLifetimeManager_ResetPopLimit_Hook(char* thisp, int, int bucketType, int size)
{
	// The game want to clean up the array
	if (size == 0)
	{
		return EnemyLifetimeManager_ResetPopLimit.thiscall<int>(thisp, bucketType, size);
	}

	if (bucketType == 0) // bodies
	{
		size = std::max(size, IncreasedEntityPersistenceBodies);
	}

	if (bucketType == 1) // limbs
	{
		size = std::max(size, IncreasedEntityPersistenceLimbs);
	}

	return EnemyLifetimeManager_ResetPopLimit.thiscall<int>(thisp, bucketType, size);
}

static char* __fastcall EnemyLifetimeManager_Ctor_Hook(char* thisp)
{
	char* result = EnemyLifetimeManager_Ctor.thiscall<char*>(thisp);

	if (IncreasedEntityPersistenceBodies != 0)
	{
		EnemyLifetimeManager_ResetPopLimit.thiscall<int>(thisp, 0, IncreasedEntityPersistenceBodies); // CORPSE
	}

	if (IncreasedEntityPersistenceLimbs != 0)
	{
		EnemyLifetimeManager_ResetPopLimit.thiscall<int>(thisp, 1, IncreasedEntityPersistenceLimbs); // BODYPART
	}

	return result;
}

static void ApplyIncreasedEntityPersistence()
{
	if (!IncreasedEntityPersistence) return;

	EnemyLifetimeManager_ResetPopLimit = HookHelper::CreateHook((void*)GetAddress(Addr::EnemyLifetimeManager_ResetPopLimit), &EnemyLifetimeManager_ResetPopLimit_Hook);
	EnemyLifetimeManager_Ctor = HookHelper::CreateHook((void*)GetAddress(Addr::EnemyLifetimeManager_Ctor), &EnemyLifetimeManager_Ctor_Hook);
}

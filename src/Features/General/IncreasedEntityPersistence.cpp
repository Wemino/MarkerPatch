#pragma once

#include "../../Globals.cpp"

// ==========================
// IncreasedEntityPersistence
// ==========================

safetyhook::InlineHook EnemyLifetimeManager_ResetPopLimit;
safetyhook::InlineHook EnemyLifetimeManager_Ctor;
safetyhook::InlineHook FunctionScheduler_ScheduleFunction_Generic;
safetyhook::InlineHook HealthComponent_Ctor;

static void(__cdecl* IMsgDataHandle_Unbind)(unsigned int) = nullptr;

static constexpr int DEFERRED_FUNCTION_COUNT = 1024;

struct DeferredFunction
{
	void(__cdecl* ptr)(void*, void*);
	void* value0;
	void* value1;
	DeferredFunction* pNext;
};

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

static void __fastcall FunctionScheduler_ScheduleFunction_Generic_Hook(uintptr_t thisp, int, void* callback, unsigned int nDelayFrames, void* pContext, void* pContext2)
{
	DeferredFunction*& pFreeList = *reinterpret_cast<DeferredFunction**>(thisp);

	// Without a free entry the game runs the current list again from inside a callback and deletes objects twice
	if (!pFreeList)
	{
		DeferredFunction* functions = new DeferredFunction[DEFERRED_FUNCTION_COUNT];

		for (int i = 0; i < DEFERRED_FUNCTION_COUNT; i++)
		{
			functions[i].pNext = i + 1 < DEFERRED_FUNCTION_COUNT ? &functions[i + 1] : nullptr;
		}

		pFreeList = functions;
	}

	FunctionScheduler_ScheduleFunction_Generic.unsafe_thiscall<void>(thisp, callback, nDelayFrames, pContext, pContext2);
}

static uintptr_t __fastcall HealthComponent_Ctor_Hook(uintptr_t thisp, int, void* pGameObj, void* attrPacket)
{
	uintptr_t result = HealthComponent_Ctor.unsafe_thiscall<uintptr_t>(thisp, pGameObj, attrPacket);

	// The game has 512 message handles, m_lastDamageData keeps one for as long as the body exists and never uses it
	IMsgDataHandle_Unbind(*reinterpret_cast<unsigned int*>(thisp + 0x24));

	return result;
}

static void ApplyIncreasedEntityPersistence()
{
	if (!IncreasedEntityPersistence) return;

	EnemyLifetimeManager_ResetPopLimit = HookHelper::CreateHook((void*)GetAddress(Addr::EnemyLifetimeManager_ResetPopLimit), &EnemyLifetimeManager_ResetPopLimit_Hook);
	EnemyLifetimeManager_Ctor = HookHelper::CreateHook((void*)GetAddress(Addr::EnemyLifetimeManager_Ctor), &EnemyLifetimeManager_Ctor_Hook);
	FunctionScheduler_ScheduleFunction_Generic = HookHelper::CreateHook((void*)GetAddress(Addr::FunctionScheduler_ScheduleFunction_Generic), &FunctionScheduler_ScheduleFunction_Generic_Hook);
	IMsgDataHandle_Unbind = reinterpret_cast<decltype(IMsgDataHandle_Unbind)>(GetAddress(Addr::IMsgDataHandle_Unbind));
	HealthComponent_Ctor = HookHelper::CreateHook((void*)GetAddress(Addr::HealthComponent_Ctor), &HealthComponent_Ctor_Hook);
}

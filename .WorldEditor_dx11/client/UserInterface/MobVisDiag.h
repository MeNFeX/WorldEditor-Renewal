#pragma once

#include "Locale_inc.h"

#if defined(ENABLE_MOB_VIS_DIAG) && ENABLE_MOB_VIS_DIAG

class CInstanceBase;

// logs/mob_vis.txt + logs/mob_mesh_explode.txt — batch CS / mesh explode hunting.
namespace MobVisDiag
{
	void ResetSession();
	void Log(const char* szFmt, ...);
	void OnBatchEnqueue(bool bOk, UINT vtx, int bones, bool bEnemyOnlySkipped);
	void OnBatchFlush(UINT entities, UINT dispatches, UINT groups);
	void OnStaleBatchBind(DWORD dwVID);
	void OnRenderNoCS(DWORD dwVID, const char* szWhy);
	// why: 10=no batched shader, 11=defer off, 12=not allowed (PC/NPC), a=why b=vtx
	void OnBatchSkip(UINT why, UINT vtx);
	void OnEnemyDeform(CInstanceBase* pInst, const char* szTag);
	void OnEnemyRender(CInstanceBase* pInst, const char* szTag);
}

#define MOB_VIS_LOG(...) MobVisDiag::Log(__VA_ARGS__)

#else

class CInstanceBase;

namespace MobVisDiag
{
	inline void ResetSession() {}
	inline void Log(const char*, ...) {}
	inline void OnBatchEnqueue(bool, UINT, int, bool) {}
	inline void OnBatchFlush(UINT, UINT, UINT) {}
	inline void OnStaleBatchBind(DWORD) {}
	inline void OnRenderNoCS(DWORD, const char*) {}
	inline void OnBatchSkip(UINT, UINT) {}
	inline void OnEnemyDeform(CInstanceBase*, const char*) {}
	inline void OnEnemyRender(CInstanceBase*, const char*) {}
}

#define MOB_VIS_LOG(...) ((void)0)

#endif

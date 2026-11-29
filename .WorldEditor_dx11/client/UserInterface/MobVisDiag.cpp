#include "StdAfx.h"
#include "MobVisDiag.h"

#if defined(ENABLE_MOB_VIS_DIAG) && ENABLE_MOB_VIS_DIAG

#include "InstanceBase.h"
#include "PythonCharacterManager.h"
#include "../GameLib/ActorInstance.h"
#include "../GameLib/RaceMotionData.h"
#include "../EterGrnLib/ModelInstance.h"
#include "../EterGrnLib/LODController.h"

#include <cstdio>
#include <cstdarg>
#include <direct.h>
#include <cstring>

namespace MobVisDiag
{
	static DWORD s_dwLastFlushTick = 0;
	static char s_szBuf[1 << 15];
	static size_t s_nBuf = 0;
	static DWORD s_dwEnqueueFail = 0;
	static DWORD s_dwStale = 0;
	static DWORD s_dwNoCS = 0;

	static DWORD s_dwExplodeFlush = 0;
	static char s_szExplodeBuf[1 << 16];
	static size_t s_nExplode = 0;
	static bool s_bExplodeHeader = false;

	static void Flush(bool bForce)
	{
		if (s_nBuf == 0)
			return;
		const DWORD now = GetTickCount();
		if (!bForce && (now - s_dwLastFlushTick) < 500 && s_nBuf < (sizeof(s_szBuf) * 3) / 4)
			return;
		_mkdir("logs");
		FILE* fp = nullptr;
		if (fopen_s(&fp, "logs/mob_vis.txt", "a") != 0 || !fp)
			return;
		fwrite(s_szBuf, 1, s_nBuf, fp);
		fclose(fp);
		s_nBuf = 0;
		s_szBuf[0] = 0;
		s_dwLastFlushTick = now;
	}

	static void FlushExplode(bool bForce)
	{
		if (s_nExplode == 0)
			return;
		const DWORD now = GetTickCount();
		if (!bForce && (now - s_dwExplodeFlush) < 200 && s_nExplode < 10000)
			return;
		_mkdir("logs");
		FILE* fp = nullptr;
		if (fopen_s(&fp, "logs/mob_mesh_explode.txt", s_bExplodeHeader ? "a" : "w") != 0 || !fp)
			return;
		if (!s_bExplodeHeader)
		{
			SYSTEMTIME st;
			GetLocalTime(&st);
			fprintf(fp,
				"=== MOB MESH EXPLODE DIAG ===\n"
				"Started %04d-%02d-%02d %02d:%02d:%02d\n"
				"CS_BATCHED=%d ENEMY_VS_INST=%d\n"
				"ROOT_FIX: SetBoneMatrices clears ALL leftover bones; CS uploads full skeleton\n"
				"Format: TAG vid race mot upd skipCS shared bonesHint csReady csValid pos dist cluster\n\n",
				(int)st.wYear, (int)st.wMonth, (int)st.wDay,
				(int)st.wHour, (int)st.wMinute, (int)st.wSecond,
#if defined(ENABLE_MESH_DEFORM_CS_BATCHED) && ENABLE_MESH_DEFORM_CS_BATCHED
				1,
#else
				0,
#endif
#if defined(ENABLE_SKINNED_INSTANCED_ENEMIES) && ENABLE_SKINNED_INSTANCED_ENEMIES
				1
#else
				0
#endif
			);
			s_bExplodeHeader = true;
		}
		fwrite(s_szExplodeBuf, 1, s_nExplode, fp);
		fclose(fp);
		s_nExplode = 0;
		s_szExplodeBuf[0] = 0;
		s_dwExplodeFlush = now;
	}

	void ResetSession()
	{
		Flush(true);
		FlushExplode(true);
		s_bExplodeHeader = false;
		_mkdir("logs");
		FILE* fp = nullptr;
		if (fopen_s(&fp, "logs/mob_vis.txt", "w") == 0 && fp)
		{
			SYSTEMTIME st;
			GetLocalTime(&st);
			fprintf(fp,
				"=== MOB VIS DIAG ===\n"
				"Started %04d-%02d-%02d %02d:%02d:%02d\n"
				"BATCHED=%d ENEMY_ONLY=%d\n\n",
				(int)st.wYear, (int)st.wMonth, (int)st.wDay,
				(int)st.wHour, (int)st.wMinute, (int)st.wSecond,
#if defined(ENABLE_MESH_DEFORM_CS_BATCHED) && ENABLE_MESH_DEFORM_CS_BATCHED
				1,
#else
				0,
#endif
#if defined(MESH_DEFORM_BATCH_ENEMY_ONLY) && MESH_DEFORM_BATCH_ENEMY_ONLY
				1
#else
				0
#endif
			);
			fclose(fp);
		}
		s_nBuf = 0;
		s_dwEnqueueFail = s_dwStale = s_dwNoCS = 0;
		s_dwLastFlushTick = GetTickCount();
	}

	void Log(const char* szFmt, ...)
	{
		if (!szFmt)
			return;
		char line[480];
		va_list args;
		va_start(args, szFmt);
		vsnprintf_s(line, _TRUNCATE, szFmt, args);
		va_end(args);
		char out[520];
		sprintf_s(out, "[%u] %s\n", GetTickCount(), line);
		const size_t n = strlen(out);
		if (s_nBuf + n >= sizeof(s_szBuf))
			Flush(true);
		if (s_nBuf + n < sizeof(s_szBuf))
		{
			memcpy(s_szBuf + s_nBuf, out, n);
			s_nBuf += n;
			s_szBuf[s_nBuf] = 0;
		}
		Flush(false);
	}

	static void ExplodeLog(const char* szLine)
	{
		if (!szLine)
			return;
		char out[560];
		sprintf_s(out, "[%u] %s\n", GetTickCount(), szLine);
		const size_t n = strlen(out);
		if (s_nExplode + n >= sizeof(s_szExplodeBuf))
			FlushExplode(true);
		if (s_nExplode + n < sizeof(s_szExplodeBuf))
		{
			memcpy(s_szExplodeBuf + s_nExplode, out, n);
			s_nExplode += n;
			s_szExplodeBuf[s_nExplode] = 0;
		}
		FlushExplode(false);
	}

	void OnBatchEnqueue(bool bOk, UINT vtx, int bones, bool bEnemyOnlySkipped)
	{
		if (bEnemyOnlySkipped)
			return;
		if (bOk)
			return;
		if (++s_dwEnqueueFail > 20 && (s_dwEnqueueFail % 50) != 0)
			return;
		Log("ENQUEUE_FAIL vtx=%u bones=%d (fallback single CS)", vtx, bones);
	}

	void OnBatchFlush(UINT entities, UINT dispatches, UINT groups)
	{
		static DWORD s_dwLast = 0;
		const DWORD now = GetTickCount();
		if (now - s_dwLast < 1000)
			return;
		s_dwLast = now;
		Log("FLUSH ents=%u disp=%u groups=%u | fail=%u stale=%u noCS=%u",
			entities, dispatches, groups, s_dwEnqueueFail, s_dwStale, s_dwNoCS);
	}

	void OnStaleBatchBind(DWORD dwVID)
	{
		++s_dwStale;
		if (s_dwStale <= 8 || (s_dwStale % 40) == 0)
			Log("STALE_BATCH VID=%u → VS skin fallback", dwVID);
	}

	void OnRenderNoCS(DWORD dwVID, const char* szWhy)
	{
		++s_dwNoCS;
		if (s_dwNoCS <= 8 || (s_dwNoCS % 40) == 0)
			Log("RENDER_NO_CS VID=%u why=%s", dwVID, szWhy ? szWhy : "?");
	}

	void OnBatchSkip(UINT why, UINT vtx)
	{
		static DWORD s_skip[16] = {};
		const UINT idx = (why < 16) ? why : 0;
		++s_skip[idx];
		if (s_skip[idx] > 8 && (s_skip[idx] % 100) != 0)
			return;
		const char* sz = "?";
		if (why == 10) sz = "no_batched_shader";
		else if (why == 11) sz = "defer_off";
		else if (why == 12) sz = "not_allowed";
		Log("BATCH_SKIP why=%u(%s) vtx=%u count=%u", why, sz, vtx, s_skip[idx]);
	}

	static const char* MotName(UINT t)
	{
		switch (t)
		{
		case CRaceMotionData::TYPE_WAIT: return "WAIT";
		case CRaceMotionData::TYPE_MOVE: return "MOVE";
		case CRaceMotionData::TYPE_ATTACK: return "ATTACK";
		case CRaceMotionData::TYPE_DIE: return "DIE";
		case CRaceMotionData::TYPE_EVENT: return "SPAWN";
		case CRaceMotionData::TYPE_DAMAGE: return "DMG";
		default: return "OTH";
		}
	}

	static void SnapshotEnemy(CInstanceBase* pInst, const char* szTag)
	{
		if (!pInst || !szTag)
			return;
		if (!(pInst->IsEnemy() && !pInst->IsPC() && !pInst->IsStone()))
			return;

		CActorInstance& rk = pInst->GetGraphicThingInstanceRef();
		const Vector3& pos = rk.GetPosition();
		float dist = 0.0f;
		if (CInstanceBase* pMain = CPythonCharacterManager::Instance().GetMainInstancePtr())
			dist = pInst->NEW_GetDistanceFromDestInstance(*pMain);

		int skipCS = -1, shared = -1, bones = -1, csReady = -1, csValid = -1;
		CGrannyLODController* pLod = rk.GetLODControllerPointer(0);
		if (pLod && pLod->isModelInstance())
		{
			CGrannyModelInstance* pMI = pLod->GetModelInstance();
			if (pMI)
			{
#ifdef ENABLE_MESH_DEFORM_CS
				skipCS = pMI->IsSkipMeshDeformCS() ? 1 : 0;
				csReady = pMI->IsMeshDeformCSReady() ? 1 : 0;
				csValid = pMI->IsMeshDeformCSHasValidOutput() ? 1 : 0;
#endif
				shared = pMI->IsSkipSharedPoseDeform() ? 1 : 0;
				bones = pMI->GetMaxBoneIndexHint();
			}
		}

		// Cluster detect: same race within 5 units of another logged enemy.
		static DWORD s_lastRace[32];
		static float s_lastX[32], s_lastY[32];
		static int s_lastN = 0;
		int cluster = 0;
		const DWORD race = pInst->GetRace();
		for (int i = 0; i < s_lastN; ++i)
		{
			if (s_lastRace[i] != race)
				continue;
			const float dx = pos.x - s_lastX[i];
			const float dy = pos.y - s_lastY[i];
			if (dx * dx + dy * dy < 25.0f)
				++cluster;
		}
		if (s_lastN < 32)
		{
			s_lastRace[s_lastN] = race;
			s_lastX[s_lastN] = pos.x;
			s_lastY[s_lastN] = pos.y;
			++s_lastN;
		}
		else
		{
			for (int i = 0; i < 31; ++i)
			{
				s_lastRace[i] = s_lastRace[i + 1];
				s_lastX[i] = s_lastX[i + 1];
				s_lastY[i] = s_lastY[i + 1];
			}
			s_lastRace[31] = race;
			s_lastX[31] = pos.x;
			s_lastY[31] = pos.y;
		}

		static DWORD s_dwBurst = 0;
		static DWORD s_dwLast = 0;
		const DWORD now = GetTickCount();
		if (now - s_dwLast > 1500)
			s_dwBurst = 0;
		if (s_dwBurst > 120)
			return;
		++s_dwBurst;
		s_dwLast = now;

		char line[560];
		sprintf_s(line,
			"%s vid=%u race=%u mot=%s upd=%d skipCS=%d shared=%d bonesHint=%d csReady=%d csValid=%d "
			"pos=(%.0f,%.0f,%.0f) dist=%.0f cluster=%d",
			szTag,
			pInst->GetVirtualID(),
			race,
			MotName(rk.GetCurMotionType()),
			rk.IsDeformUpdated() ? 1 : 0,
			skipCS, shared, bones, csReady, csValid,
			pos.x, pos.y, pos.z, dist, cluster);
		ExplodeLog(line);
		Log("%s", line);
		if (cluster > 0)
		{
			char warn[200];
			sprintf_s(warn, "WARN_CLUSTER vid=%u race=%u near=%d (same race <5u)",
				pInst->GetVirtualID(), race, cluster);
			ExplodeLog(warn);
		}
		if (skipCS == 1)
			ExplodeLog("WARN_SKIPCS sticky on enemy — should be 0");
		if (csReady == 1 && csValid == 0 && strcmp(szTag, "DEFORM_POST") == 0)
			ExplodeLog("WARN_CS_NO_VALID after deform — UAV empty");
	}

	void OnEnemyDeform(CInstanceBase* pInst, const char* szTag)
	{
		SnapshotEnemy(pInst, szTag ? szTag : "DEFORM");
	}

	void OnEnemyRender(CInstanceBase* pInst, const char* szTag)
	{
		SnapshotEnemy(pInst, szTag ? szTag : "RENDER");
	}
}

#endif

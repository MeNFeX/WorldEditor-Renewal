#include "StdAfx.h"
#include "MetinVisDiag.h"

#if defined(ENABLE_METIN_VIS_DIAG) && ENABLE_METIN_VIS_DIAG

#include "InstanceBase.h"
#include "PythonCharacterManager.h"
#include "MetinInstancedRenderer.h"
#include "../EterGrnLib/LODController.h"
#include "../EterGrnLib/ModelInstance.h"
#include "../EterLib/ShaderManager.h"

#include <cstdio>
#include <cstdarg>
#include <direct.h>
#include <cmath>

namespace MetinVisDiag
{
	static DWORD s_dwLastFlushTick = 0;
	static char s_szBuf[1 << 16];
	static size_t s_nBuf = 0;

	static void Flush(bool bForce)
	{
		if (s_nBuf == 0)
			return;
		const DWORD now = GetTickCount();
		if (!bForce && (now - s_dwLastFlushTick) < 500 && s_nBuf < (sizeof(s_szBuf) * 3) / 4)
			return;

		_mkdir("logs");
		FILE* fp = nullptr;
		// Open/close each flush so the file is not locked while the client runs.
		if (fopen_s(&fp, "logs/metin_vis.txt", "a") != 0 || !fp)
			return;
		fwrite(s_szBuf, 1, s_nBuf, fp);
		fclose(fp);
		s_nBuf = 0;
		s_szBuf[0] = 0;
		s_dwLastFlushTick = now;
	}

	void ResetSession()
	{
		Flush(true);
		_mkdir("logs");
		FILE* fp = nullptr;
		if (fopen_s(&fp, "logs/metin_vis.txt", "w") == 0 && fp)
		{
			SYSTEMTIME st;
			GetLocalTime(&st);
			fprintf(fp,
				"=== METIN VIS DIAG ===\n"
				"Started %04d-%02d-%02d %02d:%02d:%02d\n"
				"BATCHED=%d FAST_DEFORM=%d SKIP_DEFORM=%d SKIP_RENDER=%d\n\n",
				(int)st.wYear, (int)st.wMonth, (int)st.wDay,
				(int)st.wHour, (int)st.wMinute, (int)st.wSecond,
#if defined(ENABLE_MESH_DEFORM_CS_BATCHED) && ENABLE_MESH_DEFORM_CS_BATCHED
				1,
#else
				0,
#endif
#if defined(METIN_INSTANCED_FAST_DEFORM) && METIN_INSTANCED_FAST_DEFORM
				1,
#else
				0,
#endif
#if defined(METIN_INSTANCED_SKIP_DEFORM) && METIN_INSTANCED_SKIP_DEFORM
				1,
#else
				0,
#endif
#if defined(METIN_INSTANCED_SKIP_RENDER) && METIN_INSTANCED_SKIP_RENDER
				1
#else
				0
#endif
			);
			fclose(fp);
		}
		s_nBuf = 0;
		s_dwLastFlushTick = GetTickCount();
	}

	void Log(const char* szFmt, ...)
	{
		if (!szFmt)
			return;
		char line[512];
		va_list args;
		va_start(args, szFmt);
		vsnprintf_s(line, _TRUNCATE, szFmt, args);
		va_end(args);

		char out[560];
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

	void LogMatrixSample(DWORD dwVID, const char* szTag, const float* m16)
	{
		if (!m16)
		{
			Log("VID=%u %s matrix=NULL", dwVID, szTag ? szTag : "?");
			return;
		}
		const float tx = m16[12], ty = m16[13], tz = m16[14];
		const float sx = sqrtf(m16[0] * m16[0] + m16[1] * m16[1] + m16[2] * m16[2]);
		const bool bNan = !isfinite(tx) || !isfinite(ty) || !isfinite(tz) || !isfinite(sx);
		const bool bTiny = (sx < 1e-3f);
		Log("VID=%u %s T=(%.1f,%.1f,%.1f) scale~%.3f%s%s",
			dwVID, szTag ? szTag : "mat",
			tx, ty, tz, sx,
			bNan ? " NAN" : "",
			bTiny ? " TINY_SCALE" : "");
	}

	void LogStoneSnapshot(DWORD dwVID, const char* szStage)
	{
		CInstanceBase* p = CPythonCharacterManager::Instance().GetInstancePtr(dwVID);
		if (!p || !p->IsStone())
		{
			Log("VID=%u %s — instance missing or not stone", dwVID, szStage ? szStage : "?");
			return;
		}

		TPixelPosition pos;
		p->NEW_GetPixelPosition(&pos);

		CActorInstance& rk = p->GetGraphicThingInstanceRef();
		const int lodCount = (int)rk.GetLODControllerCount();
		CGrannyLODController* pLod = lodCount > 0 ? rk.GetLODControllerPointer(0) : nullptr;
		CGrannyModelInstance* pMI = pLod ? pLod->GetModelInstance() : nullptr;
		const bool bEmpty = pMI ? pMI->IsEmpty() : true;
		const bool bRigid = pMI ? pMI->HasRigidMeshes() : false;
		const Matrix* pMats = pMI ? pMI->GetMeshMatricesPtr() : nullptr;

		const bool bCan = p->GetRenderStatus() ? true : false;
		const bool bElig = p->IsEligibleForMetinInstancedRender() ? true : false;
		const bool bWas = CMetinInstancedRenderer::Instance().WasInstanced(dwVID);
		const bool bActive = CMetinInstancedRenderer::Instance().IsActive();

#if defined(ENABLE_MESH_DEFORM_CS_BATCHED) && ENABLE_MESH_DEFORM_CS_BATCHED
		const bool bBatchAvail = SHADERMANAGER.IsMeshDeformCSBatchedAvailable();
#else
		const bool bBatchAvail = false;
#endif

		Log("VID=%u %s pos=(%.1f,%.1f,%.1f) canRender=%d elig=%d wasInst=%d vtfActive=%d lod=%d empty=%d rigid=%d batchCS=%d",
			dwVID, szStage ? szStage : "snap",
			pos.x, pos.y, pos.z,
			bCan ? 1 : 0, bElig ? 1 : 0, bWas ? 1 : 0, bActive ? 1 : 0,
			lodCount, bEmpty ? 1 : 0, bRigid ? 1 : 0, bBatchAvail ? 1 : 0);

		if (pMats)
			LogMatrixSample(dwVID, "meshMatrices[0]", reinterpret_cast<const float*>(&pMats[0]));
		else
			Log("VID=%u meshMatrices=NULL (VTF would draw identity/garbage)", dwVID);
	}
}

#endif // ENABLE_METIN_VIS_DIAG

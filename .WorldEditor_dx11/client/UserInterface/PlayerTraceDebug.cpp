#include "StdAfx.h"

#ifdef ENABLE_DEBUG_OVERLAY

#include "PlayerTraceDebug.h"
#include "PythonCharacterManager.h"
#include "InstanceBase.h"
#include "Locale_inc.h"
#include "DebugOverlay.h"
#include "../EterLib/DebugFrameStats.h"
#include "../EterLib/ResourceManager.h"
#include "../EterLib/StateManager.h"
#include "../EterLib/ShaderManager.h"
#if defined(ENABLE_SKINNED_INSTANCED_MOBS) && ENABLE_SKINNED_INSTANCED_MOBS
#include "MobSkinnedInstancedRenderer.h"
#include "../GameLib/ActorInstance.h"
#include "../EterGrnLib/LODController.h"
#include "../EterGrnLib/ModelInstance.h"
#endif

#include "../eterLib/GrpTextInstance.h"
#include "../eterLib/GrpText.h"
#include "../eterPythonLib/PythonGraphic.h"

#include <cstdio>
#include <cstdarg>
#include <direct.h>
#include <cstring>

namespace
{
	static const DWORD COL_BG = 0xF0101018;
	static const DWORD COL_HDR = 0xF0181828;
	static const DWORD COL_BORDER = 0xFF6A4A3A;
	static const DWORD COL_TITLE = 0xFFFFCC66;
	static const DWORD COL_LABEL = 0xFFB0C0D0;
	static const DWORD COL_VALUE = 0xFFE8E8F0;
	static const DWORD COL_OK = 0xFF60E080;
	static const DWORD COL_WARN = 0xFFFFCC44;
	static const DWORD COL_BAD = 0xFFFF6060;
	static const DWORD COL_DIM = 0xFF808890;
	static const DWORD COL_CPU = 0xFFFFAA66;
}

CPlayerTraceDebug gs_PlayerTraceDebug;

CPlayerTraceDebug::CPlayerTraceDebug()
	: m_bInitialized(false)
	, m_bEnabled(false)
	, m_iRingHead(0)
	, m_iRingCount(0)
	, m_uPcAlive(0), m_uPcMounted(0), m_uPcOnFoot(0), m_uModelParts(0)
	, m_uNameActive(0), m_uNameCulled(0)
	, m_uDeformSingle(0), m_uDeformBatch(0)
	, m_uGearSkip(0), m_uPartsRendered(0)
	, m_nLogBuf(0)
	, m_dwLastLogFlushTick(0)
	, m_fPosX(40.0f), m_fPosY(40.0f)
	, m_fPanelWidth(540.0f), m_fPanelHeight(540.0f)
	, m_pFont(nullptr), m_pFontSmall(nullptr)
{
	memset(m_aRing, 0, sizeof(m_aRing));
	memset(m_fCostAcc, 0, sizeof(m_fCostAcc));
	memset(m_fCostDisp, 0, sizeof(m_fCostDisp));
	m_szLogBuf[0] = 0;
}

CPlayerTraceDebug::~CPlayerTraceDebug()
{
	Destroy();
}

void CPlayerTraceDebug::Initialize()
{
	if (m_bInitialized)
		return;
	CGraphicText* pFontRes = NULL;
	static const char* kFonts[] = { "Tahoma:16b.fnt", "Tahoma:12.fnt", "Tahoma:14.fnt" };
	for (int i = 0; i < 3; ++i)
	{
		CResource* pRes = CResourceManager::Instance().GetResourcePointer(kFonts[i]);
		if (pRes && !pRes->IsEmpty())
		{
			pFontRes = (CGraphicText*)pRes;
			break;
		}
	}
	if (!pFontRes)
		return;
	m_pFont = CGraphicTextInstance::New();
	m_pFont->SetTextPointer(pFontRes);
	m_pFont->SetHorizonalAlign(CGraphicTextInstance::HORIZONTAL_ALIGN_LEFT);
	m_pFont->SetColor(1.f, 1.f, 1.f);
	m_pFontSmall = CGraphicTextInstance::New();
	m_pFontSmall->SetTextPointer(pFontRes);
	m_pFontSmall->SetHorizonalAlign(CGraphicTextInstance::HORIZONTAL_ALIGN_LEFT);
	m_pFontSmall->SetColor(0.9f, 0.9f, 0.95f);
	m_bInitialized = true;
}

void CPlayerTraceDebug::Destroy()
{
	FlushLogBuffer(true);
	if (m_pFont) { CGraphicTextInstance::Delete(m_pFont); m_pFont = nullptr; }
	if (m_pFontSmall) { CGraphicTextInstance::Delete(m_pFontSmall); m_pFontSmall = nullptr; }
	m_bEnabled = false;
	m_bInitialized = false;
}

void CPlayerTraceDebug::Toggle()
{
	if (!m_bInitialized)
		Initialize();
	m_bEnabled = !m_bEnabled;
	if (m_bEnabled)
	{
		WriteHeader();
		Push("SESSION", "Alt+F8 ON — PC/mount debug. Mounted PCs = solo CS (no VS_INST). Shift+F8=MOB.");
	}
	else
	{
		WriteLine("--- PLAYER TRACE OFF ---");
		FlushLogBuffer(true);
	}
}

void CPlayerTraceDebug::WriteHeader()
{
#if !defined(ENABLE_PLAYER_TRACE_FILE_LOG) || !ENABLE_PLAYER_TRACE_FILE_LOG
	return;
#else
	_mkdir("logs");
	FILE* fp = fopen("logs/player_trace.txt", "w");
	if (!fp)
		return;
	fprintf(fp,
		"=== PLAYER TRACE (F8) ===\n"
		"PC+mount+pet: VS_INST like mobs (per-instance bones; mounted no shared pose).\n"
		"Horse Collect uses horse world matrix. Hybrid skip always draws leftover mounts.\n"
		"Watch: PC_VS_INST inst>0, mounts visible, TextTail world batch.\n"
		"Shift+F8 = MOB TRACE | F10 = UI TRACE\n\n");
	fclose(fp);
#endif
}

void CPlayerTraceDebug::FlushLogBuffer(bool bForce)
{
#if !defined(ENABLE_PLAYER_TRACE_FILE_LOG) || !ENABLE_PLAYER_TRACE_FILE_LOG
	m_nLogBuf = 0;
	m_szLogBuf[0] = 0;
	(void)bForce;
	return;
#else
	if (m_nLogBuf <= 0)
		return;
	const DWORD now = ELTimer_GetMSec();
	if (!bForce && (now - m_dwLastLogFlushTick) < 200 && m_nLogBuf < 3500)
		return;
	FILE* fp = fopen("logs/player_trace.txt", "a");
	if (fp)
	{
		fwrite(m_szLogBuf, 1, m_nLogBuf, fp);
		fclose(fp);
	}
	m_nLogBuf = 0;
	m_szLogBuf[0] = 0;
	m_dwLastLogFlushTick = now;
#endif
}

void CPlayerTraceDebug::WriteLine(const char* szLine)
{
	if (!szLine)
		return;
	const int n = (int)strlen(szLine);
	if (m_nLogBuf + n + 2 >= (int)sizeof(m_szLogBuf))
		FlushLogBuffer(true);
	memcpy(m_szLogBuf + m_nLogBuf, szLine, n);
	m_nLogBuf += n;
	m_szLogBuf[m_nLogBuf++] = '\n';
	m_szLogBuf[m_nLogBuf] = 0;
}

void CPlayerTraceDebug::Push(const char* szStage, const char* szFmt, ...)
{
	if (!m_bEnabled)
		return;
	char szDetail[kDetailLen];
	va_list args;
	va_start(args, szFmt);
	// Never abort on long fmt (old STATS line crashed F8 via vsprintf_s).
	_vsnprintf_s(szDetail, _TRUNCATE, szFmt, args);
	va_end(args);
	PushInternal(szStage, szDetail);
}

void CPlayerTraceDebug::PushInternal(const char* szStage, const char* szDetail)
{
	SEvent& e = m_aRing[m_iRingHead];
	e.dwTick = ELTimer_GetMSec();
	strncpy_s(e.szStage, szStage ? szStage : "", _TRUNCATE);
	strncpy_s(e.szDetail, szDetail ? szDetail : "", _TRUNCATE);
	m_iRingHead = (m_iRingHead + 1) % kRingSize;
	if (m_iRingCount < kRingSize)
		++m_iRingCount;

	char szLine[384];
	sprintf_s(szLine, "[%u] %s | %s", e.dwTick, e.szStage, e.szDetail);
	WriteLine(szLine);
	FlushLogBuffer(false);
}

void CPlayerTraceDebug::OnFrameStats(unsigned pcAlive, unsigned modelParts, unsigned nameActive, unsigned nameCulled,
	unsigned deformSingle, unsigned deformBatch, unsigned partsInstanced, unsigned partsSingle,
	unsigned pcMounted, unsigned pcOnFoot)
{
	if (!m_bEnabled)
		return;
	m_uPcAlive = pcAlive;
	m_uPcMounted = pcMounted;
	m_uPcOnFoot = pcOnFoot;
	m_uModelParts = modelParts;
	m_uNameActive = nameActive;
	m_uNameCulled = nameCulled;
	m_uDeformSingle = deformSingle;
	m_uDeformBatch = deformBatch;
	m_uGearSkip = partsInstanced;
	m_uPartsRendered = partsSingle;
}

void CPlayerTraceDebug::SetNameCullStats(unsigned nameActive, unsigned nameCulled)
{
	if (!m_bEnabled)
		return;
	m_uNameActive = nameActive;
	m_uNameCulled = nameCulled;
}

void CPlayerTraceDebug::RefreshLiveStats()
{
	if (!m_bEnabled)
		return;

	unsigned pc = 0, pcMounted = 0, pcOnFoot = 0, parts = 0, partsInstanced = 0, partsSingle = 0;
#if defined(ENABLE_SKINNED_INSTANCED_MOBS) && ENABLE_SKINNED_INSTANCED_MOBS
	CMobSkinnedInstancedRenderer* pMob = nullptr;
	if (CMobSkinnedInstancedRenderer::Instance().IsActive())
		pMob = &CMobSkinnedInstancedRenderer::Instance();
#endif
	CPythonCharacterManager& mgr = CPythonCharacterManager::Instance();
	for (auto it = mgr.CharacterInstanceBegin(); it != mgr.CharacterInstanceEnd(); ++it)
	{
		CInstanceBase* p = *it;
		if (!p || !p->IsPC())
			continue;
		++pc;
		if (p->IsMountingHorse() || p->GetMountVnum() != 0)
			++pcMounted;
		else
			++pcOnFoot;
		CActorInstance& rkActor = p->GetGraphicThingInstanceRef();
		const unsigned lod = (unsigned)rkActor.GetLODControllerCount();
		parts += lod;
		for (unsigned i = 0; i < lod; ++i)
		{
			CGrannyLODController* pLod = rkActor.GetLODControllerPointer(i);
			if (!pLod || !pLod->isModelInstance())
				continue;
			CGrannyModelInstance* pMI = pLod->GetModelInstance();
			if (!pMI)
				continue;
#if defined(ENABLE_SKINNED_INSTANCED_MOBS) && ENABLE_SKINNED_INSTANCED_MOBS
			if (pMob && pMob->WasModelInstanced(pMI))
				++partsInstanced;
			else
#endif
				++partsSingle;
		}
	}

	unsigned deformSingle = 0, deformBatch = 0;
#ifdef ENABLE_MESH_DEFORM_CS
	const auto& st = SHADERMANAGER.GetMeshDeformCSStats();
	deformSingle = st.singleEntities;
	deformBatch = st.batchEntities;
#endif

	OnFrameStats(pc, parts, m_uNameActive, m_uNameCulled, deformSingle, deformBatch, partsInstanced, partsSingle, pcMounted, pcOnFoot);

	static DWORD s_lastLog = 0;
	const DWORD now = ELTimer_GetMSec();
	if (now - s_lastLog > 1000)
	{
		s_lastLog = now;
		const DWORD pcDraws = CDebugFrameStats::Instance().GetDrawCalls(OVERLAY_DRAW_CHARS_PC);
		const DWORD pcTris = CDebugFrameStats::Instance().GetTriangles(OVERLAY_DRAW_CHARS_PC);
		DWORD instBatches = 0, instCount = 0, instDraws = 0;
		DWORD pcBatches = 0, pcInst = 0, pcDrawsVs = 0, pcSharedBlock = 0, pcCollectOk = 0, pcCollectFail = 0;
#if defined(ENABLE_SKINNED_INSTANCED_MOBS) && ENABLE_SKINNED_INSTANCED_MOBS
		if (pMob)
		{
			instBatches = pMob->GetLastBatchCount();
			instCount = pMob->GetLastInstanceCount();
			instDraws = pMob->GetLastDrawCount();
			pcBatches = pMob->GetLastPcBatchCount();
			pcInst = pMob->GetLastPcInstanceCount();
			pcDrawsVs = pMob->GetLastPcDrawCount();
			pcSharedBlock = pMob->GetLastPcSharedBlocked();
			pcCollectOk = pMob->GetLastPcCollectOk();
			pcCollectFail = pMob->GetLastPcCollectFail();
		}
#endif
		Push("STATS", "pc=%u mount=%u foot=%u parts=%u instP=%u singleP=%u | vs bat=%u inst=%u | PCvs bat=%u inst=%u ok=%u fail=%u | draws=%u tris=%u defS=%u defB=%u",
			pc, pcMounted, pcOnFoot, parts, partsInstanced, partsSingle, instBatches, instCount,
			pcBatches, pcInst, pcCollectOk, pcCollectFail,
			pcDraws, pcTris, deformSingle, deformBatch);
	}
}

void CPlayerTraceDebug::AddCostMs(ECost cost, float ms)
{
	if (!m_bEnabled || cost < 0 || cost >= COST_COUNT)
		return;
	m_fCostAcc[cost] += ms;
}

void CPlayerTraceDebug::EndFrameCosts()
{
	if (!m_bEnabled)
		return;
	for (int i = 0; i < COST_COUNT; ++i)
	{
		m_fCostDisp[i] = m_fCostAcc[i];
		m_fCostAcc[i] = 0.f;
	}
}

const char* CPlayerTraceDebug::CostLabel(ECost c)
{
	switch (c)
	{
	case COST_CPU_UPDATE: return "Update";
	case COST_CPU_DEFORM: return "Deform";
	case COST_CPU_TEXT_UPDATE: return "Name update";
	case COST_CPU_TEXT_RENDER: return "Name render";
	default: return "?";
	}
}

void CPlayerTraceDebug::DrawQuad(float x1, float y1, float x2, float y2, DWORD color)
{
	CPythonGraphic::Instance().SetDiffuseColor(color);
	CPythonGraphic::Instance().RenderBar2d(x1, y1, x2, y2);
}

void CPlayerTraceDebug::DrawBorder(float x1, float y1, float x2, float y2, DWORD color)
{
	CPythonGraphic::Instance().SetDiffuseColor(color);
	CPythonGraphic::Instance().RenderLine2d(x1, y1, x2, y1);
	CPythonGraphic::Instance().RenderLine2d(x2, y1, x2, y2);
	CPythonGraphic::Instance().RenderLine2d(x2, y2, x1, y2);
	CPythonGraphic::Instance().RenderLine2d(x1, y2, x1, y1);
}

void CPlayerTraceDebug::Render()
{
	if (!m_bEnabled || !m_bInitialized)
		return;
	RefreshLiveStats();
	EndFrameCosts();

	if (!m_pFont || !m_pFontSmall)
		return;
	if (SHADERMANAGER.IsInitialized())
	{
		SHADERMANAGER.BeginUI();
		SHADERMANAGER.SetPipelineState(PSTATE_BLENDENABLE, TRUE);
		SHADERMANAGER.SetPipelineState(PSTATE_SRCBLEND, BLEND_SRCALPHA);
		SHADERMANAGER.SetPipelineState(PSTATE_DESTBLEND, BLEND_INVSRCALPHA);
		SHADERMANAGER.SetPipelineState(PSTATE_DEPTHENABLE, FALSE);
		SHADERMANAGER.CommitChanges();
	}

	const float x = m_fPosX, y = m_fPosY, w = m_fPanelWidth, h = m_fPanelHeight;
	DrawQuad(x, y, x + w, y + h, COL_BG);
	DrawQuad(x, y, x + w, y + 28, COL_HDR);
	DrawBorder(x, y, x + w, y + h, COL_BORDER);

	auto Draw = [&](CGraphicTextInstance* pf, const char* text, DWORD col, float lineY)
	{
		pf->SetColor(((col >> 16) & 0xFF) / 255.f, ((col >> 8) & 0xFF) / 255.f, (col & 0xFF) / 255.f);
		pf->SetValue(text);
		pf->Update();
		pf->SetPosition(x + 10.f, y + lineY);
		pf->Render();
	};

	char sz[220];
	float ly = 8.f;
	Draw(m_pFont, "PLAYER TRACE  (Alt+F8)  → logs/player_trace.txt", COL_TITLE, ly);
	ly = 36.f;

	sprintf_s(sz, "PCs alive: %u   mounted: %u   onFoot: %u",
		m_uPcAlive, m_uPcMounted, m_uPcOnFoot);
	Draw(m_pFontSmall, sz, COL_VALUE, ly); ly += 16.f;
	sprintf_s(sz, "modelParts: %u   (%.1f/PC)   mounted rider+horse VS_INST when ALLOW=1",
		m_uModelParts,
		m_uPcAlive > 0 ? (float)m_uModelParts / (float)m_uPcAlive : 0.f);
	Draw(m_pFontSmall, sz, COL_DIM, ly); ly += 16.f;

#if defined(ENABLE_SKINNED_INSTANCED_MOBS) && ENABLE_SKINNED_INSTANCED_MOBS
	{
		CMobSkinnedInstancedRenderer& mob = CMobSkinnedInstancedRenderer::Instance();
		sprintf_s(sz, "VS_INST: active=%d batches=%u inst=%u draws=%u rej=%u",
			mob.IsActive() ? 1 : 0,
			mob.GetLastBatchCount(), mob.GetLastInstanceCount(),
			mob.GetLastDrawCount(), mob.GetLastRejectCount());
		Draw(m_pFontSmall, sz,
			(mob.IsActive() && mob.GetLastInstanceCount() >= 8) ? COL_OK : COL_WARN, ly); ly += 16.f;
#if defined(ENABLE_SKINNED_INSTANCED_PCS) && ENABLE_SKINNED_INSTANCED_PCS
		sprintf_s(sz, "PC_VS_INST: batches=%u inst=%u draws=%u | sharedBlocked=%u",
			mob.GetLastPcBatchCount(), mob.GetLastPcInstanceCount(),
			mob.GetLastPcDrawCount(), mob.GetLastPcSharedBlocked());
		Draw(m_pFontSmall, sz,
			mob.GetLastPcInstanceCount() >= 8 ? COL_OK : COL_WARN, ly); ly += 14.f;
		sprintf_s(sz, "PC collect: ok=%u fail=%u | bones=PER-INSTANCE (attach-safe)",
			mob.GetLastPcCollectOk(), mob.GetLastPcCollectFail());
		Draw(m_pFontSmall, sz,
			mob.GetLastPcCollectFail() > mob.GetLastPcCollectOk() ? COL_BAD : COL_DIM, ly); ly += 14.f;
#endif
		sprintf_s(sz, "SHARED_POSE(mobs): groups=%u boneUpload=%u",
			mob.GetLastSharedPoseCount(), mob.GetLastBoneUploadCount());
		Draw(m_pFontSmall, sz, mob.GetLastSharedPoseCount() > 0 ? COL_OK : COL_DIM, ly); ly += 16.f;
	}
#endif

	sprintf_s(sz, "PARTS: instanced=%u  single=%u  (body/hair/weapon VS; rest single)",
		m_uGearSkip, m_uPartsRendered);
	Draw(m_pFontSmall, sz, m_uGearSkip > 0 ? COL_OK : COL_WARN, ly); ly += 16.f;

	const DWORD pcDraws = CDebugFrameStats::Instance().GetDrawCalls(OVERLAY_DRAW_CHARS_PC);
	const DWORD pcTris = CDebugFrameStats::Instance().GetTriangles(OVERLAY_DRAW_CHARS_PC);
	sprintf_s(sz, "PC DRAWS: %u   tris: %u  (body draws drop when PC_VS works)", pcDraws, pcTris);
	Draw(m_pFontSmall, sz, pcDraws > 800 ? COL_BAD : COL_OK, ly); ly += 16.f;

	sprintf_s(sz, "NAMES: active=%u  culled=%u  (crowd LOD)", m_uNameActive, m_uNameCulled);
	Draw(m_pFontSmall, sz, m_uNameActive > 64 ? COL_WARN : COL_OK, ly); ly += 16.f;

	sprintf_s(sz, "DEFORM CS: single=%u  batch=%u  (instanced body skips CS)",
		m_uDeformSingle, m_uDeformBatch);
	Draw(m_pFontSmall, sz, m_uDeformSingle > 50 ? COL_BAD : COL_LABEL, ly); ly += 18.f;

	Draw(m_pFontSmall, "CPU tracked (PC scopes, last frame ms):", COL_TITLE, ly); ly += 15.f;
	float total = 0.f;
	for (int i = 0; i < COST_COUNT; ++i)
	{
		sprintf_s(sz, "  %-12s %6.2f", CostLabel((ECost)i), m_fCostDisp[i]);
		Draw(m_pFontSmall, sz, COL_CPU, ly); ly += 14.f;
		total += m_fCostDisp[i];
	}
	sprintf_s(sz, "  TOTAL          %6.2f", total);
	Draw(m_pFontSmall, sz, COL_WARN, ly); ly += 18.f;

	sprintf_s(sz, "GLOBAL: chars=%.1fms  hud=%.1fms  names=%.1fms  deform=%.1fms",
		CDebugFrameStats::Instance().GetCpuMs(OVERLAY_CPU_CHARS),
		CDebugFrameStats::Instance().GetCpuMs(OVERLAY_CPU_UI),
		CDebugFrameStats::Instance().GetCpuMs(OVERLAY_CPU_TEXT),
		CDebugFrameStats::Instance().GetCpuMs(OVERLAY_CPU_DEFORM));
	Draw(m_pFontSmall, sz, COL_LABEL, ly); ly += 18.f;
	Draw(m_pFontSmall, "PC VS_INST + far POSE FREEZE (still visible)", COL_TITLE, ly); ly += 14.f;
	Draw(m_pFontSmall, "  • <700 full | <1400 /4 | <2400 /8 | else /16 pose", COL_DIM, ly); ly += 13.f;
	Draw(m_pFontSmall, "  • Face: rigid on body via hybrid Render | sash/FX far hide", COL_DIM, ly); ly += 13.f;
	Draw(m_pFontSmall, "  • Close F6/F8 for real FPS", COL_DIM, ly); ly += 16.f;

	Draw(m_pFontSmall, "F8 = GRASS   |   Shift+F8 = MOB   |   F10 = UI", COL_DIM, ly); ly += 14.f;

	// Recent log lines
	Draw(m_pFontSmall, "Recent:", COL_TITLE, ly); ly += 14.f;
	const int show = m_iRingCount < 6 ? m_iRingCount : 6;
	for (int i = 0; i < show; ++i)
	{
		const int idx = (m_iRingHead - 1 - i + kRingSize * 2) % kRingSize;
		sprintf_s(sz, "  %s | %s", m_aRing[idx].szStage, m_aRing[idx].szDetail);
		Draw(m_pFontSmall, sz, COL_DIM, ly); ly += 12.f;
	}
}

CPlayerTraceCostScope::CPlayerTraceCostScope(bool bPC, CPlayerTraceDebug::ECost cost)
	: m_bActive(false)
	, m_cost(cost)
{
	if (!bPC || !CPlayerTraceDebug::Instance().IsEnabled())
		return;
	m_bActive = true;
	QueryPerformanceCounter(&m_t0);
}

CPlayerTraceCostScope::~CPlayerTraceCostScope()
{
	if (!m_bActive)
		return;
	LARGE_INTEGER t1, freq;
	QueryPerformanceCounter(&t1);
	QueryPerformanceFrequency(&freq);
	const double ms = (double)(t1.QuadPart - m_t0.QuadPart) * 1000.0 / (double)freq.QuadPart;
	CPlayerTraceDebug::Instance().AddCostMs(m_cost, (float)ms);
}

#endif

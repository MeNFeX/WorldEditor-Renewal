#include "StdAfx.h"

#ifdef ENABLE_DEBUG_OVERLAY

#include "MobTraceDebug.h"
#include "PythonCharacterManager.h"
#include "InstanceBase.h"
#include "Locale_inc.h"
#include "DebugOverlay.h"
#if defined(ENABLE_SKINNED_INSTANCED_MOBS) && ENABLE_SKINNED_INSTANCED_MOBS
#include "MobSkinnedInstancedRenderer.h"
#endif
#include "../EterLib/DebugFrameStats.h"

#include "../EterLib/ResourceManager.h"
#include "../EterLib/StateManager.h"
#include "../EterGrnLib/ModelInstance.h"

#include "../eterLib/ShaderManager.h"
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
	static const DWORD COL_BORDER = 0xFF3A4A6A;
	static const DWORD COL_TITLE = 0xFF7EC8FF;
	static const DWORD COL_LABEL = 0xFFB0C0D0;
	static const DWORD COL_VALUE = 0xFFE8E8F0;
	static const DWORD COL_OK = 0xFF60E080;
	static const DWORD COL_WARN = 0xFFFFCC44;
	static const DWORD COL_BAD = 0xFFFF6060;
	static const DWORD COL_DIM = 0xFF808890;
	static const DWORD COL_CPU = 0xFFFFAA66;
	static const DWORD COL_GPU = 0xFF88DDFF;
}

CMobTraceDebug gs_MobTraceDebug;

CMobTraceDebug::CMobTraceDebug()
	: m_bInitialized(false)
	, m_bEnabled(false)
	, m_dwFocusVID(0)
	, m_iRingHead(0)
	, m_iRingCount(0)
	, m_iTrackCount(0)
	, m_uLastEnq(0), m_uLastDisp(0), m_uLastGroups(0), m_uLastEnts(0)
	, m_uLastSingleDisp(0), m_uLastSingleEnts(0)
	, m_dwEnemyAlive(0)
	, m_nLogBuf(0)
	, m_dwLastLogFlushTick(0)
	, m_fPosX(420.0f), m_fPosY(40.0f)
	, m_fPanelWidth(520.0f), m_fPanelHeight(420.0f)
	, m_pFont(nullptr), m_pFontSmall(nullptr)
{
	memset(m_aRing, 0, sizeof(m_aRing));
	memset(m_aTracks, 0, sizeof(m_aTracks));
	memset(m_fCostAcc, 0, sizeof(m_fCostAcc));
	memset(m_fCostDisp, 0, sizeof(m_fCostDisp));
	m_szLogBuf[0] = 0;
}

CMobTraceDebug::~CMobTraceDebug()
{
	Destroy();
}

void CMobTraceDebug::Initialize()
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
	m_pFont->SetVerticalAlign(CGraphicTextInstance::VERTICAL_ALIGN_TOP);

	m_pFontSmall = CGraphicTextInstance::New();
	m_pFontSmall->SetTextPointer(pFontRes);
	m_pFontSmall->SetHorizonalAlign(CGraphicTextInstance::HORIZONTAL_ALIGN_LEFT);
	m_pFontSmall->SetVerticalAlign(CGraphicTextInstance::VERTICAL_ALIGN_TOP);
	m_bInitialized = true;
}

void CMobTraceDebug::Destroy()
{
	if (m_pFont) { CGraphicTextInstance::Delete(m_pFont); m_pFont = nullptr; }
	if (m_pFontSmall) { CGraphicTextInstance::Delete(m_pFontSmall); m_pFontSmall = nullptr; }
	FlushLogBuffer(true);
	m_bInitialized = false;
	m_bEnabled = false;
}

void CMobTraceDebug::Toggle()
{
	if (!m_bInitialized)
		Initialize();
	if (!m_bInitialized)
		return;

	m_bEnabled = !m_bEnabled;
	if (m_bEnabled)
	{
		m_iRingHead = 0;
		m_iRingCount = 0;
		memset(m_aRing, 0, sizeof(m_aRing));
		memset(m_fCostAcc, 0, sizeof(m_fCostAcc));
		memset(m_fCostDisp, 0, sizeof(m_fCostDisp));
		CDebugFrameStats::Instance().SetTracking(true);
		WriteHeader();
		Push(0, "SESSION", "Shift+F8 ON — VS_PNTSkinnedInst + CS_BatchedDeform. F8 = PLAYER TRACE.");
	}
	else
	{
		if (!CDebugOverlay::Instance().IsVisible())
			CDebugFrameStats::Instance().SetTracking(false);
		WriteLine("--- MOB TRACE OFF ---");
		FlushLogBuffer(true);
	}
}

void CMobTraceDebug::WriteHeader()
{
	m_nLogBuf = 0;
	m_szLogBuf[0] = '\0';
	m_dwLastLogFlushTick = GetTickCount();
#if !defined(ENABLE_MOB_TRACE_FILE_LOG) || !ENABLE_MOB_TRACE_FILE_LOG
	return;
#else
	_mkdir("logs");

	FILE* fp = nullptr;
	if (fopen_s(&fp, "logs/mob_trace.txt", "w") != 0 || !fp)
		return;

	SYSTEMTIME st;
	GetLocalTime(&st);
	fprintf(fp,
		"=== MOB TRACE (Shift+F8) ===\n"
		"Started %04d-%02d-%02d %02d:%02d:%02d\n"
		"BATCHED=%d ENEMY_ONLY=%d BUDGET=%d\n"
		"Watch: BATCH enq/disp/ents — CS batches then GPU-copies into private VB (visible bodies).\n"
		"Format: [tick] VID stage | detail\n\n",
		(int)st.wYear, (int)st.wMonth, (int)st.wDay,
		(int)st.wHour, (int)st.wMinute, (int)st.wSecond,
#if defined(ENABLE_MESH_DEFORM_CS_BATCHED) && ENABLE_MESH_DEFORM_CS_BATCHED
		1,
#else
		0,
#endif
#if defined(MESH_DEFORM_BATCH_ENEMY_ONLY) && MESH_DEFORM_BATCH_ENEMY_ONLY
		1,
#else
		0,
#endif
#if defined(ENABLE_CHAR_DEFORM_BUDGET) && ENABLE_CHAR_DEFORM_BUDGET
		1
#else
		0
#endif
	);
	fclose(fp);
#endif
}

void CMobTraceDebug::FlushLogBuffer(bool bForce)
{
#if !defined(ENABLE_MOB_TRACE_FILE_LOG) || !ENABLE_MOB_TRACE_FILE_LOG
	m_nLogBuf = 0;
	m_szLogBuf[0] = 0;
	(void)bForce;
	return;
#else
	if (m_nLogBuf == 0)
		return;
	const DWORD now = GetTickCount();
	if (!bForce && (now - m_dwLastLogFlushTick) < 1000)
		return;
	FILE* fp = nullptr;
	if (fopen_s(&fp, "logs/mob_trace.txt", "a") != 0 || !fp)
		return;
	fwrite(m_szLogBuf, 1, m_nLogBuf, fp);
	fclose(fp);
	m_nLogBuf = 0;
	m_szLogBuf[0] = 0;
	m_dwLastLogFlushTick = now;
#endif
}

void CMobTraceDebug::WriteLine(const char* szLine)
{
	if (!szLine)
		return;
	char out[320];
	sprintf_s(out, "[%u] %s\n", GetTickCount(), szLine);
	const size_t n = strlen(out);
	if (m_nLogBuf + n >= sizeof(m_szLogBuf))
		FlushLogBuffer(true);
	if (m_nLogBuf + n < sizeof(m_szLogBuf))
	{
		memcpy(m_szLogBuf + m_nLogBuf, out, n);
		m_nLogBuf += n;
		m_szLogBuf[m_nLogBuf] = 0;
	}
	FlushLogBuffer(false);
}

void CMobTraceDebug::PushInternal(DWORD dwVID, const char* szStage, const char* szDetail)
{
	SEvent& ev = m_aRing[m_iRingHead];
	ev.dwTick = GetTickCount();
	ev.dwVID = dwVID;
	strncpy_s(ev.szStage, szStage ? szStage : "?", _TRUNCATE);
	strncpy_s(ev.szDetail, szDetail ? szDetail : "", _TRUNCATE);
	m_iRingHead = (m_iRingHead + 1) % kRingSize;
	if (m_iRingCount < kRingSize)
		++m_iRingCount;

	char line[280];
	sprintf_s(line, "v%u %s | %s", dwVID, szStage ? szStage : "?", szDetail ? szDetail : "");
	WriteLine(line);
}

void CMobTraceDebug::Push(DWORD dwVID, const char* szStage, const char* szFmt, ...)
{
	if (!m_bEnabled)
		return;
	char detail[kDetailLen];
	va_list args;
	va_start(args, szFmt);
	vsnprintf_s(detail, _TRUNCATE, szFmt, args);
	va_end(args);
	PushInternal(dwVID, szStage, detail);
}

CMobTraceDebug::SMobTrack* CMobTraceDebug::FindTrack(DWORD dwVID)
{
	for (int i = 0; i < m_iTrackCount; ++i)
		if (m_aTracks[i].dwVID == dwVID)
			return &m_aTracks[i];
	return nullptr;
}

CMobTraceDebug::SMobTrack* CMobTraceDebug::EnsureTrack(DWORD dwVID)
{
	SMobTrack* p = FindTrack(dwVID);
	if (p)
		return p;
	if (m_iTrackCount >= kMaxTracked)
	{
		for (int i = 0; i < m_iTrackCount; ++i)
		{
			if (!m_aTracks[i].bAlive)
			{
				p = &m_aTracks[i];
				memset(p, 0, sizeof(*p));
				p->dwVID = dwVID;
				return p;
			}
		}
		return nullptr;
	}
	p = &m_aTracks[m_iTrackCount++];
	memset(p, 0, sizeof(*p));
	p->dwVID = dwVID;
	return p;
}

void CMobTraceDebug::OnCreateEnd(DWORD dwVID, DWORD dwRace, bool bOk, bool bIsEnemy, const char* szName)
{
	if (!m_bEnabled || !bIsEnemy)
		return;
	SMobTrack* p = EnsureTrack(dwVID);
	if (p)
	{
		p->bAlive = bOk;
		p->bIsEnemy = bIsEnemy;
		p->dwRace = dwRace;
		if (szName)
			strncpy_s(p->szName, szName, _TRUNCATE);
	}
	if (m_dwFocusVID == 0 && bOk)
		m_dwFocusVID = dwVID;
	Push(dwVID, "CREATE", "race=%u ok=%d name=%s", dwRace, bOk ? 1 : 0, szName ? szName : "?");
}

void CMobTraceDebug::OnDelete(DWORD dwVID)
{
	if (!m_bEnabled)
		return;
	SMobTrack* p = FindTrack(dwVID);
	if (p)
		p->bAlive = false;
	if (m_dwFocusVID == dwVID)
		m_dwFocusVID = 0;
	Push(dwVID, "DELETE", "gone");
}

void CMobTraceDebug::OnDeform(DWORD dwVID, const char* szPath)
{
	if (!m_bEnabled)
		return;
	if (m_dwFocusVID != 0 && dwVID != m_dwFocusVID)
		return;
	SMobTrack* p = FindTrack(dwVID);
	if (p && szPath)
		strncpy_s(p->szLastDeform, szPath, _TRUNCATE);
	static DWORD s_last = 0;
	const DWORD now = GetTickCount();
	if (now - s_last < 400)
		return;
	s_last = now;
	Push(dwVID, "DEFORM", "%s", szPath ? szPath : "?");
}

void CMobTraceDebug::OnBatchFrame(UINT enq, UINT disp, UINT groups, UINT ents, UINT singleDisp, UINT singleEnts)
{
	if (!m_bEnabled)
		return;
	m_uLastEnq = enq;
	m_uLastDisp = disp;
	m_uLastGroups = groups;
	m_uLastEnts = ents;
	m_uLastSingleDisp = singleDisp;
	m_uLastSingleEnts = singleEnts;

	static DWORD s_last = 0;
	const DWORD now = GetTickCount();
	if (now - s_last < 500)
		return;
	s_last = now;

	const char* verdict = "OK";
	if (enq == 0 && singleEnts > 8)
		verdict = "FAIL enq=0 (Allowed/defer bug?)";
	else if (enq > 0 && disp == 0)
		verdict = "FAIL enq>0 but no dispatch";
	else if (enq > 0 && ents > 0 && disp > 0 && ents <= disp)
		verdict = "WARN no merge (different model keys)";
	else if (ents > disp * 4)
		verdict = "OK merged";

	Push(0, "BATCH", "enq=%u disp=%u grp=%u ents=%u | single=%u/%u | %s",
		enq, disp, groups, ents, singleDisp, singleEnts, verdict);
}

void CMobTraceDebug::AddCostMs(ECost cost, float ms)
{
	if (!m_bEnabled || cost < 0 || cost >= COST_COUNT)
		return;
	m_fCostAcc[cost] += ms;
}

void CMobTraceDebug::EndFrameCosts()
{
	for (int i = 0; i < COST_COUNT; ++i)
	{
		m_fCostDisp[i] = m_fCostAcc[i];
		m_fCostAcc[i] = 0.0f;
	}
}

const char* CMobTraceDebug::CostLabel(ECost c)
{
	switch (c)
	{
	case COST_CPU_UPDATE: return "Update";
	case COST_CPU_DEFORM: return "Deform";
	case COST_CPU_TEXT_UPDATE: return "Name project";
	case COST_CPU_TEXT_ARRANGE: return "Name arrange";
	case COST_CPU_TEXT_RENDER: return "Name render";
	default: return "?";
	}
}

void CMobTraceDebug::RefreshFocusedSnapshot()
{
	m_dwEnemyAlive = 0;
	CPythonCharacterManager& cm = CPythonCharacterManager::Instance();
	for (CPythonCharacterManager::CharacterIterator it = cm.CharacterInstanceBegin();
		it != cm.CharacterInstanceEnd(); ++it)
	{
		CInstanceBase* p = *it;
		if (p && p->IsEnemy() && !p->IsPC() && !p->IsStone())
			++m_dwEnemyAlive;
	}

	if (m_dwFocusVID == 0)
	{
		for (int i = 0; i < m_iTrackCount; ++i)
		{
			if (m_aTracks[i].bAlive)
			{
				m_dwFocusVID = m_aTracks[i].dwVID;
				break;
			}
		}
	}
}

void CMobTraceDebug::DrawQuad(float x1, float y1, float x2, float y2, DWORD color)
{
	CPythonGraphic::Instance().SetDiffuseColor(color);
	CPythonGraphic::Instance().RenderBar2d(x1, y1, x2, y2);
}

void CMobTraceDebug::DrawBorder(float x1, float y1, float x2, float y2, DWORD color)
{
	CPythonGraphic::Instance().SetDiffuseColor(color);
	CPythonGraphic::Instance().RenderLine2d(x1, y1, x2, y1);
	CPythonGraphic::Instance().RenderLine2d(x2, y1, x2, y2);
	CPythonGraphic::Instance().RenderLine2d(x2, y2, x1, y2);
	CPythonGraphic::Instance().RenderLine2d(x1, y2, x1, y1);
}

void CMobTraceDebug::Render()
{
	if (!m_bEnabled || !m_bInitialized)
		return;

	RefreshFocusedSnapshot();

	if (SHADERMANAGER.IsInitialized())
	{
		SHADERMANAGER.BeginUI();
		SHADERMANAGER.SetPipelineState(PSTATE_BLENDENABLE, TRUE);
		SHADERMANAGER.SetPipelineState(PSTATE_SRCBLEND, BLEND_SRCALPHA);
		SHADERMANAGER.SetPipelineState(PSTATE_DESTBLEND, BLEND_INVSRCALPHA);
		SHADERMANAGER.SetPipelineState(PSTATE_DEPTHENABLE, FALSE);
		SHADERMANAGER.SetPipelineState(PSTATE_CULLMODE, CULL_NONE);
		SHADERMANAGER.CommitChanges();
	}

#ifdef ENABLE_MESH_DEFORM_CS
	{
		const CShaderManager::MeshDeformCSStats& ds = SHADERMANAGER.GetMeshDeformCSStats();
		OnBatchFrame(ds.batchEnqueued, ds.batchDispatches, ds.batchGroups, ds.batchEntities,
			ds.singleDispatches, ds.singleEntities);
	}
#endif

	DrawQuad(m_fPosX, m_fPosY, m_fPosX + m_fPanelWidth, m_fPosY + m_fPanelHeight, COL_BG);
	DrawQuad(m_fPosX, m_fPosY, m_fPosX + m_fPanelWidth, m_fPosY + 28.0f, COL_HDR);
	DrawBorder(m_fPosX, m_fPosY, m_fPosX + m_fPanelWidth, m_fPosY + m_fPanelHeight, COL_BORDER);

	char szLine[256];
	int iX = (int)m_fPosX + 8;
	int iY = (int)m_fPosY + 6;
	const int iSmall = 12;
	const int iRight = (int)(m_fPosX + m_fPanelWidth - 8);

	auto Draw = [&](void* pFont, const char* text, DWORD color, int height)
	{
		CGraphicTextInstance* pf = (CGraphicTextInstance*)pFont;
		if (pf)
		{
			pf->SetValue(text);
			pf->SetPosition((float)iX, (float)iY);
			pf->SetColor(color);
			pf->Update();
			pf->Render();
		}
		iY += height;
	};

	Draw(m_pFont, "MOB TRACE  (Shift+F8)  → logs/mob_trace.txt", COL_TITLE, 16);
	iY += 4;
	EndFrameCosts();

	sprintf_s(szLine, "Enemies alive: %u  |  Focus VID: %u", m_dwEnemyAlive, m_dwFocusVID);
	Draw(m_pFontSmall, szLine, COL_LABEL, iSmall);

#if defined(ENABLE_SKINNED_INSTANCED_MOBS) && ENABLE_SKINNED_INSTANCED_MOBS
	{
		CMobSkinnedInstancedRenderer& mob = CMobSkinnedInstancedRenderer::Instance();
		sprintf_s(szLine, "VS_INST: active=%d batches=%u inst=%u draws=%u rej=%u",
			mob.IsActive() ? 1 : 0,
			mob.GetLastBatchCount(), mob.GetLastInstanceCount(),
			mob.GetLastDrawCount(), mob.GetLastRejectCount());
		Draw(m_pFontSmall, szLine,
			(mob.IsActive() && mob.GetLastInstanceCount() >= 8) ? COL_OK : COL_WARN, iSmall);
		sprintf_s(szLine, "SHARED_POSE: groups=%u boneUpload=%u (1 palette/group = GPU)",
			mob.GetLastSharedPoseCount(), mob.GetLastBoneUploadCount());
		Draw(m_pFontSmall, szLine,
			(mob.GetLastSharedPoseCount() > 0) ? COL_OK : COL_WARN, iSmall);
	}
#endif

	DWORD batchCol = COL_BAD;
	if (m_uLastEnts > 0 && m_uLastDisp > 0 && m_uLastEnts > m_uLastDisp)
		batchCol = COL_OK;
	else if (m_uLastEnq > 0)
		batchCol = COL_WARN;

	sprintf_s(szLine, "BATCH: enq=%u disp=%u grp=%u ents=%u",
		m_uLastEnq, m_uLastDisp, m_uLastGroups, m_uLastEnts);
	Draw(m_pFontSmall, szLine, batchCol, iSmall);

	sprintf_s(szLine, "SINGLE: disp=%u ents=%u  (should DROP when batch works)",
		m_uLastSingleDisp, m_uLastSingleEnts);
	Draw(m_pFontSmall, szLine, m_uLastSingleEnts > 50 && m_uLastEnq == 0 ? COL_BAD : COL_VALUE, iSmall);

	if (m_uLastEnq == 0 && m_uLastSingleEnts > 8)
	{
		Draw(m_pFontSmall, "FAIL: enq=0 — check Allowed left true until FlushDeferred", COL_BAD, iSmall);
	}
	else if (m_uLastEnts > m_uLastDisp && m_uLastDisp > 0)
	{
		const float avg = (float)m_uLastEnts / (float)m_uLastDisp;
		sprintf_s(szLine, "Avg ents/disp: %.1f  (ideal: many same GR2)", avg);
		Draw(m_pFontSmall, szLine, avg >= 4.0f ? COL_OK : COL_WARN, iSmall);
	}

	SMobTrack* pFocus = FindTrack(m_dwFocusVID);
	if (pFocus && pFocus->bAlive)
	{
		sprintf_s(szLine, "FOCUS VID=%u race=%u name=%s",
			pFocus->dwVID, pFocus->dwRace, pFocus->szName[0] ? pFocus->szName : "?");
		Draw(m_pFontSmall, szLine, COL_OK, iSmall);
		sprintf_s(szLine, "  DEFORM: %s", pFocus->szLastDeform[0] ? pFocus->szLastDeform : "-");
		Draw(m_pFontSmall, szLine, COL_DIM, iSmall);
	}
	else
	{
		Draw(m_pFontSmall, "No focused enemy — spawn mobs same race.", COL_WARN, iSmall);
	}

	iY += 2;
	Draw(m_pFontSmall, "--- CPU (tracked, last frame ms) ---", COL_CPU, iSmall);
	float cpuSum = 0.0f;
	for (int i = 0; i < COST_COUNT; ++i)
	{
		cpuSum += m_fCostDisp[i];
		sprintf_s(szLine, "  %-16s %6.3f ms", CostLabel((ECost)i), m_fCostDisp[i]);
		Draw(m_pFontSmall, szLine, COL_VALUE, iSmall);
	}
	sprintf_s(szLine, "  TOTAL            %6.3f ms", cpuSum);
	Draw(m_pFontSmall, szLine, COL_WARN, iSmall);

	const float gChars = CDebugFrameStats::Instance().GetCpuMs(OVERLAY_CPU_CHARS);
	const float gUi = CDebugFrameStats::Instance().GetCpuMs(OVERLAY_CPU_UI);
	const float gText = CDebugFrameStats::Instance().GetCpuMs(OVERLAY_CPU_TEXT);
	const DWORD mobDraws = CDebugFrameStats::Instance().GetDrawCalls(OVERLAY_DRAW_CHARS_MOB);
	sprintf_s(szLine, "GLOBAL: chars=%.1fms ui=%.1fms text=%.1fms mobDraws=%u",
		gChars, gUi, gText, mobDraws);
	Draw(m_pFontSmall, szLine, COL_GPU, iSmall);

	iY += 2;
	Draw(m_pFontSmall, "--- recent ---", COL_LABEL, iSmall);
	const int maxShow = 8;
	const int start = (m_iRingCount < kRingSize) ? 0 : m_iRingHead;
	const int count = m_iRingCount;
	int beginShow = count > maxShow ? count - maxShow : 0;
	int shown = 0;
	for (int i = beginShow; i < count && shown < maxShow; ++i)
	{
		const int idx = (start + i) % kRingSize;
		const SEvent& ev = m_aRing[idx];
		sprintf_s(szLine, "%u %s v%u %s", ev.dwTick % 100000, ev.szStage, ev.dwVID, ev.szDetail);
		if (strlen(szLine) > 70)
			szLine[70] = 0;
		DWORD col = COL_VALUE;
		if (strstr(ev.szDetail, "FAIL"))
			col = COL_BAD;
		else if (strstr(ev.szDetail, "OK"))
			col = COL_OK;
		Draw(m_pFontSmall, szLine, col, iSmall);
		++shown;
	}
}

CMobTraceCostScope::CMobTraceCostScope(DWORD dwVID, CMobTraceDebug::ECost cost)
	: m_dwVID(dwVID), m_cost(cost), m_bActive(false)
{
	m_t0.QuadPart = 0;
	CMobTraceDebug& tr = CMobTraceDebug::Instance();
	if (!tr.IsEnabled())
		return;
	if (dwVID != 0 && tr.GetFocusVID() != 0 && dwVID != tr.GetFocusVID())
		return;
	QueryPerformanceCounter(&m_t0);
	m_bActive = true;
}

CMobTraceCostScope::~CMobTraceCostScope()
{
	if (!m_bActive)
		return;
	LARGE_INTEGER t1, freq;
	QueryPerformanceCounter(&t1);
	QueryPerformanceFrequency(&freq);
	const double ms = (double)(t1.QuadPart - m_t0.QuadPart) * 1000.0 / (double)freq.QuadPart;
	CMobTraceDebug::Instance().AddCostMs(m_cost, (float)ms);
}

#endif // ENABLE_DEBUG_OVERLAY

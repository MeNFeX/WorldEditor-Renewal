#include "StdAfx.h"

#ifdef ENABLE_DEBUG_OVERLAY

#include "MetinTraceDebug.h"
#include "DebugOverlay.h"
#include "PythonCharacterManager.h"
#include "InstanceBase.h"
#include "Locale_inc.h"
#include "MetinInstancedRenderer.h"

#include "../EterLib/ResourceManager.h"
#include "../EterLib/StateManager.h"
#include "../EterGrnLib/LODController.h"
#include "../EterGrnLib/ModelInstance.h"
#include "../EterGrnLib/Model.h"

#include "../eterLib/ShaderManager.h"
#include "../eterLib/GrpTextInstance.h"
#include "../eterLib/GrpText.h"
#include "../eterPythonLib/PythonGraphic.h"

#include "../EterLib/DebugFrameStats.h"

#include <cstdio>
#include <cstdarg>
#include <direct.h>
#include <cstring>

// Registers CSingleton — required before any Instance() call (same pattern as CDebugFrameStats).
CMetinTraceDebug gs_MetinTraceDebug;

namespace
{
	static const DWORD COL_BG = 0xF0101018;
	static const DWORD COL_HDR = 0xF0181828;
	static const DWORD COL_BORDER = 0xFF3A4A6A;
	static const DWORD COL_TITLE = 0xFF7EC8FF;
	static const DWORD COL_LABEL = 0xFFA0A8B8;
	static const DWORD COL_OK = 0xFF60E080;
	static const DWORD COL_BAD = 0xFFE06060;
	static const DWORD COL_WARN = 0xFFE0C050;
	static const DWORD COL_VALUE = 0xFFE8ECF0;
	static const DWORD COL_DIM = 0xFF808890;
	static const DWORD COL_CPU = 0xFF70B0FF;
	static const DWORD COL_GPU = 0xFFE0A060;

	bool IsLifecycleStage(const char* szStage)
	{
		return szStage && (
			strcmp(szStage, "CREATE_BEGIN") == 0 ||
			strcmp(szStage, "CREATE_END") == 0 ||
			strcmp(szStage, "SETRACE") == 0 ||
			strcmp(szStage, "DELETE") == 0 ||
			strcmp(szStage, "FLUSH") == 0 ||
			strcmp(szStage, "TEXTAIL_ATT") == 0 ||
			strcmp(szStage, "TEXTAIL_DET") == 0 ||
			strcmp(szStage, "TEXTAIL_REG") == 0);
	}
}

CMetinTraceDebug::CMetinTraceDebug()
	: m_bEnabled(false)
	, m_bInitialized(false)
	, m_iRingHead(0)
	, m_iRingCount(0)
	, m_iTrackCount(0)
	, m_dwFocusVID(0)
	, m_dwLastFlushCollected(0)
	, m_dwLastFlushRejected(0)
	, m_dwLastFlushGroups(0)
	, m_dwLastFlushVtfDraws(0)
	, m_dwLastFlushVtfInst(0)
	, m_dwLastFlushFallback(0)
	, m_dwLastSnapshotTick(0)
	, m_dwLastCostLogTick(0)
	, m_nLogBuf(0)
	, m_dwLastLogFlushTick(0)
	, m_dwGpuMeshDrawsAcc(0), m_dwGpuMeshInstAcc(0), m_dwGpuMeshFbAcc(0)
	, m_dwGpuTextDrawsAcc(0)
	, m_dwGpuMeshDrawsDisp(0), m_dwGpuMeshInstDisp(0), m_dwGpuMeshFbDisp(0)
	, m_dwGpuTextDrawsDisp(0)
	, m_fPosX(360.0f)
	, m_fPosY(20.0f)
	, m_fPanelWidth(460.0f)
	, m_fPanelHeight(640.0f)
	, m_pFont(nullptr)
	, m_pFontSmall(nullptr)
{
	memset(m_aRing, 0, sizeof(m_aRing));
	memset(m_aTracks, 0, sizeof(m_aTracks));
	memset(m_fCostAcc, 0, sizeof(m_fCostAcc));
	memset(m_fCostDisp, 0, sizeof(m_fCostDisp));
	memset(m_szLogBuf, 0, sizeof(m_szLogBuf));
}

CMetinTraceDebug::~CMetinTraceDebug()
{
	Destroy();
}

void CMetinTraceDebug::Initialize()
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

void CMetinTraceDebug::Destroy()
{
	if (m_pFont)
	{
		CGraphicTextInstance::Delete(m_pFont);
		m_pFont = nullptr;
	}
	if (m_pFontSmall)
	{
		CGraphicTextInstance::Delete(m_pFontSmall);
		m_pFontSmall = nullptr;
	}
	FlushLogBuffer(true);
	m_bInitialized = false;
	m_bEnabled = false;
}

void CMetinTraceDebug::Toggle()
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
		m_dwGpuMeshDrawsAcc = m_dwGpuMeshInstAcc = m_dwGpuMeshFbAcc = m_dwGpuTextDrawsAcc = 0;
		m_dwGpuMeshDrawsDisp = m_dwGpuMeshInstDisp = m_dwGpuMeshFbDisp = m_dwGpuTextDrawsDisp = 0;
		CDebugFrameStats::Instance().SetTracking(true);
		WriteHeader();
		Push(0, "SESSION", "F8 ON — mesh+name tablet+CPU/GPU costs. Spawn 1 metin.");
	}
	else
	{
		if (!CDebugOverlay::Instance().IsVisible())
			CDebugFrameStats::Instance().SetTracking(false);
		WriteLine("--- METIN TRACE OFF ---");
		FlushLogBuffer(true);
	}
}

void CMetinTraceDebug::WriteHeader()
{
	m_nLogBuf = 0;
	m_szLogBuf[0] = '\0';
	m_dwLastLogFlushTick = GetTickCount();
#if !defined(ENABLE_METIN_TRACE_FILE_LOG) || !ENABLE_METIN_TRACE_FILE_LOG
	return;
#else
	_mkdir("logs");

	FILE* fp = nullptr;
	if (fopen_s(&fp, "logs/metin_trace.txt", "w") != 0 || !fp)
		return;

	SYSTEMTIME st;
	GetLocalTime(&st);
	fprintf(fp,
		"=== METIN TRACE (F8) ===\n"
		"Started %04d-%02d-%02d %02d:%02d:%02d\n"
		"Flags: METIN_INSTANCED_FX=%d DRAW=%d SKIP_RENDER=%d SKIP_DEFORM=%d FAST_DEFORM=%d\n"
		"Format: [tick ms] VID stage | detail\n"
		"Stages: CREATE/SETRACE/UPDATE/DEFORM/COLLECT/FLUSH/RENDER/SHADOW\n"
		"        TEXTAIL_ATT/REG/UPD/ARR/RND + COST summary each 1s (CPU ms + GPU draws)\n"
		"Log I/O: buffered, flush ~1s (no fopen per event)\n\n",
		(int)st.wYear, (int)st.wMonth, (int)st.wDay,
		(int)st.wHour, (int)st.wMinute, (int)st.wSecond,
#ifdef ENABLE_METIN_INSTANCED_FX
		1,
#else
		0,
#endif
#if defined(METIN_INSTANCED_DRAW) && METIN_INSTANCED_DRAW
		1,
#else
		0,
#endif
#if defined(METIN_INSTANCED_SKIP_RENDER) && METIN_INSTANCED_SKIP_RENDER
		1,
#else
		0,
#endif
#if defined(METIN_INSTANCED_SKIP_DEFORM) && METIN_INSTANCED_SKIP_DEFORM
		1,
#else
		0,
#endif
#if defined(METIN_INSTANCED_FAST_DEFORM) && METIN_INSTANCED_FAST_DEFORM
		1
#else
		0
#endif
	);
	fclose(fp);
#endif
}

void CMetinTraceDebug::FlushLogBuffer(bool bForce)
{
#if !defined(ENABLE_METIN_TRACE_FILE_LOG) || !ENABLE_METIN_TRACE_FILE_LOG
	m_nLogBuf = 0;
	m_szLogBuf[0] = '\0';
	(void)bForce;
	return;
#else
	if (m_nLogBuf == 0)
		return;

	const DWORD now = GetTickCount();
	if (!bForce && (now - m_dwLastLogFlushTick) < 1000)
		return;

	FILE* fp = nullptr;
	if (fopen_s(&fp, "logs/metin_trace.txt", "a") != 0 || !fp)
		return;

	fwrite(m_szLogBuf, 1, m_nLogBuf, fp);
	fclose(fp);
	m_nLogBuf = 0;
	m_szLogBuf[0] = '\0';
	m_dwLastLogFlushTick = now;
#endif
}

void CMetinTraceDebug::WriteLine(const char* szLine)
{
	if (!szLine)
		return;

	const size_t nLen = strlen(szLine);
	// +2 for '\n' and NUL safety; flush early if line won't fit
	if (nLen + 2 > kLogBufMax)
		return;

	if (m_nLogBuf + nLen + 1 >= kLogBufMax)
		FlushLogBuffer(true);

	memcpy(m_szLogBuf + m_nLogBuf, szLine, nLen);
	m_nLogBuf += nLen;
	m_szLogBuf[m_nLogBuf++] = '\n';
	m_szLogBuf[m_nLogBuf] = '\0';

	// Cap growth between timed flushes
	if (m_nLogBuf >= (kLogBufMax * 3) / 4)
		FlushLogBuffer(true);
}

CMetinTraceDebug::SStoneTrack* CMetinTraceDebug::FindTrack(DWORD dwVID)
{
	for (int i = 0; i < m_iTrackCount; ++i)
	{
		if (m_aTracks[i].dwVID == dwVID)
			return &m_aTracks[i];
	}
	return nullptr;
}

CMetinTraceDebug::SStoneTrack* CMetinTraceDebug::EnsureTrack(DWORD dwVID)
{
	SStoneTrack* p = FindTrack(dwVID);
	if (p)
		return p;
	if (m_iTrackCount >= kMaxTracked)
	{
		// reuse oldest dead, else oldest
		int reuse = 0;
		for (int i = 0; i < m_iTrackCount; ++i)
		{
			if (!m_aTracks[i].bAlive)
			{
				reuse = i;
				break;
			}
			if (m_aTracks[i].dwSpawnTick < m_aTracks[reuse].dwSpawnTick)
				reuse = i;
		}
		p = &m_aTracks[reuse];
	}
	else
	{
		p = &m_aTracks[m_iTrackCount++];
	}
	memset(p, 0, sizeof(*p));
	p->dwVID = dwVID;
	p->dwSpawnTick = GetTickCount();
	p->bAlive = true;
	if (m_dwFocusVID == 0)
		m_dwFocusVID = dwVID;
	return p;
}

bool CMetinTraceDebug::ShouldLogRepeating(DWORD dwVID, const char* szStage, const char* szDetail)
{
	if (IsLifecycleStage(szStage))
		return true;

	SStoneTrack* p = FindTrack(dwVID);
	if (!p)
		return true;

	const DWORD now = GetTickCount();
	const DWORD age = now - p->dwSpawnTick;
	const bool bFresh = age < 4000;

	const char* pLast = nullptr;
	if (strcmp(szStage, "UPDATE") == 0)
		pLast = p->szLastUpdate;
	else if (strcmp(szStage, "DEFORM") == 0)
		pLast = p->szLastDeform;
	else if (strcmp(szStage, "COLLECT") == 0)
		pLast = p->szLastCollect;
	else if (strcmp(szStage, "RENDER") == 0)
		pLast = p->szLastRender;
	else if (strcmp(szStage, "SHADOW") == 0)
		pLast = p->szLastShadow;
	else if (strcmp(szStage, "TEXTAIL_UPD") == 0 || strcmp(szStage, "TEXTAIL_RND") == 0
		|| strcmp(szStage, "TEXTAIL_ARR") == 0)
		pLast = p->szLastText;

	if (pLast && szDetail && strcmp(pLast, szDetail) != 0)
		return true;

	const DWORD interval = bFresh ? 100u : 500u;
	if (now - p->dwLastFrameLogTick >= interval)
		return true;

	return false;
}

void CMetinTraceDebug::PushInternal(DWORD dwVID, const char* szStage, const char* szDetail)
{
	SEvent& ev = m_aRing[m_iRingHead];
	ev.dwTick = GetTickCount();
	ev.dwVID = dwVID;
	strncpy_s(ev.szStage, szStage ? szStage : "?", _TRUNCATE);
	strncpy_s(ev.szDetail, szDetail ? szDetail : "", _TRUNCATE);
	m_iRingHead = (m_iRingHead + 1) % kRingSize;
	if (m_iRingCount < kRingSize)
		++m_iRingCount;

	char szLine[320];
	sprintf_s(szLine, "[%u] VID=%u %s | %s",
		ev.dwTick, dwVID, ev.szStage, ev.szDetail);
	WriteLine(szLine);

	SStoneTrack* p = FindTrack(dwVID);
	if (p)
		p->dwLastFrameLogTick = ev.dwTick;
}

void CMetinTraceDebug::Push(DWORD dwVID, const char* szStage, const char* szFmt, ...)
{
	if (!m_bEnabled)
		return;

	char szDetail[kDetailLen];
	szDetail[0] = 0;
	if (szFmt)
	{
		va_list args;
		va_start(args, szFmt);
		vsnprintf_s(szDetail, _TRUNCATE, szFmt, args);
		va_end(args);
	}

	if (dwVID != 0 && !ShouldLogRepeating(dwVID, szStage, szDetail))
		return;

	PushInternal(dwVID, szStage, szDetail);
}

void CMetinTraceDebug::OnCreateBegin(DWORD dwVID, DWORD dwRace, BYTE bType)
{
	if (!m_bEnabled)
		return;
	EnsureTrack(dwVID);
	Push(dwVID, "CREATE_BEGIN", "race=%u type=%u CharacterManager::CreateInstance", dwRace, (unsigned)bType);
}

void CMetinTraceDebug::OnCreateEnd(DWORD dwVID, DWORD dwRace, bool bOk, bool bIsStone, const char* szName)
{
	if (!m_bEnabled)
		return;

	SStoneTrack* p = EnsureTrack(dwVID);
	p->dwRace = dwRace;
	p->bAlive = bOk;
	if (szName)
		strncpy_s(p->szName, szName, _TRUNCATE);

	if (!bIsStone)
	{
		Push(dwVID, "CREATE_END", "OK=%d but NOT stone (race=%u) — ignore", bOk ? 1 : 0, dwRace);
		p->bAlive = false;
		return;
	}

	m_dwFocusVID = dwVID;
	Push(dwVID, "CREATE_END", "OK=%d IsStone=1 race=%u name=%s → InstanceBase::Create done",
		bOk ? 1 : 0, dwRace, szName ? szName : "?");
}

void CMetinTraceDebug::OnSetRace(DWORD dwVID, DWORD dwRace, bool bOk, int eRaceType)
{
	if (!m_bEnabled)
		return;
	SStoneTrack* p = EnsureTrack(dwVID);
	p->dwRace = dwRace;
	Push(dwVID, "SETRACE", "race=%u ok=%d raceType=%d (GraphicThingInstance::SetRace)",
		dwRace, bOk ? 1 : 0, eRaceType);
}

void CMetinTraceDebug::OnDelete(DWORD dwVID)
{
	if (!m_bEnabled)
		return;
	SStoneTrack* p = FindTrack(dwVID);
	if (p)
		p->bAlive = false;
	Push(dwVID, "DELETE", "CharacterManager::DeleteInstance");
	if (m_dwFocusVID == dwVID)
		m_dwFocusVID = 0;
}

void CMetinTraceDebug::OnUpdate(DWORD dwVID, const char* szPath)
{
	if (!m_bEnabled || !szPath)
		return;
	SStoneTrack* p = FindTrack(dwVID);
	if (!p)
		p = EnsureTrack(dwVID);
	if (!ShouldLogRepeating(dwVID, "UPDATE", szPath))
	{
		strncpy_s(p->szLastUpdate, szPath, _TRUNCATE);
		return;
	}
	strncpy_s(p->szLastUpdate, szPath, _TRUNCATE);
	PushInternal(dwVID, "UPDATE", szPath);
}

void CMetinTraceDebug::OnDeform(DWORD dwVID, const char* szPath)
{
	if (!m_bEnabled || !szPath)
		return;
	SStoneTrack* p = FindTrack(dwVID);
	if (!p)
		p = EnsureTrack(dwVID);
	if (!ShouldLogRepeating(dwVID, "DEFORM", szPath))
	{
		strncpy_s(p->szLastDeform, szPath, _TRUNCATE);
		return;
	}
	strncpy_s(p->szLastDeform, szPath, _TRUNCATE);
	PushInternal(dwVID, "DEFORM", szPath);
}

void CMetinTraceDebug::OnCollect(DWORD dwVID, bool bOk, const char* szReason)
{
	if (!m_bEnabled)
		return;
	char szDetail[72];
	sprintf_s(szDetail, "%s | %s", bOk ? "OK" : "REJECT", szReason ? szReason : "?");

	SStoneTrack* p = FindTrack(dwVID);
	if (!p)
		p = EnsureTrack(dwVID);
	p->bLastCollectOk = bOk;
	p->bWasInstanced = bOk;

	if (!ShouldLogRepeating(dwVID, "COLLECT", szDetail))
	{
		strncpy_s(p->szLastCollect, szDetail, _TRUNCATE);
		return;
	}
	strncpy_s(p->szLastCollect, szDetail, _TRUNCATE);
	PushInternal(dwVID, "COLLECT", szDetail);
}

void CMetinTraceDebug::OnFlush(DWORD dwCollected, DWORD dwRejected, DWORD dwGroups,
	DWORD dwVtfDraws, DWORD dwVtfInst, DWORD dwFallback)
{
	if (!m_bEnabled)
		return;

	m_dwLastFlushCollected = dwCollected;
	m_dwLastFlushRejected = dwRejected;
	m_dwLastFlushGroups = dwGroups;
	m_dwLastFlushVtfDraws = dwVtfDraws;
	m_dwLastFlushVtfInst = dwVtfInst;
	m_dwLastFlushFallback = dwFallback;

	char szDetail[160];
	sprintf_s(szDetail, "collected=%u rejected=%u groups=%u vtf_draws=%u vtf_inst=%u fallback=%u",
		dwCollected, dwRejected, dwGroups, dwVtfDraws, dwVtfInst, dwFallback);

	// Flush once per frame max when numbers change or fresh focus
	static DWORD s_lastTick = 0;
	static char s_last[160] = {};
	const DWORD now = GetTickCount();
	if (strcmp(s_last, szDetail) == 0 && (now - s_lastTick) < 200)
		return;
	strncpy_s(s_last, szDetail, _TRUNCATE);
	s_lastTick = now;
	AddGpuMeshProxy(dwVtfDraws, dwVtfInst, dwFallback);
	PushInternal(m_dwFocusVID, "FLUSH", szDetail);
}

void CMetinTraceDebug::OnRender(DWORD dwVID, const char* szPath)
{
	if (!m_bEnabled || !szPath)
		return;
	SStoneTrack* p = FindTrack(dwVID);
	if (!p)
		p = EnsureTrack(dwVID);
	if (!ShouldLogRepeating(dwVID, "RENDER", szPath))
	{
		strncpy_s(p->szLastRender, szPath, _TRUNCATE);
		return;
	}
	strncpy_s(p->szLastRender, szPath, _TRUNCATE);
	PushInternal(dwVID, "RENDER", szPath);
}

void CMetinTraceDebug::OnShadowCollect(DWORD dwVID, bool bOk, const char* szReason)
{
	if (!m_bEnabled)
		return;
	char szDetail[72];
	sprintf_s(szDetail, "%s | %s", bOk ? "OK" : "REJECT", szReason ? szReason : "?");
	SStoneTrack* p = FindTrack(dwVID);
	if (!p)
		p = EnsureTrack(dwVID);
	if (!ShouldLogRepeating(dwVID, "SHADOW", szDetail))
	{
		strncpy_s(p->szLastShadow, szDetail, _TRUNCATE);
		return;
	}
	strncpy_s(p->szLastShadow, szDetail, _TRUNCATE);
	PushInternal(dwVID, "SHADOW", szDetail);
}

void CMetinTraceDebug::OnTextTailAttach(DWORD dwVID, float fAddHeight, const char* szDetail)
{
	if (!m_bEnabled)
		return;
	SStoneTrack* p = EnsureTrack(dwVID);
	p->bHasTextTail = true;
	Push(dwVID, "TEXTAIL_ATT", "AttachTextTail addH=%.1f %s", fAddHeight, szDetail ? szDetail : "");
}

void CMetinTraceDebug::OnTextTailDetach(DWORD dwVID)
{
	if (!m_bEnabled)
		return;
	SStoneTrack* p = FindTrack(dwVID);
	if (p)
	{
		p->bHasTextTail = false;
		p->bTextOnScreen = false;
	}
	Push(dwVID, "TEXTAIL_DET", "DetachTextTail / DeleteCharacterTextTail");
}

void CMetinTraceDebug::OnTextTailRegister(DWORD dwVID, float fHeight, bool bOutline, const char* szName)
{
	if (!m_bEnabled)
		return;
	SStoneTrack* p = EnsureTrack(dwVID);
	p->bHasTextTail = true;
	p->fTextHeight = fHeight;
	p->bTextOutline = bOutline;
	if (szName && szName[0])
		strncpy_s(p->szName, szName, _TRUNCATE);
	Push(dwVID, "TEXTAIL_REG", "RegisterCharacterTextTail h=%.1f outline=%d name=%s",
		fHeight, bOutline ? 1 : 0, szName ? szName : "?");
}

void CMetinTraceDebug::OnTextTailUpdate(DWORD dwVID, float x, float y, float dist, bool bOnScreen)
{
	if (!m_bEnabled)
		return;
	SStoneTrack* p = FindTrack(dwVID);
	if (!p)
		p = EnsureTrack(dwVID);
	p->fTextX = x;
	p->fTextY = y;
	p->fTextDist = dist;
	p->bTextOnScreen = bOnScreen;

	char szDetail[80];
	sprintf_s(szDetail, "CPU project xy=(%.0f,%.0f) dist=%.0f %s",
		x, y, dist, bOnScreen ? "ONSCREEN" : "OFFSCREEN");
	if (!ShouldLogRepeating(dwVID, "TEXTAIL_UPD", szDetail))
	{
		strncpy_s(p->szLastText, szDetail, _TRUNCATE);
		return;
	}
	strncpy_s(p->szLastText, szDetail, _TRUNCATE);
	PushInternal(dwVID, "TEXTAIL_UPD", szDetail);
}

void CMetinTraceDebug::OnTextTailArrange(DWORD dwVID, int iParts)
{
	if (!m_bEnabled)
		return;
	SStoneTrack* p = FindTrack(dwVID);
	if (!p)
		p = EnsureTrack(dwVID);
	p->iTextParts = iParts;
	char szDetail[80];
	sprintf_s(szDetail, "CPU Arrange SetPos+TextUpdate parts=%d", iParts);
	if (!ShouldLogRepeating(dwVID, "TEXTAIL_ARR", szDetail))
	{
		strncpy_s(p->szLastText, szDetail, _TRUNCATE);
		return;
	}
	strncpy_s(p->szLastText, szDetail, _TRUNCATE);
	PushInternal(dwVID, "TEXTAIL_ARR", szDetail);
}

void CMetinTraceDebug::OnTextTailRender(DWORD dwVID, int iDrawParts, bool bSkipped)
{
	if (!m_bEnabled)
		return;
	SStoneTrack* p = FindTrack(dwVID);
	if (!p)
		p = EnsureTrack(dwVID);

	char szDetail[80];
	if (bSkipped)
		sprintf_s(szDetail, "SKIP GPU name render (far/cap/offscreen)");
	else
		sprintf_s(szDetail, "GPU name draws~%d (text+level+timer)", iDrawParts);

	if (!bSkipped)
		AddGpuTextProxy((DWORD)(iDrawParts > 0 ? iDrawParts : 1));

	strncpy_s(p->szLastText, szDetail, _TRUNCATE);

	// Skips are extremely frequent with 500 stones — keep overlay text, skip disk log.
	if (bSkipped)
		return;

	if (!ShouldLogRepeating(dwVID, "TEXTAIL_RND", szDetail))
		return;
	PushInternal(dwVID, "TEXTAIL_RND", szDetail);
}

void CMetinTraceDebug::AddCostMs(ECost cost, float ms)
{
	if (!m_bEnabled || cost < 0 || cost >= COST_COUNT || ms < 0.0f)
		return;
	m_fCostAcc[cost] += ms;
}

void CMetinTraceDebug::AddGpuMeshProxy(DWORD draws, DWORD inst, DWORD fallback)
{
	if (!m_bEnabled)
		return;
	m_dwGpuMeshDrawsAcc = draws;
	m_dwGpuMeshInstAcc = inst;
	m_dwGpuMeshFbAcc = fallback;
}

void CMetinTraceDebug::AddGpuTextProxy(DWORD draws)
{
	if (!m_bEnabled)
		return;
	m_dwGpuTextDrawsAcc += draws;
}

void CMetinTraceDebug::EndFrameCosts()
{
	if (!m_bEnabled)
		return;

	memcpy(m_fCostDisp, m_fCostAcc, sizeof(m_fCostDisp));
	m_dwGpuMeshDrawsDisp = m_dwGpuMeshDrawsAcc;
	m_dwGpuMeshInstDisp = m_dwGpuMeshInstAcc;
	m_dwGpuMeshFbDisp = m_dwGpuMeshFbAcc;
	m_dwGpuTextDrawsDisp = m_dwGpuTextDrawsAcc;

	memset(m_fCostAcc, 0, sizeof(m_fCostAcc));
	m_dwGpuTextDrawsAcc = 0;
	// mesh proxies refreshed on Flush; keep last until next flush

	const DWORD now = GetTickCount();
	if (now - m_dwLastCostLogTick >= 1000)
	{
		m_dwLastCostLogTick = now;
		WriteCostSummary();
	}

	// One disk write per second (or when buffer fills) — avoids fopen per event.
	FlushLogBuffer(false);
}

const char* CMetinTraceDebug::CostLabel(ECost c)
{
	switch (c)
	{
	case COST_CPU_UPDATE: return "Update";
	case COST_CPU_DEFORM: return "Deform";
	case COST_CPU_COLLECT: return "Collect/VTF prep";
	case COST_CPU_TEXT_UPDATE: return "NameTail Update/Project";
	case COST_CPU_TEXT_ARRANGE: return "NameTail Arrange";
	case COST_CPU_TEXT_RENDER: return "NameTail Render submit";
	default: return "?";
	}
}

void CMetinTraceDebug::WriteCostSummary()
{
	float cpuSum = 0.0f;
	for (int i = 0; i < COST_COUNT; ++i)
		cpuSum += m_fCostDisp[i];

	int biggest = 0;
	for (int i = 1; i < COST_COUNT; ++i)
	{
		if (m_fCostDisp[i] > m_fCostDisp[biggest])
			biggest = i;
	}

	char szLine[384];
	sprintf_s(szLine,
		"COST focus=%u CPU_total=%.3fms biggest=%s(%.3f) | "
		"upd=%.3f def=%.3f col=%.3f txtU=%.3f txtA=%.3f txtR=%.3f | "
		"GPU mesh draws=%u inst=%u fb=%u | GPU name draws~%u",
		m_dwFocusVID, cpuSum, CostLabel((ECost)biggest), m_fCostDisp[biggest],
		m_fCostDisp[COST_CPU_UPDATE], m_fCostDisp[COST_CPU_DEFORM], m_fCostDisp[COST_CPU_COLLECT],
		m_fCostDisp[COST_CPU_TEXT_UPDATE], m_fCostDisp[COST_CPU_TEXT_ARRANGE], m_fCostDisp[COST_CPU_TEXT_RENDER],
		m_dwGpuMeshDrawsDisp, m_dwGpuMeshInstDisp, m_dwGpuMeshFbDisp, m_dwGpuTextDrawsDisp);
	WriteLine(szLine);
}

CMetinTraceCostScope::CMetinTraceCostScope(DWORD dwVID, CMetinTraceDebug::ECost cost)
	: m_bActive(false)
	, m_cost(cost)
	, m_ullStart(0)
	, m_ullFreq(0)
{
	CMetinTraceDebug& tr = CMetinTraceDebug::Instance();
	if (!tr.IsEnabled())
		return;
	if (dwVID == 0)
		return;
	const DWORD focus = tr.GetFocusVID();
	if (focus != 0 && dwVID != focus)
		return;
	LARGE_INTEGER freq, now;
	QueryPerformanceFrequency(&freq);
	QueryPerformanceCounter(&now);
	m_ullFreq = (unsigned long long)freq.QuadPart;
	m_ullStart = (unsigned long long)now.QuadPart;
	m_bActive = true;
}

CMetinTraceCostScope::~CMetinTraceCostScope()
{
	if (!m_bActive || m_ullFreq == 0)
		return;
	LARGE_INTEGER now;
	QueryPerformanceCounter(&now);
	const double ms = (double)((unsigned long long)now.QuadPart - m_ullStart) * 1000.0 / (double)m_ullFreq;
	CMetinTraceDebug::Instance().AddCostMs(m_cost, (float)ms);
}

void CMetinTraceDebug::RefreshFocusedSnapshot()
{
	if (!m_bEnabled || m_dwFocusVID == 0)
		return;

	const DWORD now = GetTickCount();
	if (now - m_dwLastSnapshotTick < 200)
		return;
	m_dwLastSnapshotTick = now;

	CInstanceBase* pk = CPythonCharacterManager::Instance().GetInstancePtr(m_dwFocusVID);
	SStoneTrack* p = FindTrack(m_dwFocusVID);
	if (!pk || !p)
		return;

	p->bAlive = true;
	p->dwRace = pk->GetRace();
#ifdef ENABLE_METIN_INSTANCED_FX
	p->bEligible = pk->IsEligibleForMetinInstancedRender() ? true : false;
	p->bWasInstanced = CMetinInstancedRenderer::Instance().WasInstanced(m_dwFocusVID);
	// Eligible already requires __CanRender; dead stones never eligible.
	p->bCanRender = p->bEligible || (!pk->IsDead());
#else
	p->bEligible = false;
	p->bWasInstanced = false;
	p->bCanRender = !pk->IsDead();
#endif

	CActorInstance& rkActor = pk->GetGraphicThingInstanceRef();
	p->iLodCount = (int)rkActor.GetLODControllerCount();
	p->bModelEmpty = true;
	p->bHasRigid = false;
	if (p->iLodCount > 0)
	{
		CGrannyLODController* pLod = rkActor.GetLODControllerPointer(0);
		if (pLod)
		{
			CGrannyModelInstance* pModelInst = pLod->GetModelInstance();
			if (pModelInst)
			{
				p->bModelEmpty = pModelInst->IsEmpty() ? true : false;
				p->bHasRigid = pModelInst->HasRigidMeshes();
			}
		}
	}
}

void CMetinTraceDebug::DrawQuad(float x1, float y1, float x2, float y2, DWORD color)
{
	CPythonGraphic::Instance().SetDiffuseColor(color);
	CPythonGraphic::Instance().RenderBar2d(x1, y1, x2, y2);
}

void CMetinTraceDebug::DrawBorder(float x1, float y1, float x2, float y2, DWORD color)
{
	CPythonGraphic::Instance().SetDiffuseColor(color);
	CPythonGraphic::Instance().RenderLine2d(x1, y1, x2, y1);
	CPythonGraphic::Instance().RenderLine2d(x2, y1, x2, y2);
	CPythonGraphic::Instance().RenderLine2d(x2, y2, x1, y2);
	CPythonGraphic::Instance().RenderLine2d(x1, y2, x1, y1);
}

void CMetinTraceDebug::Render()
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

	DrawQuad(m_fPosX, m_fPosY, m_fPosX + m_fPanelWidth, m_fPosY + m_fPanelHeight, COL_BG);
	DrawQuad(m_fPosX, m_fPosY, m_fPosX + m_fPanelWidth, m_fPosY + 28.0f, COL_HDR);
	DrawBorder(m_fPosX, m_fPosY, m_fPosX + m_fPanelWidth, m_fPosY + m_fPanelHeight, COL_BORDER);

	char szLine[256];
	int iX = (int)m_fPosX + 8;
	int iY = (int)m_fPosY + 6;
	const int iLine = 14;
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

	Draw(m_pFont, "METIN TRACE  (F8)  → logs/metin_trace.txt", COL_TITLE, 16);
	iY += 4;

	EndFrameCosts();

	int aliveStones = 0;
	for (int i = 0; i < m_iTrackCount; ++i)
		if (m_aTracks[i].bAlive)
			++aliveStones;

#ifdef ENABLE_METIN_INSTANCED_FX
	const bool bMetinActive = CMetinInstancedRenderer::Instance().IsActive();
#else
	const bool bMetinActive = false;
#endif

	sprintf_s(szLine, "Tracked stones: %d  |  Focus VID: %u  |  VTF: %s",
		aliveStones, m_dwFocusVID, bMetinActive ? "ACTIVE" : "OFF");
	Draw(m_pFontSmall, szLine, COL_LABEL, iSmall);

	sprintf_s(szLine, "Last FLUSH: coll=%u rej=%u grp=%u draws=%u inst=%u fb=%u",
		m_dwLastFlushCollected, m_dwLastFlushRejected, m_dwLastFlushGroups,
		m_dwLastFlushVtfDraws, m_dwLastFlushVtfInst, m_dwLastFlushFallback);
	Draw(m_pFontSmall, szLine, COL_VALUE, iSmall);
	iY += 2;

	SStoneTrack* pFocus = FindTrack(m_dwFocusVID);
	if (pFocus && pFocus->bAlive)
	{
		sprintf_s(szLine, "FOCUS VID=%u race=%u name=%s",
			pFocus->dwVID, pFocus->dwRace, pFocus->szName[0] ? pFocus->szName : "?");
		Draw(m_pFontSmall, szLine, COL_OK, iSmall);

		sprintf_s(szLine, "  Mesh: CanRender=%d Eligible=%d Instanced=%d LOD=%d rigid=%d",
			pFocus->bCanRender ? 1 : 0, pFocus->bEligible ? 1 : 0, pFocus->bWasInstanced ? 1 : 0,
			pFocus->iLodCount, pFocus->bHasRigid ? 1 : 0);
		Draw(m_pFontSmall, szLine, COL_VALUE, iSmall);

		sprintf_s(szLine, "  NameTail: has=%d onScreen=%d outline=%d h=%.1f dist=%.0f parts=%d",
			pFocus->bHasTextTail ? 1 : 0, pFocus->bTextOnScreen ? 1 : 0, pFocus->bTextOutline ? 1 : 0,
			pFocus->fTextHeight, pFocus->fTextDist, pFocus->iTextParts);
		Draw(m_pFontSmall, szLine, COL_WARN, iSmall);

		sprintf_s(szLine, "  UPDATE: %s", pFocus->szLastUpdate[0] ? pFocus->szLastUpdate : "-");
		Draw(m_pFontSmall, szLine, COL_DIM, iSmall);
		sprintf_s(szLine, "  DEFORM: %s", pFocus->szLastDeform[0] ? pFocus->szLastDeform : "-");
		Draw(m_pFontSmall, szLine, COL_DIM, iSmall);
		sprintf_s(szLine, "  COLLECT: %s", pFocus->szLastCollect[0] ? pFocus->szLastCollect : "-");
		Draw(m_pFontSmall, szLine, pFocus->bLastCollectOk ? COL_OK : COL_BAD, iSmall);
		sprintf_s(szLine, "  RENDER: %s", pFocus->szLastRender[0] ? pFocus->szLastRender : "-");
		Draw(m_pFontSmall, szLine, COL_DIM, iSmall);
		sprintf_s(szLine, "  TEXTAIL: %s", pFocus->szLastText[0] ? pFocus->szLastText : "-");
		Draw(m_pFontSmall, szLine, COL_DIM, iSmall);
	}
	else
	{
		Draw(m_pFontSmall, "No focused stone — spawn one metin.", COL_WARN, iSmall);
	}

	iY += 3;
	Draw(m_pFontSmall, "--- CPU (focus stone, last frame ms) ---", COL_CPU, iSmall);
	float cpuSum = 0.0f;
	int biggest = 0;
	for (int i = 0; i < COST_COUNT; ++i)
	{
		cpuSum += m_fCostDisp[i];
		if (m_fCostDisp[i] > m_fCostDisp[biggest])
			biggest = i;
		sprintf_s(szLine, "  %-24s %6.3f ms", CostLabel((ECost)i), m_fCostDisp[i]);
		Draw(m_pFontSmall, szLine, (i == biggest && m_fCostDisp[i] > 0.01f) ? COL_BAD : COL_VALUE, iSmall);
	}
	sprintf_s(szLine, "  TOTAL CPU focus          %6.3f ms   << biggest: %s",
		cpuSum, CostLabel((ECost)biggest));
	Draw(m_pFontSmall, szLine, COL_WARN, iSmall);

	iY += 2;
	Draw(m_pFontSmall, "--- GPU (proxy / draws) ---", COL_GPU, iSmall);
	sprintf_s(szLine, "  Mesh VTF draws=%u inst=%u fallback=%u  (GPU batch)",
		m_dwGpuMeshDrawsDisp, m_dwGpuMeshInstDisp, m_dwGpuMeshFbDisp);
	Draw(m_pFontSmall, szLine, COL_VALUE, iSmall);
	sprintf_s(szLine, "  NameTail glyph draws~%u  (GPU text quads, outline=5x)",
		m_dwGpuTextDrawsDisp);
	Draw(m_pFontSmall, szLine, COL_VALUE, iSmall);

	const float gNameCpu = CDebugFrameStats::Instance().GetCpuMs(OVERLAY_CPU_TEXT);
	const DWORD gNameDraws = CDebugFrameStats::Instance().GetDrawCalls(OVERLAY_DRAW_TEXT);
	const DWORD gNameTris = CDebugFrameStats::Instance().GetTriangles(OVERLAY_DRAW_TEXT);
	sprintf_s(szLine, "  GLOBAL NameText: CPU=%.2fms draws=%u tris=%u (all names)",
		gNameCpu, gNameDraws, gNameTris);
	Draw(m_pFontSmall, szLine, COL_LABEL, iSmall);

	iY += 2;
	Draw(m_pFontSmall, "Map: CPU=Update/Deform/Collect/Name project+arrange | GPU=VTF mesh+name glyphs", COL_DIM, iSmall);

	iY += 3;
	Draw(m_pFontSmall, "--- recent events ---", COL_LABEL, iSmall);

	const int maxShow = 10;
	int shown = 0;
	const int start = (m_iRingCount < kRingSize) ? 0 : m_iRingHead;
	const int count = m_iRingCount;
	int beginShow = count > maxShow ? count - maxShow : 0;
	for (int i = beginShow; i < count && shown < maxShow; ++i)
	{
		const int idx = (start + i) % kRingSize;
		const SEvent& ev = m_aRing[idx];
		sprintf_s(szLine, "%u %s v%u %s", ev.dwTick % 100000, ev.szStage, ev.dwVID, ev.szDetail);
		if (strlen(szLine) > 72)
			szLine[72] = 0;
		DWORD col = COL_VALUE;
		if (strstr(ev.szStage, "TEXTAIL"))
			col = COL_WARN;
		else if (strcmp(ev.szStage, "COLLECT") == 0 && strstr(ev.szDetail, "REJECT"))
			col = COL_BAD;
		else if (strcmp(ev.szStage, "CREATE_END") == 0)
			col = COL_OK;
		Draw(m_pFontSmall, szLine, col, iSmall);
		++shown;
	}
}

#endif // ENABLE_DEBUG_OVERLAY

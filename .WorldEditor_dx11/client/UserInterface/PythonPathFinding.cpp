#include "StdAfx.h"

#ifdef ENABLE_PATH_FINDING

#include "PythonPathFinding.h"
#include "PythonBackground.h"
#include "PythonCharacterManager.h"
#include "InstanceBase.h"
#include "PythonMiniMap.h"
#include "PythonChat.h"
#include "Packet.h"
#include "../gamelib/MapOutdoor.h"
#include "../PRTerrainLib/Terrain.h"
#include "../eterlib/CullingManager.h"
#include <queue>
#include <cmath>
#include <stdarg.h>

namespace
{
	static void PathFindDebug(const char* c_szFmt, ...)
	{
#if !defined(ENABLE_PATH_FINDING_DEBUG)
		(void)c_szFmt;
		return;
#else
		char szBuf[512];
		va_list args;
		va_start(args, c_szFmt);
		_vsnprintf(szBuf, sizeof(szBuf), c_szFmt, args);
		va_end(args);
		szBuf[sizeof(szBuf) - 1] = '\0';

		TraceError("[PathFind] %s", szBuf);
		CPythonChat::Instance().AppendChat(CHAT_TYPE_INFO, szBuf);
#endif
	}

	struct SObjectBlockProbe
	{
		bool bBlocked;
		CDynamicSphereInstance kSphere;

		SObjectBlockProbe() : bBlocked(false)
		{
			kSphere.fRadius = 0.0f;
			kSphere.v3Position = Vector3(0.0f, 0.0f, 0.0f);
			kSphere.v3LastPosition = Vector3(0.0f, 0.0f, 0.0f);
		}

		void operator()(CGraphicObjectInstance* pOpponent)
		{
			if (bBlocked || !pOpponent)
				return;
			// Same as manual walk: ignore living entities (NPC/PC/mob) — only static map solids
			if (pOpponent->GetType() == ACTOR_OBJECT)
				return;
			if (pOpponent->CollisionDynamicSphere(kSphere))
				bBlocked = true;
		}
	};
}

CPythonPathFinding::CPythonPathFinding()
{
	m_bActive = false;
	m_uPathIndex = 0;
	m_fDestX = 0.0f;
	m_fDestY = 0.0f;
	m_fLastX = 0.0f;
	m_fLastY = 0.0f;
	m_fLastWpDist = 1.0e9f;
	m_dwLastProgressTime = 0;
	m_iRecalcCount = 0;
	m_iGridW = 0;
	m_iGridH = 0;
	m_bGridHasObjects = false;
	m_fFinalDestX = 0.0f;
	m_fFinalDestY = 0.0f;
	m_bHasFinalDest = false;
	m_fLastPartialDist = -1.0f;
	m_dwLastBridgeDebugTime = 0;
	m_dwLastAnticipateTime = 0;
	m_iAnticipateCount = 0;
	m_iAgentCellRadius = AGENT_CELL_FOOT;
	m_dwLastUnstuckTime = 0;
	m_fPreviewDestX = 0.0f;
	m_fPreviewDestY = 0.0f;
	m_bPreviewActive = false;
	m_iPreviewMeterX = -1;
	m_iPreviewMeterY = -1;
	m_dwLastPreviewTime = 0;
	m_bPreviewPending = false;
	m_iPendingMeterX = -1;
	m_iPendingMeterY = -1;
}

CPythonPathFinding::~CPythonPathFinding()
{
	Destroy();
}

void CPythonPathFinding::Destroy()
{
	Cancel();
	ClearPreview();
	m_kTempBlocked.clear();
	m_kWalkGrid.clear();
	m_iGridW = 0;
	m_iGridH = 0;
	m_strGridMapName.clear();
}

int CPythonPathFinding::WorldToCell(float f) const
{
	if (f < 0.0f)
		return (int)((f - (float)CELL_SIZE + 1.0f) / (float)CELL_SIZE);
	return (int)(f / (float)CELL_SIZE);
}

float CPythonPathFinding::CellToWorld(int c) const
{
	return (float)c * (float)CELL_SIZE + (float)CELL_SIZE * 0.5f;
}

int CPythonPathFinding::Heuristic(int ax, int ay, int bx, int by) const
{
	int dx = abs(ax - bx);
	int dy = abs(ay - by);
	if (dx > dy)
		return 14 * dy + 10 * (dx - dy);
	return 14 * dx + 10 * (dy - dx);
}

bool CPythonPathFinding::EnsureWalkGrid(bool bStampObjects)
{
	CPythonBackground& rkBG = CPythonBackground::Instance();
	if (!rkBG.IsMapReady())
		return false;

	const char* c_szMap = rkBG.GetWarpMapName();
	std::string strMap = c_szMap ? c_szMap : "";

	if (!m_kWalkGrid.empty() &&
		m_strGridMapName == strMap &&
		m_iGridW > 0 && m_iGridH > 0 &&
		m_bGridHasObjects == bStampObjects)
		return true;

	CMapOutdoor& rkMap = rkBG.GetMapOutdoorRef();
	std::vector<BYTE> kGrid;
	int iW = 0;
	int iH = 0;
	if (!rkMap.BuildPathFindingWalkGrid(kGrid, iW, iH, bStampObjects))
	{
		PathFindDebug("FAIL: BuildPathFindingWalkGrid stamp=%d", bStampObjects ? 1 : 0);
		return false;
	}

	m_kWalkGrid.swap(kGrid);
	m_iGridW = iW;
	m_iGridH = iH;
	m_strGridMapName = strMap;
	m_bGridHasObjects = bStampObjects;

	int iWalk = 0;
	for (size_t i = 0; i < m_kWalkGrid.size(); ++i)
	{
		if (m_kWalkGrid[i])
			++iWalk;
	}

	PathFindDebug("walkgrid %dx%d walkable=%d/%d stampObj=%d map=%s",
		m_iGridW, m_iGridH, iWalk, (int)m_kWalkGrid.size(), bStampObjects ? 1 : 0, m_strGridMapName.c_str());

	CInstanceBase* pkInst = CPythonCharacterManager::Instance().GetMainInstancePtr();
	if (pkInst)
	{
		TPixelPosition kPos;
		pkInst->NEW_GetPixelPosition(&kPos);
		DebugCellAt(kPos.x, kPos.y, "player@gridBuild");
	}
	return true;
}

bool CPythonPathFinding::IsGridWalkable(int cx, int cy) const
{
	if (cx < 0 || cy < 0 || cx >= m_iGridW || cy >= m_iGridH)
		return false;
	if (m_kWalkGrid.empty())
		return false;
	return m_kWalkGrid[(size_t)cy * (size_t)m_iGridW + (size_t)cx] != 0;
}

bool CPythonPathFinding::IsWalkableCell(int cx, int cy) const
{
	if (m_kTempBlocked.find(TCellKey(cx, cy)) != m_kTempBlocked.end())
		return false;
	if (!IsGridWalkable(cx, cy))
		return false;

	// Mount body vs STATIC solids only.
	// Do NOT expand NPC temp-blocks here — that sealed gaps between guards and forced huge detours.
	const int R = m_iAgentCellRadius;
	if (R > 0)
	{
		for (int dy = -R; dy <= R; ++dy)
		{
			for (int dx = -R; dx <= R; ++dx)
			{
				if (dx * dx + dy * dy > R * R)
					continue;
				if (dx == 0 && dy == 0)
					continue;
				if (!IsGridWalkable(cx + dx, cy + dy))
					return false;
			}
		}
	}
	return true;
}

float CPythonPathFinding::GetAgentClearancePixels() const
{
	CInstanceBase* pkInst = CPythonCharacterManager::Instance().GetMainInstancePtr();
	if (!pkInst)
		return 55.0f;

	bool bMounted = pkInst->IsMountingHorse() || pkInst->GetMountVnum() != 0;
#ifdef ENABLE_STANDING_MOUNT
	if (pkInst->IsMountingHoverBoard())
		bMounted = true;
#endif
	// Used for object probes — keep modest so paths still fit through gaps
	if (bMounted)
		return 95.0f;

	return 55.0f;
}

int CPythonPathFinding::GetAgentCellRadius() const
{
	CInstanceBase* pkInst = CPythonCharacterManager::Instance().GetMainInstancePtr();
	if (!pkInst)
		return AGENT_CELL_FOOT;

	bool bMounted = pkInst->IsMountingHorse() || pkInst->GetMountVnum() != 0;
#ifdef ENABLE_STANDING_MOUNT
	if (pkInst->IsMountingHoverBoard())
		bMounted = true;
#endif
	if (bMounted)
		return AGENT_CELL_MOUNT;

	return AGENT_CELL_FOOT;
}

void CPythonPathFinding::RefreshAgentRadius()
{
	m_iAgentCellRadius = GetAgentCellRadius();
	PathFindDebug("agentCellRadius=%d clearance=%.0f", m_iAgentCellRadius, GetAgentClearancePixels());
}

bool CPythonPathFinding::IsActorPathObstacle(CInstanceBase* pkInst, CInstanceBase* pkMain) const
{
	// Manual walk already passes through NPC/PC/mob — route must do the same.
	// Never stamp living entities into the walk grid.
	(void)pkInst;
	(void)pkMain;
	return false;
}

void CPythonPathFinding::StampActorObstacles(float fAroundX, float fAroundY, float fRange)
{
	CInstanceBase* pkMain = CPythonCharacterManager::Instance().GetMainInstancePtr();
	const float fRangeSq = fRange * fRange;
	const int iPlayerCx = WorldToCell(fAroundX);
	const int iPlayerCy = WorldToCell(fAroundY);

	int iStamped = 0;
	CPythonCharacterManager& rkMgr = CPythonCharacterManager::Instance();
	for (CPythonCharacterManager::CharacterIterator it = rkMgr.CharacterInstanceBegin();
		it != rkMgr.CharacterInstanceEnd();
		++it)
	{
		CInstanceBase* pkInst = *it;
		if (!IsActorPathObstacle(pkInst, pkMain))
			continue;

		TPixelPosition kPos;
		pkInst->NEW_GetPixelPosition(&kPos);
		const float fDx = kPos.x - fAroundX;
		const float fDy = kPos.y - fAroundY;
		if (fDx * fDx + fDy * fDy > fRangeSq)
			continue;

		const int cx = WorldToCell(kPos.x);
		const int cy = WorldToCell(kPos.y);

		// Skip NPC standing on / next to the player
		int adx = cx - iPlayerCx; if (adx < 0) adx = -adx;
		int ady = cy - iPlayerCy; if (ady < 0) ady = -ady;
		if (adx <= 1 && ady <= 1)
			continue;

		// Only the NPC cell (shops get +1) — keeps gaps between guards open for straight path
		int iR = pkInst->IsShop() ? 1 : 0;
		MarkTempBlockedDisk(cx, cy, iR);
		++iStamped;
	}

	PathFindDebug("StampActorObstacles around(%.0f,%.0f) range=%.0f stamped=%d",
		fAroundX, fAroundY, fRange, iStamped);
}

void CPythonPathFinding::UnblockTempAround(int cx, int cy, int iRadius)
{
	for (int dy = -iRadius; dy <= iRadius; ++dy)
	{
		for (int dx = -iRadius; dx <= iRadius; ++dx)
		{
			if (dx * dx + dy * dy > iRadius * iRadius)
				continue;
			m_kTempBlocked.erase(TCellKey(cx + dx, cy + dy));
		}
	}
}

void CPythonPathFinding::MarkTempBlockedDisk(int cx, int cy, int iRadius)
{
	for (int dy = -iRadius; dy <= iRadius; ++dy)
	{
		for (int dx = -iRadius; dx <= iRadius; ++dx)
		{
			if (dx * dx + dy * dy > iRadius * iRadius)
				continue;
			m_kTempBlocked.insert(TCellKey(cx + dx, cy + dy));
		}
	}
}

bool CPythonPathFinding::ProbeObjectBlocked(float fX, float fY) const
{
	return ProbeObjectBlockedRadius(fX, fY, GetAgentClearancePixels());
}

bool CPythonPathFinding::ProbeObjectBlockedRadius(float fX, float fY, float fRadius) const
{
	CPythonBackground& rkBG = CPythonBackground::Instance();
	if (!rkBG.IsMapReady())
		return false;

	float fZ = rkBG.GetHeight(fX, fY);
	SObjectBlockProbe kProbe;
	kProbe.kSphere.fRadius = fRadius;
	kProbe.kSphere.v3Position = Vector3(fX, -fY, fZ + 50.0f);
	kProbe.kSphere.v3LastPosition = kProbe.kSphere.v3Position;

	Vector3d center;
	center.x = fX;
	center.y = -fY;
	center.z = fZ + 50.0f;
	CCullingManager::Instance().ForInRange(center, fRadius * 2.0f + 40.0f, &kProbe);
	return kProbe.bBlocked;
}

bool CPythonPathFinding::IsBridgeDeckAt(float fX, float fY) const
{
	BYTE byAttr = 0;
	if (!CPythonBackground::Instance().GetAttr(fX, fY, &byAttr))
		return false;

	const int cx = WorldToCell(fX);
	const int cy = WorldToCell(fY);
	if (!IsGridWalkable(cx, cy))
		return false;

	// Walkable grid over water / water+block = stamped bridge deck
	if ((byAttr & CTerrainImpl::ATTRIBUTE_WATER) != 0)
		return true;

	return false;
}

int CPythonPathFinding::CountWalkableNeighbors(int cx, int cy) const
{
	static const int s_dx[8] = { 1, -1, 0, 0, 1, 1, -1, -1 };
	static const int s_dy[8] = { 0, 0, 1, -1, 1, -1, 1, -1 };
	int n = 0;
	for (int i = 0; i < 8; ++i)
	{
		if (IsWalkableCell(cx + s_dx[i], cy + s_dy[i]))
			++n;
	}
	return n;
}

void CPythonPathFinding::DebugCellAt(float fX, float fY, const char* c_szTag)
{
#if !defined(ENABLE_PATH_FINDING_DEBUG)
	(void)fX;
	(void)fY;
	(void)c_szTag;
	return;
#else
	CPythonBackground& rkBG = CPythonBackground::Instance();
	const int cx = WorldToCell(fX);
	const int cy = WorldToCell(fY);

	BYTE byAttr = 0;
	bool bAttr = rkBG.GetAttr(fX, fY, &byAttr);
	const bool bWater = bAttr && ((byAttr & CTerrainImpl::ATTRIBUTE_WATER) != 0);
	const bool bBlock = bAttr && ((byAttr & CTerrainImpl::ATTRIBUTE_BLOCK) != 0);
	const bool bGrid = IsGridWalkable(cx, cy);
	const bool bWalk = IsWalkableCell(cx, cy);
	const bool bTemp = m_kTempBlocked.find(TCellKey(cx, cy)) != m_kTempBlocked.end();
	const bool bObj = ProbeObjectBlocked(fX, fY);
	const bool bObjFoot = ProbeObjectBlockedRadius(fX, fY, 50.0f);
	const float fZ = rkBG.IsMapReady() ? rkBG.GetHeight(fX, fY) : 0.0f;

	// Neighbor walkability (N E S W)
	const int nN = IsWalkableCell(cx, cy - 1) ? 1 : 0;
	const int nE = IsWalkableCell(cx + 1, cy) ? 1 : 0;
	const int nS = IsWalkableCell(cx, cy + 1) ? 1 : 0;
	const int nW = IsWalkableCell(cx - 1, cy) ? 1 : 0;

	const char* c_szWhy = "OK";
	if (bTemp)
		c_szWhy = "NPC/shop temp-block";
	else if (!bGrid && bBlock)
		c_szWhy = "ATTR_BLOCK pe teren";
	else if (!bGrid && bWater)
		c_szWhy = "WATER pe teren";
	else if (!bGrid && !bObjFoot)
		c_szWhy = "mdatr 2D stamp (posibil ARC pe deasupra — 3D liber pe sub!)";
	else if (!bGrid && bObjFoot)
		c_szWhy = "mdatr solid REAL (3D loveste la sol)";
	else if (bGrid && !bWalk)
		c_szWhy = "agent radius / alt filtru";
	else if (bGrid && bObj)
		c_szWhy = "grid OK dar probe mount loveste obiect";

	PathFindDebug("%s cell(%d,%d) world(%.0f,%.0f) z=%.0f attr=0x%02X water=%d block=%d grid=%d walk=%d temp=%d objMount=%d objFoot=%d neigh(N%d E%d S%d W%d) WHY=%s",
		c_szTag ? c_szTag : "cell",
		cx, cy, fX, fY, fZ,
		(unsigned)byAttr,
		bWater ? 1 : 0,
		bBlock ? 1 : 0,
		bGrid ? 1 : 0,
		bWalk ? 1 : 0,
		bTemp ? 1 : 0,
		bObj ? 1 : 0,
		bObjFoot ? 1 : 0,
		nN, nE, nS, nW,
		c_szWhy);
#endif
}

int CPythonPathFinding::ReopenUnderpassAlongLine(float fStartX, float fStartY, float fDestX, float fDestY)
{
	if (m_kWalkGrid.empty() || m_iGridW <= 0 || m_iGridH <= 0)
		return 0;

	const float fDx = fDestX - fStartX;
	const float fDy = fDestY - fStartY;
	const float fLen = sqrtf(fDx * fDx + fDy * fDy);
	if (fLen < 50.0f)
		return 0;

	const int iSteps = (int)(fLen / (float)CELL_SIZE) + 1;
	int iReopened = 0;

	for (int i = 0; i <= iSteps; ++i)
	{
		const float t = (float)i / (float)iSteps;
		const float x = fStartX + fDx * t;
		const float y = fStartY + fDy * t;
		const int cx = WorldToCell(x);
		const int cy = WorldToCell(y);
		if (cx < 0 || cy < 0 || cx >= m_iGridW || cy >= m_iGridH)
			continue;

		const size_t idx = (size_t)cy * (size_t)m_iGridW + (size_t)cx;
		if (m_kWalkGrid[idx] != 0)
			continue;

		BYTE byAttr = 0;
		if (!CPythonBackground::Instance().GetAttr(x, y, &byAttr))
			continue;
		if ((byAttr & CTerrainImpl::ATTRIBUTE_BLOCK) != 0)
			continue;
		if ((byAttr & CTerrainImpl::ATTRIBUTE_WATER) != 0)
			continue;

		// 3D ground probe (foot) — if clear, this is an underpass sealed by 2D arch stamp
		if (ProbeObjectBlockedRadius(x, y, 50.0f))
			continue;

		// Reopen center + 1-cell pad so A* can thread the underpass
		for (int dy = -1; dy <= 1; ++dy)
		{
			for (int dx = -1; dx <= 1; ++dx)
			{
				const int nx = cx + dx;
				const int ny = cy + dy;
				if (nx < 0 || ny < 0 || nx >= m_iGridW || ny >= m_iGridH)
					continue;
				const size_t nidx = (size_t)ny * (size_t)m_iGridW + (size_t)nx;
				if (m_kWalkGrid[nidx] != 0)
					continue;

				const float wx = CellToWorld(nx);
				const float wy = CellToWorld(ny);
				BYTE byN = 0;
				if (!CPythonBackground::Instance().GetAttr(wx, wy, &byN))
					continue;
				if ((byN & CTerrainImpl::ATTRIBUTE_BLOCK) != 0 || (byN & CTerrainImpl::ATTRIBUTE_WATER) != 0)
					continue;
				if (ProbeObjectBlockedRadius(wx, wy, 50.0f))
					continue;

				m_kWalkGrid[nidx] = 1;
				++iReopened;
			}
		}

		PathFindDebug("REOPEN underpass cell(%d,%d) world(%.0f,%.0f) — ATTR walk + 3D free (era stamp 2D)",
			cx, cy, x, y);
	}

	if (iReopened > 0)
		PathFindDebug("REOPEN total underpass cells=%d pe linia dreapta", iReopened);
	return iReopened;
}

void CPythonPathFinding::DebugStraightCorridor(float fStartX, float fStartY, float fDestX, float fDestY)
{
#if !defined(ENABLE_PATH_FINDING_DEBUG)
	(void)fStartX;
	(void)fStartY;
	(void)fDestX;
	(void)fDestY;
	return;
#else
	const float fDx = fDestX - fStartX;
	const float fDy = fDestY - fStartY;
	const float fLen = sqrtf(fDx * fDx + fDy * fDy);
	PathFindDebug("=== STRAIGHT corridor scan len=%.0f start(%.0f,%.0f)->dest(%.0f,%.0f) ===",
		fLen, fStartX, fStartY, fDestX, fDestY);

	if (fLen < 50.0f)
		return;

	const int iSteps = (int)(fLen / ((float)CELL_SIZE * 2.0f)) + 1;
	int iBlocked = 0;
	int iFakeArch = 0;
	int iRealSolid = 0;
	int iAttr = 0;
	int iNpc = 0;

	for (int i = 0; i <= iSteps; ++i)
	{
		const float t = (float)i / (float)iSteps;
		const float x = fStartX + fDx * t;
		const float y = fStartY + fDy * t;
		const int cx = WorldToCell(x);
		const int cy = WorldToCell(y);

		BYTE byAttr = 0;
		CPythonBackground::Instance().GetAttr(x, y, &byAttr);
		const bool bWater = (byAttr & CTerrainImpl::ATTRIBUTE_WATER) != 0;
		const bool bBlock = (byAttr & CTerrainImpl::ATTRIBUTE_BLOCK) != 0;
		const bool bGrid = IsGridWalkable(cx, cy);
		const bool bTemp = m_kTempBlocked.find(TCellKey(cx, cy)) != m_kTempBlocked.end();
		const bool bObjFoot = ProbeObjectBlockedRadius(x, y, 50.0f);
		const bool bObjMount = ProbeObjectBlockedRadius(x, y, 95.0f);

		if (bGrid && !bTemp)
			continue;

		++iBlocked;
		const char* c_szWhy = "?";
		if (bTemp)
		{
			c_szWhy = "NPC/shop";
			++iNpc;
		}
		else if (bBlock || bWater)
		{
			c_szWhy = bWater ? "ATTR_WATER" : "ATTR_BLOCK";
			++iAttr;
		}
		else if (!bGrid && !bObjFoot)
		{
			c_szWhy = "FAKE_2D_STAMP (3D liber=pe sub arc/pod)";
			++iFakeArch;
		}
		else if (!bGrid && bObjFoot)
		{
			c_szWhy = "REAL_SOLID_3D";
			++iRealSolid;
		}

		PathFindDebug("BLOCKED#%d t=%.2f cell(%d,%d) (%.0f,%.0f) grid=%d temp=%d attr=0x%02X foot3D=%d mount3D=%d => %s",
			iBlocked, t, cx, cy, x, y,
			bGrid ? 1 : 0, bTemp ? 1 : 0, (unsigned)byAttr,
			bObjFoot ? 1 : 0, bObjMount ? 1 : 0, c_szWhy);
	}

	PathFindDebug("=== STRAIGHT summary blocked=%d fakeArch=%d realSolid=%d attr=%d npc=%d ===",
		iBlocked, iFakeArch, iRealSolid, iAttr, iNpc);
	if (iFakeArch > 0)
		PathFindDebug("HINT: fakeArch>0 => A* ocoleste din cauza stamp 2D pe grinzi; ReopenUnderpass ar trebui sa deschida pe sub");
#endif
}

bool CPythonPathFinding::FindNearestWalkable(int& cx, int& cy) const
{
	if (IsWalkableCell(cx, cy))
		return true;

	for (int r = 1; r <= NEAREST_SEARCH; ++r)
	{
		for (int dy = -r; dy <= r; ++dy)
		{
			for (int dx = -r; dx <= r; ++dx)
			{
				if (abs(dx) != r && abs(dy) != r)
					continue;

				int nx = cx + dx;
				int ny = cy + dy;
				if (IsWalkableCell(nx, ny))
				{
					cx = nx;
					cy = ny;
					return true;
				}
			}
		}
	}

	return false;
}

bool CPythonPathFinding::HasLineOfSight(const TPixelPosition& a, const TPixelPosition& b) const
{
	float dx = b.x - a.x;
	float dy = b.y - a.y;
	float fLen = sqrtf(dx * dx + dy * dy);
	if (fLen < 1.0f)
		return true;

	// Fine sampling — smoothed shortcuts were cutting through ATTR_BLOCK cliffs
	int iSteps = (int)(fLen / ((float)CELL_SIZE * 0.35f)) + 1;
	for (int i = 1; i <= iSteps; ++i)
	{
		float t = (float)i / (float)iSteps;
		float x = a.x + dx * t;
		float y = a.y + dy * t;

		BYTE byAttr = 0;
		CPythonBackground::Instance().GetAttr(x, y, &byAttr);
		const bool bAttrBlock = (byAttr & CTerrainImpl::ATTRIBUTE_BLOCK) != 0;
		const bool bWater = (byAttr & CTerrainImpl::ATTRIBUTE_WATER) != 0;
		const int cx = WorldToCell(x);
		const int cy = WorldToCell(y);

		// Real cliffs only — stamped bridge cells keep ATTR_BLOCK but are walkable on grid
		if (bAttrBlock && !IsGridWalkable(cx, cy))
			return false;

		if (!IsWalkableCell(cx, cy))
			return false;

		if (bWater && !IsGridWalkable(cx, cy))
			return false;

		if ((i % 2) == 0 && !bWater && !IsBridgeDeckAt(x, y) && ProbeObjectBlocked(x, y))
			return false;
	}

	return true;
}

void CPythonPathFinding::SmoothPath(TPath& path)
{
	if (path.size() < 3)
		return;

	const float fMaxSeg = 650.0f; // keep waypoints dense so MoveToDest can't cut cliffs

	TPath kSmooth;
	kSmooth.push_back(path[0]);

	size_t i = 0;
	while (i + 1 < path.size())
	{
		size_t j = path.size() - 1;
		while (j > i + 1)
		{
			float dx = path[j].x - path[i].x;
			float dy = path[j].y - path[i].y;
			float fDist = sqrtf(dx * dx + dy * dy);
			if (fDist <= fMaxSeg && HasLineOfSight(path[i], path[j]))
				break;
			--j;
		}

		kSmooth.push_back(path[j]);
		i = j;
	}

	path.swap(kSmooth);
}

void CPythonPathFinding::PullPathToDeckCenter(TPath& path)
{
	// On bridge decks, pull waypoints away from railings toward interior cells
	for (size_t i = 0; i < path.size(); ++i)
	{
		if (!IsBridgeDeckAt(path[i].x, path[i].y))
			continue;

		const int cx0 = WorldToCell(path[i].x);
		const int cy0 = WorldToCell(path[i].y);
		int iBestX = cx0;
		int iBestY = cy0;
		int iBestScore = CountWalkableNeighbors(cx0, cy0);
		if (ProbeObjectBlocked(path[i].x, path[i].y))
			iBestScore -= 4;

		for (int dy = -3; dy <= 3; ++dy)
		{
			for (int dx = -3; dx <= 3; ++dx)
			{
				if (dx == 0 && dy == 0)
					continue;
				const int nx = cx0 + dx;
				const int ny = cy0 + dy;
				if (!IsWalkableCell(nx, ny))
					continue;

				const float wx = CellToWorld(nx);
				const float wy = CellToWorld(ny);
				if (!IsBridgeDeckAt(wx, wy))
					continue;

				int score = CountWalkableNeighbors(nx, ny);
				if (ProbeObjectBlocked(wx, wy))
					score -= 4;

				// Prefer staying close to original along the longer axis of movement
				score -= (abs(dx) + abs(dy));

				if (score > iBestScore)
				{
					iBestScore = score;
					iBestX = nx;
					iBestY = ny;
				}
			}
		}

		path[i].x = CellToWorld(iBestX);
		path[i].y = CellToWorld(iBestY);
	}
}

bool CPythonPathFinding::IsGoalCell(int cx, int cy, int ex, int ey) const
{
	if (!IsWalkableCell(cx, cy))
		return false;
	return Heuristic(cx, cy, ex, ey) <= GOAL_RADIUS * 10;
}

bool CPythonPathFinding::BuildPathFromParents(int sx, int sy, int gx, int gy, const std::map<TCellKey, TCellKey>& parents, TPath& outPath)
{
	outPath.clear();
	std::vector<TCellKey> rev;
	TCellKey walk(gx, gy);
	int iGuard = 0;
	while (!(walk.first == sx && walk.second == sy))
	{
		rev.push_back(walk);
		std::map<TCellKey, TCellKey>::const_iterator it = parents.find(walk);
		if (it == parents.end())
			return false;
		if (it->second.first == walk.first && it->second.second == walk.second)
			return false;
		walk = it->second;
		if (++iGuard > m_iGridW * m_iGridH)
			return false;
	}

	outPath.reserve(rev.size() + 1);
	for (int i = (int)rev.size() - 1; i >= 0; --i)
	{
		TPixelPosition kPos;
		kPos.x = CellToWorld(rev[i].first);
		kPos.y = CellToWorld(rev[i].second);
		kPos.z = 0.0f;
		outPath.push_back(kPos);
	}
	return !outPath.empty();
}

bool CPythonPathFinding::BuildPathOnce(float fStartX, float fStartY, float fDestX, float fDestY, TPath& outPath, int iStartX, int iStartY, int iMaxExpand, bool bPreview)
{
	outPath.clear();

	int sx = iStartX;
	int sy = iStartY;
	const int ex0 = WorldToCell(fDestX);
	const int ey0 = WorldToCell(fDestY);

	if (!IsWalkableCell(sx, sy))
	{
		if (!FindNearestWalkable(sx, sy))
		{
			PathFindDebug("FAIL: no walkable near start");
			return false;
		}
	}

	// Goal = any walkable cell near the clicked point (NOT a snapped island cell)
	PathFindDebug("start(%d,%d) goalAround(%d,%d) r=%d", sx, sy, ex0, ey0, GOAL_RADIUS);

	if (IsGoalCell(sx, sy, ex0, ey0))
	{
		TPixelPosition kPos;
		kPos.x = fDestX;
		kPos.y = fDestY;
		kPos.z = 0.0f;
		outPath.push_back(kPos);
		return true;
	}

	static const int s_dx[8] = { 1, -1, 0, 0, 1, 1, -1, -1 };
	static const int s_dy[8] = { 0, 0, 1, -1, 1, -1, 1, -1 };
	static const int s_cost[8] = { 10, 10, 10, 10, 14, 14, 14, 14 };

	std::priority_queue<SNode, std::vector<SNode>, SNodeCompare> openList;
	std::map<TCellKey, SNode> bestNodes;
	std::set<TCellKey> closed;

	SNode start(sx, sy, 0, Heuristic(sx, sy, ex0, ey0), sx, sy);
	openList.push(start);
	bestNodes[TCellKey(sx, sy)] = start;

	bool bFound = false;
	SNode endNode;
	int iExpanded = 0;
	int iBestX = sx;
	int iBestY = sy;
	int iBestH = Heuristic(sx, sy, ex0, ey0);

	while (!openList.empty() && iExpanded < iMaxExpand)
	{
		SNode cur = openList.top();
		openList.pop();

		TCellKey curKey(cur.x, cur.y);
		if (closed.find(curKey) != closed.end())
			continue;

		std::map<TCellKey, SNode>::iterator itCurBest = bestNodes.find(curKey);
		if (itCurBest != bestNodes.end() && cur.g > itCurBest->second.g)
			continue;

		closed.insert(curKey);
		++iExpanded;

		const int hHere = Heuristic(cur.x, cur.y, ex0, ey0);
		if (hHere < iBestH)
		{
			iBestH = hHere;
			iBestX = cur.x;
			iBestY = cur.y;
		}

		if (IsGoalCell(cur.x, cur.y, ex0, ey0))
		{
			bFound = true;
			endNode = cur;
			break;
		}

		for (int i = 0; i < 8; ++i)
		{
			int nx = cur.x + s_dx[i];
			int ny = cur.y + s_dy[i];
			TCellKey nKey(nx, ny);

			if (closed.find(nKey) != closed.end())
				continue;

			if (!IsWalkableCell(nx, ny))
				continue;

			if (i >= 4)
			{
				if (!IsWalkableCell(cur.x + s_dx[i], cur.y) || !IsWalkableCell(cur.x, cur.y + s_dy[i]))
					continue;
			}

			int ng = cur.g + s_cost[i];
			// Prefer deck center over railing/edge cells (skip on preview — expensive)
			if (!bPreview)
			{
				const int nNeigh = CountWalkableNeighbors(nx, ny);
				if (nNeigh < 8)
					ng += (8 - nNeigh) * 6;
			}
			std::map<TCellKey, SNode>::iterator itBest = bestNodes.find(nKey);
			if (itBest != bestNodes.end() && ng >= itBest->second.g)
				continue;

			SNode nxt(nx, ny, ng, ng + Heuristic(nx, ny, ex0, ey0), cur.x, cur.y);
			bestNodes[nKey] = nxt;
			openList.push(nxt);
		}
	}

	if (bFound)
	{
		PathFindDebug("A* OK expanded=%d goal(%d,%d)", iExpanded, endNode.x, endNode.y);

		std::vector<TCellKey> rev;
		TCellKey walk(endNode.x, endNode.y);
		while (!(walk.first == sx && walk.second == sy))
		{
			rev.push_back(walk);
			std::map<TCellKey, SNode>::iterator it = bestNodes.find(walk);
			if (it == bestNodes.end())
				return false;
			if (it->second.parentX == walk.first && it->second.parentY == walk.second)
				return false;
			walk = TCellKey(it->second.parentX, it->second.parentY);
		}

		outPath.reserve(rev.size() + 1);
		for (int i = (int)rev.size() - 1; i >= 0; --i)
		{
			TPixelPosition kPos;
			kPos.x = CellToWorld(rev[i].first);
			kPos.y = CellToWorld(rev[i].second);
			kPos.z = 0.0f;
			outPath.push_back(kPos);
		}

		if (!outPath.empty())
		{
			outPath.back().x = fDestX;
			outPath.back().y = fDestY;
		}

		if (!bPreview)
		{
			SmoothPath(outPath);
			PullPathToDeckCenter(outPath);
		}
		PathFindDebug("path points=%u", (unsigned)outPath.size());

		if (!bPreview)
		{
			// Debug: dump cells on path that look like water/bridge crossings
			int iWaterOnPath = 0;
			int iBlockedOnPath = 0;
			for (size_t pi = 0; pi < outPath.size(); ++pi)
			{
				BYTE byAttr = 0;
				CPythonBackground::Instance().GetAttr(outPath[pi].x, outPath[pi].y, &byAttr);
				const bool bWater = (byAttr & CTerrainImpl::ATTRIBUTE_WATER) != 0;
				const int cx = WorldToCell(outPath[pi].x);
				const int cy = WorldToCell(outPath[pi].y);
				const bool bGrid = IsGridWalkable(cx, cy);
				if (bWater)
				{
					++iWaterOnPath;
					if (iWaterOnPath <= 8)
					{
						char szTag[48];
						_snprintf(szTag, sizeof(szTag), "pathWater[%u]", (unsigned)pi);
						DebugCellAt(outPath[pi].x, outPath[pi].y, szTag);
					}
				}
				if (!bGrid)
					++iBlockedOnPath;
			}
			PathFindDebug("pathScan waterPts=%d gridBlockedPts=%d", iWaterOnPath, iBlockedOnPath);
		}
		return !outPath.empty();
	}

	// Long-distance / disconnected goal: walk as close as we can on this component
	if (iBestX == sx && iBestY == sy)
	{
		PathFindDebug("FAIL: A* no progress expanded=%d", iExpanded);
		return false;
	}

	PathFindDebug("partial path toward dest via (%d,%d) h=%d expanded=%d", iBestX, iBestY, iBestH, iExpanded);

	std::vector<TCellKey> rev;
	TCellKey walk(iBestX, iBestY);
	while (!(walk.first == sx && walk.second == sy))
	{
		rev.push_back(walk);
		std::map<TCellKey, SNode>::iterator it = bestNodes.find(walk);
		if (it == bestNodes.end())
			return false;
		if (it->second.parentX == walk.first && it->second.parentY == walk.second)
			return false;
		walk = TCellKey(it->second.parentX, it->second.parentY);
	}

	outPath.reserve(rev.size());
	for (int i = (int)rev.size() - 1; i >= 0; --i)
	{
		TPixelPosition kPos;
		kPos.x = CellToWorld(rev[i].first);
		kPos.y = CellToWorld(rev[i].second);
		kPos.z = 0.0f;
		outPath.push_back(kPos);
	}

	if (!bPreview)
	{
		SmoothPath(outPath);
		PullPathToDeckCenter(outPath);
	}
	PathFindDebug("partial points=%u remainH=%d", (unsigned)outPath.size(), iBestH);
	return !outPath.empty();
}

bool CPythonPathFinding::BuildPath(float fStartX, float fStartY, float fDestX, float fDestY, TPath& outPath, bool bPreview)
{
	outPath.clear();

	RefreshAgentRadius();

	int sx = WorldToCell(fStartX);
	int sy = WorldToCell(fStartY);

	PathFindDebug("BuildPath cell(%d,%d)->(%d,%d) world(%.0f,%.0f)->(%.0f,%.0f) preview=%d",
		sx, sy, WorldToCell(fDestX), WorldToCell(fDestY), fStartX, fStartY, fDestX, fDestY, bPreview ? 1 : 0);

	if (!EnsureWalkGrid(true))
	{
		PathFindDebug("FAIL: no walk grid");
		return false;
	}

	// Preview: skip NPC stamp + underpass reopen (3D probes freeze hover)
	// Click path: also skip entity stamps — walk through NPC like manual control
	if (!bPreview)
	{
		m_kTempBlocked.clear();
		DebugStraightCorridor(fStartX, fStartY, fDestX, fDestY);
		ReopenUnderpassAlongLine(fStartX, fStartY, fDestX, fDestY);
	}

	// If temp-blocks isolated the player, free a small bubble around start
	if (!IsWalkableCell(sx, sy) ||
		(!IsWalkableCell(sx + 1, sy) && !IsWalkableCell(sx - 1, sy) &&
		 !IsWalkableCell(sx, sy + 1) && !IsWalkableCell(sx, sy - 1)))
	{
		PathFindDebug("start isolated — unblock around player");
		UnblockTempAround(sx, sy, 2);
		if (!IsWalkableCell(sx, sy))
			m_kTempBlocked.clear();
	}

	const float fAcceptDist = (float)(GOAL_RADIUS * CELL_SIZE + CELL_SIZE);
	const int iMaxExpand = bPreview ? MAX_EXPAND_PREVIEW : MAX_EXPAND;

	TPath kPathObj;
	if (BuildPathOnce(fStartX, fStartY, fDestX, fDestY, kPathObj, sx, sy, iMaxExpand, bPreview) && !kPathObj.empty())
	{
		float dx = kPathObj.back().x - fDestX;
		float dy = kPathObj.back().y - fDestY;
		float fDistObj = sqrtf(dx * dx + dy * dy);

		if (!bPreview)
		{
			float fPathLen = 0.0f;
			for (size_t pi = 1; pi < kPathObj.size(); ++pi)
			{
				float pdx = kPathObj[pi].x - kPathObj[pi - 1].x;
				float pdy = kPathObj[pi].y - kPathObj[pi - 1].y;
				fPathLen += sqrtf(pdx * pdx + pdy * pdy);
			}
			float fStraight = sqrtf((fDestX - fStartX) * (fDestX - fStartX) + (fDestY - fStartY) * (fDestY - fStartY));
			if (fStraight > 100.0f && fPathLen > fStraight * 1.35f)
			{
				PathFindDebug("DETOUR pathLen=%.0f straight=%.0f ratio=%.2f — vezi STRAIGHT BLOCKED# de mai sus",
					fPathLen, fStraight, fPathLen / fStraight);
				DebugStraightCorridor(fStartX, fStartY, fDestX, fDestY);
			}
		}

		if (fDistObj <= fAcceptDist)
		{
			outPath.swap(kPathObj);
			return true;
		}

		outPath.swap(kPathObj);
		return true;
	}

	if (bPreview)
		return false;

	PathFindDebug("obj path empty, try ATTR-only once");
	m_strGridMapName.clear();
	m_kWalkGrid.clear();
	m_bGridHasObjects = false;

	TPath kPathAttr;
	if (EnsureWalkGrid(false) && BuildPathOnce(fStartX, fStartY, fDestX, fDestY, kPathAttr, sx, sy, MAX_EXPAND, false) && !kPathAttr.empty())
	{
		outPath.swap(kPathAttr);
		return true;
	}

	return false;
}

void CPythonPathFinding::ClearWayPointMark()
{
	CPythonMiniMap::Instance().RemoveWayPoint(PATH_WAYPOINT_ID);
}

void CPythonPathFinding::SetWayPointMark(float fX, float fY)
{
	ClearWayPointMark();
	CPythonMiniMap::Instance().AddWayPoint(CPythonMiniMap::TYPE_WAYPOINT, PATH_WAYPOINT_ID, fX, fY, "Path", 0);
}

void CPythonPathFinding::SpawnGroundEffect(DWORD dwID, float fX, float fY, const char* c_szEffect)
{
	CPythonBackground& rkBG = CPythonBackground::Instance();
	if (!rkBG.IsMapReady())
		return;

	float fZ = rkBG.GetHeight(fX, fY);
	rkBG.CreateSpecialEffect(dwID, fX, -fY, fZ + 10.0f, c_szEffect);
}

void CPythonPathFinding::ClearPathEffects()
{
	CPythonBackground& rkBG = CPythonBackground::Instance();
	if (rkBG.IsMapReady())
	{
		rkBG.DeleteSpecialEffect(PATH_FX_DEST_ID);

		for (size_t i = 0; i < m_kTrailEffectIDs.size(); ++i)
			rkBG.DeleteSpecialEffect(m_kTrailEffectIDs[i]);

		// Sweep orphan IDs (in case list desync left crumbs on the map)
		for (DWORD dwID = PATH_FX_TRAIL_BASE; dwID < PATH_FX_TRAIL_BASE + (DWORD)PATH_FX_TRAIL_MAX; ++dwID)
			rkBG.DeleteSpecialEffect(dwID);
	}

	m_kTrailEffectIDs.clear();
	m_kTrailPositions.clear();
}

void CPythonPathFinding::SpawnPathEffects()
{
	ClearPathEffects();

	if (m_kPath.empty())
		return;

	// Trail crumbs along route
	static const char* s_szTrail = "d:/ymir work/effect/affect/path_finding_effect.mse";
	// Destination arrow only (marks end of route)
	static const char* s_szDest = "d:/ymir work/effect/etc/direction/direction_land.mse";

	TPixelPosition kPrev;
	kPrev.x = m_fLastX;
	kPrev.y = m_fLastY;
	kPrev.z = 0.0f;

	float fCarry = 0.0f;
	DWORD dwNextID = PATH_FX_TRAIL_BASE;

	for (size_t i = 0; i < m_kPath.size(); ++i)
	{
		const TPixelPosition& kCur = m_kPath[i];
		float dx = kCur.x - kPrev.x;
		float dy = kCur.y - kPrev.y;
		float fSeg = sqrtf(dx * dx + dy * dy);
		if (fSeg < 1.0f)
		{
			kPrev = kCur;
			continue;
		}

		float fDist = fCarry;
		while (fDist + (float)PATH_FX_STEP <= fSeg)
		{
			fDist += (float)PATH_FX_STEP;
			float t = fDist / fSeg;
			float x = kPrev.x + dx * t;
			float y = kPrev.y + dy * t;

			if (m_kTrailEffectIDs.size() >= (size_t)PATH_FX_TRAIL_MAX)
				break;

			SpawnGroundEffect(dwNextID, x, y, s_szTrail);
			m_kTrailEffectIDs.push_back(dwNextID);
			TPixelPosition kMark;
			kMark.x = x;
			kMark.y = y;
			kMark.z = 0.0f;
			m_kTrailPositions.push_back(kMark);
			++dwNextID;
		}

		fCarry = fSeg - fDist;
		kPrev = kCur;

		if (m_kTrailEffectIDs.size() >= (size_t)PATH_FX_TRAIL_MAX)
			break;
	}

	// Only the destination arrow at the end
	SpawnGroundEffect(PATH_FX_DEST_ID, m_fDestX, m_fDestY, s_szDest);
	PathFindDebug("effects trail=%u destArrow=1", (unsigned)m_kTrailEffectIDs.size());
}

void CPythonPathFinding::TrimPassedPathEffects(const TPixelPosition& kPos)
{
	CPythonBackground& rkBG = CPythonBackground::Instance();
	const float fClearDist = (float)WAYPOINT_REACH + 40.0f;

	size_t uKeep = 0;
	for (size_t i = 0; i < m_kTrailEffectIDs.size(); ++i)
	{
		float dx = m_kTrailPositions[i].x - kPos.x;
		float dy = m_kTrailPositions[i].y - kPos.y;
		if (sqrtf(dx * dx + dy * dy) <= fClearDist)
		{
			rkBG.DeleteSpecialEffect(m_kTrailEffectIDs[i]);
			continue;
		}

		if (uKeep != i)
		{
			m_kTrailEffectIDs[uKeep] = m_kTrailEffectIDs[i];
			m_kTrailPositions[uKeep] = m_kTrailPositions[i];
		}
		++uKeep;
	}

	m_kTrailEffectIDs.resize(uKeep);
	m_kTrailPositions.resize(uKeep);
}

void CPythonPathFinding::Cancel()
{
	if (m_bActive)
		PathFindDebug("Cancel()");

	ForceStopMovement();

	m_bActive = false;
	m_kPath.clear();
	m_uPathIndex = 0;
	m_iRecalcCount = 0;
	m_bHasFinalDest = false;
	m_fLastPartialDist = -1.0f;
	ClearWayPointMark();
	ClearPathEffects();
}

void CPythonPathFinding::InterruptByUserInput()
{
	ClearPreview();
	if (!m_bActive)
		return;

	PathFindDebug("InterruptByUserInput()");
	Cancel();
}

bool CPythonPathFinding::IsActive() const
{
	return m_bActive;
}

size_t CPythonPathFinding::GetPathPointCount() const
{
	return m_kPath.size();
}

bool CPythonPathFinding::GetPathPoint(size_t uIndex, float * pfX, float * pfY) const
{
	if (!pfX || !pfY)
		return false;
	if (uIndex >= m_kPath.size())
		return false;
	*pfX = m_kPath[uIndex].x;
	*pfY = m_kPath[uIndex].y;
	return true;
}

size_t CPythonPathFinding::GetPathIndex() const
{
	return m_uPathIndex;
}

float CPythonPathFinding::GetDestWorldX() const
{
	return m_fDestX;
}

float CPythonPathFinding::GetDestWorldY() const
{
	return m_fDestY;
}

void CPythonPathFinding::OnArrived()
{
	CInstanceBase* pkInst = CPythonCharacterManager::Instance().GetMainInstancePtr();
	TPixelPosition kPos;
	if (pkInst)
		pkInst->NEW_GetPixelPosition(&kPos);

	// Continue automatically toward the original click if we only reached a partial waypoint
	if (m_bHasFinalDest && pkInst)
	{
		float fDx = kPos.x - m_fFinalDestX;
		float fDy = kPos.y - m_fFinalDestY;
		float fDist = sqrtf(fDx * fDx + fDy * fDy);
		if (fDist > (float)WAYPOINT_REACH * 3.0f)
		{
			if (m_fLastPartialDist > 0.0f && fDist > m_fLastPartialDist - 400.0f)
			{
				PathFindDebug("blocked far from dest (dist=%.0f), stop", fDist);
				Cancel();
				PathFindDebug("stopped short of destination");
				return;
			}

			PathFindDebug("leg done, continue to final (dist=%.0f)", fDist);
			const float fSavedPartial = fDist;
			m_bActive = false;
			m_kPath.clear();
			m_uPathIndex = 0;
			m_iRecalcCount = 0;
			ClearPathEffects();

			const int iMeterX = (int)(m_fFinalDestX / 100.0f);
			const int iMeterY = (int)(m_fFinalDestY / 100.0f);
			FindAndGo(iMeterX, iMeterY);
			m_fLastPartialDist = fSavedPartial;
			return;
		}
	}

	Cancel();
	ClearPathEffects(); // ensure arrow + trail gone after arrive
	PathFindDebug("destination reached");
}

void CPythonPathFinding::MoveToCurrentWayPoint()
{
	if (!m_bActive || m_uPathIndex >= m_kPath.size())
		return;

	CInstanceBase* pkInst = CPythonCharacterManager::Instance().GetMainInstancePtr();
	if (!pkInst)
		return;

	pkInst->NEW_MoveToDestPixelPositionDirection(m_kPath[m_uPathIndex]);
}

bool CPythonPathFinding::IsObjectJamAt(const TPixelPosition& kPos) const
{
	if (IsBridgeDeckAt(kPos.x, kPos.y))
		return false;

	if (ProbeObjectBlocked(kPos.x, kPos.y))
		return true;

	if (m_uPathIndex >= m_kPath.size())
		return false;

	if (IsBridgeDeckAt(m_kPath[m_uPathIndex].x, m_kPath[m_uPathIndex].y))
		return false;

	float fDx = m_kPath[m_uPathIndex].x - kPos.x;
	float fDy = m_kPath[m_uPathIndex].y - kPos.y;
	float fLen = sqrtf(fDx * fDx + fDy * fDy);
	if (fLen < 40.0f)
		return ProbeObjectBlocked(m_kPath[m_uPathIndex].x, m_kPath[m_uPathIndex].y);

	fDx /= fLen;
	fDy /= fLen;

	for (int iDist = 60; iDist <= 200; iDist += 50)
	{
		if ((float)iDist > fLen)
			break;
		if (ProbeObjectBlocked(kPos.x + fDx * (float)iDist, kPos.y + fDy * (float)iDist))
			return true;
	}

	return false;
}

void CPythonPathFinding::ForceStopMovement()
{
	CInstanceBase* pkInst = CPythonCharacterManager::Instance().GetMainInstancePtr();
	if (!pkInst)
		return;

	pkInst->NEW_Stop();
	if (pkInst->IsWalking())
		pkInst->EndWalkingWithoutBlending();
}

bool CPythonPathFinding::FindEscapeWorldPos(float fX, float fY, float& outX, float& outY) const
{
	static const float s_dx[8] = { 1.0f, -1.0f, 0.0f, 0.0f, 0.707f, 0.707f, -0.707f, -0.707f };
	static const float s_dy[8] = { 0.0f, 0.0f, 1.0f, -1.0f, 0.707f, -0.707f, 0.707f, -0.707f };

	float fBestScore = 1.0e30f;
	bool bFound = false;

	for (int iR = 2; iR <= 12; ++iR)
	{
		for (int i = 0; i < 8; ++i)
		{
			const float x = fX + s_dx[i] * (float)(iR * CELL_SIZE);
			const float y = fY + s_dy[i] * (float)(iR * CELL_SIZE);
			const int cx = WorldToCell(x);
			const int cy = WorldToCell(y);
			if (!IsWalkableCell(cx, cy))
				continue;
			if (ProbeObjectBlocked(x, y))
				continue;

			// Mid samples from player must also be clear of objects
			bool bClear = true;
			for (int s = 1; s <= 3; ++s)
			{
				const float t = (float)s / 4.0f;
				const float mx = fX + (x - fX) * t;
				const float my = fY + (y - fY) * t;
				if (ProbeObjectBlocked(mx, my))
				{
					bClear = false;
					break;
				}
			}
			if (!bClear)
				continue;

			const float fToDest = sqrtf((x - m_fDestX) * (x - m_fDestX) + (y - m_fDestY) * (y - m_fDestY));
			const float fScore = fToDest + (float)iR * 40.0f;
			if (fScore < fBestScore)
			{
				fBestScore = fScore;
				outX = CellToWorld(cx);
				outY = CellToWorld(cy);
				bFound = true;
			}
		}

		if (bFound && iR >= 4)
			break;
	}

	return bFound;
}

bool CPythonPathFinding::RebuildPathAvoidingObjects(float fStartX, float fStartY, TPath& outPath)
{
	// Single A* only — multi-escape + retries froze the client 1-2s
	return BuildPath(fStartX, fStartY, m_fDestX, m_fDestY, outPath, false) && !outPath.empty();
}

void CPythonPathFinding::MarkNearbyObjectBlocks(float fX, float fY)
{
	static const float s_dx[8] = { 1.0f, -1.0f, 0.0f, 0.0f, 0.707f, 0.707f, -0.707f, -0.707f };
	static const float s_dy[8] = { 0.0f, 0.0f, 1.0f, -1.0f, 0.707f, -0.707f, 0.707f, -0.707f };

	const int iPlayerCx = WorldToCell(fX);
	const int iPlayerCy = WorldToCell(fY);
	const int iDiskR = 2;

	// Only static map solids via Probe (actors ignored) — never stamp NPC cells
	m_kTempBlocked.clear();
	UnblockTempAround(iPlayerCx, iPlayerCy, 1);

	for (int iDist = 70; iDist <= 360; iDist += 70)
	{
		for (int i = 0; i < 8; ++i)
		{
			const float x = fX + s_dx[i] * (float)iDist;
			const float y = fY + s_dy[i] * (float)iDist;
			if (!ProbeObjectBlocked(x, y))
				continue;

			const int cx = WorldToCell(x);
			const int cy = WorldToCell(y);
			if (cx == iPlayerCx && cy == iPlayerCy)
				continue;

			MarkTempBlockedDisk(cx, cy, iDiskR);
		}
	}

	if (m_uPathIndex < m_kPath.size())
	{
		float fDx = m_kPath[m_uPathIndex].x - fX;
		float fDy = m_kPath[m_uPathIndex].y - fY;
		float fLen = sqrtf(fDx * fDx + fDy * fDy);
		if (fLen > 1.0f)
		{
			fDx /= fLen;
			fDy /= fLen;
			for (int iDist = 80; iDist <= 360; iDist += 70)
			{
				if ((float)iDist > fLen + 80.0f)
					break;
				const float x = fX + fDx * (float)iDist;
				const float y = fY + fDy * (float)iDist;
				if (!ProbeObjectBlocked(x, y))
					continue;
				const int cx = WorldToCell(x);
				const int cy = WorldToCell(y);
				if (cx == iPlayerCx && cy == iPlayerCy)
					continue;
				MarkTempBlockedDisk(cx, cy, iDiskR + 1);
			}
		}
	}
}

bool CPythonPathFinding::AnticipateObstacleAndReroute(const TPixelPosition& kPos)
{
	if (!m_bActive || m_uPathIndex >= m_kPath.size())
		return false;

	if (IsBridgeDeckAt(kPos.x, kPos.y) || IsBridgeDeckAt(m_kPath[m_uPathIndex].x, m_kPath[m_uPathIndex].y))
		return false;

	const DWORD dwNow = ELTimer_GetMSec();
	if (dwNow - m_dwLastAnticipateTime < 600)
		return false;

	float fDx = m_kPath[m_uPathIndex].x - kPos.x;
	float fDy = m_kPath[m_uPathIndex].y - kPos.y;
	float fLen = sqrtf(fDx * fDx + fDy * fDy);
	if (fLen < 80.0f)
		return false;

	fDx /= fLen;
	fDy /= fLen;

	bool bHit = false;
	for (int iDist = 100; iDist <= 280; iDist += 90)
	{
		if ((float)iDist > fLen)
			break;
		const float x = kPos.x + fDx * (float)iDist;
		const float y = kPos.y + fDy * (float)iDist;
		if (ProbeObjectBlocked(x, y))
		{
			bHit = true;
			break;
		}
	}

	if (!bHit)
		return false;

	m_dwLastAnticipateTime = dwNow;
	// Never rebuild A* here — just skip ahead and keep walking (no freeze)
	if (AdvancePastBlockedWaypoints() || SoftUnstuckKeepMoving(kPos))
		return true;
	return false;
}

bool CPythonPathFinding::AdvancePastBlockedWaypoints()
{
	size_t uSkipped = 0;
	while (m_uPathIndex < m_kPath.size() && uSkipped < 16)
	{
		const float x = m_kPath[m_uPathIndex].x;
		const float y = m_kPath[m_uPathIndex].y;
		const int cx = WorldToCell(x);
		const int cy = WorldToCell(y);
		const bool bBlocked = ProbeObjectBlocked(x, y) || !IsWalkableCell(cx, cy);
		if (!bBlocked)
			break;
		++m_uPathIndex;
		++uSkipped;
	}
	return m_uPathIndex < m_kPath.size();
}

bool CPythonPathFinding::SoftUnstuckKeepMoving(const TPixelPosition& kPos)
{
	// Skip blocked waypoints; if path exhausted, go straight to final dest — NO A* rebuild
	if (!AdvancePastBlockedWaypoints())
	{
		m_kPath.clear();
		TPixelPosition kDest;
		kDest.x = m_fDestX;
		kDest.y = m_fDestY;
		kDest.z = 0.0f;
		m_kPath.push_back(kDest);
		m_uPathIndex = 0;
	}

	// Nudge sideways slightly if current cell is jammed (cheap, no path rebuild)
	if (ProbeObjectBlocked(kPos.x, kPos.y))
	{
		static const float s_dx[4] = { 1.0f, -1.0f, 0.0f, 0.0f };
		static const float s_dy[4] = { 0.0f, 0.0f, 1.0f, -1.0f };
		for (int i = 0; i < 4; ++i)
		{
			const float nx = kPos.x + s_dx[i] * 180.0f;
			const float ny = kPos.y + s_dy[i] * 180.0f;
			if (ProbeObjectBlocked(nx, ny))
				continue;
			if (!IsWalkableCell(WorldToCell(nx), WorldToCell(ny)))
				continue;

			TPixelPosition kNudge;
			kNudge.x = nx;
			kNudge.y = ny;
			kNudge.z = 0.0f;
			// Insert nudge then continue path
			TPath kNew;
			kNew.push_back(kNudge);
			for (size_t p = m_uPathIndex; p < m_kPath.size(); ++p)
				kNew.push_back(m_kPath[p]);
			m_kPath.swap(kNew);
			m_uPathIndex = 0;
			break;
		}
	}

	m_dwLastProgressTime = ELTimer_GetMSec();
	m_fLastX = kPos.x;
	m_fLastY = kPos.y;
	m_fLastWpDist = 1.0e9f;
	MoveToCurrentWayPoint();
	return true;
}

void CPythonPathFinding::TryUnstuckAndRecalc()
{
	CInstanceBase* pkInst = CPythonCharacterManager::Instance().GetMainInstancePtr();
	if (!pkInst)
	{
		Cancel();
		return;
	}

	const DWORD dwNow = ELTimer_GetMSec();
	if (m_dwLastUnstuckTime && dwNow - m_dwLastUnstuckTime < 400)
		return;
	m_dwLastUnstuckTime = dwNow;

	TPixelPosition kPos;
	pkInst->NEW_GetPixelPosition(&kPos);

	++m_iRecalcCount;
	if (m_iRecalcCount > 40)
	{
		// Still keep moving toward dest instead of Cancel freeze
		m_iRecalcCount = 0;
		m_kPath.clear();
		TPixelPosition kDest;
		kDest.x = m_fDestX;
		kDest.y = m_fDestY;
		kDest.z = 0.0f;
		m_kPath.push_back(kDest);
		m_uPathIndex = 0;
		MoveToCurrentWayPoint();
		return;
	}

	PathFindDebug("soft-unstuck #%d (no A* rebuild)", m_iRecalcCount);
	SoftUnstuckKeepMoving(kPos);
}

bool CPythonPathFinding::FindAndGo(int iDestMeterX, int iDestMeterY)
{
	PathFindDebug("FindAndGo(%d, %d)", iDestMeterX, iDestMeterY);

	ClearPreview();

	CInstanceBase* pkInst = CPythonCharacterManager::Instance().GetMainInstancePtr();
	if (!pkInst)
	{
		PathFindDebug("FAIL: no main instance");
		return false;
	}

	if (!CPythonBackground::Instance().IsMapReady())
	{
		PathFindDebug("FAIL: map not ready");
		return false;
	}

	TPixelPosition kPos;
	pkInst->NEW_GetPixelPosition(&kPos);
	PathFindDebug("player(%.0f, %.0f)", kPos.x, kPos.y);

	float fDestX = (float)iDestMeterX * 100.0f;
	float fDestY = (float)iDestMeterY * 100.0f;

	m_kTempBlocked.clear();
	m_iRecalcCount = 0;
	m_iAnticipateCount = 0;
	m_dwLastUnstuckTime = 0;
	m_fFinalDestX = fDestX;
	m_fFinalDestY = fDestY;
	m_bHasFinalDest = true;
	m_fLastPartialDist = -1.0f;

	// Keep cached walk-grid (full rebuild each click caused 1-2s freeze)
	TPath kPath;
	if (!BuildPath(kPos.x, kPos.y, fDestX, fDestY, kPath, false))
	{
		Cancel();
		PathFindDebug("FAIL: BuildPath");
		return false;
	}

	m_kPath.swap(kPath);
	m_uPathIndex = 0;
	m_fDestX = fDestX;
	m_fDestY = fDestY;
	m_fLastX = kPos.x;
	m_fLastY = kPos.y;
	m_fLastWpDist = 1.0e9f;
	m_dwLastProgressTime = ELTimer_GetMSec();
	m_bActive = true;

	SetWayPointMark(fDestX, fDestY);
	SpawnPathEffects();
	MoveToCurrentWayPoint();

	PathFindDebug("ACTIVE pts=%u dest(%.0f,%.0f)", (unsigned)m_kPath.size(), fDestX, fDestY);
	return true;
}

bool CPythonPathFinding::IsPreviewActive() const
{
	return m_bPreviewActive && !m_kPreviewPath.empty();
}

size_t CPythonPathFinding::GetPreviewPathPointCount() const
{
	return m_kPreviewPath.size();
}

bool CPythonPathFinding::GetPreviewPathPoint(size_t uIndex, float * pfX, float * pfY) const
{
	if (!pfX || !pfY)
		return false;
	if (uIndex >= m_kPreviewPath.size())
		return false;
	*pfX = m_kPreviewPath[uIndex].x;
	*pfY = m_kPreviewPath[uIndex].y;
	return true;
}

float CPythonPathFinding::GetPreviewDestWorldX() const
{
	return m_fPreviewDestX;
}

float CPythonPathFinding::GetPreviewDestWorldY() const
{
	return m_fPreviewDestY;
}

void CPythonPathFinding::ClearPreview()
{
	m_bPreviewActive = false;
	m_kPreviewPath.clear();
	m_iPreviewMeterX = -1;
	m_iPreviewMeterY = -1;
	m_fPreviewDestX = 0.0f;
	m_fPreviewDestY = 0.0f;
	m_bPreviewPending = false;
	m_iPendingMeterX = -1;
	m_iPendingMeterY = -1;
}

void CPythonPathFinding::SetPreviewStraightLine(float fStartX, float fStartY, float fDestX, float fDestY)
{
	m_kPreviewPath.clear();
	TPixelPosition a;
	a.x = fStartX;
	a.y = fStartY;
	a.z = 0.0f;
	TPixelPosition b;
	b.x = fDestX;
	b.y = fDestY;
	b.z = 0.0f;
	m_kPreviewPath.push_back(a);
	m_kPreviewPath.push_back(b);
	m_fPreviewDestX = fDestX;
	m_fPreviewDestY = fDestY;
	m_bPreviewActive = true;
}

void CPythonPathFinding::ProcessPendingPreview()
{
	if (!m_bPreviewPending)
		return;

	const DWORD dwNow = ELTimer_GetMSec();
	if (dwNow - m_dwLastPreviewTime < (DWORD)PREVIEW_COOLDOWN_MS)
		return;

	const int iDestMeterX = m_iPendingMeterX;
	const int iDestMeterY = m_iPendingMeterY;
	m_bPreviewPending = false;

	CInstanceBase* pkInst = CPythonCharacterManager::Instance().GetMainInstancePtr();
	if (!pkInst || !CPythonBackground::Instance().IsMapReady())
		return;

	TPixelPosition kPos;
	pkInst->NEW_GetPixelPosition(&kPos);

	const float fDestX = (float)iDestMeterX * 100.0f;
	const float fDestY = (float)iDestMeterY * 100.0f;

	TPath kPath;
	if (BuildPath(kPos.x, kPos.y, fDestX, fDestY, kPath, true) && !kPath.empty())
	{
		m_kPreviewPath.swap(kPath);
		m_fPreviewDestX = fDestX;
		m_fPreviewDestY = fDestY;
		m_iPreviewMeterX = iDestMeterX;
		m_iPreviewMeterY = iDestMeterY;
		m_bPreviewActive = true;
	}

	m_dwLastPreviewTime = dwNow;
}

bool CPythonPathFinding::PreviewTo(int iDestMeterX, int iDestMeterY)
{
	if (iDestMeterX <= 0 || iDestMeterY <= 0)
	{
		ClearPreview();
		return false;
	}

	// Quantize so rapid mouse moves don't spam A*
	iDestMeterX = (iDestMeterX / PREVIEW_QUANTIZE_M) * PREVIEW_QUANTIZE_M;
	iDestMeterY = (iDestMeterY / PREVIEW_QUANTIZE_M) * PREVIEW_QUANTIZE_M;
	if (iDestMeterX <= 0)
		iDestMeterX = PREVIEW_QUANTIZE_M;
	if (iDestMeterY <= 0)
		iDestMeterY = PREVIEW_QUANTIZE_M;

	if (m_bPreviewActive &&
		m_iPreviewMeterX == iDestMeterX &&
		m_iPreviewMeterY == iDestMeterY &&
		!m_bPreviewPending)
		return true;

	CInstanceBase* pkInst = CPythonCharacterManager::Instance().GetMainInstancePtr();
	if (!pkInst || !CPythonBackground::Instance().IsMapReady())
	{
		ClearPreview();
		return false;
	}

	TPixelPosition kPos;
	pkInst->NEW_GetPixelPosition(&kPos);

	const float fDestX = (float)iDestMeterX * 100.0f;
	const float fDestY = (float)iDestMeterY * 100.0f;

	// Instant cheap line — never block the frame on A*
	SetPreviewStraightLine(kPos.x, kPos.y, fDestX, fDestY);
	m_iPreviewMeterX = iDestMeterX;
	m_iPreviewMeterY = iDestMeterY;

	m_iPendingMeterX = iDestMeterX;
	m_iPendingMeterY = iDestMeterY;
	m_bPreviewPending = true;

	// A* runs later in Update() — never block the mouse frame
	return true;
}

void CPythonPathFinding::Update()
{
	ProcessPendingPreview();

	if (!m_bActive)
		return;

	CInstanceBase* pkInst = CPythonCharacterManager::Instance().GetMainInstancePtr();
	if (!pkInst)
	{
		Cancel();
		return;
	}

	if (pkInst->IsDead())
	{
		Cancel();
		return;
	}

	TPixelPosition kPos;
	pkInst->NEW_GetPixelPosition(&kPos);

	float fDxDest = kPos.x - m_fDestX;
	float fDyDest = kPos.y - m_fDestY;
	if (sqrtf(fDxDest * fDxDest + fDyDest * fDyDest) <= (float)WAYPOINT_REACH)
	{
		OnArrived();
		return;
	}

	if (m_uPathIndex >= m_kPath.size())
	{
		OnArrived();
		return;
	}

	TrimPassedPathEffects(kPos);

	// Skip waypoints that sit on bridge railings (obj collision) — keep walking the deck center
	while (m_uPathIndex < m_kPath.size() &&
		IsBridgeDeckAt(m_kPath[m_uPathIndex].x, m_kPath[m_uPathIndex].y) &&
		ProbeObjectBlocked(m_kPath[m_uPathIndex].x, m_kPath[m_uPathIndex].y))
	{
		++m_uPathIndex;
	}
	if (m_uPathIndex >= m_kPath.size())
	{
		OnArrived();
		return;
	}

	// Periodic debug when standing on / approaching water ATTR (bridge zone)
	{
		BYTE byAttr = 0;
		CPythonBackground::Instance().GetAttr(kPos.x, kPos.y, &byAttr);
		const bool bNearWater = (byAttr & CTerrainImpl::ATTRIBUTE_WATER) != 0;
		bool bAheadWater = false;
		if (m_uPathIndex < m_kPath.size())
		{
			BYTE byA2 = 0;
			CPythonBackground::Instance().GetAttr(m_kPath[m_uPathIndex].x, m_kPath[m_uPathIndex].y, &byA2);
			bAheadWater = (byA2 & CTerrainImpl::ATTRIBUTE_WATER) != 0;
		}

		DWORD dwNow = ELTimer_GetMSec();
		if ((bNearWater || bAheadWater) && dwNow - m_dwLastBridgeDebugTime > 1500)
		{
			m_dwLastBridgeDebugTime = dwNow;
			DebugCellAt(kPos.x, kPos.y, "bridgeZone@player");
			if (m_uPathIndex < m_kPath.size())
				DebugCellAt(m_kPath[m_uPathIndex].x, m_kPath[m_uPathIndex].y, "bridgeZone@wp");
		}
	}

	// Soft avoid only — never full A* mid-run (that caused freezes)
	if (AnticipateObstacleAndReroute(kPos))
		return;

	float fDx = kPos.x - m_kPath[m_uPathIndex].x;
	float fDy = kPos.y - m_kPath[m_uPathIndex].y;
	float fDist = sqrtf(fDx * fDx + fDy * fDy);

	if (fDist <= (float)WAYPOINT_REACH)
	{
		++m_uPathIndex;
		m_dwLastProgressTime = ELTimer_GetMSec();
		m_fLastX = kPos.x;
		m_fLastY = kPos.y;
		m_fLastWpDist = 1.0e9f;

		if (m_uPathIndex >= m_kPath.size())
		{
			OnArrived();
			return;
		}

		MoveToCurrentWayPoint();
		return;
	}

	DWORD dwNow = ELTimer_GetMSec();
	const bool bObjJam = IsObjectJamAt(kPos);

	if (bObjJam)
	{
		float fMoved = sqrtf((kPos.x - m_fLastX) * (kPos.x - m_fLastX) + (kPos.y - m_fLastY) * (kPos.y - m_fLastY));
		const bool bCleared = !ProbeObjectBlocked(kPos.x, kPos.y) && fMoved >= 80.0f;
		if (bCleared)
		{
			m_fLastWpDist = fDist;
			m_fLastX = kPos.x;
			m_fLastY = kPos.y;
			m_dwLastProgressTime = dwNow;
		}
		else if (dwNow - m_dwLastProgressTime >= 500)
		{
			// Instant soft skip — never stop / never A*
			SoftUnstuckKeepMoving(kPos);
			return;
		}
	}
	else if (fDist < m_fLastWpDist - (float)STUCK_WP_PROGRESS)
	{
		m_fLastWpDist = fDist;
		m_fLastX = kPos.x;
		m_fLastY = kPos.y;
		m_dwLastProgressTime = dwNow;
	}
	else if (dwNow - m_dwLastProgressTime >= 900)
	{
		SoftUnstuckKeepMoving(kPos);
		return;
	}

	// Always keep walking — never idle / freeze
	if (!pkInst->IsWalking())
		MoveToCurrentWayPoint();
}

#endif // ENABLE_PATH_FINDING

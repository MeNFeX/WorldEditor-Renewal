#pragma once

#ifdef ENABLE_PATH_FINDING

#include <vector>
#include <set>
#include <map>
#include <queue>
#include "../gamelib/MapType.h"

class CInstanceBase;

class CPythonPathFinding : public CSingleton<CPythonPathFinding>
{
public:
	CPythonPathFinding();
	virtual ~CPythonPathFinding();

	void Destroy();
	void Update();

	// Atlas coords in meters (same as GetAtlasInfo / /goto)
	bool FindAndGo(int iDestMeterX, int iDestMeterY);
	void Cancel();
	bool IsActive() const;

	// Manual WASD / click / attack / skill → stop route
	void InterruptByUserInput();

	// CTRL+hover preview on atlas (no movement)
	bool PreviewTo(int iDestMeterX, int iDestMeterY);
	void ClearPreview();
	bool IsPreviewActive() const;

	// For Atlas GPS line rendering (world pixel coords)
	size_t GetPathPointCount() const;
	bool GetPathPoint(size_t uIndex, float * pfX, float * pfY) const;
	size_t GetPathIndex() const;
	float GetDestWorldX() const;
	float GetDestWorldY() const;

	size_t GetPreviewPathPointCount() const;
	bool GetPreviewPathPoint(size_t uIndex, float * pfX, float * pfY) const;
	float GetPreviewDestWorldX() const;
	float GetPreviewDestWorldY() const;

private:
	enum
	{
		// Match attr.atr cell size (HALF_CELLSCALE = 100)
		CELL_SIZE = 100,
		MAX_EXPAND = 250000,
		WAYPOINT_REACH = 160,
		STUCK_MS = 2200,
		OBJ_STUCK_MS = 1400,
		UNSTUCK_COOLDOWN_MS = 2000,
		STUCK_MOVE_MIN = 25,
		STUCK_WP_PROGRESS = 20,
		NEAREST_SEARCH = 24,
		GOAL_RADIUS = 6,
		PATH_WAYPOINT_ID = 900001,

		PATH_FX_DEST_ID = 910000,
		PATH_FX_TRAIL_BASE = 910001,
		PATH_FX_TRAIL_MAX = 220,
		PATH_FX_STEP = 140,

		// Preview must stay cheap — full A* every mouse move freezes the client
		MAX_EXPAND_PREVIEW = 12000,
		PREVIEW_COOLDOWN_MS = 150,
		PREVIEW_QUANTIZE_M = 8,

		// Agent clearance (cells): 0 = don't inflate corridor; solids already padded in walk-grid
		AGENT_CELL_FOOT = 0,
		AGENT_CELL_MOUNT = 0,
	};

	struct SNode
	{
		int x;
		int y;
		int g;
		int f;
		int parentX;
		int parentY;

		SNode() : x(0), y(0), g(0), f(0), parentX(0), parentY(0) {}
		SNode(int _x, int _y, int _g, int _f, int _px, int _py)
			: x(_x), y(_y), g(_g), f(_f), parentX(_px), parentY(_py) {}
	};

	struct SNodeCompare
	{
		bool operator()(const SNode& a, const SNode& b) const
		{
			if (a.f != b.f)
				return a.f > b.f;
			if (a.g != b.g)
				return a.g < b.g;
			if (a.x != b.x)
				return a.x < b.x;
			return a.y < b.y;
		}
	};

	typedef std::pair<int, int> TCellKey;
	typedef std::vector<TPixelPosition> TPath;

	int WorldToCell(float f) const;
	float CellToWorld(int c) const;
	int Heuristic(int ax, int ay, int bx, int by) const;

	bool EnsureWalkGrid(bool bStampObjects);
	bool IsGridWalkable(int cx, int cy) const;
	bool IsWalkableCell(int cx, int cy) const;
	void MarkTempBlockedDisk(int cx, int cy, int iRadius);

	float GetAgentClearancePixels() const;
	int GetAgentCellRadius() const;
	void RefreshAgentRadius();
	bool IsActorPathObstacle(CInstanceBase* pkInst, CInstanceBase* pkMain) const;
	void StampActorObstacles(float fAroundX, float fAroundY, float fRange);
	void UnblockTempAround(int cx, int cy, int iRadius);

	bool FindNearestWalkable(int& cx, int& cy) const;
	bool BuildPathOnce(float fStartX, float fStartY, float fDestX, float fDestY, TPath& outPath, int iStartX, int iStartY, int iMaxExpand, bool bPreview);
	bool BuildPathFromParents(int sx, int sy, int gx, int gy, const std::map<TCellKey, TCellKey>& parents, TPath& outPath);
	bool BuildPath(float fStartX, float fStartY, float fDestX, float fDestY, TPath& outPath, bool bPreview);
	void SetPreviewStraightLine(float fStartX, float fStartY, float fDestX, float fDestY);
	void ProcessPendingPreview();
	void SmoothPath(TPath& path);
	void PullPathToDeckCenter(TPath& path);
	bool HasLineOfSight(const TPixelPosition& a, const TPixelPosition& b) const;
	bool ProbeObjectBlocked(float fX, float fY) const;
	bool ProbeObjectBlockedRadius(float fX, float fY, float fRadius) const;
	bool IsBridgeDeckAt(float fX, float fY) const;
	int CountWalkableNeighbors(int cx, int cy) const;
	bool IsGoalCell(int cx, int cy, int ex, int ey) const;
	void DebugCellAt(float fX, float fY, const char* c_szTag);
	void DebugStraightCorridor(float fStartX, float fStartY, float fDestX, float fDestY);
	int ReopenUnderpassAlongLine(float fStartX, float fStartY, float fDestX, float fDestY);

	void ClearWayPointMark();
	void SetWayPointMark(float fX, float fY);
	void MoveToCurrentWayPoint();
	void OnArrived();
	void TryUnstuckAndRecalc();
	bool AdvancePastBlockedWaypoints();
	bool SoftUnstuckKeepMoving(const TPixelPosition& kPos);
	bool AnticipateObstacleAndReroute(const TPixelPosition& kPos);
	void MarkNearbyObjectBlocks(float fX, float fY);
	bool IsObjectJamAt(const TPixelPosition& kPos) const;
	bool FindEscapeWorldPos(float fX, float fY, float& outX, float& outY) const;
	void ForceStopMovement();
	bool RebuildPathAvoidingObjects(float fStartX, float fStartY, TPath& outPath);

	void ClearPathEffects();
	void SpawnPathEffects();
	void TrimPassedPathEffects(const TPixelPosition& kPos);
	void SpawnGroundEffect(DWORD dwID, float fX, float fY, const char* c_szEffect);

private:
	bool m_bActive;
	TPath m_kPath;
	size_t m_uPathIndex;
	float m_fDestX;
	float m_fDestY;
	float m_fLastX;
	float m_fLastY;
	float m_fLastWpDist;
	DWORD m_dwLastProgressTime;
	int m_iRecalcCount;
	std::set<TCellKey> m_kTempBlocked;

	std::vector<DWORD> m_kTrailEffectIDs;
	std::vector<TPixelPosition> m_kTrailPositions;

	std::vector<BYTE> m_kWalkGrid;
	int m_iGridW;
	int m_iGridH;
	std::string m_strGridMapName;
	bool m_bGridHasObjects;
	float m_fFinalDestX;
	float m_fFinalDestY;
	bool m_bHasFinalDest;
	float m_fLastPartialDist;
	DWORD m_dwLastBridgeDebugTime;
	DWORD m_dwLastAnticipateTime;
	int m_iAnticipateCount;
	int m_iAgentCellRadius;
	DWORD m_dwLastUnstuckTime;

	TPath m_kPreviewPath;
	float m_fPreviewDestX;
	float m_fPreviewDestY;
	bool m_bPreviewActive;
	int m_iPreviewMeterX;
	int m_iPreviewMeterY;
	DWORD m_dwLastPreviewTime;
	bool m_bPreviewPending;
	int m_iPendingMeterX;
	int m_iPendingMeterY;
};

#endif // ENABLE_PATH_FINDING

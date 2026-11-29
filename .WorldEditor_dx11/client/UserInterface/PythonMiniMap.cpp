#include "StdAfx.h"
#include "../eterLib/StateManager.h"
#include "../eterLib/ShaderManager.h"
#include "../eterLib/GrpSubImage.h"
#include "../eterlib/Camera.h"
#include "../EterPack/EterPackManager.h"
#include "PythonMiniMap.h"
#include "PythonBackground.h"
#include "PythonCharacterManager.h"
#include "PythonGuild.h"
#include "Locale_inc.h"

#include "AbstractPlayer.h"

#include "../eterPythonLib/PythonWindowManager.h"

#ifdef ENABLE_PATH_FINDING
#include "PythonPathFinding.h"
#include "../eterPythonLib/PythonGraphic.h"
#endif

#if defined(__BL_BATTLE_ROYALE__)
#include "PythonBattleRoyaleManager.h"
#endif

#ifdef __AUTO_HUNT__
#include "PythonPlayer.h"
#endif

#include <time.h>
#include <set>
#include <vector>

static void MiniMapSetMarkColor(CGraphicImageInstance& rkMark, DWORD dwColor)
{
	Color c(dwColor);
	rkMark.SetDiffuseColor(c.r, c.g, c.b, 1.0f);
	STATEMANAGER.SetParticleColor(dwColor);
}

// One/few draws for many same-color marks (avoids 1-draw-per-metin on minimap).
template <typename TMarkVec>
static void MiniMapRenderMarkBatch(CGraphicImageInstance& rkMark, const TMarkVec& rkPositions)
{
	if (rkPositions.empty())
		return;

	static std::vector<float> s_xy;
	s_xy.resize(rkPositions.size() * 2);
	for (size_t i = 0; i < rkPositions.size(); ++i)
	{
		s_xy[i * 2 + 0] = rkPositions[i].m_fX;
		s_xy[i * 2 + 1] = rkPositions[i].m_fY;
	}
	rkMark.RenderBatchPositions(s_xy.data(), rkPositions.size());
}

static bool __IsAtlasOreVnum(DWORD dwVnum)
{
	switch (dwVnum)
	{
		case 20047:
		case 20048:
		case 20049:
		case 20050:
		case 20051:
		case 20052:
		case 20053:
		case 20054:
		case 20055:
		case 20056:
		case 20057:
		case 20058:
		case 20059:
		case 30301:
		case 30302:
		case 30303:
		case 30304:
		case 30305:
		case 30306:
			return true;
	}
	return false;
}

#ifdef USE_MARK_ATLAS_BINARY
#include <boost/algorithm/string/replace.hpp>
#include "PythonNonPlayer.h"
#ifdef ENABLE_IKASHOP_ENTITIES
#include "PythonIkarusShop.h"
#endif
#endif

#if defined(__BL_MINIMAP_SMOOTH_ZOOM__)
constexpr DWORD g_dwMinimapSmoothZoomMSec = 500; // Upper = Slower

static float __EaseOutQuad(float t)
{
	return 1 - (1 - t) * (1 - t);
}

void CPythonMiniMap::__StartZoomProcess()
{
	m_dwZoomBeginTime = CTimer::Instance().GetCurrentMillisecond();
	m_dwZoomEndTime = m_dwZoomBeginTime + g_dwMinimapSmoothZoomMSec;
}

bool CPythonMiniMap::__IsZoomProcess() const
{
	return m_fTargetZoom != m_fScale;
}
#endif

void CPythonMiniMap::AddObserver(DWORD dwVID, float fSrcX, float fSrcY)
{
	std::map<DWORD, SObserver>::iterator f=m_kMap_dwVID_kObserver.find(dwVID);
	if (m_kMap_dwVID_kObserver.end()==f)
	{
		SObserver kObserver;
		kObserver.dwSrcTime=ELTimer_GetMSec();
		kObserver.dwDstTime=kObserver.dwSrcTime+1000;
		kObserver.fSrcX=fSrcX;
		kObserver.fSrcY=fSrcY;
		kObserver.fDstX=fSrcX;
		kObserver.fDstY=fSrcY;
		kObserver.fCurX=fSrcX;
		kObserver.fCurY=fSrcY;
		m_kMap_dwVID_kObserver.insert(std::map<DWORD, SObserver>::value_type(dwVID, kObserver));
	}
	else
	{
		SObserver& rkObserver=f->second;
		rkObserver.dwSrcTime=ELTimer_GetMSec();
		rkObserver.dwDstTime=rkObserver.dwSrcTime+1000;
		rkObserver.fSrcX=fSrcX;
		rkObserver.fSrcY=fSrcY;
		rkObserver.fDstX=fSrcX;
		rkObserver.fDstY=fSrcY;
		rkObserver.fCurX=fSrcX;
		rkObserver.fCurY=fSrcY;
	}
}

void CPythonMiniMap::MoveObserver(DWORD dwVID, float fDstX, float fDstY)
{
	std::map<DWORD, SObserver>::iterator f=m_kMap_dwVID_kObserver.find(dwVID);
	if (m_kMap_dwVID_kObserver.end()==f)
		return;

	SObserver& rkObserver=f->second;
	rkObserver.dwSrcTime=ELTimer_GetMSec();
	rkObserver.dwDstTime=rkObserver.dwSrcTime+1000;
	rkObserver.fSrcX=rkObserver.fCurX;
	rkObserver.fSrcY=rkObserver.fCurY;
	rkObserver.fDstX=fDstX;
	rkObserver.fDstY=fDstY;
}

void CPythonMiniMap::RemoveObserver(DWORD dwVID)
{
	m_kMap_dwVID_kObserver.erase(dwVID);
}

void CPythonMiniMap::SetCenterPosition(float fCenterX, float fCenterY)
{
	m_fCenterX = fCenterX;
	m_fCenterY = fCenterY;

	CMapOutdoor& rkMap = CPythonBackground::Instance().GetMapOutdoorRef();
	for (BYTE byTerrainNum = 0; byTerrainNum < AROUND_AREA_NUM; ++byTerrainNum)
	{
		m_lpMiniMapTexture[byTerrainNum] = NULL;
		CTerrain * pTerrain;

		if (rkMap.GetTerrainPointer(byTerrainNum, &pTerrain))
		{
			m_lpMiniMapTexture[byTerrainNum] = pTerrain->GetMiniMapTexture(4);
			continue;
		}

		switch (byTerrainNum)
		{
			case 1:
			case 3:
			case 5:
			case 7:
				if (rkMap.GetTerrainPointer(4, &pTerrain))
					m_lpMiniMapTexture[byTerrainNum] = pTerrain->GetMiniMapTexture(byTerrainNum);
				break;

			case 0:
				if (rkMap.GetTerrainPointer(1, &pTerrain))
					m_lpMiniMapTexture[byTerrainNum] = pTerrain->GetMiniMapTexture(3);
				else if (rkMap.GetTerrainPointer(3, &pTerrain))
					m_lpMiniMapTexture[byTerrainNum] = pTerrain->GetMiniMapTexture(1);
				else if (rkMap.GetTerrainPointer(4, &pTerrain))
					m_lpMiniMapTexture[byTerrainNum] = pTerrain->GetMiniMapTexture(0);
				break;

			case 2:
				if (rkMap.GetTerrainPointer(1, &pTerrain))
					m_lpMiniMapTexture[byTerrainNum] = pTerrain->GetMiniMapTexture(5);
				else if (rkMap.GetTerrainPointer(5, &pTerrain))
					m_lpMiniMapTexture[byTerrainNum] = pTerrain->GetMiniMapTexture(1);
				else if (rkMap.GetTerrainPointer(4, &pTerrain))
					m_lpMiniMapTexture[byTerrainNum] = pTerrain->GetMiniMapTexture(2);
				break;

			case 6:
				if (rkMap.GetTerrainPointer(7, &pTerrain))
					m_lpMiniMapTexture[byTerrainNum] = pTerrain->GetMiniMapTexture(3);
				else if (rkMap.GetTerrainPointer(3, &pTerrain))
					m_lpMiniMapTexture[byTerrainNum] = pTerrain->GetMiniMapTexture(7);
				else if (rkMap.GetTerrainPointer(4, &pTerrain))
					m_lpMiniMapTexture[byTerrainNum] = pTerrain->GetMiniMapTexture(6);
				break;

			case 8:
				if (rkMap.GetTerrainPointer(7, &pTerrain))
					m_lpMiniMapTexture[byTerrainNum] = pTerrain->GetMiniMapTexture(5);
				else if (rkMap.GetTerrainPointer(5, &pTerrain))
					m_lpMiniMapTexture[byTerrainNum] = pTerrain->GetMiniMapTexture(7);
				else if (rkMap.GetTerrainPointer(4, &pTerrain))
					m_lpMiniMapTexture[byTerrainNum] = pTerrain->GetMiniMapTexture(8);
				break;
		}
	}

	const TOutdoorMapCoordinate & rOutdoorMapCoord = rkMap.GetCurCoordinate();

	m_fCenterCellX = (m_fCenterX - (float)(rOutdoorMapCoord.m_sTerrainCoordX * CTerrainImpl::TERRAIN_XSIZE)) / (float)(CTerrainImpl::CELLSCALE);
	m_fCenterCellY = (m_fCenterY - (float)(rOutdoorMapCoord.m_sTerrainCoordY * CTerrainImpl::TERRAIN_YSIZE)) / (float)(CTerrainImpl::CELLSCALE);

	__SetPosition();
}

void CPythonMiniMap::Update(float fCenterX, float fCenterY)
{
	// Hidden minimap + atlas: skip entity mark scan (Python still calls Update each frame).
	if (!m_bShow && !m_bShowAtlas)
		return;

	CPythonBackground& rkBG=CPythonBackground::Instance();
	if (!rkBG.IsMapOutdoor())
		return;

#if defined(__BL_MINIMAP_SMOOTH_ZOOM__)
	if (__IsZoomProcess())
	{
		const long lCurMSec = CTimer::Instance().GetCurrentMillisecond();
		
		if (lCurMSec <= m_dwZoomEndTime)
		{
			const float fRatio = static_cast<float>(lCurMSec - m_dwZoomBeginTime) / g_dwMinimapSmoothZoomMSec;
			SetScale(GetLinearInterpolation(m_fScale, m_fTargetZoom, __EaseOutQuad(fRatio)));
		}
		else
		{
			SetScale(m_fTargetZoom);
		}
	}
#endif

	// Update minimap center position
	if (m_fCenterX != fCenterX || m_fCenterY != fCenterY )
		SetCenterPosition(fCenterX, fCenterY);

	// ĳ���� ����Ʈ ����
	m_OtherPCPositionVector.clear();
	m_PartyPCPositionVector.clear();
	m_NPCPositionVector.clear();
	#ifdef ENABLE_STONEMINIMAP
	m_MetinPositionVector.clear();
#endif
#if defined(NAMECOLOR_BOSS_CLIENT) || defined(ENABLE_DUNGEON_BOSS_ICON_IN_MAP)
	m_BossPositionVector.clear();
#endif
#ifdef ENABLE_DUNGEON_BOSS_ICON_IN_MAP
	m_DungeonPositionVector.clear();
#endif
	m_MonsterPositionVector.clear();
	m_WarpPositionVector.clear();

	float fooCellScale = 1.0f / ((float) CTerrainImpl::CELLSCALE);

	CPythonCharacterManager& rkChrMgr=CPythonCharacterManager::Instance();

	CInstanceBase* pkInstMain=rkChrMgr.GetMainInstancePtr();
	if (!pkInstMain)
		return;

#if defined(MOB_CROWD_ANI_THRESHOLD)
	const unsigned aliveCount = rkChrMgr.GetAliveEntityCount();
	const bool bCrowdMiniMap = (aliveCount >= (unsigned)MOB_CROWD_ANI_THRESHOLD);
	static const size_t kMaxCrowdMonsterMarks = 64;
	static const size_t kMaxCrowdPCMarks = 64;
#else
	const bool bCrowdMiniMap = false;
	static const size_t kMaxCrowdMonsterMarks = 64;
	static const size_t kMaxCrowdPCMarks = 64;
#endif

	CPythonCharacterManager::CharacterIterator i;
	for(i = rkChrMgr.CharacterInstanceBegin(); i!=rkChrMgr.CharacterInstanceEnd(); ++i)
	{
		CInstanceBase* pkInstEach=*i;

		// Crowd minimap: stop scanning enemies once mark budget is full.
		if (bCrowdMiniMap
			&& m_MonsterPositionVector.size() >= kMaxCrowdMonsterMarks
			&& pkInstEach->IsEnemy()
#ifdef ENABLE_DUNGEON_BOSS_ICON_IN_MAP
			&& !IsBoss(pkInstEach->GetRace())
#elif defined(NAMECOLOR_BOSS_CLIENT)
			&& !pkInstEach->IsBoss()
#endif
			)
			continue;
#ifdef ENABLE_STONEMINIMAP
		// Crowd: 2000 stones overlap into one blob on a 128px minimap — cap marks.
		if (bCrowdMiniMap && m_MetinPositionVector.size() >= kMaxCrowdMonsterMarks * 2 && pkInstEach->IsStone())
			continue;
#endif

		TPixelPosition kInstancePosition;
		pkInstEach->NEW_GetPixelPosition(&kInstancePosition);
		float fDistanceFromCenterX = (kInstancePosition.x - m_fCenterX) * fooCellScale * m_fScale;
		float fDistanceFromCenterY = (kInstancePosition.y - m_fCenterY) * fooCellScale * m_fScale;
		if (fabs(fDistanceFromCenterX) >= m_fMiniMapRadius || fabs(fDistanceFromCenterY) >= m_fMiniMapRadius)
			continue;

		float fDistanceFromCenter = sqrtf(fDistanceFromCenterX * fDistanceFromCenterX + fDistanceFromCenterY * fDistanceFromCenterY );
		if ( fDistanceFromCenter >= m_fMiniMapRadius )
			continue;

		TMarkPosition aMarkPosition;

		if (pkInstEach->IsPC() && !pkInstEach->IsInvisibility())
		{
			if (pkInstEach == CPythonCharacterManager::Instance().GetMainInstancePtr())
				continue;

			// Crowd of fake bots: yellow blob — cap other-PC marks (same idea as monsters).
			if (bCrowdMiniMap
				&& (m_OtherPCPositionVector.size() + m_PartyPCPositionVector.size()) >= kMaxCrowdPCMarks)
				continue;

			aMarkPosition.m_fX = ( m_fWidth - (float)m_WhiteMark.GetWidth() ) / 2.0f + fDistanceFromCenterX + m_fScreenX;
			aMarkPosition.m_fY = ( m_fHeight - (float)m_WhiteMark.GetHeight() ) / 2.0f + fDistanceFromCenterY + m_fScreenY;
			aMarkPosition.m_eNameColor=pkInstEach->GetNameColorIndex();
			if (aMarkPosition.m_eNameColor==CInstanceBase::NAMECOLOR_PARTY)
				m_PartyPCPositionVector.push_back(aMarkPosition);
			else
				m_OtherPCPositionVector.push_back(aMarkPosition);
		}
#ifdef ENABLE_STONEMINIMAP
		else if (pkInstEach->IsStone())
		{
			aMarkPosition.m_fX = (m_fWidth - (float)m_WhiteMark.GetWidth()) / 2.0f + fDistanceFromCenterX + m_fScreenX;
			aMarkPosition.m_fY = (m_fHeight - (float)m_WhiteMark.GetHeight()) / 2.0f + fDistanceFromCenterY + m_fScreenY;

			m_MetinPositionVector.push_back(aMarkPosition);
		}
#endif
		else if (pkInstEach->IsNPC())
		{
#ifdef ENABLE_GRAPHIC_ON_OFF
			if (!pkInstEach->GetRenderStatus())
				continue;
#endif
#ifdef ENABLE_DUNGEON_BOSS_ICON_IN_MAP
			if (GetDungeonNPC(pkInstEach->GetRace()))
			{
				aMarkPosition.m_fX = (m_fWidth - (float)m_DungeonMark.GetWidth()) / 2.0f + fDistanceFromCenterX + m_fScreenX;
				aMarkPosition.m_fY = (m_fHeight - (float)m_DungeonMark.GetHeight()) / 2.0f + fDistanceFromCenterY + m_fScreenY;
				m_DungeonPositionVector.push_back(aMarkPosition);
			}
			else
#endif
			{
				aMarkPosition.m_fX = ( m_fWidth - (float)m_WhiteMark.GetWidth() ) / 2.0f + fDistanceFromCenterX + m_fScreenX;
				aMarkPosition.m_fY = ( m_fHeight - (float)m_WhiteMark.GetHeight() ) / 2.0f + fDistanceFromCenterY + m_fScreenY;

				m_NPCPositionVector.push_back(aMarkPosition);
			}
		}
#ifdef ENABLE_DUNGEON_BOSS_ICON_IN_MAP
		else if (pkInstEach->IsEnemy() && IsBoss(pkInstEach->GetRace()))
		{
			aMarkPosition.m_fX = (m_fWidth - (float)m_BossMark.GetWidth()) / 2.0f + fDistanceFromCenterX + m_fScreenX;
			aMarkPosition.m_fY = (m_fHeight - (float)m_BossMark.GetHeight()) / 2.0f + fDistanceFromCenterY + m_fScreenY;
			m_BossPositionVector.push_back(aMarkPosition);
		}
		else if (pkInstEach->IsEnemy())
#else
#ifdef NAMECOLOR_BOSS_CLIENT
		else if (pkInstEach->IsEnemy() && !pkInstEach->IsBoss())
#else
		else if (pkInstEach->IsEnemy())
#endif
#endif
		{
			// Crowd: dense red blob — cap marks (500× push + draw was waste under UI ms).
			if (bCrowdMiniMap && m_MonsterPositionVector.size() >= kMaxCrowdMonsterMarks)
				continue;

			aMarkPosition.m_fX = ( m_fWidth - (float)m_WhiteMark.GetWidth() ) / 2.0f + fDistanceFromCenterX + m_fScreenX;
			aMarkPosition.m_fY = ( m_fHeight - (float)m_WhiteMark.GetHeight() ) / 2.0f + fDistanceFromCenterY + m_fScreenY;

			m_MonsterPositionVector.push_back(aMarkPosition);
		}
#if defined(NAMECOLOR_BOSS_CLIENT) && !defined(ENABLE_DUNGEON_BOSS_ICON_IN_MAP)
		else if (pkInstEach->IsBoss())
        {
            aMarkPosition.m_fX = ( m_fWidth - (float)m_WhiteMark.GetWidth() ) / 2.0f + fDistanceFromCenterX + m_fScreenX;
            aMarkPosition.m_fY = ( m_fHeight - (float)m_WhiteMark.GetHeight() ) / 2.0f + fDistanceFromCenterY + m_fScreenY;

            m_BossPositionVector.push_back(aMarkPosition);
        }
#endif
		else if (pkInstEach->IsWarp())
		{
			aMarkPosition.m_fX = ( m_fWidth - (float)m_WhiteMark.GetWidth() ) / 2.0f + fDistanceFromCenterX + m_fScreenX;
			aMarkPosition.m_fY = ( m_fHeight - (float)m_WhiteMark.GetHeight() ) / 2.0f + fDistanceFromCenterY + m_fScreenY;

			m_WarpPositionVector.push_back(aMarkPosition);
		}
	}

#ifdef ENABLE_IKASHOP_ENTITIES
	// Offline shops are not CharacterManager instances — paint them as NPC marks.
	{
		static std::vector<std::pair<float, float>> s_shopMiniMapPos;
		CPythonIkarusShop::Instance().CollectMiniMapPositions(s_shopMiniMapPos, 128);
		for (const auto& shopPos : s_shopMiniMapPos)
		{
			const float fDistanceFromCenterX = (shopPos.first - m_fCenterX) * fooCellScale * m_fScale;
			const float fDistanceFromCenterY = (shopPos.second - m_fCenterY) * fooCellScale * m_fScale;
			if (fabs(fDistanceFromCenterX) >= m_fMiniMapRadius || fabs(fDistanceFromCenterY) >= m_fMiniMapRadius)
				continue;

			const float fDistanceFromCenter = sqrtf(fDistanceFromCenterX * fDistanceFromCenterX + fDistanceFromCenterY * fDistanceFromCenterY);
			if (fDistanceFromCenter >= m_fMiniMapRadius)
				continue;

			TMarkPosition aMarkPosition;
			aMarkPosition.m_fX = (m_fWidth - (float)m_WhiteMark.GetWidth()) / 2.0f + fDistanceFromCenterX + m_fScreenX;
			aMarkPosition.m_fY = (m_fHeight - (float)m_WhiteMark.GetHeight()) / 2.0f + fDistanceFromCenterY + m_fScreenY;
			aMarkPosition.m_eNameColor = CInstanceBase::NAMECOLOR_NPC;
			m_NPCPositionVector.push_back(aMarkPosition);
		}
	}
#endif

	{
		DWORD dwCurTime=ELTimer_GetMSec();

		std::map<DWORD, SObserver>::iterator i;
		for (i=m_kMap_dwVID_kObserver.begin(); i!=m_kMap_dwVID_kObserver.end(); ++i)
		{
			SObserver& rkObserver=i->second;

			float fPos=float(dwCurTime-rkObserver.dwSrcTime)/float(rkObserver.dwDstTime-rkObserver.dwSrcTime);
			if (fPos<0.0f) fPos=0.0f;
			else if (fPos>1.0f) fPos=1.0f;

			rkObserver.fCurX=(rkObserver.fDstX-rkObserver.fSrcX)*fPos+rkObserver.fSrcX;
			rkObserver.fCurY=(rkObserver.fDstY-rkObserver.fSrcY)*fPos+rkObserver.fSrcY;

			TPixelPosition kInstancePosition;
			kInstancePosition.x=rkObserver.fCurX;
			kInstancePosition.y=rkObserver.fCurY;
			kInstancePosition.z=0.0f;

			float fDistanceFromCenterX = (kInstancePosition.x - m_fCenterX) * fooCellScale * m_fScale;
			float fDistanceFromCenterY = (kInstancePosition.y - m_fCenterY) * fooCellScale * m_fScale;
			if (fabs(fDistanceFromCenterX) >= m_fMiniMapRadius || fabs(fDistanceFromCenterY) >= m_fMiniMapRadius)
				continue;

			float fDistanceFromCenter = sqrtf(fDistanceFromCenterX * fDistanceFromCenterX + fDistanceFromCenterY * fDistanceFromCenterY );
			if ( fDistanceFromCenter >= m_fMiniMapRadius )
				continue;

			TMarkPosition aMarkPosition;
			aMarkPosition.m_fX = ( m_fWidth - (float)m_WhiteMark.GetWidth() ) / 2.0f + fDistanceFromCenterX + m_fScreenX;
			aMarkPosition.m_fY = ( m_fHeight - (float)m_WhiteMark.GetHeight() ) / 2.0f + fDistanceFromCenterY + m_fScreenY;
			aMarkPosition.m_eNameColor=CInstanceBase::NAMECOLOR_PARTY;
			m_PartyPCPositionVector.push_back(aMarkPosition);
		}
	}

	{
		TAtlasMarkInfoVector::iterator itor = m_AtlasWayPointInfoVector.begin();
		for (; itor != m_AtlasWayPointInfoVector.end(); ++itor)
		{
			TAtlasMarkInfo & rAtlasMarkInfo = *itor;

			if (TYPE_TARGET != rAtlasMarkInfo.m_byType)
				continue;

			if (0 != rAtlasMarkInfo.m_dwChrVID)
			{
				CInstanceBase * pInstance = CPythonCharacterManager::Instance().GetInstancePtr(rAtlasMarkInfo.m_dwChrVID);
				if (pInstance)
				{
					TPixelPosition kPixelPosition;
					pInstance->NEW_GetPixelPosition(&kPixelPosition);
					__UpdateWayPoint(&rAtlasMarkInfo, kPixelPosition.x, kPixelPosition.y);
				}
			}

			const float c_fMiniMapWindowRadius = 55.0f;

			float fDistanceFromCenterX = (rAtlasMarkInfo.m_fX - m_fCenterX) * fooCellScale * m_fScale;
			float fDistanceFromCenterY = (rAtlasMarkInfo.m_fY - m_fCenterY) * fooCellScale * m_fScale;
			float fDistanceFromCenter = sqrtf(fDistanceFromCenterX * fDistanceFromCenterX + fDistanceFromCenterY * fDistanceFromCenterY );

			if (fDistanceFromCenter >= c_fMiniMapWindowRadius)
			{
				float fRadianX = acosf(fDistanceFromCenterX / fDistanceFromCenter);
				float fRadianY = asinf(fDistanceFromCenterY / fDistanceFromCenter);
				fDistanceFromCenterX = 55.0f * cosf(fRadianX);
				fDistanceFromCenterY = 55.0f * sinf(fRadianY);
				rAtlasMarkInfo.m_fMiniMapX = ( m_fWidth - (float)m_WhiteMark.GetWidth() ) / 2.0f + fDistanceFromCenterX + m_fScreenX + 2.0f;
				rAtlasMarkInfo.m_fMiniMapY = ( m_fHeight - (float)m_WhiteMark.GetHeight() ) / 2.0f + fDistanceFromCenterY + m_fScreenY + 2.0f;
			}
			else
			{
				rAtlasMarkInfo.m_fMiniMapX = ( m_fWidth - (float)m_WhiteMark.GetWidth() ) / 2.0f + fDistanceFromCenterX + m_fScreenX;
				rAtlasMarkInfo.m_fMiniMapY = ( m_fHeight - (float)m_WhiteMark.GetHeight() ) / 2.0f + fDistanceFromCenterY + m_fScreenY;
			}
		}
	}
}

void CPythonMiniMap::Render(float fScreenX, float fScreenY)
{
	CPythonBackground& rkBG=CPythonBackground::Instance();
	if (!rkBG.IsMapOutdoor())
		return;

	if (!m_bShow)
		return;

	if (!rkBG.IsMapReady())
		return;


	if (m_fScreenX != fScreenX || m_fScreenY != fScreenY)
	{
		m_fScreenX = fScreenX;
		m_fScreenY = fScreenY;
		__SetPosition();
	}

	SHADERMANAGER.PushState();

	SHADERMANAGER.BeginUI();
	SHADERMANAGER.SetMatrix(MATRIX_VIEW, &CGraphicBase::GetIdentityMatrix());
	SHADERMANAGER.SetSamplerState(0, SAMPLER_MIPFILTER, FILTER_POINT);
	SHADERMANAGER.SetSamplerState(0, SAMPLER_MINFILTER, FILTER_LINEAR);
	SHADERMANAGER.SetSamplerState(0, SAMPLER_MAGFILTER, FILTER_LINEAR);
	SHADERMANAGER.SetSamplerState(0, SAMPLER_ADDRESSU, ADDRESS_CLAMP);
	SHADERMANAGER.SetSamplerState(0, SAMPLER_ADDRESSV, ADDRESS_CLAMP);
	SHADERMANAGER.SetSamplerState(1, SAMPLER_ADDRESSU, ADDRESS_CLAMP);
	SHADERMANAGER.SetSamplerState(1, SAMPLER_ADDRESSV, ADDRESS_CLAMP);
	SHADERMANAGER.SetSamplerState(1, SAMPLER_MINFILTER, FILTER_LINEAR);
	SHADERMANAGER.SetSamplerState(1, SAMPLER_MAGFILTER, FILTER_LINEAR);

	CGraphicTexture* pMiniMapFilter = m_MiniMapFilterGraphicImageInstance.GetTexturePointer();
	SHADERMANAGER.SetInputLayout(INPUT_LAYOUT_PDT);
	SHADERMANAGER.SetVertexBuffer(0, m_VertexBuffer.GetD3DVertexBuffer(), sizeof(TPDTVertex));
	SHADERMANAGER.SetIndexBuffer(m_IndexBuffer.GetD3DIndexBuffer());
	SHADERMANAGER.SetShaderResource(1, pMiniMapFilter ? pMiniMapFilter->GetD3DTexture() : NULL);
	SHADERMANAGER.SetMatrix(MATRIX_TEXTURE1, &m_matMiniMapCover);
	SHADERMANAGER.SetMatrix(MATRIX_WORLD, &m_matWorld);

	// ui_ps requires MaterialParams.w AND ParticleParams.z (mask latch).
	SHADERMANAGER.SetMaterialParams(0.0f, 0.0f, 0.0f, 1.0f);
	SHADERMANAGER.SetMiniMapMaskLatch(true);
	SHADERMANAGER.CommitChanges();

	for (BYTE byTerrainNum = 0; byTerrainNum < AROUND_AREA_NUM; ++byTerrainNum)
	{
		// Re-assert mask + WORLD each tile (DrawIndexed/BeginUI must not wipe them).
		SHADERMANAGER.SetMatrix(MATRIX_WORLD, &m_matWorld);
		SHADERMANAGER.SetMaterialParams(0.0f, 0.0f, 0.0f, 1.0f);
		SHADERMANAGER.SetMiniMapMaskLatch(true);
		if (m_lpMiniMapTexture[byTerrainNum])
			SHADERMANAGER.SetShaderResource(0, m_lpMiniMapTexture[byTerrainNum]);
		else
			SHADERMANAGER.SetDefaultTexture(0);

		SHADERMANAGER.DrawIndexed(TOPOLOGY_TRIANGLELIST, byTerrainNum * 4, 4, byTerrainNum * 6, 2);
	}

	SHADERMANAGER.SetMaterialParams(0.0f, 0.0f, 0.0f, 0.0f);
	SHADERMANAGER.SetMiniMapMaskLatch(false);
	SHADERMANAGER.SetShaderResource(1, NULL);
	SHADERMANAGER.SetTwoTextureBlend(false);
	SHADERMANAGER.SetDefaultTexture(0);
	SHADERMANAGER.PopState();
	SHADERMANAGER.SetMaterialParams(0.0f, 0.0f, 0.0f, 0.0f);
	SHADERMANAGER.SetMiniMapMaskLatch(false);
	SHADERMANAGER.SetShaderResource(1, NULL);
	SHADERMANAGER.SetTwoTextureBlend(false);
	SHADERMANAGER.SetDefaultTexture(0);
	if (SHADERMANAGER.IsInterfacePass())
		SHADERMANAGER.BeginUI();
	SHADERMANAGER.CommitChanges();

	SetDiffuseOperation();
	SHADERMANAGER.SetMatrix(MATRIX_WORLD, &m_matIdentity);
	SHADERMANAGER.SetParticleColor(0xFFFFFFFF);
	SHADERMANAGER.SetMaterialParams(0.0f, 0.0f, 0.0f, 0.0f);
	SHADERMANAGER.SetShaderResource(1, NULL);

	STATEMANAGER.SetParticleColor(0xFFFFFFFF);
	TInstancePositionVectorIterator aIterator;

	if (m_fScale >= 2.0f)
	{
		// Monster
		MiniMapSetMarkColor(m_WhiteMark, CInstanceBase::GetIndexedNameColor(CInstanceBase::NAMECOLOR_MOB));
		MiniMapRenderMarkBatch(m_WhiteMark, m_MonsterPositionVector);

		// Other PC
		aIterator = m_OtherPCPositionVector.begin();
		while (aIterator != m_OtherPCPositionVector.end())
		{
			TMarkPosition & rPosition = *aIterator;
#if defined(__BL_BATTLE_ROYALE__)
			if (CPythonBackground::Instance().IsBattleRoyaleMap() && PythonBattleRoyaleManager::Instance().IsPlaying())
				MiniMapSetMarkColor(m_WhiteMark, CInstanceBase::GetIndexedNameColor(CInstanceBase::NAMECOLOR_MOB));
			else
				MiniMapSetMarkColor(m_WhiteMark, CInstanceBase::GetIndexedNameColor(rPosition.m_eNameColor));
#else
			MiniMapSetMarkColor(m_WhiteMark, CInstanceBase::GetIndexedNameColor(rPosition.m_eNameColor));
#endif
			m_WhiteMark.SetPosition(rPosition.m_fX, rPosition.m_fY);
			m_WhiteMark.Render();
			++aIterator;
		}

		// Party PC
		if (!m_PartyPCPositionVector.empty())
		{
			const float now = CTimer::Instance().GetCurrentSecond();
			float v = (1.0f + std::sin(now * 6.0f)) / 5.0f + 0.6f;
			Color c(CInstanceBase::GetIndexedNameColor(CInstanceBase::NAMECOLOR_PARTY));//(m_MarkTypeToColorMap[TYPE_PARTY]);
			Color d(v,v,v,1);
			ColorModulate(&c,&c,&d);
			MiniMapSetMarkColor(m_WhiteMark, (DWORD)c);
			aIterator = m_PartyPCPositionVector.begin();
			while (aIterator != m_PartyPCPositionVector.end())
			{
				TMarkPosition & rPosition = *aIterator;
				m_WhiteMark.SetPosition(rPosition.m_fX, rPosition.m_fY);
				m_WhiteMark.Render();
				++aIterator;
			}
		}
	}

	// NPC
	MiniMapSetMarkColor(m_WhiteMark, CInstanceBase::GetIndexedNameColor(CInstanceBase::NAMECOLOR_NPC));
	MiniMapRenderMarkBatch(m_WhiteMark, m_NPCPositionVector);
	
#ifdef ENABLE_STONEMINIMAP
	// Metin — was 1 DrawIndexed per stone (500 stones → +500 "Map Objects" draws)
	MiniMapSetMarkColor(m_WhiteMark, CInstanceBase::GetIndexedNameColor(CInstanceBase::NAMECOLOR_METIN));
	MiniMapRenderMarkBatch(m_WhiteMark, m_MetinPositionVector);
#endif

#ifdef NAMECOLOR_BOSS_CLIENT
    MiniMapSetMarkColor(m_WhiteMark, CInstanceBase::GetIndexedNameColor(CInstanceBase::NAMECOLOR_BOSS));
    aIterator = m_BossPositionVector.begin();
    while (aIterator != m_BossPositionVector.end())
    {
        TMarkPosition & rPosition = *aIterator;
#ifdef ENABLE_DUNGEON_BOSS_ICON_IN_MAP
        m_BossMark.SetPosition(rPosition.m_fX, rPosition.m_fY);
        m_BossMark.Render();
#else
        m_WhiteMark.SetPosition(rPosition.m_fX, rPosition.m_fY);
        m_WhiteMark.Render();
#endif
        ++aIterator;
    }
#endif

#ifdef ENABLE_DUNGEON_BOSS_ICON_IN_MAP
	MiniMapSetMarkColor(m_DungeonMark, CInstanceBase::GetIndexedNameColor(CInstanceBase::NAMECOLOR_METIN));
	aIterator = m_DungeonPositionVector.begin();
	while (aIterator != m_DungeonPositionVector.end())
	{
		TMarkPosition& rPosition = *aIterator;
		m_DungeonMark.SetPosition(rPosition.m_fX, rPosition.m_fY);
		m_DungeonMark.Render();
		++aIterator;
	}
#endif
	// Warp
	MiniMapSetMarkColor(m_WhiteMark, CInstanceBase::GetIndexedNameColor(CInstanceBase::NAMECOLOR_WARP));
	aIterator = m_WarpPositionVector.begin();
	while (aIterator != m_WarpPositionVector.end())
	{
		TMarkPosition & rPosition = *aIterator;
		m_WhiteMark.SetPosition(rPosition.m_fX, rPosition.m_fY);
		m_WhiteMark.Render();
		++aIterator;
	}

	

#ifdef __AUTO_HUNT__
	if (m_bAutoHuntRageStatus && !m_MiniMapAutoHuntRange.IsEmpty())
	{
		float calc = (1.0f / 100.0f) * (m_fAutoHuntImageRadius * (m_fScale / 2.0f));
		if (calc > 1.2f)
			calc = 1.2f;
		m_MiniMapAutoHuntRange.SetScale(calc, calc);
		const float newRadius = calc * (100.0f / 1.0f);
		m_MiniMapAutoHuntRange.SetPosition((m_fWidth - newRadius) / 2.0f + m_fScreenX, (m_fHeight - newRadius) / 2.0f + m_fScreenY);
		m_MiniMapAutoHuntRange.SetDiffuseColor(1.0f, 1.0f, 1.0f, 0.2f);
		m_MiniMapAutoHuntRange.Render();
	}
	if (CPythonPlayer::Instance().GetAutoHuntStatus() && !m_MiniMapAutoHuntStartPoint.IsEmpty())
	{
		const TPixelPosition* m_bAutoHuntPosition = CPythonPlayer::Instance().GetAutoHuntStartPosition();

		const float calc = (1.0f / 15.0f) * (15.0f * (m_fScale / 2.0f));
		m_MiniMapAutoHuntStartPoint.SetScale(calc, calc);

		const float fooCellScale = 1.0f / ((float)CTerrainImpl::CELLSCALE);

		const float fDistanceFromCenterX = (m_bAutoHuntPosition->x - m_fCenterX) * fooCellScale * m_fScale;
		const float fDistanceFromCenterY = (m_bAutoHuntPosition->y - m_fCenterY) * fooCellScale * m_fScale;

		const float newRadius = calc * (15.0f / 1.0f);

		m_MiniMapAutoHuntStartPoint.SetPosition((m_fWidth - newRadius) / 2.0f + fDistanceFromCenterX + m_fScreenX, (m_fHeight - newRadius) / 2.0f + fDistanceFromCenterY + m_fScreenY);
		m_MiniMapAutoHuntStartPoint.Render();
	}
#endif

	// ĳ���� ��ũ
	CInstanceBase * pkInst = CPythonCharacterManager::Instance().GetMainInstancePtr();

	if (pkInst)
	{
		float fRotation;
		fRotation = (540.0f - pkInst->GetRotation());
		while(fRotation > 360.0f)
			fRotation -= 360.0f;
		while(fRotation < 0.0f)
			fRotation += 360.0f;

		m_PlayerMark.SetRotation(fRotation);
		m_PlayerMark.Render();
	}

	// Target
	{
		TAtlasMarkInfoVector::iterator itor = m_AtlasWayPointInfoVector.begin();
		for (; itor != m_AtlasWayPointInfoVector.end(); ++itor)
		{
			TAtlasMarkInfo & rAtlasMarkInfo = *itor;

			if (TYPE_TARGET != rAtlasMarkInfo.m_byType)
				continue;
			if (rAtlasMarkInfo.m_fMiniMapX <= 0.0f)
				continue;
			if (rAtlasMarkInfo.m_fMiniMapY <= 0.0f)
				continue;

			__RenderTargetMark(rAtlasMarkInfo.m_fMiniMapX, rAtlasMarkInfo.m_fMiniMapY);
		}
	}

	CCamera* pkCmrCur=CCameraManager::Instance().GetCurrentCamera();

	// ī�޶� ����
	if (pkCmrCur)
	{
		m_MiniMapCameraraphicImageInstance.SetRotation(pkCmrCur->GetRoll());
		m_MiniMapCameraraphicImageInstance.Render();
	}

	SHADERMANAGER.SetMaterialParams(0.0f, 0.0f, 0.0f, 0.0f);
	SHADERMANAGER.SetShaderResource(1, NULL);
}

void CPythonMiniMap::SetScale(float fScale)
{
	if (fScale >= 4.0f)
		fScale = 4.0f;
	if (fScale <= 0.5f)
		fScale = 0.5f;
	m_fScale = fScale;

	__SetPosition();
}

#if defined(__BL_MINIMAP_SMOOTH_ZOOM__)
void CPythonMiniMap::ScaleUp()
{
	if (__IsZoomProcess())
		return;

	m_fTargetZoom = fMIN(m_fTargetZoom * 2.0f, 4.0f);
	__StartZoomProcess();
}

void CPythonMiniMap::ScaleDown()
{
	if (__IsZoomProcess())
		return;

	m_fTargetZoom = fMAX(m_fTargetZoom * 0.5f, 0.5f);
	__StartZoomProcess();
}
#else
void CPythonMiniMap::ScaleUp()
{
	m_fScale *= 2.0f;
	if (m_fScale >= 4.0f)
		m_fScale = 4.0f;
	__SetPosition();
}

void CPythonMiniMap::ScaleDown()
{
	m_fScale *= 0.5f;
	if (m_fScale <= 0.5f)
		m_fScale = 0.5f;
	__SetPosition();
}
#endif

void CPythonMiniMap::SetMiniMapSize(float fWidth, float fHeight)
{
	m_fWidth = fWidth;
	m_fHeight = fHeight;
}

#pragma pack(push)
#pragma pack(1)
typedef struct _MINIMAPVERTEX
{
    float x, y, z;
    DWORD color;
    float u, v;
} MINIMAPVERTEX, *LPMINIMAPVERTEX;
#pragma pack(pop)

bool CPythonMiniMap::Create()
{
	const std::string strImageRoot = "D:/ymir work/ui/";
	const std::string strImageFilter = strImageRoot + "minimap_image_filter.dds";
	const std::string strImageCamera = strImageRoot + "minimap_camera.dds";

#ifdef ENABLE_MINIMAP_WHITEMARK_NEW
	const std::string strPlayerMark = strImageRoot + "minimap/whitemark_new.tga";
	const std::string strWhiteMark = strImageRoot + "minimap/whitemark_new.tga";
#else
	const std::string strPlayerMark = strImageRoot + "minimap/playermark.sub";
	const std::string strWhiteMark = strImageRoot + "minimap/whitemark.sub";
#endif

	const std::string strBossMark = strImageRoot + "minimap/boss_mark_new.tga";
#ifdef ENABLE_DUNGEON_BOSS_ICON_IN_MAP
	const std::string strDungeonMark = strImageRoot + "minimap/dungeon_mark.tga";
#endif

	// �̴ϸ� Ŀ��
	CGraphicImage * pImage = (CGraphicImage *) CResourceManager::Instance().GetResourcePointer(strImageFilter.c_str());
	m_MiniMapFilterGraphicImageInstance.SetImagePointer(pImage);
	pImage = (CGraphicImage *) CResourceManager::Instance().GetResourcePointer(strImageCamera.c_str());
	m_MiniMapCameraraphicImageInstance.SetImagePointer(pImage);

#ifdef __AUTO_HUNT__
	const std::string strImageRange = strImageRoot + "minimap_range.tga";
	pImage = (CGraphicImage*)CResourceManager::Instance().GetResourcePointer(strImageRange.c_str());
	m_MiniMapAutoHuntRange.SetImagePointer(pImage);

	const std::string strImageStar = strImageRoot + "minimap/star.tga";
	pImage = (CGraphicImage*)CResourceManager::Instance().GetResourcePointer(strImageStar.c_str());
	m_MiniMapAutoHuntStartPoint.SetImagePointer(pImage);

	m_bAutoHuntRageStatus = false;
	m_fAutoHuntImageRadius = pImage->GetWidth();
#endif

	m_matMiniMapCover._11 = 1.0f / ((float)m_MiniMapFilterGraphicImageInstance.GetWidth());
	m_matMiniMapCover._22 = 1.0f / ((float)m_MiniMapFilterGraphicImageInstance.GetHeight());
	m_matMiniMapCover._33 = 0.0f;

	// ĳ���� ��ũ
	CGraphicSubImage * pSubImage = (CGraphicSubImage *) CResourceManager::Instance().GetResourcePointer(strPlayerMark.c_str());
	m_PlayerMark.SetImagePointer(pSubImage);

	pSubImage = (CGraphicSubImage *) CResourceManager::Instance().GetResourcePointer(strWhiteMark.c_str());
	m_WhiteMark.SetImagePointer(pSubImage);

	pSubImage = (CGraphicSubImage*)CResourceManager::Instance().GetResourcePointer(strBossMark.c_str());
	m_BossMark.SetImagePointer(pSubImage);

#ifdef ENABLE_DUNGEON_BOSS_ICON_IN_MAP
	pSubImage = (CGraphicSubImage*)CResourceManager::Instance().GetResourcePointer(strDungeonMark.c_str());
	m_DungeonMark.SetImagePointer(pSubImage);
#endif

	char buf[256];
	for (int i = 0; i < MINI_WAYPOINT_IMAGE_COUNT; ++i)
	{
		sprintf(buf, "%sminimap/mini_waypoint%02d.sub", strImageRoot.c_str(), i+1);
		m_MiniWayPointGraphicImageInstances[i].SetImagePointer((CGraphicSubImage *) CResourceManager::Instance().GetResourcePointer(buf));
		m_MiniWayPointGraphicImageInstances[i].SetRenderingMode(CGraphicExpandedImageInstance::RENDERING_MODE_SCREEN);
	}
	for (int j = 0; j < WAYPOINT_IMAGE_COUNT; ++j)
	{
		sprintf(buf, "%sminimap/waypoint%02d.sub", strImageRoot.c_str(), j+1);
		m_WayPointGraphicImageInstances[j].SetImagePointer((CGraphicSubImage *) CResourceManager::Instance().GetResourcePointer(buf));
		m_WayPointGraphicImageInstances[j].SetRenderingMode(CGraphicExpandedImageInstance::RENDERING_MODE_SCREEN);
	}
	for (int k = 0; k < TARGET_MARK_IMAGE_COUNT; ++k)
	{
		sprintf(buf, "%sminimap/targetmark%02d.sub", strImageRoot.c_str(), k+1);
		m_TargetMarkGraphicImageInstances[k].SetImagePointer((CGraphicSubImage *) CResourceManager::Instance().GetResourcePointer(buf));
		m_TargetMarkGraphicImageInstances[k].SetRenderingMode(CGraphicExpandedImageInstance::RENDERING_MODE_SCREEN);
	}

	m_GuildAreaFlagImageInstance.SetImagePointer((CGraphicSubImage *) CResourceManager::Instance().GetResourcePointer("d:/ymir work/ui/minimap/GuildArea01.sub"));

	// �׷��� ������ ����
#pragma pack(push)
#pragma pack(1)
	LPMINIMAPVERTEX		lpMiniMapVertex;
	LPMINIMAPVERTEX		lpOrigMiniMapVertex;
#pragma pack(pop)

	if (!m_VertexBuffer.Create(36, INPUT_LAYOUT_PDT, D3D11_USAGE_DYNAMIC))
	{
		return false;
	}

	if (m_VertexBuffer.Lock((void **) &lpOrigMiniMapVertex))
	{
		char * pchMiniMapVertex = (char *)lpOrigMiniMapVertex;
		memset(pchMiniMapVertex, 0, sizeof(char) * 864);
		const UINT vtxStride = 24;
		lpMiniMapVertex = (LPMINIMAPVERTEX) pchMiniMapVertex;

		for (int iY = -3; iY <= 1; ++iY)
		{
			if (0 == iY%2)
				continue;
			float fY = 0.5f * ((float)iY);
			for (int iX = -3; iX <= 1; ++iX)
			{
				if (0 == iX%2)
					continue;
				float fX = 0.5f * ((float)iX);
				lpMiniMapVertex = (LPMINIMAPVERTEX) pchMiniMapVertex;
				lpMiniMapVertex->x = fX;
				lpMiniMapVertex->y = fY;
				lpMiniMapVertex->z = 0.0f;
				lpMiniMapVertex->color = 0xFFFFFFFF;
				lpMiniMapVertex->u = 0.0f;
				lpMiniMapVertex->v = 0.0f;
				pchMiniMapVertex += vtxStride;
				lpMiniMapVertex = (LPMINIMAPVERTEX) pchMiniMapVertex;
				lpMiniMapVertex->x = fX;
				lpMiniMapVertex->y = fY + 1.0f;
				lpMiniMapVertex->z = 0.0f;
				lpMiniMapVertex->color = 0xFFFFFFFF;
				lpMiniMapVertex->u = 0.0f;
				lpMiniMapVertex->v = 1.0f;
				pchMiniMapVertex += vtxStride;
				lpMiniMapVertex = (LPMINIMAPVERTEX) pchMiniMapVertex;
				lpMiniMapVertex->x = fX + 1.0f;
				lpMiniMapVertex->y = fY;
				lpMiniMapVertex->z = 0.0f;
				lpMiniMapVertex->color = 0xFFFFFFFF;
				lpMiniMapVertex->u = 1.0f;
				lpMiniMapVertex->v = 0.0f;
				pchMiniMapVertex += vtxStride;
				lpMiniMapVertex = (LPMINIMAPVERTEX) pchMiniMapVertex;
				lpMiniMapVertex->x = fX + 1.0f;
				lpMiniMapVertex->y = fY + 1.0f;
				lpMiniMapVertex->z = 0.0f;
				lpMiniMapVertex->color = 0xFFFFFFFF;
				lpMiniMapVertex->u = 1.0f;
				lpMiniMapVertex->v = 1.0f;
				pchMiniMapVertex += vtxStride;
			}
		}

		m_VertexBuffer.Unlock();
	}

	if (!m_IndexBuffer.Create(54, DXGI_FORMAT_R16_UINT, D3D11_USAGE_DYNAMIC))
	{
		return false;
	}

	WORD pwIndices[54] =
	{
		0, 1, 2, 2, 1, 3,
		4, 5, 6, 6, 5, 7,
		8, 9, 10, 10, 9, 11,

		12, 13, 14, 14, 13, 15,
		16, 17, 18, 18, 17, 19,
		20, 21, 22, 22, 21, 23,

		24, 25, 26, 26, 25, 27,
		28, 29, 30, 30, 29, 31,
		32, 33, 34, 34, 33, 35
	};

	void * pIndices;

	if (m_IndexBuffer.Lock(&pIndices))
	{
		memcpy(pIndices, pwIndices, 54 * sizeof(WORD));
		m_IndexBuffer.Unlock();
	}

	return true;
}

void CPythonMiniMap::__SetPosition()
{
	m_fMiniMapRadius = fMIN(6400.0f / ((float) CTerrainImpl::CELLSCALE) * m_fScale, 64.0f);

	m_matWorld._11 = m_fWidth * m_fScale;
	m_matWorld._22 = m_fHeight * m_fScale;
	m_matWorld._41 = (1.0f + m_fScale) * m_fWidth * 0.5f - m_fCenterCellX * m_fScale + m_fScreenX;
	m_matWorld._42 = (1.0f + m_fScale) * m_fHeight * 0.5f - m_fCenterCellY * m_fScale + m_fScreenY;

	if (!m_MiniMapFilterGraphicImageInstance.IsEmpty())
	{
		m_matMiniMapCover._41 = -(m_fScreenX) / ((float)m_MiniMapFilterGraphicImageInstance.GetWidth());
		m_matMiniMapCover._42 = -(m_fScreenY) / ((float)m_MiniMapFilterGraphicImageInstance.GetHeight());
	}

	if (!m_PlayerMark.IsEmpty())
		m_PlayerMark.SetPosition( ( m_fWidth - (float)m_PlayerMark.GetWidth() ) / 2.0f + m_fScreenX,
		( m_fHeight - (float)m_PlayerMark.GetHeight() ) / 2.0f  + m_fScreenY );

	if (!m_MiniMapCameraraphicImageInstance.IsEmpty())
		m_MiniMapCameraraphicImageInstance.SetPosition( ( m_fWidth - (float)m_MiniMapCameraraphicImageInstance.GetWidth() ) / 2.0f + m_fScreenX,
		( m_fHeight - (float)m_MiniMapCameraraphicImageInstance.GetHeight() ) / 2.0f  + m_fScreenY );
}

//////////////////////////////////////////////////////////////////////////
// Atlas

void CPythonMiniMap::ClearAtlasMarkInfo()
{
	m_AtlasNPCInfoVector.clear();
	m_AtlasMetinInfoVector.clear();
	m_AtlasWarpInfoVector.clear();
#if defined(USE_BOSS_MARK_ON_ATLAS) && !defined(ENABLE_DUNGEON_BOSS_ICON_IN_MAP)
	m_AtlasBossInfoVector.clear();
#endif
#ifdef ENABLE_DUNGEON_BOSS_ICON_IN_MAP
	m_AtlasDungeonInfoVector.clear();
#endif
}

#ifdef ENABLE_DUNGEON_BOSS_ICON_IN_MAP
void CPythonMiniMap::ClearAtlasBossMarkInfo()
{
#ifdef USE_BOSS_MARK_ON_ATLAS
	m_AtlasBossInfoVector.clear();
#endif
	m_AtlasDungeonInfoVector.clear();
}
#endif

#ifdef M2_USE_NPC_POSITION_PACKET
#ifdef ENABLE_ATLAS_BOSS_DEBUG
const char* CPythonMiniMap::GetAtlasBossDebug() const
{
	return m_strAtlasBossDebug.c_str();
}

static void SetAtlasBossDebugString(std::string& rOut, const char* c_szMsg)
{
	rOut = c_szMsg;
	TraceError("[ATLAS_BOSS] %s", c_szMsg);
}
#endif

void CPythonMiniMap::RegisterAtlasMark(BYTE byType, DWORD mobVnum, const char * c_szName, long lx, long ly, int regenInterval, int regenRemaining)
{
#ifdef ENABLE_DUNGEON_BOSS_ICON_IN_MAP
	{
		for (TAtlasMarkInfoVector::iterator it = m_AtlasBossInfoVector.begin(); it != m_AtlasBossInfoVector.end(); ++it)
		{
			if (it->mobVnum != mobVnum)
				continue;

			const long dx = (long) it->m_fX - lx;
			const long dy = (long) it->m_fY - ly;
			if (labs(dx) <= 150 && labs(dy) <= 150)
			{
				if (regenInterval > 0 || it->regenInterval <= 0)
					it->regenInterval = regenInterval;
				it->regenTime = regenRemaining;
				if (regenRemaining > 0)
					it->dwRegenEndTime = (DWORD) ::time(NULL) + (DWORD) regenRemaining;
				else
					it->dwRegenEndTime = 0;
#ifdef ENABLE_ATLAS_BOSS_DEBUG
				char szDbg[256];
				snprintf(szDbg, sizeof(szDbg), "merge exact vnum=%u pos=%ld,%ld rem=%d end=%u marks=%u",
					mobVnum, lx, ly, regenRemaining, it->dwRegenEndTime, (DWORD) m_AtlasBossInfoVector.size());
				SetAtlasBossDebugString(m_strAtlasBossDebug, szDbg);
#endif
				return;
			}
		}

#ifdef ENABLE_ATLAS_BOSS_DEBUG
		{
			char szDbg[256];
			snprintf(szDbg, sizeof(szDbg), "merge miss vnum=%u pkt=%ld,%ld rem=%d bossMarks=%u IsBoss=%d",
				mobVnum, lx, ly, regenRemaining, (DWORD) m_AtlasBossInfoVector.size(), IsBoss(mobVnum) ? 1 : 0);
			SetAtlasBossDebugString(m_strAtlasBossDebug, szDbg);
		}
#endif
	}
#endif

	TAtlasMarkInfo aAtlasMarkInfo;

	aAtlasMarkInfo.m_fX = float(lx);
	aAtlasMarkInfo.m_fY = float(ly);
	aAtlasMarkInfo.m_strText = c_szName;
	aAtlasMarkInfo.mobVnum = mobVnum;
#ifdef ENABLE_DUNGEON_BOSS_ICON_IN_MAP
	aAtlasMarkInfo.regenInterval = regenInterval;
	aAtlasMarkInfo.regenTime = regenRemaining;
	if (regenRemaining > 0)
		aAtlasMarkInfo.dwRegenEndTime = (DWORD)::time(NULL) + (DWORD)regenRemaining;
	else
		aAtlasMarkInfo.dwRegenEndTime = 0;
#else
	aAtlasMarkInfo.regenInterval = regenInterval;
	aAtlasMarkInfo.regenTime = regenRemaining;
#endif

	aAtlasMarkInfo.m_fScreenX = aAtlasMarkInfo.m_fX / m_fAtlasMaxX * m_fAtlasImageSizeX - (float)m_WhiteMark.GetWidth() / 2.0f;
	aAtlasMarkInfo.m_fScreenY = aAtlasMarkInfo.m_fY / m_fAtlasMaxY * m_fAtlasImageSizeY - (float)m_WhiteMark.GetHeight() / 2.0f;

#ifdef ENABLE_DUNGEON_BOSS_ICON_IN_MAP
	if (GetDungeonNPC(mobVnum))
	{
		aAtlasMarkInfo.m_byType = TYPE_NPC;
		aAtlasMarkInfo.m_fScreenX = aAtlasMarkInfo.m_fX / m_fAtlasMaxX * m_fAtlasImageSizeX - (float)m_DungeonMark.GetWidth() / 2.0f;
		aAtlasMarkInfo.m_fScreenY = aAtlasMarkInfo.m_fY / m_fAtlasMaxY * m_fAtlasImageSizeY - (float)m_DungeonMark.GetHeight() / 2.0f;
		m_AtlasDungeonInfoVector.push_back(aAtlasMarkInfo);
		return;
	}
	if (IsBoss(mobVnum))
	{
		aAtlasMarkInfo.m_byType = TYPE_MONSTER;
		aAtlasMarkInfo.m_fScreenX = aAtlasMarkInfo.m_fX / m_fAtlasMaxX * m_fAtlasImageSizeX - (float)m_BossMark.GetWidth() / 2.0f;
		aAtlasMarkInfo.m_fScreenY = aAtlasMarkInfo.m_fY / m_fAtlasMaxY * m_fAtlasImageSizeY - (float)m_BossMark.GetHeight() / 2.0f;
		m_AtlasBossInfoVector.push_back(aAtlasMarkInfo);
		return;
	}
#endif

	switch(byType)
	{
#ifdef USE_BOSS_MARK_ON_ATLAS
		case CActorInstance::TYPE_ENEMY:
			aAtlasMarkInfo.m_fScreenX = aAtlasMarkInfo.m_fX / m_fAtlasMaxX * m_fAtlasImageSizeX - (float)m_BossMark.GetWidth() / 2.0f;
			aAtlasMarkInfo.m_fScreenY = aAtlasMarkInfo.m_fY / m_fAtlasMaxY * m_fAtlasImageSizeY - (float)m_BossMark.GetHeight() / 2.0f;
			aAtlasMarkInfo.m_byType = TYPE_MONSTER;
			m_AtlasBossInfoVector.push_back(aAtlasMarkInfo);
			break;
#endif
		case CActorInstance::TYPE_NPC:
			aAtlasMarkInfo.m_byType = TYPE_NPC;
			m_AtlasNPCInfoVector.push_back(aAtlasMarkInfo);
			break;
		case CActorInstance::TYPE_WARP:
			aAtlasMarkInfo.m_byType = TYPE_WARP;
			{
				int iPos = aAtlasMarkInfo.m_strText.find(" ");
				if (iPos >= 0)
					aAtlasMarkInfo.m_strText[iPos]=0;

			}
			m_AtlasWarpInfoVector.push_back(aAtlasMarkInfo);
			break;
	}
}
#endif

void CPythonMiniMap::ClearGuildArea()
{
	m_GuildAreaInfoVector.clear();
}

void CPythonMiniMap::RegisterGuildArea(DWORD dwID, DWORD dwGuildID, long x, long y, long width, long height)
{
	TGuildAreaInfo kGuildAreaInfo;
	kGuildAreaInfo.dwGuildID = dwGuildID;
	kGuildAreaInfo.lx = x;
	kGuildAreaInfo.ly = y;
	kGuildAreaInfo.lwidth = width;
	kGuildAreaInfo.lheight = height;
	m_GuildAreaInfoVector.push_back(kGuildAreaInfo);
}

void CPythonMiniMap::GetGuildAreaRects(DWORD dwGuildID, std::vector<RECT> & rkVec_kRect)
{
	TGuildAreaInfoVectorIterator itor = m_GuildAreaInfoVector.begin();
	for (; itor != m_GuildAreaInfoVector.end(); ++itor)
	{
		TGuildAreaInfo & rAreaInfo = *itor;

		if (rAreaInfo.dwGuildID != dwGuildID)
			continue;

		RECT rect;
		rect.left = rAreaInfo.lx;
		rect.top = rAreaInfo.ly;
		rect.right = rAreaInfo.lx + rAreaInfo.lwidth;
		rect.bottom = rAreaInfo.ly + rAreaInfo.lheight;
		rkVec_kRect.push_back(rect);
	}
}

DWORD CPythonMiniMap::GetGuildAreaID(DWORD x, DWORD y)
{
	TGuildAreaInfoVectorIterator itor = m_GuildAreaInfoVector.begin();
	for (; itor != m_GuildAreaInfoVector.end(); ++itor)
	{
		TGuildAreaInfo & rAreaInfo = *itor;

		if (x >= rAreaInfo.lx)
		if (y >= rAreaInfo.ly)
		if (x <= rAreaInfo.lx + rAreaInfo.lwidth)
		if (y <= rAreaInfo.ly + rAreaInfo.lheight)
		{
			return rAreaInfo.dwGuildID;
		}
	}

	return 0xffffffff;
}

void CPythonMiniMap::CreateTarget(int iID, const char * c_szName)
{
	AddWayPoint(TYPE_TARGET, iID, 0.0f, 0.0f, c_szName);
}

void CPythonMiniMap::UpdateTarget(int iID, int ix, int iy)
{
	TAtlasMarkInfo * pkInfo;
	if (!__GetWayPoint(iID, &pkInfo))
		return;

	if (0 != pkInfo->m_dwChrVID)
	{
		if (CPythonCharacterManager::Instance().GetInstancePtr(pkInfo->m_dwChrVID))
			return;
	}

	if (ix < m_dwAtlasBaseX)
		return;
	if (iy < m_dwAtlasBaseY)
		return;
	if (ix > m_dwAtlasBaseX+DWORD(m_fAtlasMaxX))
		return;
	if (iy > m_dwAtlasBaseY+DWORD(m_fAtlasMaxY))
		return;

	__UpdateWayPoint(pkInfo, ix-int(m_dwAtlasBaseX), iy-int(m_dwAtlasBaseY));
}

void CPythonMiniMap::CreateTarget(int iID, const char * c_szName, DWORD dwVID)
{
	AddWayPoint(TYPE_TARGET, iID, 0.0f, 0.0f, c_szName, dwVID);
}

void CPythonMiniMap::DeleteTarget(int iID)
{
	RemoveWayPoint(iID);
}

void CPythonMiniMap::__LoadAtlasMarkInfo()
{
	ClearAtlasMarkInfo();
	// Guild areas are NOT cleared here: the land list packet arrives at ENTERGAME,
	// before the atlas loads, and clearing would wipe it. RecvLandPacket clears and
	// re-registers the areas whenever a (possibly empty) land list arrives.

	auto& rkBG = CPythonBackground::Instance();
	if (!rkBG.IsMapOutdoor())
	{
		return;
	}

	auto& rkMap = rkBG.GetMapOutdoorRef();

#ifdef USE_MARK_ATLAS_BINARY
#ifdef ENABLE_DUNGEON_BOSS_ICON_IN_MAP
	m_AtlasBossInfoVector.clear();
#endif
	static std::initializer_list<const char*> c_pszList = { "npc.txt",
#if defined(USE_BOSS_MARK_ON_ATLAS)
	"boss.txt",
#endif
	"stone.txt",
	};

	for (const char* c_szRow : c_pszList)
	{
		char szAtlasMark[128 + 1] = {};

		if (!rkMap.GetName().compare("map_a2"))
		{
			_snprintf(szAtlasMark, sizeof(szAtlasMark), "locale/common/atlas/map_n_threeway/%s", c_szRow);
		}
		else
		{
			_snprintf(szAtlasMark, sizeof(szAtlasMark), "locale/common/atlas/%s/%s", rkMap.GetName().c_str(), c_szRow);
		}

		const VOID* pvData;
		CMappedFile kFile;
		if (!CEterPackManager::Instance().Get(kFile, szAtlasMark, &pvData, __FUNCTION__))
		{
			Tracef("CPythonMiniMap::__LoadAtlasMarkInfo: %s doesn't exists.\n", szAtlasMark);
			continue;  // Continue to next file instead of returning
		}

		CMemoryTextFileLoader kTextFileLoader;
		kTextFileLoader.Bind(kFile.Size(), pvData);

		CTokenVector kTokenVector;
		for (DWORD i = 0; i < kTextFileLoader.GetLineCount(); ++i)
		{
			if (!kTextFileLoader.SplitLineByTab(i, &kTokenVector))
			{
				continue;
			}

			if (kTokenVector.size() < 1)
			{
				TraceError("__LoadAtlasMarkInfo: invalid line %u (%s).", i, szAtlasMark);
				continue;
			}

			const std::string& strFirst = kTokenVector[0];
			if (strFirst.find("/") != std::string::npos)
			{
				continue;
			}

			if (strFirst.find("m") == std::string::npos)
			{
				continue;
			}

			if (strFirst.empty())
			{
				continue;
			}

#ifdef USE_REGEN_RANDOM_POS
			if (kTokenVector.size() < 12)
#else
			if (kTokenVector.size() < 11)
#endif
			{
				TraceError("__LoadAtlasMarkInfo: invalid line %u (%s).", i, szAtlasMark);
				continue;
			}

#ifdef USE_REGEN_RANDOM_POS
			const std::string& strRandom = kTokenVector[11];
			int iRandom = atoi(strRandom.c_str());
			if (iRandom != 0)
			{
				continue;
			}
#endif

			const std::string& strVnum = kTokenVector[10];
			const DWORD dwVnum = atoi(strVnum.c_str());

			const CPythonNonPlayer::TMobTable* pMobTable = CPythonNonPlayer::Instance().GetTable(dwVnum);
			if (!pMobTable)
			{
				TraceError("__LoadAtlasMarkInfo: monsterVnum doesn't exists line: %u, vnum: %s (%s).", i, strVnum.c_str(), szAtlasMark);
				continue;
			}

			const std::string& strPosX = kTokenVector[1];
			const std::string& strPosY = kTokenVector[2];

			float fPosX = atof(strPosX.c_str());
			fPosX *= 100;

			float fPosY = atof(strPosY.c_str());
			fPosY *= 100;

			if (pMobTable->bType == CActorInstance::TYPE_NPC
				|| pMobTable->bType == CActorInstance::TYPE_WARP
				|| pMobTable->bType == CActorInstance::TYPE_STONE
#ifdef USE_BOSS_MARK_ON_ATLAS
				|| pMobTable->bType == CActorInstance::TYPE_ENEMY
				|| (!strcmp(c_szRow, "boss.txt") && pMobTable->bRank >= CPythonNonPlayer::MOB_RANK_BOSS)
#endif
			)
			{
				TAtlasMarkInfo info = {};
				info.m_fX = fPosX;
				info.m_fY = fPosY;
				info.m_strText = pMobTable->szLocaleName;
				info.mobVnum = dwVnum;

				switch (pMobTable->bType)
				{
					case CActorInstance::TYPE_WARP:
					{
						info.m_fScreenX = info.m_fX / m_fAtlasMaxX * m_fAtlasImageSizeX - (float)m_WhiteMark.GetWidth() / 2.0f;
						info.m_fScreenY = info.m_fY / m_fAtlasMaxY * m_fAtlasImageSizeY - (float)m_WhiteMark.GetHeight() / 2.0f;

						info.m_byType = TYPE_WARP;

						int iPos = info.m_strText.find(" ");
						if (iPos >= 0)
						{
							info.m_strText[iPos] = 0;
						}

						break;
					}
					case CActorInstance::TYPE_STONE:
					{
						info.m_fScreenX = info.m_fX / m_fAtlasMaxX * m_fAtlasImageSizeX - (float)m_WhiteMark.GetWidth() / 2.0f;
						info.m_fScreenY = info.m_fY / m_fAtlasMaxY * m_fAtlasImageSizeY - (float)m_WhiteMark.GetHeight() / 2.0f;

						info.m_byType = TYPE_METIN;
						break;
					}
#ifdef USE_BOSS_MARK_ON_ATLAS
					case CActorInstance::TYPE_ENEMY:
					{
						info.m_fScreenX = info.m_fX / m_fAtlasMaxX * m_fAtlasImageSizeX - (float)m_BossMark.GetWidth() / 2.0f;
						info.m_fScreenY = info.m_fY / m_fAtlasMaxY * m_fAtlasImageSizeY - (float)m_BossMark.GetHeight() / 2.0f;

						info.m_byType = TYPE_BOSS;
						break;
					}
#endif
					default:
					{
						if (!strcmp(c_szRow, "boss.txt") && pMobTable->bRank >= CPythonNonPlayer::MOB_RANK_BOSS)
						{
							info.m_fScreenX = info.m_fX / m_fAtlasMaxX * m_fAtlasImageSizeX - (float)m_BossMark.GetWidth() / 2.0f;
							info.m_fScreenY = info.m_fY / m_fAtlasMaxY * m_fAtlasImageSizeY - (float)m_BossMark.GetHeight() / 2.0f;
							info.m_byType = TYPE_BOSS;
							break;
						}

						info.m_fScreenX = info.m_fX / m_fAtlasMaxX * m_fAtlasImageSizeX - (float)m_WhiteMark.GetWidth() / 2.0f;
						info.m_fScreenY = info.m_fY / m_fAtlasMaxY * m_fAtlasImageSizeY - (float)m_WhiteMark.GetHeight() / 2.0f;

						info.m_byType = TYPE_NPC;
						break;
					}
				}

				switch (info.m_byType)
				{
					case TYPE_NPC:
					{
						m_AtlasNPCInfoVector.emplace_back(info);
						break;
					}
					case TYPE_WARP:
					{
						m_AtlasWarpInfoVector.emplace_back(info);
						break;
					}
					case TYPE_METIN:
					{
						m_AtlasMetinInfoVector.emplace_back(info);
						break;
					}
#ifdef USE_BOSS_MARK_ON_ATLAS
					case TYPE_BOSS:
					{
						const std::string& strTime = kTokenVector[7];

						std::string strTimeOuput = strTime;

						long lMulti = 1;

						if (strTime.find("h") != std::string::npos)
						{
							lMulti = 3600;
							boost::replace_all(strTimeOuput, "h", "");
						}
						else if (strTime.find("m") != std::string::npos)
						{
							lMulti = 60;
							boost::replace_all(strTimeOuput, "m", "");
						}
						else if (strTime.find("s") != std::string::npos)
						{
							boost::replace_all(strTimeOuput, "s", "");
						}

						int32_t regenTime = atoi(strTimeOuput.c_str());
						regenTime *= lMulti;
						info.regenInterval = regenTime;
						info.regenTime = 0;
#ifdef ENABLE_DUNGEON_BOSS_ICON_IN_MAP
						info.dwRegenEndTime = 0;
#endif

						m_AtlasBossInfoVector.emplace_back(info);
						break;
					}
#endif
					default:
					{
						break;
					}
				}
			}
		}
	}
#else
	// LOCALE
	char szAtlasMarkInfoFileName[64+1];
	_snprintf(szAtlasMarkInfoFileName, sizeof(szAtlasMarkInfoFileName), "%s/map/%s_point.txt", LocaleService_GetLocalePath(), rkMap.GetName().c_str());
	// END_OF_LOCALE

	CTokenVectorMap stTokenVectorMap;

	if (!LoadMultipleTextData(szAtlasMarkInfoFileName, stTokenVectorMap))
	{
		Tracef(" CPythonMiniMap::__LoadAtlasMarkInfo File Load %s ERROR\n", szAtlasMarkInfoFileName);
		return;
	}

	const std::string strType[TYPE_COUNT] = { "OPC", "OPCPVP", "OPCPVPSELF", "NPC", "MONSTER", "WARP", "WAYPOINT" };

	for (DWORD i = 0; i < stTokenVectorMap.size(); ++i)
	{
		char szMarkInfoName[32+1];
		_snprintf(szMarkInfoName, sizeof(szMarkInfoName), "%d", i);

		if (stTokenVectorMap.end() == stTokenVectorMap.find(szMarkInfoName))
			continue;

		const CTokenVector & rVector = stTokenVectorMap[szMarkInfoName];

		const std::string & c_rstrType = rVector[0].c_str();
		const std::string & c_rstrPositionX = rVector[1].c_str();
		const std::string & c_rstrPositionY = rVector[2].c_str();
		const std::string & c_rstrText = rVector[3].c_str();

		TAtlasMarkInfo aAtlasMarkInfo;

		for ( int i = 0; i < TYPE_COUNT; ++i)
		{
			if (0 == c_rstrType.compare(strType[i]))
				aAtlasMarkInfo.m_byType = (BYTE)i;
		}
		aAtlasMarkInfo.m_fX = atof(c_rstrPositionX.c_str());
		aAtlasMarkInfo.m_fY = atof(c_rstrPositionY.c_str());
		aAtlasMarkInfo.m_strText = c_rstrText;

		aAtlasMarkInfo.m_fScreenX = aAtlasMarkInfo.m_fX / m_fAtlasMaxX * m_fAtlasImageSizeX - (float)m_WhiteMark.GetWidth() / 2.0f;
		aAtlasMarkInfo.m_fScreenY = aAtlasMarkInfo.m_fY / m_fAtlasMaxY * m_fAtlasImageSizeY - (float)m_WhiteMark.GetHeight() / 2.0f;

		switch(aAtlasMarkInfo.m_byType)
		{
			case TYPE_NPC:
				m_AtlasNPCInfoVector.push_back(aAtlasMarkInfo);
				break;
			case TYPE_WARP:
				m_AtlasWarpInfoVector.push_back(aAtlasMarkInfo);
				break;
		}
	}
#endif
}

static bool __IsMapInAtlasConfig(const char* c_szMapName)
{
	if (!c_szMapName || !*c_szMapName)
		return false;

	static bool s_bLoaded = false;
	static std::set<std::string> s_kMapNames;

	if (!s_bLoaded)
	{
		s_bLoaded = true;

		const VOID* pvData = NULL;
		CMappedFile kFile;
		if (CEterPackManager::Instance().Get(kFile, "locale/common/atlas_config.txt", &pvData, __FUNCTION__))
		{
			CMemoryTextFileLoader kTextFileLoader;
			kTextFileLoader.Bind(kFile.Size(), pvData);

			for (DWORD i = 0; i < kTextFileLoader.GetLineCount(); ++i)
			{
				std::string stLine = kTextFileLoader.GetLineString(i);
				while (!stLine.empty() && (stLine[0] == ' ' || stLine[0] == '\t' || stLine[0] == '\r'))
					stLine.erase(0, 1);
				if (stLine.empty() || stLine[0] == '#')
					continue;

				// first token = map name (tab or space separated)
				size_t end = stLine.find_first_of(" \t\r\n");
				std::string stMap = (end == std::string::npos) ? stLine : stLine.substr(0, end);
				if (stMap.empty())
					continue;

				for (size_t c = 0; c < stMap.size(); ++c)
				{
					if (stMap[c] >= 'A' && stMap[c] <= 'Z')
						stMap[c] = (char)(stMap[c] - 'A' + 'a');
				}
				s_kMapNames.insert(stMap);
			}
		}
	}

	std::string stKey = c_szMapName;
	for (size_t c = 0; c < stKey.size(); ++c)
	{
		if (stKey[c] >= 'A' && stKey[c] <= 'Z')
			stKey[c] = (char)(stKey[c] - 'A' + 'a');
	}
	return s_kMapNames.find(stKey) != s_kMapNames.end();
}

bool CPythonMiniMap::LoadAtlas()
{
	CPythonBackground& rkBG=CPythonBackground::Instance();
	if (!rkBG.IsMapOutdoor())
		return false;

	CMapOutdoor& rkMap=rkBG.GetMapOutdoorRef();

	const bool bKeepAtlasImageHidden = !m_bRenderAtlasImage;
	m_bRenderAtlasImage = true; // Reset on map change

	const char* playerMarkFileName = "d:/ymir work/ui/minimap/playermark.sub";

	char atlasFileNameMap[1024+1];
	char atlasFileNameUi[1024+1];
	snprintf(atlasFileNameMap, sizeof(atlasFileNameMap), "%s/atlas.sub", rkMap.GetName().c_str());
	snprintf(atlasFileNameUi, sizeof(atlasFileNameUi), "d:/ymir work/ui/atlas/%s/atlas.sub", rkMap.GetName().c_str());

	const bool bExistMap = CEterPackManager::Instance().isExist(atlasFileNameMap, __FUNCTION__, false);
	const bool bExistUi = CEterPackManager::Instance().isExist(atlasFileNameUi, __FUNCTION__, false);

	const char* atlasFileName = NULL;
	if (bExistMap)
		atlasFileName = atlasFileNameMap;
	else if (bExistUi)
		atlasFileName = atlasFileNameUi;
	else if (!__IsMapInAtlasConfig(rkMap.GetName().c_str()))
	{
		// Missing atlas.sub in both places AND not listed in atlas_config (tile atlas).
		TraceError("CPythonMiniMap::LoadAtlas: atlas.sub missing for map [%s] (tried: %s | %s) and map not in atlas_config.txt",
			rkMap.GetName().c_str(), atlasFileNameMap, atlasFileNameUi);
	}

	m_AtlasImageInstance.Destroy();
	m_AtlasPlayerMark.Destroy();
	CGraphicImage* pkGrpImgAtlas = NULL;
	if (atlasFileName)
		pkGrpImgAtlas = (CGraphicImage *) CResourceManager::Instance().GetResourcePointer(atlasFileName);
	if (pkGrpImgAtlas)
	{
		m_AtlasImageInstance.SetImagePointer(pkGrpImgAtlas);

		if (pkGrpImgAtlas->IsEmpty())
			m_bAtlas=false;
		else
			m_bAtlas=true;
	}
	else
	{
		m_bAtlas=false;
	}
	m_AtlasPlayerMark.SetImagePointer((CGraphicSubImage *) CResourceManager::Instance().GetResourcePointer(playerMarkFileName));

	short sTerrainCountX, sTerrainCountY;
	rkMap.GetBaseXY(&m_dwAtlasBaseX, &m_dwAtlasBaseY);
	rkMap.GetTerrainCount(&sTerrainCountX, &sTerrainCountY);
	m_fAtlasMaxX = (float) sTerrainCountX * CTerrainImpl::TERRAIN_XSIZE;
	m_fAtlasMaxY = (float) sTerrainCountY * CTerrainImpl::TERRAIN_YSIZE;

	m_fAtlasImageSizeX = (float) m_AtlasImageInstance.GetWidth();
	m_fAtlasImageSizeY = (float) m_AtlasImageInstance.GetHeight();

	// Tile-based maps (aet2_*) often have no atlas.sub → size 0.
	// Use terrain grid so NPC marks are not stuck at (0,0) / overflow coords.
	if (m_fAtlasImageSizeX <= 0.0f || m_fAtlasImageSizeY <= 0.0f)
	{
		m_fAtlasImageSizeX = (float)sTerrainCountX * 256.0f;
		m_fAtlasImageSizeY = (float)sTerrainCountY * 256.0f;
		m_bAtlas = (m_fAtlasImageSizeX > 0.0f && m_fAtlasImageSizeY > 0.0f);
	}

#ifdef ENABLE_ATLAS_SCALE
	m_fAtlasOriginalSizeX = m_fAtlasImageSizeX;
	m_fAtlasOriginalSizeY = m_fAtlasImageSizeY;
	m_fAtlasScaleX = 1.0f;
	m_fAtlasScaleY = 1.0f;
#endif

	__LoadAtlasMarkInfo();
	
#if defined(__BL_BATTLE_ROYALE__)
	if (rkMap.GetName() == "metin2_map_battleroyale")
		CreateBattleRoyaleElectricField();
#endif

	if (m_bShowAtlas)
		OpenAtlasWindow();

	if (bKeepAtlasImageHidden)
		m_bRenderAtlasImage = false;

	return true;
}

void CPythonMiniMap::__GlobalPositionToAtlasPosition(long lx, long ly, float * pfx, float * pfy)
{
	*pfx = lx / m_fAtlasMaxX * m_fAtlasImageSizeX;
	*pfy = ly / m_fAtlasMaxY * m_fAtlasImageSizeY;
}

void CPythonMiniMap::UpdateAtlas()
{
	CInstanceBase * pkInst = CPythonCharacterManager::Instance().GetMainInstancePtr();

	if (pkInst)
	{
		TPixelPosition kInstPos;
		pkInst->NEW_GetPixelPosition(&kInstPos);

		float fRotation;
		fRotation = (540.0f - pkInst->GetRotation());
		while(fRotation > 360.0f)
			fRotation -= 360.0f;
		while(fRotation < 0.0f)
			fRotation += 360.0f;

		m_AtlasPlayerMark.SetPosition(kInstPos.x / m_fAtlasMaxX * m_fAtlasImageSizeX - (float)m_AtlasPlayerMark.GetWidth() / 2.0f,
			kInstPos.y / m_fAtlasMaxY * m_fAtlasImageSizeY - (float)m_AtlasPlayerMark.GetHeight() / 2.0f);
		m_AtlasPlayerMark.SetRotation(fRotation);
	}
	
#if defined(__BL_BATTLE_ROYALE__)
	if (CPythonBackground::Instance().IsBattleRoyaleMap() && PythonBattleRoyaleManager::Instance().IsPlaying())
		UpdateBattleRoyaleElectricField();
#endif

	{
		TGuildAreaInfoVectorIterator itor = m_GuildAreaInfoVector.begin();
		for (; itor != m_GuildAreaInfoVector.end(); ++itor)
		{
			TGuildAreaInfo & rInfo = *itor;
			__GlobalPositionToAtlasPosition(rInfo.lx, rInfo.ly, &rInfo.fsxRender, &rInfo.fsyRender);
			__GlobalPositionToAtlasPosition(rInfo.lx+rInfo.lwidth, rInfo.ly+rInfo.lheight, &rInfo.fexRender, &rInfo.feyRender);
		}
	}
}

void CPythonMiniMap::RenderAtlas(float fScreenX, float fScreenY)
{
	if (!m_bShowAtlas)
		return;

	// Always refresh — BindHUDImageWorld/BeginUI may have replaced the matrix
	// while m_fAtlasScreenX/Y still matched the window position.
	m_matWorldAtlas._41 = fScreenX;
	m_matWorldAtlas._42 = fScreenY;
	m_fAtlasScreenX = fScreenX;
	m_fAtlasScreenY = fScreenY;

#if defined(ENABLE_UI_IMAGE_DEFER_BATCH) && ENABLE_UI_IMAGE_DEFER_BATCH
	CGraphicImageInstance::FlushDeferredUIBatch();
#endif

	STATEMANAGER.SetMatrix(MATRIX_WORLD, &m_matWorldAtlas);
	SHADERMANAGER.SetMatrix(MATRIX_WORLD, &m_matWorldAtlas);
	SHADERMANAGER.SetMatrix(MATRIX_VIEW, &CGraphicBase::GetIdentityMatrix());

	if (m_bRenderAtlasImage)
	{
		m_AtlasImageInstance.Render();
#if defined(ENABLE_UI_IMAGE_DEFER_BATCH) && ENABLE_UI_IMAGE_DEFER_BATCH
		CGraphicImageInstance::FlushDeferredUIBatch();
#endif
	}

	// DX11: BindHUDImageWorld/BeginUI can wipe WORLD mid-draw. Guild flags already
	// bake fScreenX/Y into absolute coords with identity WORLD — do the same for
	// all atlas marks so tile-atlas maps keep markers on the parchment.
	STATEMANAGER.SetMatrix(MATRIX_WORLD, &m_matIdentity);
	SHADERMANAGER.SetMatrix(MATRIX_WORLD, &m_matIdentity);

	STATEMANAGER.SetParticleColor(0xFFFFFFFF);
	MiniMapSetMarkColor(m_WhiteMark, CInstanceBase::GetIndexedNameColor(CInstanceBase::NAMECOLOR_NPC));
	m_AtlasMarkInfoVectorIterator = m_AtlasNPCInfoVector.begin();
	while (m_AtlasMarkInfoVectorIterator != m_AtlasNPCInfoVector.end())
	{
		TAtlasMarkInfo & rAtlasMarkInfo = *m_AtlasMarkInfoVectorIterator;
		const bool bOre = __IsAtlasOreVnum(rAtlasMarkInfo.mobVnum);
		if (bOre)
		{
			if (IsAtlasFilterHidden(ATLAS_FILTER_ORE))
			{
				++m_AtlasMarkInfoVectorIterator;
				continue;
			}
		}
		else if (IsAtlasFilterHidden(ATLAS_FILTER_NPC))
		{
			++m_AtlasMarkInfoVectorIterator;
			continue;
		}

		m_WhiteMark.SetPosition(fScreenX + rAtlasMarkInfo.m_fScreenX, fScreenY + rAtlasMarkInfo.m_fScreenY);
		m_WhiteMark.Render();
		++m_AtlasMarkInfoVectorIterator;
	}

	MiniMapSetMarkColor(m_WhiteMark, CInstanceBase::GetIndexedNameColor(CInstanceBase::NAMECOLOR_WARP));
	m_AtlasMarkInfoVectorIterator = m_AtlasWarpInfoVector.begin();
	while (m_AtlasMarkInfoVectorIterator != m_AtlasWarpInfoVector.end())
	{
		TAtlasMarkInfo & rAtlasMarkInfo = *m_AtlasMarkInfoVectorIterator;
		if (!IsAtlasFilterHidden(ATLAS_FILTER_WARP))
		{
			m_WhiteMark.SetPosition(fScreenX + rAtlasMarkInfo.m_fScreenX, fScreenY + rAtlasMarkInfo.m_fScreenY);
			m_WhiteMark.Render();
		}
		++m_AtlasMarkInfoVectorIterator;
	}

	MiniMapSetMarkColor(m_WhiteMark, CInstanceBase::GetIndexedNameColor(CInstanceBase::NAMECOLOR_WAYPOINT));
	m_AtlasMarkInfoVectorIterator = m_AtlasWayPointInfoVector.begin();
	for (; m_AtlasMarkInfoVectorIterator != m_AtlasWayPointInfoVector.end(); ++m_AtlasMarkInfoVectorIterator)
	{
		TAtlasMarkInfo & rAtlasMarkInfo = *m_AtlasMarkInfoVectorIterator;

		if (IsAtlasFilterHidden(ATLAS_FILTER_MARK))
			continue;

		if (rAtlasMarkInfo.m_fScreenX <= 0.0f)
			continue;
		if (rAtlasMarkInfo.m_fScreenY <= 0.0f)
			continue;

		if (TYPE_TARGET == rAtlasMarkInfo.m_byType)
		{
			__RenderMiniWayPointMark(int(fScreenX + rAtlasMarkInfo.m_fScreenX), int(fScreenY + rAtlasMarkInfo.m_fScreenY));
		}
		else
		{
			__RenderWayPointMark(int(fScreenX + rAtlasMarkInfo.m_fScreenX), int(fScreenY + rAtlasMarkInfo.m_fScreenY));
		}
	}

#ifdef USE_BOSS_MARK_ON_ATLAS
	if (!IsAtlasFilterHidden(ATLAS_FILTER_LEADER))
	{
		m_AtlasMarkInfoVectorIterator = m_AtlasBossInfoVector.begin();
		while (m_AtlasMarkInfoVectorIterator != m_AtlasBossInfoVector.end())
		{
			TAtlasMarkInfo& rAtlasMarkInfo = *m_AtlasMarkInfoVectorIterator;
			m_BossMark.SetPosition(fScreenX + rAtlasMarkInfo.m_fScreenX, fScreenY + rAtlasMarkInfo.m_fScreenY);
			m_BossMark.Render();
			++m_AtlasMarkInfoVectorIterator;
		}
	}
#endif

#ifdef ENABLE_DUNGEON_BOSS_ICON_IN_MAP
	if (!IsAtlasFilterHidden(ATLAS_FILTER_LEADER))
	{
		m_AtlasMarkInfoVectorIterator = m_AtlasDungeonInfoVector.begin();
		while (m_AtlasMarkInfoVectorIterator != m_AtlasDungeonInfoVector.end())
		{
			TAtlasMarkInfo& rAtlasMarkInfo = *m_AtlasMarkInfoVectorIterator;
			m_DungeonMark.SetPosition(fScreenX + rAtlasMarkInfo.m_fScreenX, fScreenY + rAtlasMarkInfo.m_fScreenY);
			m_DungeonMark.Render();
			++m_AtlasMarkInfoVectorIterator;
		}
	}
#endif

	// Metin Stones (GM only) - render from server or stone.txt
	if (m_bShowAtlasMetinStones && !IsAtlasFilterHidden(ATLAS_FILTER_STONE))
	{
		MiniMapSetMarkColor(m_WhiteMark, CInstanceBase::GetIndexedNameColor(CInstanceBase::NAMECOLOR_METIN));
		
		// use static stone.txt data
		m_AtlasMarkInfoVectorIterator = m_AtlasMetinInfoVector.begin();
		while (m_AtlasMarkInfoVectorIterator != m_AtlasMetinInfoVector.end())
		{
			TAtlasMarkInfo& rAtlasMarkInfo = *m_AtlasMarkInfoVectorIterator;
			m_WhiteMark.SetPosition(fScreenX + rAtlasMarkInfo.m_fScreenX, fScreenY + rAtlasMarkInfo.m_fScreenY);
			m_WhiteMark.Render();
			++m_AtlasMarkInfoVectorIterator;
		}
	}

	// Players (GM only) - render from server data with PINK color
	if (m_bShowAtlasPlayers)
	{
		// Pink color: 0xFFFF00FF (Magenta)
		MiniMapSetMarkColor(m_WhiteMark, 0xFFFF00FF);
		
		// use local character manager (limited to visible range)
		CPythonCharacterManager& rkChrMgr = CPythonCharacterManager::Instance();
		CInstanceBase* pkMainInst = rkChrMgr.GetMainInstancePtr();
		
		for (CPythonCharacterManager::CharacterIterator i = rkChrMgr.CharacterInstanceBegin(); i != rkChrMgr.CharacterInstanceEnd(); ++i)
		{
			CInstanceBase* pkInstEach = *i;
			if (!pkInstEach || pkInstEach == pkMainInst)
				continue;
			
			bool bIsPlayer = pkInstEach->IsPC() || pkInstEach->IsGameMaster();
			if (!bIsPlayer && (pkInstEach->IsNPC() || pkInstEach->IsEnemy() || pkInstEach->IsStone()))
				continue;
			
			TPixelPosition kInstancePosition;
			pkInstEach->NEW_GetPixelPosition(&kInstancePosition);
			
			if (kInstancePosition.x < 0.0f || kInstancePosition.y < 0.0f || 
				kInstancePosition.x > m_fAtlasMaxX || kInstancePosition.y > m_fAtlasMaxY)
				continue;
			
			const float fMarkX = fScreenX + kInstancePosition.x / m_fAtlasMaxX * m_fAtlasImageSizeX - (float)m_WhiteMark.GetWidth() / 2.0f;
			const float fMarkY = fScreenY + kInstancePosition.y / m_fAtlasMaxY * m_fAtlasImageSizeY - (float)m_WhiteMark.GetHeight() / 2.0f;
			
			m_WhiteMark.SetPosition(fMarkX, fMarkY);
			m_WhiteMark.Render();
		}
	}

	
#ifdef ENABLE_PATH_FINDING
	// GPS route on atlas (yellow line) — absolute screen space (identity WORLD)
	RenderAtlasPathGps();
#endif

#if defined(__BL_BATTLE_ROYALE__)
	if (CPythonBackground::Instance().IsBattleRoyaleMap() && PythonBattleRoyaleManager::Instance().IsPlaying())
		RenderBattleRoyaleElectricField();
#endif	
	
	if ((ELTimer_GetMSec() / 500) % 2)
	{
		if (!IsAtlasFilterHidden(ATLAS_FILTER_SELF))
		{
			const float fPlayerLocalX = m_AtlasPlayerMark.GetPositionX();
			const float fPlayerLocalY = m_AtlasPlayerMark.GetPositionY();
			m_AtlasPlayerMark.SetPosition(fScreenX + fPlayerLocalX, fScreenY + fPlayerLocalY);
			m_AtlasPlayerMark.Render();
			m_AtlasPlayerMark.SetPosition(fPlayerLocalX, fPlayerLocalY);
		}
	}

	STATEMANAGER.SetMatrix(MATRIX_WORLD, &m_matIdentity);
	SHADERMANAGER.SetMatrix(MATRIX_WORLD, &m_matIdentity);

	if (!IsAtlasFilterHidden(ATLAS_FILTER_GUILD))
	{
		TGuildAreaInfoVectorIterator itor = m_GuildAreaInfoVector.begin();
		for (; itor != m_GuildAreaInfoVector.end(); ++itor)
		{
			TGuildAreaInfo & rInfo = *itor;

			m_GuildAreaFlagImageInstance.SetPosition(fScreenX+(rInfo.fsxRender+rInfo.fexRender)/2.0f - m_GuildAreaFlagImageInstance.GetWidth()/2,
													 fScreenY+(rInfo.fsyRender+rInfo.feyRender)/2.0f - m_GuildAreaFlagImageInstance.GetHeight()/2);
			m_GuildAreaFlagImageInstance.Render();
		}
	}
}

#ifdef ENABLE_PATH_FINDING
void CPythonMiniMap::RenderAtlasPathGps()
{
	if (m_fAtlasMaxX < 1.0f || m_fAtlasMaxY < 1.0f)
		return;
	if (m_fAtlasImageSizeX < 1.0f || m_fAtlasImageSizeY < 1.0f)
		return;

	auto collectActive = [&](std::vector<Vector2>& kPts)
	{
		kPts.clear();
		if (!CPythonPathFinding::Instance().IsActive())
			return;

		CInstanceBase * pkInst = CPythonCharacterManager::Instance().GetMainInstancePtr();
		if (pkInst)
		{
			TPixelPosition kPos;
			pkInst->NEW_GetPixelPosition(&kPos);
			kPts.push_back(Vector2(kPos.x, kPos.y));
		}

		const size_t uCount = CPythonPathFinding::Instance().GetPathPointCount();
		const size_t uIndex = CPythonPathFinding::Instance().GetPathIndex();
		for (size_t i = uIndex; i < uCount; ++i)
		{
			float fx = 0.0f;
			float fy = 0.0f;
			if (!CPythonPathFinding::Instance().GetPathPoint(i, &fx, &fy))
				continue;
			kPts.push_back(Vector2(fx, fy));
		}

		kPts.push_back(Vector2(
			CPythonPathFinding::Instance().GetDestWorldX(),
			CPythonPathFinding::Instance().GetDestWorldY()));
	};

	auto collectPreview = [&](std::vector<Vector2>& kPts)
	{
		kPts.clear();
		if (!CPythonPathFinding::Instance().IsPreviewActive())
			return;

		CInstanceBase * pkInst = CPythonCharacterManager::Instance().GetMainInstancePtr();
		if (pkInst)
		{
			TPixelPosition kPos;
			pkInst->NEW_GetPixelPosition(&kPos);
			kPts.push_back(Vector2(kPos.x, kPos.y));
		}

		const size_t uCount = CPythonPathFinding::Instance().GetPreviewPathPointCount();
		for (size_t i = 0; i < uCount; ++i)
		{
			float fx = 0.0f;
			float fy = 0.0f;
			if (!CPythonPathFinding::Instance().GetPreviewPathPoint(i, &fx, &fy))
				continue;
			kPts.push_back(Vector2(fx, fy));
		}

		kPts.push_back(Vector2(
			CPythonPathFinding::Instance().GetPreviewDestWorldX(),
			CPythonPathFinding::Instance().GetPreviewDestWorldY()));
	};

	auto thinPts = [](std::vector<Vector2>& kPts)
	{
		if (kPts.size() <= 120)
			return;
		std::vector<Vector2> kThin;
		kThin.reserve(120);
		kThin.push_back(kPts.front());
		const size_t uStep = kPts.size() / 100;
		for (size_t i = 1; i + 1 < kPts.size(); i += (uStep < 1 ? 1 : uStep))
			kThin.push_back(kPts[i]);
		kThin.push_back(kPts.back());
		kPts.swap(kThin);
	};

	std::vector<Vector2> kPreviewPts;
	std::vector<Vector2> kActivePts;
	collectPreview(kPreviewPts);
	collectActive(kActivePts);
	thinPts(kPreviewPts);
	thinPts(kActivePts);

	if (kPreviewPts.size() < 2 && kActivePts.size() < 2)
		return;

	// RenderLine2d / BeginUI wipe WORLD — bake atlas origin into absolute screen coords
	// (same pattern as atlas marks + guild flags).
	STATEMANAGER.SetMatrix(MATRIX_WORLD, &m_matIdentity);
	SHADERMANAGER.SetMatrix(MATRIX_WORLD, &m_matIdentity);
	SHADERMANAGER.SetMatrix(MATRIX_VIEW, &CGraphicBase::GetIdentityMatrix());

	auto drawStrip = [&](const std::vector<Vector2>& kPts, DWORD dwColor, float fOffX, float fOffY)
	{
		if (kPts.size() < 2)
			return;
		CPythonGraphic::Instance().SetDiffuseColor(dwColor);
		for (size_t i = 0; i + 1 < kPts.size(); ++i)
		{
			const float x0 = m_fAtlasScreenX + kPts[i].x / m_fAtlasMaxX * m_fAtlasImageSizeX + fOffX;
			const float y0 = m_fAtlasScreenY + kPts[i].y / m_fAtlasMaxY * m_fAtlasImageSizeY + fOffY;
			const float x1 = m_fAtlasScreenX + kPts[i + 1].x / m_fAtlasMaxX * m_fAtlasImageSizeX + fOffX;
			const float y1 = m_fAtlasScreenY + kPts[i + 1].y / m_fAtlasMaxY * m_fAtlasImageSizeY + fOffY;
			CPythonGraphic::Instance().RenderLine2d(x0, y0, x1, y1);
		}
	};

	auto drawPath = [&](const std::vector<Vector2>& kPts, DWORD dwCore, DWORD dwOutline)
	{
		if (kPts.size() < 2)
			return;
		drawStrip(kPts, dwOutline, -1.0f, 0.0f);
		drawStrip(kPts, dwOutline, 1.0f, 0.0f);
		drawStrip(kPts, dwOutline, 0.0f, -1.0f);
		drawStrip(kPts, dwOutline, 0.0f, 1.0f);
		drawStrip(kPts, dwCore, 0.0f, 0.0f);
	};

	// Preview (CTRL hover): cyan ghost — under active yellow if both exist
	drawPath(kPreviewPts,
		D3DCOLOR_ARGB(200, 80, 220, 255),
		D3DCOLOR_ARGB(160, 10, 40, 60));

	// Active route: yellow
	drawPath(kActivePts,
		D3DCOLOR_ARGB(230, 255, 220, 40),
		D3DCOLOR_ARGB(200, 40, 30, 0));

}
#endif // ENABLE_PATH_FINDING

bool CPythonMiniMap::GetPickedInstanceInfo(float fScreenX, float fScreenY, std::string & rReturnName, float * pReturnPosX, float * pReturnPosY, DWORD * pdwTextColor)
{
#if defined(__BL_BATTLE_ROYALE__)
	if (CPythonBackground::Instance().IsBattleRoyaleMap() && PythonBattleRoyaleManager::Instance().IsDisablePickedInstanceInfo())
		return false;
#endif
	float fDistanceFromMiniMapCenterX = fScreenX - m_fScreenX - m_fWidth * 0.5f;
	float fDistanceFromMiniMapCenterY = fScreenY - m_fScreenY - m_fHeight * 0.5f;

	if (sqrtf(fDistanceFromMiniMapCenterX * fDistanceFromMiniMapCenterX + fDistanceFromMiniMapCenterY * fDistanceFromMiniMapCenterY) > m_fMiniMapRadius )
		return false;

	float fRealX = m_fCenterX + fDistanceFromMiniMapCenterX / m_fScale * ((float) CTerrainImpl::CELLSCALE);
	float fRealY = m_fCenterY + fDistanceFromMiniMapCenterY / m_fScale * ((float) CTerrainImpl::CELLSCALE);

	CInstanceBase * pkInst = CPythonCharacterManager::Instance().GetMainInstancePtr();

	if (pkInst)
	{
		TPixelPosition kInstPos;
		pkInst->NEW_GetPixelPosition(&kInstPos);

		if (fabs(kInstPos.x - fRealX) < ((float) CTerrainImpl::CELLSCALE) * 6.0f / m_fScale &&
			fabs(kInstPos.y - fRealY) < ((float) CTerrainImpl::CELLSCALE) * 6.0f / m_fScale)
		{
#if defined(WJ_COMBAT_ZONE) && defined(WJ_COMBAT_ZONE_HIDE_INFO_USER)
			rReturnName = (pkInst->IsCombatZoneMap()) ? "" : pkInst->GetNameString();
#else
			rReturnName = pkInst->GetNameString();
#endif
			*pReturnPosX = kInstPos.x;
			*pReturnPosY = kInstPos.y;
			*pdwTextColor = pkInst->GetNameColor();
			return true;
		}
	}

	if (m_fScale < 1.0f)
		return false;

	CPythonCharacterManager& rkChrMgr=CPythonCharacterManager::Instance();
	CPythonCharacterManager::CharacterIterator i;
	for(i = rkChrMgr.CharacterInstanceBegin(); i!=rkChrMgr.CharacterInstanceEnd(); ++i)
	{
		CInstanceBase* pkInstEach=*i;
		if (pkInstEach->IsInvisibility())
			continue;
		if (m_fScale < 2.0f && (pkInstEach->IsEnemy() || pkInstEach->IsPC()))
			continue;
		TPixelPosition kInstancePosition;
		pkInstEach->NEW_GetPixelPosition(&kInstancePosition);

		if (fabs(kInstancePosition.x - fRealX) < ((float) CTerrainImpl::CELLSCALE) * 3.0f / m_fScale &&
			fabs(kInstancePosition.y - fRealY) < ((float) CTerrainImpl::CELLSCALE) * 3.0f / m_fScale)
		{
#if defined(WJ_COMBAT_ZONE) && defined(WJ_COMBAT_ZONE_HIDE_INFO_USER)
			rReturnName = (pkInstEach->IsCombatZoneMap()) ? "" : pkInstEach->GetNameString();
#else
			rReturnName = pkInstEach->GetNameString();				
#endif
			*pReturnPosX = kInstancePosition.x;
			*pReturnPosY = kInstancePosition.y;
			*pdwTextColor = pkInstEach->GetNameColor();
			return true;
		}
	}
	return false;
}


#ifdef ENABLE_DUNGEON_BOSS_ICON_IN_MAP
bool CPythonMiniMap::GetAtlasInfo(float fScreenX, float fScreenY, std::string & rReturnString, float * pReturnPosX, float * pReturnPosY, DWORD * pdwTextColor, DWORD * pdwGuildID, DWORD * pdwRemaining, bool * isBoss, DWORD * pdwRegenInterval)
#else
bool CPythonMiniMap::GetAtlasInfo(float fScreenX, float fScreenY, std::string & rReturnString, float * pReturnPosX, float * pReturnPosY, DWORD * pdwTextColor, DWORD * pdwGuildID)
#endif
{
	float fImageSizeX = m_fAtlasImageSizeX;
	float fImageSizeY = m_fAtlasImageSizeY;
	if (fImageSizeX < 1.0f)
		fImageSizeX = 1.0f;
	if (fImageSizeY < 1.0f)
		fImageSizeY = 1.0f;

	float fRealX = (fScreenX - m_fAtlasScreenX) * (m_fAtlasMaxX / fImageSizeX);
	float fRealY = (fScreenY - m_fAtlasScreenY) * (m_fAtlasMaxY / fImageSizeY);

#ifdef ENABLE_MINIMAP_TELEPORT
	*pReturnPosX = fRealX;
	*pReturnPosY = fRealY;
#endif

	//((float) CTerrainImpl::CELLSCALE) * 10.0f
	float fCheckWidth = (m_fAtlasMaxX / fImageSizeX) * 5.0f;
	float fCheckHeight = (m_fAtlasMaxY / fImageSizeY) * 5.0f;

	CInstanceBase * pkInst = CPythonCharacterManager::Instance().GetMainInstancePtr();

#ifdef ENABLE_DUNGEON_BOSS_ICON_IN_MAP
	*pdwRemaining = 0;
	*pdwRegenInterval = 0;
	*isBoss = false;
#endif

	if (pkInst)
	{
		TPixelPosition kInstPos;
		pkInst->NEW_GetPixelPosition(&kInstPos);

		if (!IsAtlasFilterHidden(ATLAS_FILTER_SELF) &&
			kInstPos.x-fCheckWidth<fRealX && kInstPos.x+fCheckWidth>fRealX &&
			kInstPos.y-fCheckHeight<fRealY && kInstPos.y+fCheckHeight>fRealY)
		{
#if defined(WJ_COMBAT_ZONE) && defined(WJ_COMBAT_ZONE_HIDE_INFO_USER)
			rReturnString = (pkInst->IsCombatZoneMap()) ? "" : pkInst->GetNameString();
#else
			rReturnString = pkInst->GetNameString();				
#endif
			*pReturnPosX = kInstPos.x;
			*pReturnPosY = kInstPos.y;
			*pdwTextColor = pkInst->GetNameColor();
			return true;
		}
	}

	m_AtlasMarkInfoVectorIterator = m_AtlasNPCInfoVector.begin();
	while (m_AtlasMarkInfoVectorIterator != m_AtlasNPCInfoVector.end())
	{
		TAtlasMarkInfo & rAtlasMarkInfo = *m_AtlasMarkInfoVectorIterator;
		const bool bOre = __IsAtlasOreVnum(rAtlasMarkInfo.mobVnum);
		if (bOre)
		{
			if (IsAtlasFilterHidden(ATLAS_FILTER_ORE))
			{
				++m_AtlasMarkInfoVectorIterator;
				continue;
			}
		}
		else if (IsAtlasFilterHidden(ATLAS_FILTER_NPC))
		{
			++m_AtlasMarkInfoVectorIterator;
			continue;
		}

		if (rAtlasMarkInfo.m_fX-fCheckWidth/2<fRealX && rAtlasMarkInfo.m_fX+fCheckWidth>fRealX &&
			rAtlasMarkInfo.m_fY-fCheckWidth/2<fRealY && rAtlasMarkInfo.m_fY+fCheckHeight>fRealY)
		{
			rReturnString = rAtlasMarkInfo.m_strText;
			*pReturnPosX = rAtlasMarkInfo.m_fX;
			*pReturnPosY = rAtlasMarkInfo.m_fY;
			*pdwTextColor = CInstanceBase::GetIndexedNameColor(CInstanceBase::NAMECOLOR_NPC);//m_MarkTypeToColorMap[rAtlasMarkInfo.m_byType];
			return true;
		}
		++m_AtlasMarkInfoVectorIterator;
	}

#ifdef ENABLE_DUNGEON_BOSS_ICON_IN_MAP
	if (!IsAtlasFilterHidden(ATLAS_FILTER_LEADER))
	{
		m_AtlasMarkInfoVectorIterator = m_AtlasDungeonInfoVector.begin();
		while (m_AtlasMarkInfoVectorIterator != m_AtlasDungeonInfoVector.end())
		{
			TAtlasMarkInfo& rAtlasMarkInfo = *m_AtlasMarkInfoVectorIterator;

			if (rAtlasMarkInfo.m_fX - fCheckWidth / 2 < fRealX && rAtlasMarkInfo.m_fX + fCheckWidth > fRealX &&
				rAtlasMarkInfo.m_fY - fCheckWidth / 2 < fRealY && rAtlasMarkInfo.m_fY + fCheckHeight > fRealY)
			{
				rReturnString = rAtlasMarkInfo.m_strText;
				*pReturnPosX = rAtlasMarkInfo.m_fX;
				*pReturnPosY = rAtlasMarkInfo.m_fY;
				*pdwTextColor = CInstanceBase::GetIndexedNameColor(CInstanceBase::NAMECOLOR_METIN);
				return true;
			}
			++m_AtlasMarkInfoVectorIterator;
		}
	}
#endif

#ifdef USE_BOSS_MARK_ON_ATLAS
	if (!IsAtlasFilterHidden(ATLAS_FILTER_LEADER))
	{
		m_AtlasMarkInfoVectorIterator = m_AtlasBossInfoVector.begin();
		while (m_AtlasMarkInfoVectorIterator != m_AtlasBossInfoVector.end())
		{
			TAtlasMarkInfo& rAtlasMarkInfo = *m_AtlasMarkInfoVectorIterator;

			if (rAtlasMarkInfo.m_fX - fCheckWidth / 2 < fRealX && rAtlasMarkInfo.m_fX + fCheckWidth > fRealX &&
				rAtlasMarkInfo.m_fY - fCheckWidth / 2 < fRealY && rAtlasMarkInfo.m_fY + fCheckHeight > fRealY)
			{
				rReturnString = rAtlasMarkInfo.m_strText;
				*pReturnPosX = rAtlasMarkInfo.m_fX;
				*pReturnPosY = rAtlasMarkInfo.m_fY;
#ifdef ENABLE_DUNGEON_BOSS_ICON_IN_MAP
				*pdwRegenInterval = (DWORD)rAtlasMarkInfo.regenInterval;
				if (rAtlasMarkInfo.dwRegenEndTime > (DWORD)::time(NULL))
					*pdwRemaining = (DWORD)(rAtlasMarkInfo.dwRegenEndTime - (DWORD)::time(NULL));
				else
					*pdwRemaining = 0;
				*isBoss = true;
#endif
				*pdwTextColor = CInstanceBase::GetIndexedNameColor(CInstanceBase::NAMECOLOR_METIN);
				return true;
			}
			++m_AtlasMarkInfoVectorIterator;
		}
	}
#endif

	// Metin Stones tooltip (GM only)
	if (m_bShowAtlasMetinStones && !IsAtlasFilterHidden(ATLAS_FILTER_STONE))
	{
		m_AtlasMarkInfoVectorIterator = m_AtlasMetinInfoVector.begin();
		while (m_AtlasMarkInfoVectorIterator != m_AtlasMetinInfoVector.end())
		{
			TAtlasMarkInfo& rAtlasMarkInfo = *m_AtlasMarkInfoVectorIterator;

			if (rAtlasMarkInfo.m_fX - fCheckWidth / 2 < fRealX && rAtlasMarkInfo.m_fX + fCheckWidth > fRealX &&
				rAtlasMarkInfo.m_fY - fCheckWidth / 2 < fRealY && rAtlasMarkInfo.m_fY + fCheckHeight > fRealY)
			{
				rReturnString = rAtlasMarkInfo.m_strText;
				*pReturnPosX = rAtlasMarkInfo.m_fX;
				*pReturnPosY = rAtlasMarkInfo.m_fY;
				*pdwTextColor = CInstanceBase::GetIndexedNameColor(CInstanceBase::NAMECOLOR_METIN);
				return true;
			}
			++m_AtlasMarkInfoVectorIterator;
		}
	}

	m_AtlasMarkInfoVectorIterator = m_AtlasWarpInfoVector.begin();
	while (m_AtlasMarkInfoVectorIterator != m_AtlasWarpInfoVector.end())
	{
		TAtlasMarkInfo & rAtlasMarkInfo = *m_AtlasMarkInfoVectorIterator;
		if (!IsAtlasFilterHidden(ATLAS_FILTER_WARP) &&
			rAtlasMarkInfo.m_fX-fCheckWidth/2<fRealX && rAtlasMarkInfo.m_fX+fCheckWidth>fRealX &&
			rAtlasMarkInfo.m_fY-fCheckWidth/2<fRealY && rAtlasMarkInfo.m_fY+fCheckHeight>fRealY)
		{
			rReturnString = rAtlasMarkInfo.m_strText;
			*pReturnPosX = rAtlasMarkInfo.m_fX;
			*pReturnPosY = rAtlasMarkInfo.m_fY;
			*pdwTextColor = CInstanceBase::GetIndexedNameColor(CInstanceBase::NAMECOLOR_WARP);//m_MarkTypeToColorMap[rAtlasMarkInfo.m_byType];
			return true;
		}
		++m_AtlasMarkInfoVectorIterator;
	}

	m_AtlasMarkInfoVectorIterator = m_AtlasWayPointInfoVector.begin();
	while (m_AtlasMarkInfoVectorIterator != m_AtlasWayPointInfoVector.end())
	{
		TAtlasMarkInfo & rAtlasMarkInfo = *m_AtlasMarkInfoVectorIterator;
		if (!IsAtlasFilterHidden(ATLAS_FILTER_MARK) &&
			rAtlasMarkInfo.m_fScreenX > 0.0f &&
			rAtlasMarkInfo.m_fScreenY > 0.0f &&
			rAtlasMarkInfo.m_fX-fCheckWidth/2<fRealX && rAtlasMarkInfo.m_fX+fCheckWidth>fRealX &&
			rAtlasMarkInfo.m_fY-fCheckWidth/2<fRealY && rAtlasMarkInfo.m_fY+fCheckHeight>fRealY)
		{
			rReturnString = rAtlasMarkInfo.m_strText;
			*pReturnPosX = rAtlasMarkInfo.m_fX;
			*pReturnPosY = rAtlasMarkInfo.m_fY;
			*pdwTextColor = CInstanceBase::GetIndexedNameColor(CInstanceBase::NAMECOLOR_WAYPOINT);//m_MarkTypeToColorMap[rAtlasMarkInfo.m_byType];
			return true;
		}
		++m_AtlasMarkInfoVectorIterator;
	}

	if (!IsAtlasFilterHidden(ATLAS_FILTER_GUILD))
	{
		TGuildAreaInfoVector::iterator itor = m_GuildAreaInfoVector.begin();
		for (; itor!=m_GuildAreaInfoVector.end(); ++itor)
		{
			TGuildAreaInfo & rInfo = *itor;
			if (fScreenX - m_fAtlasScreenX >= rInfo.fsxRender)
			if (fScreenY - m_fAtlasScreenY >= rInfo.fsyRender)
			if (fScreenX - m_fAtlasScreenX <= rInfo.fexRender)
			if (fScreenY - m_fAtlasScreenY <= rInfo.feyRender)
			{
				if (CPythonGuild::Instance().GetGuildName(rInfo.dwGuildID, &rReturnString))
				{
					*pdwGuildID = rInfo.dwGuildID;
				}
				else
				{
					rReturnString = "empty_guild_area";
				}

				*pReturnPosX = rInfo.lx + rInfo.lwidth/2;
				*pReturnPosY = rInfo.ly + rInfo.lheight/2;
				*pdwTextColor = CInstanceBase::GetIndexedNameColor(CInstanceBase::NAMECOLOR_PARTY);
				return true;
			}
		}
	}

	return false;
}

bool CPythonMiniMap::GetAtlasSize(float * pfSizeX, float * pfSizeY)
{
	CPythonBackground& rkBG=CPythonBackground::Instance();
	if (!rkBG.IsMapOutdoor())
		return false;

	*pfSizeX = m_fAtlasImageSizeX;
	*pfSizeY = m_fAtlasImageSizeY;

	return true;
}

// Atlas
//////////////////////////////////////////////////////////////////////////

//////////////////////////////////////////////////////////////////////////
// WayPoint
void CPythonMiniMap::AddWayPoint(BYTE byType, DWORD dwID, float fX, float fY, std::string strText, DWORD dwChrVID)
{
	m_AtlasMarkInfoVectorIterator = m_AtlasWayPointInfoVector.begin();
	while (m_AtlasMarkInfoVectorIterator != m_AtlasWayPointInfoVector.end())
	{
		TAtlasMarkInfo & rAtlasMarkInfo = *m_AtlasMarkInfoVectorIterator;
		if (rAtlasMarkInfo.m_dwID == dwID)
			return;
		++m_AtlasMarkInfoVectorIterator;
	}

	TAtlasMarkInfo aAtlasMarkInfo;
	aAtlasMarkInfo.m_byType = byType;
	aAtlasMarkInfo.m_dwID = dwID;
	aAtlasMarkInfo.m_fX = fX;
	aAtlasMarkInfo.m_fY = fY;
	aAtlasMarkInfo.m_fScreenX = 0.0f;
	aAtlasMarkInfo.m_fScreenY = 0.0f;
	aAtlasMarkInfo.m_fMiniMapX = 0.0f;
	aAtlasMarkInfo.m_fMiniMapY = 0.0f;
	aAtlasMarkInfo.m_strText = strText;
	aAtlasMarkInfo.m_dwChrVID = dwChrVID;
	__UpdateWayPoint(&aAtlasMarkInfo, fX, fY);
	m_AtlasWayPointInfoVector.push_back(aAtlasMarkInfo);

}

void CPythonMiniMap::RemoveWayPoint(DWORD dwID)
{
	m_AtlasMarkInfoVectorIterator = m_AtlasWayPointInfoVector.begin();
	while (m_AtlasMarkInfoVectorIterator != m_AtlasWayPointInfoVector.end())
	{
		TAtlasMarkInfo & rAtlasMarkInfo = *m_AtlasMarkInfoVectorIterator;
		if (rAtlasMarkInfo.m_dwID == dwID)
		{
			m_AtlasMarkInfoVectorIterator = m_AtlasWayPointInfoVector.erase(m_AtlasMarkInfoVectorIterator);
			return;
		}
		++m_AtlasMarkInfoVectorIterator;
	}
}

bool CPythonMiniMap::__GetWayPoint(DWORD dwID, TAtlasMarkInfo ** ppkInfo)
{
	TAtlasMarkInfoVectorIterator itor = m_AtlasWayPointInfoVector.begin();
	for (; itor != m_AtlasWayPointInfoVector.end(); ++itor)
	{
		TAtlasMarkInfo & rInfo = *itor;
		if (dwID == rInfo.m_dwID)
		{
			*ppkInfo = &rInfo;
			return true;
		}
	}

	return false;
}

void CPythonMiniMap::__UpdateWayPoint(TAtlasMarkInfo * pkInfo, int ix, int iy)
{
	pkInfo->m_fX = float(ix);
	pkInfo->m_fY = float(iy);
	pkInfo->m_fScreenX = pkInfo->m_fX / m_fAtlasMaxX * m_fAtlasImageSizeX;
	pkInfo->m_fScreenY = pkInfo->m_fY / m_fAtlasMaxY * m_fAtlasImageSizeY;
}

// WayPoint
//////////////////////////////////////////////////////////////////////////

void CPythonMiniMap::__RenderWayPointMark(int ixCenter, int iyCenter)
{
	int iNum = (ELTimer_GetMSec() / 67) % WAYPOINT_IMAGE_COUNT;

	CGraphicImageInstance & rInstance = m_WayPointGraphicImageInstances[iNum];
	rInstance.SetPosition(ixCenter - rInstance.GetWidth()/2, iyCenter - rInstance.GetHeight()/2);
	rInstance.Render();
}

void CPythonMiniMap::__RenderMiniWayPointMark(int ixCenter, int iyCenter)
{
	int iNum = (ELTimer_GetMSec() / 67) % MINI_WAYPOINT_IMAGE_COUNT;

	CGraphicImageInstance & rInstance = m_MiniWayPointGraphicImageInstances[iNum];
	rInstance.SetPosition(ixCenter - rInstance.GetWidth()/2, iyCenter - rInstance.GetHeight()/2);
	rInstance.Render();
}

void CPythonMiniMap::__RenderTargetMark(int ixCenter, int iyCenter)
{
	int iNum = (ELTimer_GetMSec() / 80) % TARGET_MARK_IMAGE_COUNT;

	CGraphicImageInstance & rInstance = m_TargetMarkGraphicImageInstances[iNum];
	rInstance.SetPosition(ixCenter - rInstance.GetWidth()/2, iyCenter - rInstance.GetHeight()/2);
	rInstance.Render();
}

void CPythonMiniMap::AddSignalPoint(float fX, float fY)
{
	static unsigned int g_id = 255;

	TSignalPoint sp;
	sp.id = g_id;
	sp.v2Pos.x = fX;
	sp.v2Pos.y = fY;

	m_SignalPointVector.push_back(sp);

	AddWayPoint(TYPE_WAYPOINT, g_id, fX, fY, "");

	g_id++;
}

void CPythonMiniMap::ClearAllSignalPoint()
{
	for(auto it = m_SignalPointVector.begin();it!=m_SignalPointVector.end();++it)
	{
		RemoveWayPoint(it->id);
	}
	m_SignalPointVector.clear();
}

void CPythonMiniMap::RegisterAtlasWindow(PyObject* poHandler)
{
	m_poHandler = poHandler;
}

void CPythonMiniMap::UnregisterAtlasWindow()
{
	m_poHandler = 0;
}

void CPythonMiniMap::OpenAtlasWindow()
{
	if (m_poHandler)
	{
		PyCallClassMemberFunc(m_poHandler,"Show", Py_BuildValue("()"));
	}
}

void CPythonMiniMap::SetAtlasCenterPosition(int x, int y)
{
	if (m_poHandler)
	{
		//int sw = UI::CWindowManager::Instance().GetScreenWidth();
		//int sh = UI::CWindowManager::Instance().GetScreenHeight();
		//PyCallClassMemberFunc(m_poHandler,"SetPosition", Py_BuildValue("(ii)",sw/2+x,sh/2+y));
		PyCallClassMemberFunc(m_poHandler,"SetCenterPositionAdjust", Py_BuildValue("(ii)",x,y));
	}
}

bool CPythonMiniMap::IsAtlas()
{
	return m_bAtlas;
}

void CPythonMiniMap::ShowAtlas()
{
	m_bShowAtlas=true;
}

void CPythonMiniMap::HideAtlas()
{
	m_bShowAtlas=false;
}

bool CPythonMiniMap::CanShowAtlas()
{
	return m_bShowAtlas;
}

// GM Atlas Functions
void CPythonMiniMap::ShowAtlasMetinStones()
{
	m_bShowAtlasMetinStones = true;
}

void CPythonMiniMap::HideAtlasMetinStones()
{
	m_bShowAtlasMetinStones = false;
}

bool CPythonMiniMap::IsShowAtlasMetinStones()
{
	return m_bShowAtlasMetinStones;
}

void CPythonMiniMap::ShowAtlasPlayers()
{
	m_bShowAtlasPlayers = true;
}

void CPythonMiniMap::HideAtlasPlayers()
{
	m_bShowAtlasPlayers = false;
}

bool CPythonMiniMap::IsShowAtlasPlayers()
{
	return m_bShowAtlasPlayers;
}

void CPythonMiniMap::SetAtlasFilter(DWORD dwFilter)
{
	m_dwAtlasFilter = dwFilter;
}

DWORD CPythonMiniMap::GetAtlasFilter() const
{
	return m_dwAtlasFilter;
}

bool CPythonMiniMap::IsAtlasFilterHidden(DWORD dwFilterBit) const
{
	return (m_dwAtlasFilter & dwFilterBit) != 0;
}

bool CPythonMiniMap::CanShow()
{
	return m_bShow;
}

void CPythonMiniMap::Show()
{
	m_bShow=true;
}

void CPythonMiniMap::Hide()
{
	m_bShow=false;
}

void CPythonMiniMap::__Initialize()
{
	m_poHandler = 0;

	SetMiniMapSize(128.0f, 128.0f);

	m_fScale = 2.0f;

#if defined(__BL_MINIMAP_SMOOTH_ZOOM__)
	m_fTargetZoom = m_fScale;
	m_dwZoomBeginTime = 0;
	m_dwZoomEndTime = 0;
#endif

	m_fCenterX = m_fWidth * 0.5f;
	m_fCenterY = m_fHeight * 0.5f;

	m_fScreenX = 0.0f;
	m_fScreenY = 0.0f;

	m_fAtlasScreenX = 0.0f;
	m_fAtlasScreenY = 0.0f;

	m_dwAtlasBaseX = 0;
	m_dwAtlasBaseY = 0;

	m_fAtlasMaxX = 0.0f;
	m_fAtlasMaxY = 0.0f;

	m_fAtlasImageSizeX = 0.0f;
	m_fAtlasImageSizeY = 0.0f;

#ifdef ENABLE_ATLAS_SCALE
	m_fAtlasScaleX = 1.0f;
	m_fAtlasScaleY = 1.0f;
	m_fAtlasOriginalSizeX = 0.0f;
	m_fAtlasOriginalSizeY = 0.0f;
#endif

	m_bAtlas = false;

	m_bShow = false;
	m_bShowAtlas = false;
	m_bRenderAtlasImage = true;
	m_bShowAtlasMetinStones = false;
	m_bShowAtlasPlayers = false;
	m_dwAtlasFilter = 0;

	MatrixIdentity(&m_matIdentity);
	MatrixIdentity(&m_matWorld);
	MatrixIdentity(&m_matMiniMapCover);
	MatrixIdentity(&m_matWorldAtlas);
}

void CPythonMiniMap::Destroy()
{
	ClearAllSignalPoint();
	m_poHandler = 0;

	m_VertexBuffer.Destroy();
	m_IndexBuffer.Destroy();

	m_PlayerMark.Destroy();

	m_MiniMapFilterGraphicImageInstance.Destroy();
	m_MiniMapCameraraphicImageInstance.Destroy();

#ifdef __AUTO_HUNT__
	if (!m_MiniMapAutoHuntRange.IsEmpty())
		m_MiniMapAutoHuntRange.Destroy();
	if (!m_MiniMapAutoHuntStartPoint.IsEmpty())
		m_MiniMapAutoHuntStartPoint.Destroy();
#endif

	m_AtlasWayPointInfoVector.clear();
	m_AtlasImageInstance.Destroy();
	m_AtlasPlayerMark.Destroy();
	m_WhiteMark.Destroy();
	m_BossMark.Destroy();
#ifdef ENABLE_DUNGEON_BOSS_ICON_IN_MAP
	m_DungeonMark.Destroy();
#endif

	for (int i = 0; i < MINI_WAYPOINT_IMAGE_COUNT; ++i)
		m_MiniWayPointGraphicImageInstances[i].Destroy();
	for (int j = 0; j < WAYPOINT_IMAGE_COUNT; ++j)
		m_WayPointGraphicImageInstances[j].Destroy();
	for (int k = 0; k < TARGET_MARK_IMAGE_COUNT; ++k)
		m_TargetMarkGraphicImageInstances[k].Destroy();

	m_GuildAreaFlagImageInstance.Destroy();
	
#if defined(__BL_BATTLE_ROYALE__)
	m_AtlasRedCircleImageInstance.Destroy();
	m_AtlasWhiteCircleImageInstance.Destroy();
#endif

	__Initialize();
}

CPythonMiniMap::CPythonMiniMap()
{
	__Initialize();
}

CPythonMiniMap::~CPythonMiniMap()
{
	Destroy();
}

#ifdef ENABLE_ATLAS_SCALE
void CPythonMiniMap::SetAtlasScale(float fx, float fy)
{
	m_fAtlasScaleX = fx;
	m_fAtlasScaleY = fy;

	m_AtlasImageInstance.SetScale(fx, fy);

	m_fAtlasImageSizeX = m_fAtlasOriginalSizeX * fx;
	m_fAtlasImageSizeY = m_fAtlasOriginalSizeY * fy;

	// Recalculate all marker positions with new scale
	UpdateAtlasMarkerPositions();
}

void CPythonMiniMap::UpdateAtlasMarkerPositions()
{
	// Update NPC marker positions
	for (TAtlasMarkInfoVector::iterator it = m_AtlasNPCInfoVector.begin(); it != m_AtlasNPCInfoVector.end(); ++it)
	{
		TAtlasMarkInfo& rInfo = *it;
		rInfo.m_fScreenX = rInfo.m_fX / m_fAtlasMaxX * m_fAtlasImageSizeX - (float)m_WhiteMark.GetWidth() / 2.0f;
		rInfo.m_fScreenY = rInfo.m_fY / m_fAtlasMaxY * m_fAtlasImageSizeY - (float)m_WhiteMark.GetHeight() / 2.0f;
	}

	// Update Warp marker positions
	for (TAtlasMarkInfoVector::iterator it = m_AtlasWarpInfoVector.begin(); it != m_AtlasWarpInfoVector.end(); ++it)
	{
		TAtlasMarkInfo& rInfo = *it;
		rInfo.m_fScreenX = rInfo.m_fX / m_fAtlasMaxX * m_fAtlasImageSizeX - (float)m_WhiteMark.GetWidth() / 2.0f;
		rInfo.m_fScreenY = rInfo.m_fY / m_fAtlasMaxY * m_fAtlasImageSizeY - (float)m_WhiteMark.GetHeight() / 2.0f;
	}

	// Update Metin marker positions
	for (TAtlasMarkInfoVector::iterator it = m_AtlasMetinInfoVector.begin(); it != m_AtlasMetinInfoVector.end(); ++it)
	{
		TAtlasMarkInfo& rInfo = *it;
		rInfo.m_fScreenX = rInfo.m_fX / m_fAtlasMaxX * m_fAtlasImageSizeX - (float)m_WhiteMark.GetWidth() / 2.0f;
		rInfo.m_fScreenY = rInfo.m_fY / m_fAtlasMaxY * m_fAtlasImageSizeY - (float)m_WhiteMark.GetHeight() / 2.0f;
	}

	// Update WayPoint marker positions
	for (TAtlasMarkInfoVector::iterator it = m_AtlasWayPointInfoVector.begin(); it != m_AtlasWayPointInfoVector.end(); ++it)
	{
		TAtlasMarkInfo& rInfo = *it;
		rInfo.m_fScreenX = rInfo.m_fX / m_fAtlasMaxX * m_fAtlasImageSizeX;
		rInfo.m_fScreenY = rInfo.m_fY / m_fAtlasMaxY * m_fAtlasImageSizeY;
	}

#ifdef USE_BOSS_MARK_ON_ATLAS
	// Update Boss marker positions
	for (TAtlasMarkInfoVector::iterator it = m_AtlasBossInfoVector.begin(); it != m_AtlasBossInfoVector.end(); ++it)
	{
		TAtlasMarkInfo& rInfo = *it;
		rInfo.m_fScreenX = rInfo.m_fX / m_fAtlasMaxX * m_fAtlasImageSizeX - (float)m_BossMark.GetWidth() / 2.0f;
		rInfo.m_fScreenY = rInfo.m_fY / m_fAtlasMaxY * m_fAtlasImageSizeY - (float)m_BossMark.GetHeight() / 2.0f;
	}
#endif
}

void CPythonMiniMap::ResetAtlasScale()
{
	SetAtlasScale(1.0f, 1.0f);
}

void CPythonMiniMap::GetAtlasScale(float* pfx, float* pfy)
{
	*pfx = m_fAtlasScaleX;
	*pfy = m_fAtlasScaleY;
}

void CPythonMiniMap::GetAtlasOriginalSize(float* pfx, float* pfy)
{
	*pfx = m_fAtlasOriginalSizeX;
	*pfy = m_fAtlasOriginalSizeY;
}
#endif

// Tile-based atlas support
void CPythonMiniMap::SetAtlasImageVisible(bool bVisible)
{
	m_bRenderAtlasImage = bVisible;
}

void CPythonMiniMap::SetAtlasPixelSize(float fWidth, float fHeight)
{
	m_fAtlasImageSizeX = fWidth;
	m_fAtlasImageSizeY = fHeight;
#ifdef ENABLE_ATLAS_SCALE
	m_fAtlasOriginalSizeX = fWidth;
	m_fAtlasOriginalSizeY = fHeight;
	m_fAtlasScaleX = 1.0f;
	m_fAtlasScaleY = 1.0f;
#endif
	m_bAtlas = (fWidth > 0.0f && fHeight > 0.0f);

#ifdef ENABLE_ATLAS_SCALE
	UpdateAtlasMarkerPositions();
#endif
}

void CPythonMiniMap::GetTerrainCount(short* psCountX, short* psCountY)
{
	CPythonBackground& rkBG = CPythonBackground::Instance();
	if (!rkBG.IsMapOutdoor())
	{
		*psCountX = 0;
		*psCountY = 0;
		return;
	}
	CMapOutdoor& rkMap = rkBG.GetMapOutdoorRef();
	rkMap.GetTerrainCount(psCountX, psCountY);
}

#if defined(__BL_BATTLE_ROYALE__)
void CPythonMiniMap::CreateBattleRoyaleElectricField()
{
	CGraphicImage* pImage = (CGraphicImage*)CResourceManager::Instance().GetResourcePointer(PythonBattleRoyaleManager::Instance().GetAtlasElectricFieldImagePath().c_str());
	m_AtlasRedCircleImageInstance.SetImagePointer(pImage);
	m_AtlasRedCircleImageInstance.SetDiffuseColor(1.0f, 0.0f, 0.0f, 1.0f);
	m_AtlasWhiteCircleImageInstance.SetImagePointer(pImage);
}

void CPythonMiniMap::UpdateBattleRoyaleElectricField()
{
	if (PythonBattleRoyaleManager::Instance().GetRedCirclePos().w > 0.0f)
	{
		const float fScale = PythonBattleRoyaleManager::Instance().GetRedCirclePos().w * 100.0f / m_fAtlasMaxX * m_fAtlasImageSizeX / PythonBattleRoyaleManager::Instance().GetUnknown0();
		m_AtlasRedCircleImageInstance.SetScale(fScale, fScale);

		const float fX = PythonBattleRoyaleManager::Instance().GetRedCirclePos().x * 100.0f / m_fAtlasMaxX * m_fAtlasImageSizeX - m_AtlasRedCircleImageInstance.GetWidth() * fScale * 0.5f;
		const float fY = PythonBattleRoyaleManager::Instance().GetRedCirclePos().y * 100.0f / m_fAtlasMaxY * m_fAtlasImageSizeY - m_AtlasRedCircleImageInstance.GetHeight() * fScale * 0.5f;
		m_AtlasRedCircleImageInstance.SetPosition(fX, fY);
	}

	if (PythonBattleRoyaleManager::Instance().GetWhiteCirclePos().w > 0.0f)
	{
		const float fScale = PythonBattleRoyaleManager::Instance().GetWhiteCirclePos().w * 100.0f / m_fAtlasMaxX * m_fAtlasImageSizeX / PythonBattleRoyaleManager::Instance().GetUnknown0();
		m_AtlasWhiteCircleImageInstance.SetScale(fScale, fScale);
		
		const float fX = PythonBattleRoyaleManager::Instance().GetWhiteCirclePos().x * 100.0f / m_fAtlasMaxX * m_fAtlasImageSizeX - m_AtlasWhiteCircleImageInstance.GetWidth() * fScale * 0.5f;
		const float fY = PythonBattleRoyaleManager::Instance().GetWhiteCirclePos().y * 100.0f / m_fAtlasMaxY * m_fAtlasImageSizeY - m_AtlasWhiteCircleImageInstance.GetHeight() * fScale * 0.5f;
		m_AtlasWhiteCircleImageInstance.SetPosition(fX, fY);
	}
}

void CPythonMiniMap::RenderBattleRoyaleElectricField()
{
#if defined(__BL_CLIP_MASK__)
	CGraphicImage* pAtlasImage = m_AtlasImageInstance.GetGraphicImagePointer();
	if (!pAtlasImage)
		return;

	RECT r = pAtlasImage->GetRectReference();
#endif

	const float fLocalWhiteX = m_AtlasWhiteCircleImageInstance.GetPositionX();
	const float fLocalWhiteY = m_AtlasWhiteCircleImageInstance.GetPositionY();
	const float fLocalRedX = m_AtlasRedCircleImageInstance.GetPositionX();
	const float fLocalRedY = m_AtlasRedCircleImageInstance.GetPositionY();

	if (PythonBattleRoyaleManager::Instance().GetWhiteCirclePos().w > 0.0f)
	{
		m_AtlasWhiteCircleImageInstance.SetPosition(m_fAtlasScreenX + fLocalWhiteX, m_fAtlasScreenY + fLocalWhiteY);
#if defined(__BL_CLIP_MASK__)
		m_AtlasWhiteCircleImageInstance.Render(&r);
#else
		m_AtlasWhiteCircleImageInstance.Render();
#endif
		m_AtlasWhiteCircleImageInstance.SetPosition(fLocalWhiteX, fLocalWhiteY);
	}

	if (PythonBattleRoyaleManager::Instance().GetRedCirclePos().w > 0.0f)
	{
		m_AtlasRedCircleImageInstance.SetPosition(m_fAtlasScreenX + fLocalRedX, m_fAtlasScreenY + fLocalRedY);
#if defined(__BL_CLIP_MASK__)
		m_AtlasRedCircleImageInstance.Render(&r);
#else
		m_AtlasRedCircleImageInstance.Render();
#endif
		m_AtlasRedCircleImageInstance.SetPosition(fLocalRedX, fLocalRedY);
	}
}
#endif

#ifdef __AUTO_HUNT__
void CPythonMiniMap::ChangeAutoHuntRange(float fVal)
{
	m_fAutoHuntImageRadius = fVal + 40.0;
	__SetPosition();
}
#endif
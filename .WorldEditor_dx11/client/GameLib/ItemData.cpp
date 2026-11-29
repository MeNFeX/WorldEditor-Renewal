#include "StdAfx.h"
#include "../eterLib/ResourceManager.h"

#include "ItemData.h"
#ifdef ENABLE_AURA_SYSTEM
#include "../EffectLib/EffectManager.h"
#endif
CDynamicPool<CItemData>		CItemData::ms_kPool;

extern DWORD GetDefaultCodePage();

CItemData* CItemData::New()
{
	return ms_kPool.Alloc();
}

void CItemData::Delete(CItemData* pkItemData)
{
	pkItemData->Clear();
	ms_kPool.Free(pkItemData);
}

void CItemData::DestroySystem()
{
	ms_kPool.Destroy();
}

CGraphicThing * CItemData::GetModelThing()
{
	return m_pModelThing;
}

CGraphicThing * CItemData::GetSubModelThing()
{
	if (m_pSubModelThing)
		return m_pSubModelThing;
	else
		return m_pModelThing;
}

CGraphicThing * CItemData::GetDropModelThing()
{
	return m_pDropModelThing;
}

CGraphicSubImage * CItemData::GetIconImage()
{
	if(m_pIconImage == NULL && m_strIconFileName.empty() == false)
		__SetIconImage(m_strIconFileName.c_str());
	return m_pIconImage;
}

DWORD CItemData::GetLODModelThingCount()
{
	return m_pLODModelThingVector.size();
}

BOOL CItemData::GetLODModelThingPointer(DWORD dwIndex, CGraphicThing ** ppModelThing)
{
	if (dwIndex >= m_pLODModelThingVector.size())
		return FALSE;

	*ppModelThing = m_pLODModelThingVector[dwIndex];

	return TRUE;
}

DWORD CItemData::GetAttachingDataCount()
{
	return m_AttachingDataVector.size();
}

BOOL CItemData::GetCollisionDataPointer(DWORD dwIndex, const NRaceData::TAttachingData ** c_ppAttachingData)
{
	if (dwIndex >= GetAttachingDataCount())
		return FALSE;

	if (NRaceData::ATTACHING_DATA_TYPE_COLLISION_DATA != m_AttachingDataVector[dwIndex].dwType)
		return FALSE;

	*c_ppAttachingData = &m_AttachingDataVector[dwIndex];
	return TRUE;
}

BOOL CItemData::GetAttachingDataPointer(DWORD dwIndex, const NRaceData::TAttachingData ** c_ppAttachingData)
{
	if (dwIndex >= GetAttachingDataCount())
		return FALSE;

	*c_ppAttachingData = &m_AttachingDataVector[dwIndex];
	return TRUE;
}

void CItemData::SetSummary(const std::string& c_rstSumm)
{
	m_strSummary=c_rstSumm;
}

void CItemData::SetDescription(const std::string& c_rstDesc)
{
	m_strDescription=c_rstDesc;
}

void CItemData::SetRed(const std::string& c_rstKirmizi)
{
	m_strRed=c_rstKirmizi;
}
void CItemData::SetBlue(const std::string& c_rstMavi)
{
	m_strBlue=c_rstMavi;
}
void CItemData::SetGreen(const std::string& c_rstYesil)
{
	m_strGreen=c_rstYesil;
}
void CItemData::SetYellow(const std::string& c_rstSari)
{
	m_strYellow=c_rstSari;
}
void CItemData::SetOrange(const std::string& c_rstTuruncu)
{
	m_strOrange=c_rstTuruncu;
}
void CItemData::SetPink(const std::string& c_rstPembe)
{
	m_strPink=c_rstPembe;
}
void CItemData::SetPurple(const std::string& c_rstMor)
{
	m_strPurple=c_rstMor;
}

/*
BOOL CItemData::LoadItemData(const char * c_szFileName)
{
	CTextFileLoader TextFileLoader;

	if (!TextFileLoader.Load(c_szFileName))
	{
		//Lognf(1, "CItemData::LoadItemData(c_szFileName=%s) - FAILED", c_szFileName);
		return FALSE;
	}

	TextFileLoader.SetTop();

	TextFileLoader.GetTokenString("modelfilename", &m_strModelFileName);
	TextFileLoader.GetTokenString("submodelfilename", &m_strSubModelFileName);
	TextFileLoader.GetTokenString("dropmodelfilename", &m_strDropModelFileName);
	TextFileLoader.GetTokenString("iconimagefilename", &m_strIconFileName);

	char szDescriptionKey[32+1];
	_snprintf(szDescriptionKey, 32, "%ddescription", GetDefaultCodePage());
	if (!TextFileLoader.GetTokenString(szDescriptionKey, &m_strDescription))
	{
		TextFileLoader.GetTokenString("description", &m_strDescription);
	}

	// LOD Model File Name List
	CTokenVector * pLODModelList;
	if (TextFileLoader.GetTokenVector("lodmodellist", &pLODModelList))
	{
		m_strLODModelFileNameVector.clear();
		m_strLODModelFileNameVector.resize(pLODModelList->size());

		for (DWORD i = 0; i < pLODModelList->size(); ++i)
		{
			m_strLODModelFileNameVector[i] = pLODModelList->at(0);
		}
	}

	// Attaching Data
	// Item �� Attaching Data �ϴ� ����.
//	if (TextFileLoader.SetChildNode("attachingdata"))
//	{
//		if (!NRaceData::LoadAttachingData(TextFileLoader, &m_AttachingDataVector))
//			return FALSE;
//
//		TextFileLoader.SetParentNode();
//	}

	__LoadFiles();

	return TRUE;
}
*/
void CItemData::SetDefaultItemData(const char * c_szIconFileName, const char * c_szModelFileName)
{
	if(c_szModelFileName)
	{
		m_strModelFileName = c_szModelFileName;
		m_strDropModelFileName = c_szModelFileName;
	}
	else
	{
		m_strModelFileName = "";
		m_strDropModelFileName = "d:/ymir work/item/etc/item_bag.gr2";
	}
	m_strIconFileName = c_szIconFileName;

	m_strSubModelFileName = "";
	m_strDescription = "";
	m_strSummary = "";
	m_strRed = "";
	m_strBlue = "";
	m_strGreen = "";
	m_strYellow = "";
	m_strOrange = "";
	m_strPink = "";
	m_strPurple = "";
	memset(m_ItemTable.alSockets, 0, sizeof(m_ItemTable.alSockets));

	__LoadFiles();
}

void CItemData::__LoadFiles()
{
	// Model File Name
	if (!m_strModelFileName.empty())
		m_pModelThing = (CGraphicThing *)CResourceManager::Instance().GetResourcePointer(m_strModelFileName.c_str());

	if (!m_strSubModelFileName.empty())
		m_pSubModelThing = (CGraphicThing *)CResourceManager::Instance().GetResourcePointer(m_strSubModelFileName.c_str());

	if (!m_strDropModelFileName.empty())
		m_pDropModelThing = (CGraphicThing *)CResourceManager::Instance().GetResourcePointer(m_strDropModelFileName.c_str());


	if (!m_strLODModelFileNameVector.empty())
	{
		m_pLODModelThingVector.clear();
		m_pLODModelThingVector.resize(m_strLODModelFileNameVector.size());

		for (DWORD i = 0; i < m_strLODModelFileNameVector.size(); ++i)
		{
			const std::string & c_rstrLODModelFileName = m_strLODModelFileNameVector[i];
			m_pLODModelThingVector[i] = (CGraphicThing *)CResourceManager::Instance().GetResourcePointer(c_rstrLODModelFileName.c_str());
		}
	}
}

#define ENABLE_LOAD_ALTER_ITEMICON
void CItemData::__SetIconImage(const char * c_szFileName)
{
	if (!CResourceManager::Instance().IsFileExist(c_szFileName, __FUNCTION__))
	{
		TraceError("%s not found. CItemData::__SetIconImage",c_szFileName);
		m_pIconImage = NULL;
#ifdef ENABLE_LOAD_ALTER_ITEMICON
		static const char* c_szAlterIconImage = "icon/item/27995.tga";
		if (CResourceManager::Instance().IsFileExist(c_szAlterIconImage, __FUNCTION__))
			m_pIconImage = (CGraphicSubImage *)CResourceManager::Instance().GetResourcePointer(c_szAlterIconImage);
#endif
	}
	else if (m_pIconImage == NULL)
		m_pIconImage = (CGraphicSubImage *)CResourceManager::Instance().GetResourcePointer(c_szFileName);
}

void CItemData::SetItemTableData(TItemTable * pItemTable)
{
	memcpy(&m_ItemTable, pItemTable, sizeof(TItemTable));
}
#ifdef ENABLE_SASH_SYSTEM
void CItemData::SetItemScale(const std::string strJob, const std::string strSex, const std::string strScaleX, const std::string strScaleY, const std::string strScaleZ, const std::string strPositionX, const std::string strPositionY, const std::string strPositionZ)
{
	DWORD dwPos;
	if (strJob == "JOB_WARRIOR")
		dwPos = NRaceData::JOB_WARRIOR;
	else if (strJob == "JOB_ASSASSIN")
		dwPos = NRaceData::JOB_ASSASSIN;
	else if (strJob == "JOB_SURA")
		dwPos = NRaceData::JOB_SURA;
	else if (strJob == "JOB_SHAMAN")
		dwPos = NRaceData::JOB_SHAMAN;
#ifdef ENABLE_WOLFMAN_CHARACTER
	else
		dwPos = NRaceData::JOB_WOLFMAN;
#else
	else if (strJob == "JOB_WOLFMAN")
		return;
#endif

	dwPos += 1;
	if (strSex == "F")
		dwPos += 5;
	
	m_ScaleTable.tInfo[dwPos].fScaleX = float(atof(strScaleX.c_str()) / 100.0f);
	m_ScaleTable.tInfo[dwPos].fScaleY = float(atof(strScaleY.c_str()) / 100.0f);
	m_ScaleTable.tInfo[dwPos].fScaleZ = float(atof(strScaleZ.c_str()) / 100.0f);
	m_ScaleTable.tInfo[dwPos].fPositionX = float(atof(strPositionX.c_str()) * 100.0f);
	m_ScaleTable.tInfo[dwPos].fPositionY = float(atof(strPositionY.c_str()) * 100.0f);
	m_ScaleTable.tInfo[dwPos].fPositionZ = float(atof(strPositionZ.c_str()) * 100.0f);
}

bool CItemData::GetItemScale(DWORD dwPos, float & fScaleX, float & fScaleY, float & fScaleZ, float & fPositionX, float & fPositionY, float & fPositionZ)
{
	if (dwPos >= sizeof(m_ScaleTable.tInfo) / sizeof(m_ScaleTable.tInfo[0]))
		return false;

	fScaleX = m_ScaleTable.tInfo[dwPos].fScaleX;
	fScaleY = m_ScaleTable.tInfo[dwPos].fScaleY;
	fScaleZ = m_ScaleTable.tInfo[dwPos].fScaleZ;
	fPositionX = m_ScaleTable.tInfo[dwPos].fPositionX;
	fPositionY = m_ScaleTable.tInfo[dwPos].fPositionY;
	fPositionZ = m_ScaleTable.tInfo[dwPos].fPositionZ;
	// Unset rows stay 0 from Clear() — keep caller defaults (1,1,1) instead of zero-scale.
	if (fScaleX == 0.0f && fScaleY == 0.0f && fScaleZ == 0.0f)
		return false;
	return true;
}
#endif

const CItemData::TItemTable* CItemData::GetTable() const
{
	return &m_ItemTable;
}

DWORD CItemData::GetIndex() const
{
	return m_ItemTable.dwVnum;
}

const char * CItemData::GetName() const
{
	return m_ItemTable.szLocaleName;
}

const char * CItemData::GetDescription() const
{
	return m_strDescription.c_str();
}

const char * CItemData::GetSummary() const
{
	return m_strSummary.c_str();
}

const char * CItemData::GetRed() const
{
	return m_strRed.c_str();
}
const char * CItemData::GetBlue() const
{
	return m_strBlue.c_str();
}
const char * CItemData::GetGreen() const
{
	return m_strGreen.c_str();
}
const char * CItemData::GetYellow() const
{
	return m_strYellow.c_str();
}
const char * CItemData::GetOrange() const
{
	return m_strOrange.c_str();
}
const char * CItemData::GetPink() const
{
	return m_strPink.c_str();
}
const char * CItemData::GetPurple() const
{
	return m_strPurple.c_str();
}

BYTE CItemData::GetType() const
{
	return m_ItemTable.bType;
}

BYTE CItemData::GetSubType() const
{
	return m_ItemTable.bSubType;
}

#define DEF_STR(x) #x

const char* CItemData::GetUseTypeString() const
{
	if (GetType() != CItemData::ITEM_TYPE_USE)
	{
		return "NOT_USE_TYPE";
	}

	switch (GetSubType())
	{
		case USE_TUNING:
		{
			return DEF_STR(USE_TUNING);
		}
		case USE_DETACHMENT:
		{
			return DEF_STR(USE_DETACHMENT);
		}
		case USE_CLEAN_SOCKET:
		{
			return DEF_STR(USE_CLEAN_SOCKET);
		}
		case USE_CHANGE_ATTRIBUTE:
		{
			return DEF_STR(USE_CHANGE_ATTRIBUTE);
		}
#ifdef __BL_67_ATTR__
		case USE_CHANGE_ATTRIBUTE2:
		{
			return DEF_STR(USE_CHANGE_ATTRIBUTE2);
		}
#endif
		case USE_ADD_ATTRIBUTE:
		{
			return DEF_STR(USE_ADD_ATTRIBUTE);
		}
		case USE_ADD_ATTRIBUTE2:
		{
			return DEF_STR(USE_ADD_ATTRIBUTE2);
		}
		case USE_ADD_ACCESSORY_SOCKET:
		{
			return DEF_STR(USE_ADD_ACCESSORY_SOCKET);
		}
		case USE_PUT_INTO_ACCESSORY_SOCKET:
		{
			return DEF_STR(USE_PUT_INTO_ACCESSORY_SOCKET);
		}
		case USE_PUT_INTO_BELT_SOCKET:
		{
			return DEF_STR(USE_PUT_INTO_BELT_SOCKET);
		}
		case USE_PUT_INTO_RING_SOCKET:
		{
			return DEF_STR(USE_PUT_INTO_RING_SOCKET);
		}
//#ifdef ENABLE_SOULBIND_SYSTEM
		case USE_BIND:
		{
			return DEF_STR(USE_BIND);
		}
		case USE_UNBIND:
		{
			return DEF_STR(USE_UNBIND);
		}
//#endif
		case USE_CHANGE_COSTUME_ATTR:
		{
			return DEF_STR(USE_CHANGE_COSTUME_ATTR);
		}
		case USE_RESET_COSTUME_ATTR:
		{
			return DEF_STR(USE_RESET_COSTUME_ATTR);
		}
//#ifdef ENABLE_AURA_SYSTEM
		case USE_PUT_INTO_AURA_SOCKET:
			return DEF_STR(USE_PUT_INTO_AURA_SOCKET);
//#endif
		case USE_ADD_BOOSTER_ATTR:
		{
			return DEF_STR(USE_ADD_BOOSTER_ATTR);
		}
		case USE_CHANGE_BOOSTER_ATTR:
		{
			return DEF_STR(USE_CHANGE_BOOSTER_ATTR);
		}
		case USE_ADD_BOOSTER_TIME:
		{
			return DEF_STR(USE_ADD_BOOSTER_TIME);
		}
//#ifdef USE_CRYSTAL_SYSTEM
		case USE_ADD_ATTR_CRYSTAL:
		{
			return DEF_STR(USE_ADD_ATTR_CRYSTAL);
		}
		case USE_CHANGE_ATTR_CRYSTAL:
		{
			return DEF_STR(USE_CHANGE_ATTR_CRYSTAL);
		}
		case USE_RECHARGE_CRYSTAL:
		{
			return DEF_STR(USE_RECHARGE_CRYSTAL);
		}
//#endif
#ifdef ENABLE_COLOR_SLOT_ITEM
		case USE_BORDER_BRUSH:
		{
			return DEF_STR(USE_BORDER_BRUSH);
		}
#endif
		case USE_ADD_REAL_TIME_ATTRIBUTE:
			return DEF_STR(USE_ADD_REAL_TIME_ATTRIBUTE);
		case USE_CHANGE_REAL_TIME_ATTRIBUTE:
			return DEF_STR(USE_CHANGE_REAL_TIME_ATTRIBUTE);
		case USE_REMOVE_REAL_TIME_ATTRIBUTE:
			return DEF_STR(USE_REMOVE_REAL_TIME_ATTRIBUTE);
#ifdef ENABLE_ITEM_STICKER_SYSTEM
		case USE_STICKER:
			return DEF_STR(USE_STICKER);
		case USE_STICKER_REMOVER:
			return DEF_STR(USE_STICKER_REMOVER);
#endif
		default:
		{
			return "USE_UNKNOWN_TYPE";
		}
	}
}

#ifdef ENABLE_AURA_SYSTEM
void CItemData::SetAuraScaleTableData(BYTE byJob, BYTE bySex, float fMeshScaleX, float fMeshScaleY, float fMeshScaleZ, float fParticleScale)
{
	m_AuraScaleTable.v3MeshScale[bySex][byJob].x = fMeshScaleX;
	m_AuraScaleTable.v3MeshScale[bySex][byJob].y = fMeshScaleY;
	m_AuraScaleTable.v3MeshScale[bySex][byJob].z = fMeshScaleZ;
	m_AuraScaleTable.fParticleScale[bySex][byJob] = fParticleScale;
}

Vector3& CItemData::GetAuraMeshScaleVector(BYTE byJob, BYTE bySex)
{
	return m_AuraScaleTable.v3MeshScale[bySex][byJob];
}

float CItemData::GetAuraParticleScale(BYTE byJob, BYTE bySex)
{
	return m_AuraScaleTable.fParticleScale[bySex][byJob];
}

void CItemData::SetAuraEffectID(const char* szAuraEffectPath)
{
	if (szAuraEffectPath)
		CEffectManager::Instance().RegisterEffect2(szAuraEffectPath, &m_dwAuraEffectID);
}
#endif

DWORD CItemData::GetWeaponType() const
{
#ifdef ENABLE_WEAPON_COSTUME_SYSTEM
	if (GetType()==CItemData::ITEM_TYPE_COSTUME && GetSubType()==CItemData::COSTUME_WEAPON)
		return GetValue(3);
#endif
	return m_ItemTable.bSubType;
}

BYTE CItemData::GetSize() const
{
	return m_ItemTable.bSize;
}

BOOL CItemData::IsAntiFlag(DWORD dwFlag) const
{
	return (dwFlag & m_ItemTable.dwAntiFlags) != 0;
}

BOOL CItemData::IsFlag(DWORD dwFlag) const
{
	return (dwFlag & m_ItemTable.dwFlags) != 0;
}

BOOL CItemData::IsWearableFlag(DWORD dwFlag) const
{
	return (dwFlag & m_ItemTable.dwWearFlags) != 0;
}

BOOL CItemData::HasNextGrade() const
{
	return 0 != m_ItemTable.dwRefinedVnum;
}

DWORD CItemData::GetWearFlags() const
{
	return m_ItemTable.dwWearFlags;
}

long long CItemData::GetIBuyItemPrice() const
{
	return m_ItemTable.dwIBuyItemPrice;
}

long long CItemData::GetISellItemPrice() const
{
	return m_ItemTable.dwISellItemPrice;
}
BOOL CItemData::GetLimit(BYTE byIndex, TItemLimit * pItemLimit) const
{
	if (byIndex >= ITEM_LIMIT_MAX_NUM)
	{
		assert(byIndex < ITEM_LIMIT_MAX_NUM);
		return FALSE;
	}

	*pItemLimit = m_ItemTable.aLimits[byIndex];

	return TRUE;
}

BOOL CItemData::GetApply(BYTE byIndex, TItemApply * pItemApply) const
{
	if (byIndex >= ITEM_APPLY_MAX_NUM)
	{
		assert(byIndex < ITEM_APPLY_MAX_NUM);
		return FALSE;
	}

	*pItemApply = m_ItemTable.aApplies[byIndex];
	return TRUE;
}

long CItemData::GetValue(BYTE byIndex) const
{
	if (byIndex >= ITEM_VALUES_MAX_NUM)
	{
		assert(byIndex < ITEM_VALUES_MAX_NUM);
		return 0;
	}

	return m_ItemTable.alValues[byIndex];
}

long CItemData::SetSocket(BYTE byIndex,DWORD value)
{
	if (byIndex >= ITEM_SOCKET_MAX_NUM)
	{
		assert(byIndex < ITEM_SOCKET_MAX_NUM);
		return -1;
	}

	return m_ItemTable.alSockets[byIndex] = value;
}

long CItemData::GetSocket(BYTE byIndex) const
{
	if (byIndex >= ITEM_SOCKET_MAX_NUM)
	{
		assert(byIndex < ITEM_SOCKET_MAX_NUM);
		return -1;
	}

	return m_ItemTable.alSockets[byIndex];
}

//������ ���� ���� �Լ� ����� ���� ����!!(���Ŀ� ��ģ��)
//SocketCount = 1 �̸� �ʱ޹���
//SocketCount = 2 �̸� �߱޹���
//SocketCount = 3 �̸� ���޹���
int CItemData::GetSocketCount() const
{
	return m_ItemTable.bGainSocketPct;
}

DWORD CItemData::GetIconNumber() const
{
	return m_ItemTable.dwVnum;
//!@#
//	return m_ItemTable.dwIconNumber;
}

UINT CItemData::GetSpecularPoweru() const
{
	return m_ItemTable.bSpecular;
}

float CItemData::GetSpecularPowerf() const
{
	UINT uSpecularPower=GetSpecularPoweru();

	return float(uSpecularPower) / 100.0f;
}

//refine ���� �����۹�ȣ ���ڸ��� ��ġ�Ѵ�-_-(���̺��̿����� �ٲ� ����)
UINT CItemData::GetRefine() const
{
#ifdef ENABLE_REFINE_OVER_9
	const char* refine = strrchr(GetName(), '+');
	if (!refine)
		return 0;

	return atoi(refine + 1);
#else
	return GetIndex() % 10;
#endif
}

BOOL CItemData::IsEquipment() const
{
	switch (GetType())
	{
		case ITEM_TYPE_WEAPON:
		case ITEM_TYPE_ARMOR:
		case ITEM_TYPE_SPECIAL_RING:
			return TRUE;
	}

	return FALSE;
}

void CItemData::Clear()
{
	m_strSummary = "";
	m_strRed = "";
	m_strBlue = "";
	m_strGreen = "";
	m_strYellow = "";
	m_strOrange = "";
	m_strPink = "";
	m_strPurple = "";
	m_strModelFileName = "";
	m_strSubModelFileName = "";
	m_strDropModelFileName = "";
	m_strIconFileName = "";
	m_strLODModelFileNameVector.clear();
#ifdef ENABLE_AURA_SYSTEM
	memset(&m_AuraScaleTable, 0, sizeof(m_AuraScaleTable));
	m_dwAuraEffectID = 0;
#endif

	m_pModelThing = NULL;
	m_pSubModelThing = NULL;
	m_pDropModelThing = NULL;
	m_pIconImage = NULL;
	m_pLODModelThingVector.clear();
	#ifdef ENABLE_SASH_SYSTEM
	memset(&m_ScaleTable, 0, sizeof(m_ScaleTable));
	#endif
	memset(&m_ItemTable, 0, sizeof(m_ItemTable));
}

CItemData::CItemData()
{
	Clear();
}

CItemData::~CItemData()
{
}

#if defined(ENABLE_WIKI) || defined(INSIDE_RENDER)
WORD CItemData::GetRefinedSet() const
{
	return m_ItemTable.wRefineSet;
}
WORD CItemData::GetRefinedVnum() const
{
	return m_ItemTable.dwRefinedVnum;
}
#endif

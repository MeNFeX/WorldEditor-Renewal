#include "StdAfx.h"
#include "../eterPack/EterPackManager.h"
#include "../eterLib/ResourceManager.h"

#include "ItemManager.h"

static DWORD s_adwItemProtoKey[4] =
{
	173217,
	72619434,
	408587239,
	27973291
};

#ifdef USE_OFFLINESHOP_SEARCH_V2
bool CItemManager::GetNameByHint(const std::string& stHint, std::string& recvHint, uint32_t& recvVnum)
{
    // Do not read beyond stHint.c_str() when the hint is shorter than the buffer.
    // Preserve the original maximum search prefix length.
    std::string tmpName = stHint.substr(0, CItemData::ITEM_NAME_MAX_LEN);
    std::transform(tmpName.begin(), tmpName.end(), tmpName.begin(),
        [](unsigned char c) { return static_cast<char>(std::tolower(c)); });

    for (const auto& [k, v] : m_ItemMap)
    {
        std::string stTmpName = v->GetName();
        if (!stTmpName.size())
        {
            continue;
        }

        std::transform(stTmpName.begin(), stTmpName.end(), stTmpName.begin(),
            [](unsigned char c) { return static_cast<char>(std::tolower(c)); });

        const size_t tmpNameLen = tmpName.length();
        if (stTmpName.length() < tmpNameLen)
        {
            continue;
        }

        if (!stTmpName.substr(0, tmpNameLen).compare(tmpName))
        {
            recvHint = v->GetName();
            recvVnum = k;
            return true;
        }
    }

    return false;
}
#endif

BOOL CItemManager::SelectItemData(DWORD dwIndex)
{
	TItemMap::iterator f = m_ItemMap.find(dwIndex);

	if (m_ItemMap.end() == f)
	{
		int n = m_vec_ItemRange.size();
		for (int i = 0; i < n; i++)
		{
			CItemData * p = m_vec_ItemRange[i];
			const CItemData::TItemTable * pTable = p->GetTable();
			if ((pTable->dwVnum < dwIndex) &&
				dwIndex < (pTable->dwVnum + pTable->dwVnumRange))
			{
				m_pSelectedItemData = p;
				return TRUE;
			}
		}
		// Missing vnum is common when locale pack/proto is stale — do not flood syserr.
		return FALSE;
	}

	m_pSelectedItemData = f->second;

	return TRUE;
}

CItemData * CItemManager::GetSelectedItemDataPointer()
{
	return m_pSelectedItemData;
}

BOOL CItemManager::GetItemDataPointer(DWORD dwItemID, CItemData ** ppItemData)
{
	if (0 == dwItemID)
		return FALSE;

	TItemMap::iterator f = m_ItemMap.find(dwItemID);

	if (m_ItemMap.end() == f)
	{
		int n = m_vec_ItemRange.size();
		for (int i = 0; i < n; i++)
		{
			CItemData * p = m_vec_ItemRange[i];
			const CItemData::TItemTable * pTable = p->GetTable();
			if ((pTable->dwVnum < dwItemID) &&
				dwItemID < (pTable->dwVnum + pTable->dwVnumRange))
			{
				*ppItemData = p;
				return TRUE;
			}
		}
		return FALSE;
	}

	*ppItemData = f->second;

	return TRUE;
}

CItemData * CItemManager::MakeItemData(DWORD dwIndex)
{
	TItemMap::iterator f = m_ItemMap.find(dwIndex);

	if (m_ItemMap.end() == f)
	{
		CItemData * pItemData = CItemData::New();

		m_ItemMap.insert(TItemMap::value_type(dwIndex, pItemData));

		return pItemData;
	}

	return f->second;
}

////////////////////////////////////////////////////////////////////////////////////////
// Load Item Table

bool CItemManager::LoadItemList(const char * c_szFileName)
{
	CMappedFile File;
	LPCVOID pData;

	if (!CEterPackManager::Instance().Get(File, c_szFileName, &pData, __FUNCTION__))
		return false;

	CMemoryTextFileLoader textFileLoader;
	textFileLoader.Bind(File.Size(), pData);

	CTokenVector TokenVector;
    for (DWORD i = 0; i < textFileLoader.GetLineCount(); ++i)
	{
		if (!textFileLoader.SplitLine(i, &TokenVector, "\t"))
			continue;

		if (!(TokenVector.size() == 3 || TokenVector.size() == 4))
		{
			TraceError(" CItemManager::LoadItemList(%s) - StrangeLine in %d\n", c_szFileName, i);
			continue;
		}

		const std::string & c_rstrID = TokenVector[0];
		const std::string & c_rstrType = TokenVector[1];
		const std::string & c_rstrIcon = TokenVector[2];

		DWORD dwItemVNum=atoi(c_rstrID.c_str());

		CItemData * pItemData = MakeItemData(dwItemVNum);

		extern BOOL USE_VIETNAM_CONVERT_WEAPON_VNUM;
		if (USE_VIETNAM_CONVERT_WEAPON_VNUM)
		{
			extern DWORD Vietnam_ConvertWeaponVnum(DWORD vnum);
			DWORD dwMildItemVnum = Vietnam_ConvertWeaponVnum(dwItemVNum);
			if (dwMildItemVnum == dwItemVNum)
			{
				if (4 == TokenVector.size())
				{
					const std::string & c_rstrModelFileName = TokenVector[3];
					pItemData->SetDefaultItemData(c_rstrIcon.c_str(), c_rstrModelFileName.c_str());
				}
				else
				{
					pItemData->SetDefaultItemData(c_rstrIcon.c_str());
				}
			}
			else
			{
				DWORD dwMildBaseVnum = dwMildItemVnum / 10 * 10;
				char szMildIconPath[MAX_PATH];
				sprintf(szMildIconPath, "icon/item/%.5d.tga", dwMildBaseVnum);
				if (4 == TokenVector.size())
				{
					char szMildModelPath[MAX_PATH];
					sprintf(szMildModelPath, "d:/ymir work/item/weapon/%.5d.gr2", dwMildBaseVnum);
					pItemData->SetDefaultItemData(szMildIconPath, szMildModelPath);
				}
				else
				{
					pItemData->SetDefaultItemData(szMildIconPath);
				}
			}
		}
		else
		{
			if (4 == TokenVector.size())
			{
#ifdef ENABLE_AURA_SYSTEM
				if (!strcmp(c_rstrType.c_str(), "AURA"))
				{
					const std::string& c_rstrAuraEffectFileName = TokenVector[3];
					pItemData->SetAuraEffectID(c_rstrAuraEffectFileName.c_str());
					pItemData->SetDefaultItemData(c_rstrIcon.c_str());
				}
				else
				{
					const std::string& c_rstrModelFileName = TokenVector[3];
					pItemData->SetDefaultItemData(c_rstrIcon.c_str(), c_rstrModelFileName.c_str());
				}
#else
				const std::string& c_rstrModelFileName = TokenVector[3];
				pItemData->SetDefaultItemData(c_rstrIcon.c_str(), c_rstrModelFileName.c_str());
#endif
			}
			else
			{
				pItemData->SetDefaultItemData(c_rstrIcon.c_str());
			}
		}

	}

	return true;
}
#ifdef ENABLE_AURA_SYSTEM
bool CItemManager::LoadAuraScale(const char* c_szFileName)
{
	CMappedFile File;
	LPCVOID pData;
	if (!CEterPackManager::Instance().Get(File, c_szFileName, &pData, __FUNCTION__))
		return false;

	CMemoryTextFileLoader textFileLoader;
	textFileLoader.Bind(File.Size(), pData);

	CTokenVector TokenVector;
	for (DWORD i = 0; i < textFileLoader.GetLineCount(); ++i)
	{
		if (!textFileLoader.SplitLine(i, &TokenVector, "\t"))
			continue;

		if (TokenVector.size() != AURA_SCALE_COL_NUM)
		{
			TraceError(" CItemManager::LoadAuraScale(%s) - Error on line %d\n", c_szFileName, i);
			continue;
		}

		const std::string& c_rstrID = TokenVector[AURA_SCALE_COL_VNUM];
		const std::string& c_rstrJob = TokenVector[AURA_SCALE_COL_JOB];
		const std::string& c_rstrSex = TokenVector[AURA_SCALE_COL_SEX];
		const std::string& c_rstrMeshScaleX = TokenVector[AURA_SCALE_COL_MESH_SCALE_X];
		const std::string& c_rstrMeshScaleY = TokenVector[AURA_SCALE_COL_MESH_SCALE_Y];
		const std::string& c_rstrMeshScaleZ = TokenVector[AURA_SCALE_COL_MESH_SCALE_Z];
		const std::string& c_rstrParticleScale = TokenVector[AURA_SCALE_COL_PARTICLE_SCALE];

		DWORD dwItemVnum = atoi(c_rstrID.c_str());
		BYTE byJob = 0;
		if (!strcmp(c_rstrJob.c_str(), "JOB_WARRIOR"))
			byJob = NRaceData::JOB_WARRIOR;
		if (!strcmp(c_rstrJob.c_str(), "JOB_ASSASSIN"))
			byJob = NRaceData::JOB_ASSASSIN;
		if (!strcmp(c_rstrJob.c_str(), "JOB_SURA"))
			byJob = NRaceData::JOB_SURA;
		if (!strcmp(c_rstrJob.c_str(), "JOB_SHAMAN"))
			byJob = NRaceData::JOB_SHAMAN;
#ifdef ENABLE_WOLFMAN_CHARACTER
		if (!strcmp(c_rstrJob.c_str(), "JOB_WOLFMAN"))
			byJob = NRaceData::JOB_WOLFMAN;
#endif
		BYTE bySex = c_rstrSex[0] == 'M';

		float fMeshScaleX = atof(c_rstrMeshScaleX.c_str()) * 0.01f;
		float fMeshScaleY = atof(c_rstrMeshScaleY.c_str()) * 0.01f;
		float fMeshScaleZ = atof(c_rstrMeshScaleZ.c_str()) * 0.01f;
		float fParticleScale = atof(c_rstrParticleScale.c_str());

		for (BYTE i = 0; i < CItemData::AURA_GRADE_MAX_NUM; ++i)
		{
			CItemData* pItemData = MakeItemData(dwItemVnum + i);
			if (pItemData)
				pItemData->SetAuraScaleTableData(byJob, bySex, fMeshScaleX, fMeshScaleY, fMeshScaleZ, fParticleScale);
		}
	}
	return true;
}
#endif

const std::string& __SnapString(const std::string& c_rstSrc, std::string& rstTemp)
{
	UINT uSrcLen=c_rstSrc.length();
	if (uSrcLen<2)
		return c_rstSrc;

	if (c_rstSrc[0]!='"')
		return c_rstSrc;

	UINT uLeftCut=1;

	UINT uRightCut=uSrcLen;
	if (c_rstSrc[uSrcLen-1]=='"')
		uRightCut=uSrcLen-1;

	rstTemp=c_rstSrc.substr(uLeftCut, uRightCut-uLeftCut);
	return rstTemp;
}
#ifdef ENABLE_IKASHOP_RENEWAL
void CItemManager::GetItemsNameMap(std::map<DWORD, std::string>& inMap)
{
	inMap.clear();

	for(auto& it : m_ItemMap)
		inMap.insert(std::make_pair(it.first, it.second->GetName())); 
}
#endif

bool CItemManager::LoadItemDesc(const char* c_szFileName)
{
	const VOID* pvData;
	CMappedFile kFile;
	if (!CEterPackManager::Instance().Get(kFile, c_szFileName, &pvData, __FUNCTION__))
	{
		Tracenf("CItemManager::LoadItemDesc(c_szFileName=%s) - Load Error", c_szFileName);
		return false;
	}

	CMemoryTextFileLoader kTextFileLoader;
	kTextFileLoader.Bind(kFile.Size(), pvData);

	std::string stTemp;

	CTokenVector kTokenVector;
	for (DWORD i = 0; i < kTextFileLoader.GetLineCount(); ++i)
	{
		if (!kTextFileLoader.SplitLineByTab(i, &kTokenVector))
			continue;

		while (kTokenVector.size()<ITEMDESC_COL_NUM)
			kTokenVector.push_back("");

		//assert(kTokenVector.size()==ITEMDESC_COL_NUM);

		DWORD dwVnum=atoi(kTokenVector[ITEMDESC_COL_VNUM].c_str());
		const std::string& c_rstDesc=kTokenVector[ITEMDESC_COL_DESC];
		const std::string& c_rstSumm=kTokenVector[ITEMDESC_COL_SUMM];
		const std::string& c_rstKirmizi=kTokenVector[ITEMDESC_COL_Kirmizi];
		const std::string& c_rstMavi=kTokenVector[ITEMDESC_COL_Mavi];
		const std::string& c_rstYesil=kTokenVector[ITEMDESC_COL_Yesil];
		const std::string& c_rstSari=kTokenVector[ITEMDESC_COL_Sari];
		const std::string& c_rstTuruncu=kTokenVector[ITEMDESC_COL_Turuncu];
		const std::string& c_rstPembe=kTokenVector[ITEMDESC_COL_Pembe];
		const std::string& c_rstMor=kTokenVector[ITEMDESC_COL_Mor];
		TItemMap::iterator f = m_ItemMap.find(dwVnum);
		if (m_ItemMap.end() == f)
			continue;

		CItemData* pkItemDataFind = f->second;

		pkItemDataFind->SetDescription(__SnapString(c_rstDesc, stTemp));
		pkItemDataFind->SetSummary(__SnapString(c_rstSumm, stTemp));
		pkItemDataFind->SetRed(__SnapString(c_rstKirmizi, stTemp));
		pkItemDataFind->SetBlue(__SnapString(c_rstMavi, stTemp));
		pkItemDataFind->SetGreen(__SnapString(c_rstYesil, stTemp));
		pkItemDataFind->SetYellow(__SnapString(c_rstSari, stTemp));
		pkItemDataFind->SetOrange(__SnapString(c_rstTuruncu, stTemp));
		pkItemDataFind->SetPink(__SnapString(c_rstPembe, stTemp));
		pkItemDataFind->SetPurple(__SnapString(c_rstMor, stTemp));
	}
	return true;
}

DWORD GetHashCode( const char* pString )
{
	   unsigned long i,len;
	   unsigned long ch;
	   unsigned long result;

	   len     = strlen( pString );
	   result = 5381;
	   for( i=0; i<len; i++ )
	   {
	   	   ch = (unsigned long)pString[i];
	   	   result = ((result<< 5) + result) + ch; // hash * 33 + ch
	   }

	   return result;
}

// The mapped input stays alive until the caller has consumed the decompressed table.
static bool ReadItemTablePayload(CMappedFile& file, DWORD key[], DWORD rowSize, DWORD& rows, CLZObject& output)
{
	DWORD bytes;
	if (!file.Read(&rows, sizeof(rows)) || !file.Read(&bytes, sizeof(bytes)))
		return false;
	if (bytes > file.Size() - file.GetSeekPosition() || bytes < sizeof(CLZObject::THeader) + sizeof(DWORD))
		return false;

	const BYTE* payload = file.GetCurrentSeekPoint();
	CLZObject::THeader header;
	memcpy(&header, payload, sizeof(header));
	const DWORD available = bytes - sizeof(header);
	if (rows > header.dwRealSize / rowSize)
		return false;
	if (header.dwEncryptSize)
	{
		if ((header.dwEncryptSize % 8) != 0 || header.dwEncryptSize > INT_MAX ||
			header.dwEncryptSize > available || header.dwCompressedSize > header.dwEncryptSize - sizeof(DWORD))
			return false;
	}
	else if (header.dwCompressedSize > available - sizeof(DWORD))
		return false;

	return CLZO::Instance().Decompress(output, payload, key);
}

bool CItemManager::LoadItemTable(const char* c_szFileName)
{
	CMappedFile file;
	LPCVOID pvData;

	if (!CEterPackManager::Instance().Get(file, c_szFileName, &pvData, __FUNCTION__))
	{
		TraceError("CItemManager::LoadItemTable: cannot open '%s' (missing from pack/disk)", c_szFileName);
		return false;
	}

	DWORD dwFourCC, dwElements;
	DWORD dwVersion=0;
	DWORD dwStride=0;

	if (!file.Read(&dwFourCC, sizeof(dwFourCC)))
		return false;

	if (dwFourCC == MAKEFOURCC('M', 'I', 'P', 'X'))
	{
		if (!file.Read(&dwVersion, sizeof(dwVersion)) || !file.Read(&dwStride, sizeof(dwStride)))
			return false;

		if (dwVersion != 1)
		{
			TraceError("CItemManager::LoadItemTable: invalid item_proto[%s] VERSION[%u]", c_szFileName, dwVersion);
			return false;
		}

		if (dwStride != sizeof(CItemData::TItemTable))
		{
			TraceError("CItemManager::LoadItemTable: item_proto[%s] STRIDE[%u] != sizeof(TItemTable)[%u] — rebuild DumpProto + repack locale",
				c_szFileName, dwStride, (unsigned)sizeof(CItemData::TItemTable));
			return false;
		}
	}
	else if (dwFourCC != MAKEFOURCC('M', 'I', 'P', 'T'))
	{
		TraceError("CItemManager::LoadItemTable: invalid item proto type %s", c_szFileName);
		return false;
	}

	CLZObject zObj;
	if (!ReadItemTablePayload(file, s_adwItemProtoKey, sizeof(CItemData::TItemTable), dwElements, zObj))
	{
		TraceError("CItemManager::LoadItemTable: decompress failed for '%s' (wrong key or corrupt pack)", c_szFileName);
		return false;
	}

	/////

	char szName[64+1];
	std::map<DWORD,DWORD> itemNameMap;

	for (DWORD i = 0; i < dwElements; ++i)
	{
		CItemData::TItemTable & t = *((CItemData::TItemTable *) zObj.GetBuffer() + i);
		CItemData::TItemTable * table = &t;

		CItemData * pItemData;
		DWORD dwVnum = table->dwVnum;
		const DWORD nameHash = GetHashCode(table->szName);

		TItemMap::iterator f = m_ItemMap.find(dwVnum);
		if (m_ItemMap.end() == f)
		{
			_snprintf(szName, sizeof(szName), "icon/item/%05d.tga", dwVnum);

			if (CResourceManager::Instance().IsFileExist(szName, __FUNCTION__) == false)
			{
				std::map<DWORD, DWORD>::iterator itVnum = itemNameMap.find(nameHash);

				if (itVnum != itemNameMap.end())
					_snprintf(szName, sizeof(szName), "icon/item/%05d.tga", itVnum->second);
				else
					_snprintf(szName, sizeof(szName), "icon/item/%05d.tga", dwVnum-dwVnum % 10);

				if (CResourceManager::Instance().IsFileExist(szName, __FUNCTION__) == false)
				{
					#ifdef _DEBUG
					TraceError("%16s(#%-5d) cannot find icon file. setting to default.", table->szName, dwVnum);
					#endif
					const DWORD EmptyBowl = 27995;
					_snprintf(szName, sizeof(szName), "icon/item/%05d.tga", EmptyBowl);
				}
			}

			pItemData = CItemData::New();

			pItemData->SetDefaultItemData(szName);
			m_ItemMap.insert(TItemMap::value_type(dwVnum, pItemData));
		}
		else
		{
			pItemData = f->second;
		}
		itemNameMap.try_emplace(nameHash, dwVnum);
		pItemData->SetItemTableData(table);
		if (0 != table->dwVnumRange)
		{
			m_vec_ItemRange.push_back(pItemData);
		}
	}

	Tracef("CItemManager::LoadItemTable('%s'): OK elements=%u map=%u\n", c_szFileName, dwElements, (unsigned)m_ItemMap.size());
	return true;
}
#ifdef ENABLE_SASH_SYSTEM
bool CItemManager::LoadItemScale(const char * c_szFileName)
{
	const VOID* pvData;
	CMappedFile kFile;
	if (!CEterPackManager::Instance().Get(kFile, c_szFileName, &pvData, __FUNCTION__))
		return false;
	
	CMemoryTextFileLoader kTextFileLoader;
	kTextFileLoader.Bind(kFile.Size(), pvData);
	
	CTokenVector kTokenVector;
	for (DWORD i = 0; i < kTextFileLoader.GetLineCount(); ++i)
	{
		if (!kTextFileLoader.SplitLineByTab(i, &kTokenVector))
			continue;
		
		if (kTokenVector.size() < ITEMSCALE_NUM)
		{
			TraceError("LoadItemScale: invalid line %d (%s).", i, c_szFileName);
			continue;
		}
		
		const std::string & strJob = kTokenVector[ITEMSCALE_JOB];
		const std::string & strSex = kTokenVector[ITEMSCALE_SEX];
		const std::string & strScaleX = kTokenVector[ITEMSCALE_SCALE_X];
		const std::string & strScaleY = kTokenVector[ITEMSCALE_SCALE_Y];
		const std::string & strScaleZ = kTokenVector[ITEMSCALE_SCALE_Z];
		const std::string & strPositionX = kTokenVector[ITEMSCALE_POSITION_X];
		const std::string & strPositionY = kTokenVector[ITEMSCALE_POSITION_Y];
		const std::string & strPositionZ = kTokenVector[ITEMSCALE_POSITION_Z];
		
		for (int j = 0; j < 5; ++j)
		{
			CItemData * pItemData = MakeItemData(atoi(kTokenVector[ITEMSCALE_VNUM].c_str()) + j);
			pItemData->SetItemScale(strJob, strSex, strScaleX, strScaleY, strScaleZ, strPositionX, strPositionY, strPositionZ);
		}
	}
	
	return true;
}
#endif

#ifdef ENABLE_SHINING_TABLE_SYSTEM
bool CItemManager::LoadShiningTable(const char* szShiningTable)
{
	const VOID* pvData;
	CMappedFile kFile;
	if (!CEterPackManager::Instance().Get(kFile, szShiningTable, &pvData, __FUNCTION__))
		return false;

	CMemoryTextFileLoader textFileLoader;
	textFileLoader.Bind(kFile.Size(), pvData);

	CTokenVector TokenVector;
	for (DWORD i = 0; i < textFileLoader.GetLineCount(); ++i)
	{
		if (!textFileLoader.SplitLine(i, &TokenVector, "\t"))
			continue;

		if (TokenVector.size() < 2)
			continue;
		if (TokenVector.size() > 2)
			TraceError("CItemManager::LoadShiningTable(%s) - LoadShiningTable in %d\n - RowSize: %d MaxRowSize: %d", szShiningTable, i, TokenVector.size(), 2);

		const std::string& c_rstrID = TokenVector[0];

		int pos = c_rstrID.find("~");
		if (std::string::npos == pos)
		{
			DWORD dwItemVNum = atoi(c_rstrID.c_str());

			CItemData* pItemData = MakeItemData(dwItemVNum);
			if (pItemData)
			{
				m_shiningItemMap.emplace(dwItemVNum, TokenVector[1]);
			}
		}
		else
		{
			std::string s_start_vnum(c_rstrID.substr(0, pos));
			std::string s_end_vnum(c_rstrID.substr(pos + 1));
			int start_vnum = atoi(s_start_vnum.c_str());
			int end_vnum = atoi(s_end_vnum.c_str());
			DWORD vnum = start_vnum;

			while (vnum <= end_vnum)
			{
				CItemData* pItemData = MakeItemData(vnum);
				if (pItemData)
				{
					m_shiningItemMap.emplace(vnum, TokenVector[1]);
				}
				++vnum;
			}
		}
	}
	return true;
}
#endif

void CItemManager::Destroy()
{
	TItemMap::iterator i;
	for (i=m_ItemMap.begin(); i!=m_ItemMap.end(); ++i)
		CItemData::Delete(i->second);

	m_ItemMap.clear();
	m_pSelectedItemData = nullptr;
	m_vec_ItemRange.clear();
#ifdef ENABLE_SHINING_TABLE_SYSTEM
	m_shiningItemMap.clear();
#endif
#ifdef ENABLE_SHOW_CHEST_DROP
	m_ItemDropInfoMap.clear();
#endif
}

CItemManager::CItemManager() : m_pSelectedItemData(NULL)
{
}
CItemManager::~CItemManager()
{
	Destroy();
}

#if defined(ENABLE_SHOW_CHEST_DROP)
static DWORD s_adwChestItemInfoKey[4] =
{
	173217,
	72619434,
	408587239,
	27973291
};

static bool ChestItemSizeLess(const CItemManager::SDropItemInfo& lhs, const CItemManager::SDropItemInfo& rhs)
{
	CItemData* left;
	CItemData* right;
	if (!CItemManager::Instance().GetItemDataPointer(lhs.dwDropVnum, &left))
		return false;
	if (!CItemManager::Instance().GetItemDataPointer(rhs.dwDropVnum, &right))
		return true;
	return left->GetSize() < right->GetSize();
}

bool CItemManager::LoadChestDropInfo(const char* c_szFileName)
{
	if (m_ItemDropInfoMap.empty() == false)
		return true;

	CMappedFile file;
	LPCVOID pvData;

	if (!CEterPackManager::Instance().Get(file, c_szFileName, &pvData, __FUNCTION__))
		return false;

	struct SLZODropData { DWORD dwItemVnum; DWORD dwDropVnum; int iCount; };
	DWORD dwElements;
	CLZObject zObj;
	if (!ReadItemTablePayload(file, s_adwChestItemInfoKey, sizeof(SLZODropData), dwElements, zObj))
		return false;

	const SLZODropData* arrDropInfo = reinterpret_cast<const SLZODropData*>(zObj.GetBuffer());

	for (DWORD i = 0; i < dwElements; i++)
	{
		const SLZODropData& data = *(arrDropInfo + i);
		m_ItemDropInfoMap[data.dwItemVnum].push_back({ data.dwDropVnum, data.iCount });
	}

	for (TChestDropItemInfoMap::iterator it = m_ItemDropInfoMap.begin(); it != m_ItemDropInfoMap.end(); ++it)
	{
		TChestDropItemInfoVec& vecDrop = it->second;

		std::sort(vecDrop.begin(), vecDrop.end(), ChestItemSizeLess);
	}

	return true;
}

void CItemManager::LoadChestDropFromServer(DWORD chestIndex, TChestDropItemInfoVec& drop)
{
	std::sort(drop.begin(), drop.end(), ChestItemSizeLess);

	auto it = m_ItemDropInfoMap.find(chestIndex);
	if (it != m_ItemDropInfoMap.end())
		m_ItemDropInfoMap.erase(it);
	m_ItemDropInfoMap.emplace(chestIndex, drop);

}
void CItemManager::ClearChest(DWORD chestIndex)
{
	auto it = m_ItemDropInfoMap.find(chestIndex);
	if (it != m_ItemDropInfoMap.end())
		m_ItemDropInfoMap.erase(it);
}
const CItemManager::TChestDropItemInfoVec* CItemManager::GetItemDropInfoVec(const DWORD dwVnum) const
{
	TChestDropItemInfoMap::const_iterator it = m_ItemDropInfoMap.find(dwVnum);
	if (it != m_ItemDropInfoMap.end())
	{
		const TChestDropItemInfoVec* pVec = &(it->second);
		return pVec;
	}

	return nullptr;
}
#endif

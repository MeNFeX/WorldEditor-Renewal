#include "StdAfx.h"
#include "PythonSkillCostume.h"
#include "../EterPack/EterPackManager.h"

std::string CPythonSkillCostume::ms_strEmpty;

CPythonSkillCostume::CPythonSkillCostume()
{
}

CPythonSkillCostume::~CPythonSkillCostume()
{
	Clear();
}

void CPythonSkillCostume::Clear()
{
	m_mapSkillCostume.clear();
}

bool CPythonSkillCostume::LoadSkillCostumeTable(const char* c_szFileName)
{
	const VOID* pvData = NULL;
	CMappedFile kFile;

	if (!CEterPackManager::Instance().Get(kFile, c_szFileName, &pvData, __FUNCTION__))
	{
		return true;  // Returnăm true pentru a nu bloca jocul
	}

	if (!pvData)
	{
		return true;
	}

	CMemoryTextFileLoader kTextFileLoader;
	kTextFileLoader.Bind(kFile.Size(), pvData);

	CTokenVector kTokenVector;

	for (DWORD i = 0; i < kTextFileLoader.GetLineCount(); ++i)
	{
		if (!kTextFileLoader.SplitLineByTab(i, &kTokenVector))
			continue;

		// Skip comentarii și linii goale
		if (kTokenVector.empty())
			continue;

		if (kTokenVector[0].empty() || kTokenVector[0][0] == '#')
			continue;

		// Format: VNUM	SKILL_SLOT	SET_ID	MOTION_PATH
		if (kTokenVector.size() < 4)
		{
			continue;
		}

		TSkillCostumeData data;
		data.dwVnum = atoi(kTokenVector[0].c_str());
		data.bSkillSlot = atoi(kTokenVector[1].c_str());
		data.bSetIndex = atoi(kTokenVector[2].c_str());
		data.strMotionPath = kTokenVector[3];

		if (data.dwVnum == 0)
			continue;

		if (data.bSkillSlot < 1 || data.bSkillSlot > 6)
		{
			continue;
		}

		m_mapSkillCostume[data.dwVnum] = data;
	}

	return true;
}

const CPythonSkillCostume::TSkillCostumeData* CPythonSkillCostume::GetSkillCostumeData(DWORD dwVnum) const
{
	auto it = m_mapSkillCostume.find(dwVnum);
	if (it == m_mapSkillCostume.end())
		return nullptr;
	return &it->second;
}

const std::string& CPythonSkillCostume::GetMotionPath(DWORD dwVnum) const
{
	auto it = m_mapSkillCostume.find(dwVnum);
	if (it == m_mapSkillCostume.end())
		return ms_strEmpty;
	return it->second.strMotionPath;
}

BYTE CPythonSkillCostume::GetSkillSlot(DWORD dwVnum) const
{
	auto it = m_mapSkillCostume.find(dwVnum);
	if (it == m_mapSkillCostume.end())
		return 0;
	return it->second.bSkillSlot;
}

bool CPythonSkillCostume::HasData(DWORD dwVnum) const
{
	return m_mapSkillCostume.find(dwVnum) != m_mapSkillCostume.end();
}

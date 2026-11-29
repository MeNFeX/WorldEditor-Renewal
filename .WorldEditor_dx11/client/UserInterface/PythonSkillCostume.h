#pragma once

#include <map>
#include <string>
#include "../EterBase/Singleton.h"

// Skill Costume Effect System
// Citește din locale/common/skill_costume.txt
// Format: VNUM	SKILL_SLOT	SET_ID	MOTION_PATH

class CPythonSkillCostume : public CSingleton<CPythonSkillCostume>
{
public:
	struct TSkillCostumeData
	{
		DWORD dwVnum;
		BYTE bSkillSlot;			// 1-6 pentru cele 6 skill-uri active
		BYTE bSetIndex;				// Set ID (1, 2, 3, ...) din item_proto value4
		std::string strMotionPath;	// Calea către .msa (animație)
		
		TSkillCostumeData() : dwVnum(0), bSkillSlot(0), bSetIndex(1) {}
	};
	
	typedef std::map<DWORD, TSkillCostumeData> TSkillCostumeMap;

public:
	CPythonSkillCostume();
	virtual ~CPythonSkillCostume();

	bool LoadSkillCostumeTable(const char* c_szFileName);
	
	const TSkillCostumeData* GetSkillCostumeData(DWORD dwVnum) const;
	const std::string& GetMotionPath(DWORD dwVnum) const;
	BYTE GetSkillSlot(DWORD dwVnum) const;
	bool HasData(DWORD dwVnum) const;
	
	// Iteratori pentru a accesa toate intrările
	TSkillCostumeMap::const_iterator Begin() const { return m_mapSkillCostume.begin(); }
	TSkillCostumeMap::const_iterator End() const { return m_mapSkillCostume.end(); }
	size_t GetCount() const { return m_mapSkillCostume.size(); }

	void Clear();

private:
	TSkillCostumeMap m_mapSkillCostume;
	static std::string ms_strEmpty;
};

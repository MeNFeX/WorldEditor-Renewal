#pragma once

#ifdef ENABLE_STACK_ATTR

#include "Packet.h"
#include <map>

class CPythonItemStackAttr : public CSingleton<CPythonItemStackAttr>
{
public:
	CPythonItemStackAttr();
	virtual ~CPythonItemStackAttr();

	void Clear();
	void LoadItem(const TStackAttrItem& rItemData);

	int IsItemStackAttr(DWORD dwVnum) const;
	int GetTypeBonus(DWORD dwVnum, int index) const;
	int GetBonusType(DWORD dwVnum, int index) const;
	int GetBonusRewardProgress(DWORD dwVnum, int index) const;
	int GetBonusMaxStack(DWORD dwVnum, int index) const;
	int GetBonusVnum(DWORD dwVnum, int index) const;
	int GetMaxBonus(DWORD dwVnum, int index) const;

protected:
	std::map<DWORD, TStackAttrItem> m_ItemStackAttr;
};

#endif

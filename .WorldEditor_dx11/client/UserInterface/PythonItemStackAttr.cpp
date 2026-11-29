#include "StdAfx.h"

#ifdef ENABLE_STACK_ATTR

#include "PythonItemStackAttr.h"

CPythonItemStackAttr::CPythonItemStackAttr()
{
}

CPythonItemStackAttr::~CPythonItemStackAttr()
{
	m_ItemStackAttr.clear();
}

void CPythonItemStackAttr::Clear()
{
	m_ItemStackAttr.clear();
}

int CPythonItemStackAttr::GetTypeBonus(DWORD dwVnum, int index) const
{
	std::map<DWORD, TStackAttrItem>::const_iterator it = m_ItemStackAttr.find(dwVnum);
	if (it == m_ItemStackAttr.end())
		return -1;
	if (index < 0 || index >= 3)
		return -1;
	return it->second.bMissionType[index];
}

int CPythonItemStackAttr::GetBonusType(DWORD dwVnum, int index) const
{
	std::map<DWORD, TStackAttrItem>::const_iterator it = m_ItemStackAttr.find(dwVnum);
	if (it == m_ItemStackAttr.end())
		return -1;
	if (index < 0 || index >= 3)
		return -1;
	return it->second.bApplyType[index];
}

int CPythonItemStackAttr::GetBonusRewardProgress(DWORD dwVnum, int index) const
{
	std::map<DWORD, TStackAttrItem>::const_iterator it = m_ItemStackAttr.find(dwVnum);
	if (it == m_ItemStackAttr.end())
		return -1;
	if (index < 0 || index >= 3)
		return -1;
	return it->second.iProgressStep[index];
}

int CPythonItemStackAttr::GetBonusMaxStack(DWORD dwVnum, int index) const
{
	std::map<DWORD, TStackAttrItem>::const_iterator it = m_ItemStackAttr.find(dwVnum);
	if (it == m_ItemStackAttr.end())
		return -1;
	if (index < 0 || index >= 3)
		return -1;
	return it->second.iMaxProgress[index];
}

int CPythonItemStackAttr::GetBonusVnum(DWORD dwVnum, int index) const
{
	std::map<DWORD, TStackAttrItem>::const_iterator it = m_ItemStackAttr.find(dwVnum);
	if (it == m_ItemStackAttr.end())
		return -1;
	if (index < 0 || index >= 3)
		return -1;
	return it->second.dwFilterVnum[index];
}

int CPythonItemStackAttr::GetMaxBonus(DWORD dwVnum, int index) const
{
	std::map<DWORD, TStackAttrItem>::const_iterator it = m_ItemStackAttr.find(dwVnum);
	if (it == m_ItemStackAttr.end())
		return -1;
	if (index < 0 || index >= 3)
		return -1;
	return it->second.iMaxBonus[index];
}

int CPythonItemStackAttr::IsItemStackAttr(DWORD dwVnum) const
{
	return m_ItemStackAttr.find(dwVnum) != m_ItemStackAttr.end();
}

void CPythonItemStackAttr::LoadItem(const TStackAttrItem& rStackAttr)
{
	m_ItemStackAttr[rStackAttr.dwItemVnum] = rStackAttr;
}

#endif

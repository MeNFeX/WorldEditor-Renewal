#include "StdAfx.h"
#include "PythonItem.h"
#include "Packet.h"

#include "../gamelib/ItemManager.h"
#include "../gamelib/GameLibDefines.h"
#include "InstanceBase.h"
#include "AbstractApplication.h"

#ifdef __SKILL_COSTUME__
#include "PythonSkillCostume.h"
#endif
#ifdef ENABLE_STACK_ATTR
#include "PythonItemStackAttr.h"
#endif
#ifdef ENABLE_ITEM_STICKER_SYSTEM
#include "StickerCatalog.h"
#endif

extern int TWOHANDED_WEWAPON_ATT_SPEED_DECREASE_VALUE;

PyObject * itemSetUseSoundFileName(PyObject * poSelf, PyObject * poArgs)
{
	int iUseSound;
	if (!PyTuple_GetInteger(poArgs, 0, &iUseSound))
		return Py_BadArgument();

	char* szFileName;
	if (!PyTuple_GetString(poArgs, 1, &szFileName))
		return Py_BadArgument();

	CPythonItem& rkItem=CPythonItem::Instance();
	rkItem.SetUseSoundFileName(iUseSound, szFileName);
	return Py_BuildNone();
}

PyObject* itemIsWeddingItem(PyObject* poSelf, PyObject* poArgs)
{
	DWORD dwItemIndex;
	switch (PyTuple_Size(poArgs))
	{
	case 0:
	{
		CItemData* pItemData = CItemManager::Instance().GetSelectedItemDataPointer();
		if (!pItemData)
			return Py_BuildException("No item selected!");
		dwItemIndex = pItemData->GetIndex();
		break;
	}
	case 1:
	{
		if (!PyTuple_GetUnsignedLong(poArgs, 0, &dwItemIndex))
			return Py_BuildException();
		break;
	}
	default:
		return Py_BuildException();
	}
	//if ((dwItemIndex == 50201 || dwItemIndex == 50202) || (dwItemIndex >= 11901 && dwItemIndex <= 11914))
	//	return Py_BuildValue("i", TRUE);

	switch (dwItemIndex)
	{
		case CItemData::WEDDING_TUXEDO1:
		case CItemData::WEDDING_TUXEDO2:
		case CItemData::WEDDING_TUXEDO3:
		case CItemData::WEDDING_TUXEDO4:
		case CItemData::WEDDING_BRIDE_DRESS1:
		case CItemData::WEDDING_BRIDE_DRESS2:
		case CItemData::WEDDING_BRIDE_DRESS3:
		case CItemData::WEDDING_BRIDE_DRESS4:
		case CItemData::WEDDING_BOUQUET1:
		case CItemData::WEDDING_BOUQUET2:
			return Py_BuildValue("i", TRUE);
			break;
	}

	return Py_BuildValue("i", FALSE);
}

PyObject* itemGetItemNameByVnum(PyObject* poSelf, PyObject* poArgs)
{
	DWORD dwItemIndex;
	if (!PyTuple_GetUnsignedLong(poArgs, 0, &dwItemIndex))
		return Py_BadArgument();

	if (!CItemManager::Instance().SelectItemData(dwItemIndex))
	{
		return Py_BuildValue("s", "");
	}

	return Py_BuildValue("s", CItemManager::Instance().GetSelectedItemDataPointer()->GetName());
}

PyObject * itemSetDropSoundFileName(PyObject * poSelf, PyObject * poArgs)
{
	int iDropSound;
	if (!PyTuple_GetInteger(poArgs, 0, &iDropSound))
		return Py_BadArgument();

	char* szFileName;
	if (!PyTuple_GetString(poArgs, 1, &szFileName))
		return Py_BadArgument();

	CPythonItem& rkItem=CPythonItem::Instance();
	rkItem.SetDropSoundFileName(iDropSound, szFileName);
	return Py_BuildNone();
}

PyObject * itemIsValidItem(PyObject * poSelf, PyObject * poArgs)
{
	int iIndex;
	if (!PyTuple_GetInteger(poArgs, 0, &iIndex))
		return Py_BadArgument();

	if (iIndex <= 0)
		return Py_BuildValue("i", 0);

	CItemData * pItemData = NULL;
	return Py_BuildValue("i", CItemManager::Instance().GetItemDataPointer(iIndex, &pItemData) ? 1 : 0);
}

PyObject * itemSelectItem(PyObject * poSelf, PyObject * poArgs)
{
	int iIndex;
	if (!PyTuple_GetInteger(poArgs, 0, &iIndex))
		return Py_BadArgument();

	if (!CItemManager::Instance().SelectItemData(iIndex))
	{
		// Fallback icon item; silent if missing (stale locale pack / fast-login).
		CItemManager::Instance().SelectItemData(60001);
	}

	return Py_BuildNone();
}

PyObject * itemGetItemName(PyObject * poSelf, PyObject * poArgs)
{
	CItemData * pItemData = CItemManager::Instance().GetSelectedItemDataPointer();
	if (!pItemData)
		return Py_BuildValue("s", "");

	return Py_BuildValue("s", pItemData->GetName());
}

PyObject * itemGetItemDescription(PyObject * poSelf, PyObject * poArgs)
{
	CItemData * pItemData = CItemManager::Instance().GetSelectedItemDataPointer();
	if (!pItemData)
		return Py_BuildException("no selected item data");

	return Py_BuildValue("s", pItemData->GetDescription());
}

PyObject * itemGetItemSummary(PyObject * poSelf, PyObject * poArgs)
{
	CItemData * pItemData = CItemManager::Instance().GetSelectedItemDataPointer();
	if (!pItemData)
		return Py_BuildException("no selected item data");

	return Py_BuildValue("s", pItemData->GetSummary());
}

PyObject * itemGetItemRed(PyObject * poSelf, PyObject * poArgs)
{
	CItemData * pItemData = CItemManager::Instance().GetSelectedItemDataPointer();
	if (!pItemData)
		return Py_BuildException("no selected item data");

	return Py_BuildValue("s", pItemData->GetRed());
}
PyObject * itemGetItemBlue(PyObject * poSelf, PyObject * poArgs)
{
	CItemData * pItemData = CItemManager::Instance().GetSelectedItemDataPointer();
	if (!pItemData)
		return Py_BuildException("no selected item data");

	return Py_BuildValue("s", pItemData->GetBlue());
}
PyObject * itemGetItemGreen(PyObject * poSelf, PyObject * poArgs)
{
	CItemData * pItemData = CItemManager::Instance().GetSelectedItemDataPointer();
	if (!pItemData)
		return Py_BuildException("no selected item data");

	return Py_BuildValue("s", pItemData->GetGreen());
}
PyObject * itemGetItemYellow(PyObject * poSelf, PyObject * poArgs)
{
	CItemData * pItemData = CItemManager::Instance().GetSelectedItemDataPointer();
	if (!pItemData)
		return Py_BuildException("no selected item data");

	return Py_BuildValue("s", pItemData->GetYellow());
}
PyObject * itemGetItemOrange(PyObject * poSelf, PyObject * poArgs)
{
	CItemData * pItemData = CItemManager::Instance().GetSelectedItemDataPointer();
	if (!pItemData)
		return Py_BuildException("no selected item data");

	return Py_BuildValue("s", pItemData->GetOrange());
}
PyObject * itemGetItemPink(PyObject * poSelf, PyObject * poArgs)
{
	CItemData * pItemData = CItemManager::Instance().GetSelectedItemDataPointer();
	if (!pItemData)
		return Py_BuildException("no selected item data");

	return Py_BuildValue("s", pItemData->GetPink());
}
PyObject * itemGetItemPurple(PyObject * poSelf, PyObject * poArgs)
{
	CItemData * pItemData = CItemManager::Instance().GetSelectedItemDataPointer();
	if (!pItemData)
		return Py_BuildException("no selected item data");

	return Py_BuildValue("s", pItemData->GetPurple());
}

PyObject * itemGetIconImage(PyObject * poSelf, PyObject * poArgs)
{
	CItemData * pItemData = CItemManager::Instance().GetSelectedItemDataPointer();
	if (!pItemData)
		return Py_BuildNone();

//	if (CItemData::ITEM_TYPE_SKILLBOOK == pItemData->GetType())
//	{
//		char szItemName[64+1];
//		_snprintf(szItemName, "d:/ymir work/ui/items/etc/book_%02d.sub", );
//		CGraphicImage * pImage = (CGraphicImage *)CResourceManager::Instance().GetResourcePointer(szItemName);
//	}

	return Py_BuildPointer(pItemData->GetIconImage());
}

PyObject * itemGetIconImageFileName(PyObject * poSelf, PyObject * poArgs)
{
	CItemData * pItemData = CItemManager::Instance().GetSelectedItemDataPointer();
	if (!pItemData)
		return Py_BuildValue("s", "");

	CGraphicSubImage * pImage = pItemData->GetIconImage();
	if (!pImage)
		return Py_BuildValue("s", "");

	return Py_BuildValue("s", pImage->GetFileName());
}

PyObject * itemGetItemSize(PyObject * poSelf, PyObject * poArgs)
{
	CItemData * pItemData = CItemManager::Instance().GetSelectedItemDataPointer();
	if (!pItemData)
		return Py_BuildException("no selected item data");

	return Py_BuildValue("(ii)", 1, pItemData->GetSize());
}

PyObject * itemGetItemType(PyObject * poSelf, PyObject * poArgs)
{
	CItemData * pItemData = CItemManager::Instance().GetSelectedItemDataPointer();
	if (!pItemData)
		return Py_BuildException("no selected item data");

	return Py_BuildValue("i", pItemData->GetType());
}

PyObject * itemGetItemSubType(PyObject * poSelf, PyObject * poArgs)
{
	CItemData * pItemData = CItemManager::Instance().GetSelectedItemDataPointer();
	if (!pItemData)
		return Py_BuildException("no selected item data");

	return Py_BuildValue("i", pItemData->GetSubType());
}

PyObject * itemGetIBuyItemPrice(PyObject * poSelf, PyObject * poArgs)
{
	CItemData * pItemData = CItemManager::Instance().GetSelectedItemDataPointer();

	if (!pItemData)
		return Py_BuildException("no selected item data");

	return PyLong_FromLongLong(pItemData->GetIBuyItemPrice());
}

PyObject * itemGetISellItemPrice(PyObject * poSelf, PyObject * poArgs)
{
	CItemData * pItemData = CItemManager::Instance().GetSelectedItemDataPointer();

	if (!pItemData)
		return Py_BuildException("no selected item data");

	return PyLong_FromLongLong(pItemData->GetISellItemPrice());
}


PyObject * itemIsAntiFlag(PyObject * poSelf, PyObject * poArgs)
{
	int iFlag;
	if (!PyTuple_GetInteger(poArgs, 0, &iFlag))
		return Py_BadArgument();

	CItemData * pItemData = CItemManager::Instance().GetSelectedItemDataPointer();
	if (!pItemData)
		return Py_BuildException("no selected item data");

	return Py_BuildValue("i", pItemData->IsAntiFlag(iFlag));
}

PyObject * itemIsFlag(PyObject * poSelf, PyObject * poArgs)
{
	int iFlag;
	if (!PyTuple_GetInteger(poArgs, 0, &iFlag))
		return Py_BadArgument();

	CItemData * pItemData = CItemManager::Instance().GetSelectedItemDataPointer();
	if (!pItemData)
		return Py_BuildException("no selected item data");

	return Py_BuildValue("i", pItemData->IsFlag(iFlag));
}

PyObject * itemIsWearableFlag(PyObject * poSelf, PyObject * poArgs)
{
	int iFlag;
	if (!PyTuple_GetInteger(poArgs, 0, &iFlag))
		return Py_BadArgument();

	CItemData * pItemData = CItemManager::Instance().GetSelectedItemDataPointer();
	if (!pItemData)
		return Py_BuildException("no selected item data");

	return Py_BuildValue("i", pItemData->IsWearableFlag(iFlag));
}

PyObject * itemIs1GoldItem(PyObject * poSelf, PyObject * poArgs)
{
	CItemData * pItemData = CItemManager::Instance().GetSelectedItemDataPointer();
	if (!pItemData)
		return Py_BuildException("no selected item data");

	return Py_BuildValue("i", pItemData->IsFlag(ITEM_FLAG_COUNT_PER_1GOLD));
}

PyObject * itemGetLimit(PyObject * poSelf, PyObject * poArgs)
{
	int iValueIndex;
	if (!PyTuple_GetInteger(poArgs, 0, &iValueIndex))
		return Py_BadArgument();

	CItemData * pItemData = CItemManager::Instance().GetSelectedItemDataPointer();
	if (!pItemData)
		return Py_BuildException("Not yet select item data");

	CItemData::TItemLimit ItemLimit;
	if (!pItemData->GetLimit(iValueIndex, &ItemLimit))
		return Py_BuildException();

	return Py_BuildValue("ii", ItemLimit.bType, ItemLimit.lValue);
}

PyObject * itemGetAffect(PyObject * poSelf, PyObject * poArgs)
{
	int iValueIndex;
	if (!PyTuple_GetInteger(poArgs, 0, &iValueIndex))
		return Py_BadArgument();

	CItemData * pItemData = CItemManager::Instance().GetSelectedItemDataPointer();
	if (!pItemData)
		return Py_BuildException("Not yet select item data");

	CItemData::TItemApply ItemApply;
	if (!pItemData->GetApply(iValueIndex, &ItemApply))
		return Py_BuildException();

	if ((CItemData::APPLY_ATT_SPEED == ItemApply.bType) && (CItemData::ITEM_TYPE_WEAPON == pItemData->GetType()) && (CItemData::WEAPON_TWO_HANDED == pItemData->GetSubType()))
	{
		ItemApply.lValue -= TWOHANDED_WEWAPON_ATT_SPEED_DECREASE_VALUE;
	}

	return Py_BuildValue("ii", ItemApply.bType, ItemApply.lValue);
}

PyObject * itemGetValue(PyObject * poSelf, PyObject * poArgs)
{
	int iValueIndex;
	if (!PyTuple_GetInteger(poArgs, 0, &iValueIndex))
		return Py_BadArgument();

	CItemData * pItemData = CItemManager::Instance().GetSelectedItemDataPointer();
	if (!pItemData)
		return Py_BuildException("Not yet select item data");

	return Py_BuildValue("i", pItemData->GetValue(iValueIndex));
}

PyObject * itemGetSocket(PyObject * poSelf, PyObject * poArgs)
{
	int iValueIndex;
	if (!PyTuple_GetInteger(poArgs, 0, &iValueIndex))
		return Py_BadArgument();

	CItemData * pItemData = CItemManager::Instance().GetSelectedItemDataPointer();
	if (!pItemData)
		return Py_BuildException("Not yet select item data");

	return Py_BuildValue("i", pItemData->GetSocket(iValueIndex));
}

PyObject * itemGetIconInstance(PyObject * poSelf, PyObject * poArgs)
{
	CItemData * pItemData = CItemManager::Instance().GetSelectedItemDataPointer();
	if (!pItemData)
		return Py_BuildException("Not yet select item data");

	CGraphicSubImage * pImage = pItemData->GetIconImage();
	if (!pImage)
		return Py_BuildException("Cannot get icon image by %d", pItemData->GetIndex());

	CGraphicImageInstance * pImageInstance = CGraphicImageInstance::New();
	pImageInstance->SetImagePointer(pImage);

	return Py_BuildPointer(pImageInstance);
}

PyObject * itemDeleteIconInstance(PyObject * poSelf, PyObject * poArgs)
{
	uintptr_t iHandle;
	if (!PyTuple_GetInteger(poArgs, 0, &iHandle))
		return Py_BadArgument();

	CGraphicImageInstance::Delete((CGraphicImageInstance *) iHandle);

	return Py_BuildNone();
}

PyObject * itemIsEquipmentVID(PyObject * poSelf, PyObject * poArgs)
{
	int iItemVID;
	if (!PyTuple_GetInteger(poArgs, 0, &iItemVID))
		return Py_BadArgument();

	CItemManager::Instance().SelectItemData(iItemVID);
	CItemData * pItemData = CItemManager::Instance().GetSelectedItemDataPointer();
	if (!pItemData)
		return Py_BuildException("Not yet select item data");

	return Py_BuildValue("i", pItemData->IsEquipment());
}

#ifdef ENABLE_ITEM_STICKER_SYSTEM
PyObject* itemGetStickerTextureFileName(PyObject* poSelf, PyObject* poArgs)
{
	int iVnum;
	if (!PyTuple_GetInteger(poArgs, 0, &iVnum))
		return Py_BadArgument();

	const std::string path = CStickerCatalog::Instance().GetTexturePath((DWORD) iVnum);
	return Py_BuildValue("s", path.c_str());
}
#endif

// 2005.05.20.myevan.���� USE_TYPE üũ
PyObject* itemGetUseType(PyObject * poSelf, PyObject * poArgs)
{
	int iItemVID;
	if (!PyTuple_GetInteger(poArgs, 0, &iItemVID))
		return Py_BadArgument();

	CItemManager::Instance().SelectItemData(iItemVID);
	CItemData * pItemData = CItemManager::Instance().GetSelectedItemDataPointer();
	if (!pItemData)
		return Py_BuildException("Can't find select item data");

	return Py_BuildValue("s", pItemData->GetUseTypeString());
}

PyObject * itemIsRefineScroll(PyObject * poSelf, PyObject * poArgs)
{
	int iItemIndex;
	if (!PyTuple_GetInteger(poArgs, 0, &iItemIndex))
		return Py_BadArgument();

	CItemManager::Instance().SelectItemData(iItemIndex);
	CItemData * pItemData = CItemManager::Instance().GetSelectedItemDataPointer();
	if (!pItemData)
		return Py_BuildException("Can't find select item data");

	if (pItemData->GetType() != CItemData::ITEM_TYPE_USE)
		return Py_BuildValue("i", FALSE);

	switch (pItemData->GetSubType())
	{
		case USE_TUNING:
			return Py_BuildValue("i", TRUE);
			break;
	}

	return Py_BuildValue("i", FALSE);
}

PyObject * itemIsDetachScroll(PyObject * poSelf, PyObject * poArgs)
{
	int iItemIndex;
	if (!PyTuple_GetInteger(poArgs, 0, &iItemIndex))
		return Py_BadArgument();

	CItemManager::Instance().SelectItemData(iItemIndex);
	CItemData * pItemData = CItemManager::Instance().GetSelectedItemDataPointer();
	if (!pItemData)
		return Py_BuildException("Can't find select item data");

	int iType = pItemData->GetType();
	int iSubType = pItemData->GetSubType();
	if (iType == CItemData::ITEM_TYPE_USE)
	if (iSubType == USE_DETACHMENT)
	{
#ifdef ENABLE_SASH_SYSTEM
		if (pItemData->GetIndex() == SASH_EXTRACT_ABSORBED_VNUM)
			return Py_BuildValue("i", FALSE);
#endif
		return Py_BuildValue("i", TRUE);
	}

	return Py_BuildValue("i", FALSE);
}

PyObject * itemCanAddToQuickSlotItem(PyObject * poSelf, PyObject * poArgs)
{
	int iItemIndex;
	if (!PyTuple_GetInteger(poArgs, 0, &iItemIndex))
		return Py_BadArgument();

	CItemManager::Instance().SelectItemData(iItemIndex);
	CItemData * pItemData = CItemManager::Instance().GetSelectedItemDataPointer();
	if (!pItemData)
		return Py_BuildException("Can't find select item data");

	if (CItemData::ITEM_TYPE_USE == pItemData->GetType() || CItemData::ITEM_TYPE_QUEST == pItemData->GetType())
	{
		return Py_BuildValue("i", TRUE);
	}

	return Py_BuildValue("i", FALSE);
}

PyObject * itemIsKey(PyObject * poSelf, PyObject * poArgs)
{
	int iItemIndex;
	if (!PyTuple_GetInteger(poArgs, 0, &iItemIndex))
		return Py_BadArgument();

	CItemManager::Instance().SelectItemData(iItemIndex);
	CItemData * pItemData = CItemManager::Instance().GetSelectedItemDataPointer();
	if (!pItemData)
		return Py_BuildException("Can't find select item data");

	if (CItemData::ITEM_TYPE_TREASURE_KEY == pItemData->GetType())
	{
		return Py_BuildValue("i", TRUE);
	}

	return Py_BuildValue("i", FALSE);
}

PyObject * itemIsMetin(PyObject * poSelf, PyObject * poArgs)
{
	int iItemIndex;
	if (!PyTuple_GetInteger(poArgs, 0, &iItemIndex))
		return Py_BadArgument();

	CItemManager::Instance().SelectItemData(iItemIndex);
	CItemData * pItemData = CItemManager::Instance().GetSelectedItemDataPointer();
	if (!pItemData)
		return Py_BuildException("Can't find select item data");

	if (CItemData::ITEM_TYPE_METIN == pItemData->GetType())
	{
		return Py_BuildValue("i", TRUE);
	}

	return Py_BuildValue("i", FALSE);
}

PyObject * itemRender(PyObject * poSelf, PyObject * poArgs)
{
	CPythonItem::Instance().Render();
	return Py_BuildNone();
}

PyObject * itemUpdate(PyObject * poSelf, PyObject * poArgs)
{
	IAbstractApplication& rkApp=IAbstractApplication::GetSingleton();

	POINT ptMouse;
	rkApp.GetMousePosition(&ptMouse);

	CPythonItem::Instance().Update(ptMouse);
	return Py_BuildNone();
}

PyObject * itemCreateItem(PyObject * poSelf, PyObject * poArgs)
{
	int iVirtualID;
	if (!PyTuple_GetInteger(poArgs, 0, &iVirtualID))
		return Py_BadArgument();
	int iVirtualNumber;
	if (!PyTuple_GetInteger(poArgs, 1, &iVirtualNumber))
		return Py_BadArgument();

	float x;
	if (!PyTuple_GetFloat(poArgs, 2, &x))
		return Py_BadArgument();
	float y;
	if (!PyTuple_GetFloat(poArgs, 3, &y))
		return Py_BadArgument();
	float z;
	if (!PyTuple_GetFloat(poArgs, 4, &z))
		return Py_BadArgument();

	bool bDrop = true;
	PyTuple_GetBoolean(poArgs, 5, &bDrop);

	CPythonItem::Instance().CreateItem(iVirtualID, iVirtualNumber, x, y, z, bDrop);

	return Py_BuildNone();
}

PyObject * itemDeleteItem(PyObject * poSelf, PyObject * poArgs)
{
	int iVirtualID;
	if (!PyTuple_GetInteger(poArgs, 0, &iVirtualID))
		return Py_BadArgument();

	CPythonItem::Instance().DeleteItem(iVirtualID);
	return Py_BuildNone();
}

PyObject * itemPick(PyObject * poSelf, PyObject * poArgs)
{
	DWORD dwItemID;
	if (CPythonItem::Instance().GetPickedItemID(&dwItemID))
		return Py_BuildValue("i", dwItemID);
	else
		return Py_BuildValue("i", -1);
}

PyObject* itemGetPointTypeByApplyType(PyObject*/* poSelf*/, PyObject* poArgs)
{
	BYTE bType = 0;
	if (!PyTuple_GetByte(poArgs, 0, &bType))
	{
		return Py_BuildException();
	}

	return Py_BuildValue("i", ApplyTypeToPointType(bType));
}

PyObject* itemGetApplyTypeByPointType(PyObject*/* poSelf*/, PyObject* poArgs)
{
	BYTE bType = 0;
	if (!PyTuple_GetByte(poArgs, 0, &bType))
	{
		return Py_BuildException();
	}

	return Py_BuildValue("i", PointTypeToApplyType(bType));
}

PyObject* itemLoadItemTable(PyObject* poSelf, PyObject* poArgs)
{
	char * szFileName;
	if (!PyTuple_GetString(poArgs, 0, &szFileName))
		return Py_BadArgument();

	CItemManager::Instance().LoadItemTable(szFileName);
	return Py_BuildNone();
}

PyObject* itemGetItemNamesFull(PyObject* poSelf, PyObject* poArgs)
{
	const auto itemMap = CItemManager::Instance().GetItems();
	PyObject* poList = PyList_New(static_cast<Py_ssize_t>(itemMap.size()));
	if (!poList)
		return NULL;
	Py_ssize_t i = 0;
	for (auto it = itemMap.begin(); it != itemMap.end(); ++it, ++i)
	{
		CItemData* pData = it->second;
		PyObject* poDict = pData
			? Py_BuildValue("{s:i,s:s}", "itemVnum", pData->GetIndex(), "itemName", pData->GetName())
			: PyDict_New();
		if (!poDict)
		{
			Py_DECREF(poList);
			return NULL;
		}
		PyList_SET_ITEM(poList, i, poDict);
	}
	return poList;
}

#ifdef ENABLE_DROP_ITEM_WORLDARD

PyObject * itemGetItemNames(PyObject * poSelf, PyObject * poArgs)
{
	const auto m_ItemMap = CItemManager::Instance().GetItems();
	auto f = m_ItemMap.begin();
	PyObject* dict = PyTuple_New(m_ItemMap.size());
	if (!dict)
		return NULL;
	int i = 0;
	while (m_ItemMap.end() != f)
	{
		PyObject* item = Py_BuildValue("{s:i,s:s}", "vnum", f->second->GetIndex(), "name", f->second->GetName());
		if (!item)
		{
			Py_DECREF(dict);
			return NULL;
		}
		PyTuple_SetItem(dict, i++, item);
		f++;
	}
	return dict;
}

#endif

#include <cctype>
PyObject* itemGetItemsByName(PyObject* poSelf, PyObject* poArgs)
{
	char* szItemName;
	if (!PyTuple_GetString(poArgs, 0, &szItemName))
		return Py_BadArgument();
	const auto m_vec_ItemRange = CItemManager::Instance().GetItems();
	std::string searchedFileName(szItemName);
	PyObject* poList = PyList_New(0);
	if (!poList)
		return NULL;

	for (auto i = m_vec_ItemRange.begin(); i != m_vec_ItemRange.end(); ++i)
	{
		CItemData* p = i->second;
		const CItemData::TItemTable* pTable = p->GetTable();
		if (pTable)
		{
			std::string tempFileName(pTable->szLocaleName);
			std::transform(tempFileName.begin(), tempFileName.end(), tempFileName.begin(),[](unsigned char c) { return std::tolower(c); });
			if (tempFileName.compare(0, searchedFileName.length(), searchedFileName) == 0)
			{
				PyObject* poItemVnum = PyInt_FromLong(pTable->dwVnum);
				if (!poItemVnum || PyList_Append(poList, poItemVnum) < 0)
				{
					Py_XDECREF(poItemVnum);
					Py_DECREF(poList);
					return NULL;
				}
				Py_DECREF(poItemVnum);
			}
		}
	}
	return poList;
}

#if defined(ENABLE_SHOW_CHEST_DROP)
#include "../EterPythonLib/grid.h"
#include "PythonNetworkStream.h"

PyObject* itemHasDropInfo(PyObject* poSelf, PyObject* poArgs)
{
	int iItemIndex;
	if (!PyTuple_GetInteger(poArgs, 0, &iItemIndex))
		return Py_BadArgument();
	
	CItemData* pItemData;
	if (!CItemManager::Instance().GetItemDataPointer(iItemIndex, &pItemData))
		return Py_BuildValue("b", false);

	switch (pItemData->GetType())
	{
	case CItemData::EItemType::ITEM_TYPE_GIFTBOX:
	case CItemData::EItemType::ITEM_TYPE_TREASURE_BOX:
		break;
	default:
		return Py_BuildValue("b", false);
	}
	
	const CItemManager::TChestDropItemInfoVec* vDropInfo = CItemManager::Instance().GetItemDropInfoVec(iItemIndex);
	const bool bHasInfo = (vDropInfo != nullptr && (vDropInfo->empty() == false));

	return Py_BuildValue("b", bHasInfo);
}

PyObject* itemGetDropClear(PyObject* poSelf, PyObject* poArgs)
{
	int iItemIndex;
	if (!PyTuple_GetInteger(poArgs, 0, &iItemIndex))
		return Py_BadArgument();
	CItemManager::Instance().ClearChest(iItemIndex);
	return Py_BuildNone();
}
PyObject* itemGetDropInfo(PyObject* poSelf, PyObject* poArgs)
{
	int iItemIndex;
	if (!PyTuple_GetInteger(poArgs, 0, &iItemIndex))
		return Py_BadArgument();

	PyObject* poList = PyList_New(0);
	uint8_t pageCount(0);

	const CItemManager::TChestDropItemInfoVec* vDropInfo = CItemManager::Instance().GetItemDropInfoVec(iItemIndex);
	if (vDropInfo != nullptr && vDropInfo->empty() == false)
	{
		CGrid m_Grid(5, 8);

		for (CItemManager::TChestDropItemInfoVec::const_iterator it = vDropInfo->begin(); it != vDropInfo->end(); ++it)
		{
			const CItemManager::SDropItemInfo& dwDropInfo = *it;

			CItemData* pItemData;
			if (!CItemManager::Instance().GetItemDataPointer(dwDropInfo.dwDropVnum, &pItemData))
				continue;

			const BYTE bItemSize = pItemData->GetSize();

			while (true)
			{
				const int iPos = m_Grid.FindBlank(1, bItemSize);

				if (iPos >= 0)
				{
					m_Grid.Put(iPos, 1, bItemSize);
					PyList_Append(poList, Py_BuildValue("iiii", pageCount, iPos, dwDropInfo.dwDropVnum, dwDropInfo.iCount));
					break;
				}
				else
				{
					m_Grid.Clear();
					++pageCount;
				}
			}
		}
	}
	else
	{
		char cmd[54];
		snprintf(cmd, sizeof(cmd), "/chestdrop %d",iItemIndex);
		CPythonNetworkStream::Instance().SendChatPacket(cmd, CHAT_TYPE_COMMAND);
	}

	return Py_BuildValue("iO", pageCount, poList);
}
#endif

#ifdef ENABLE_WIKI
PyObject* itemGetRefineSet(PyObject* poSelf, PyObject* poArgs)
{
	CItemData* pItemData = CItemManager::Instance().GetSelectedItemDataPointer();
	if (!pItemData)
		return Py_BuildException("Can't find select item data");
	return Py_BuildValue("i", pItemData->GetRefinedSet());
}
PyObject* itemGetRefinedVnum(PyObject* poSelf, PyObject* poArgs)
{
	CItemData* pItemData = CItemManager::Instance().GetSelectedItemDataPointer();
	if (!pItemData)
		return Py_BuildException("Can't find select item data");
	return Py_BuildValue("i", pItemData->GetRefinedVnum());
}

PyObject* itemSelectItemWiki(PyObject* poSelf, PyObject* poArgs)
{
	int iIndex;
	if (!PyTuple_GetInteger(poArgs, 0, &iIndex))
		return Py_BadArgument();
	if (!CItemManager::Instance().SelectItemData(iIndex))
		return Py_BuildValue("i", 0);
	return Py_BuildValue("i", 1);
}
#endif

#ifdef USE_OFFLINESHOP_SEARCH_V2
PyObject* itemGetItemDataByNamePart(PyObject*/* poSelf*/, PyObject* poArgs)
{
    std::string stHint;
    if (!PyTuple_GetString(poArgs, 0, stHint))
    {
        return Py_BuildException();
    }

    if (stHint.empty())
    {
        return Py_BuildValue("(si)", "", -1);
    }

    std::string recvHint;
    uint32_t recvVnum;
    if (CItemManager::Instance().GetNameByHint(stHint, recvHint, recvVnum))
    {
        return Py_BuildValue("(si)", recvHint.c_str(), recvVnum);
    }

    return Py_BuildValue("(si)", "", -1);
}
#endif

#ifdef USE_DROP_AFFECT_BONUSES
PyObject* itemIsDropAffectBonus(PyObject*/* poSelf*/, PyObject* poArgs)
{
	DWORD dwItemVnum;
	if (!PyTuple_GetUnsignedLong(poArgs, 0, &dwItemVnum))
	{
		return Py_BuildException();
	}

	return Py_BuildValue("b", ItIsDropAffectBonus(dwItemVnum));
}
#endif

#ifdef USE_PREMIUM_AFFECT
PyObject* itemIsPremiumUser(PyObject*/* poSelf*/, PyObject* poArgs)
{
	DWORD dwItemVnum;
	if (!PyTuple_GetUnsignedLong(poArgs, 0, &dwItemVnum))
	{
		return Py_BuildException();
	}

	return Py_BuildValue("b", IsPremiumUserItem(dwItemVnum));
}
#endif

PyObject* itemGetApplyPoint(PyObject* poSelf, PyObject* poArgs)
{
	int applyType = 0;
	if (!PyTuple_GetInteger(poArgs, 0, &applyType))
		return Py_BadArgument();

	return Py_BuildValue("i", ApplyTypeToPointType((BYTE)applyType));
}

#ifdef ENABLE_PREVIEW_COSTUME
PyObject* itemGetAllPreviewItems(PyObject* poSelf, PyObject* poArgs)
{
	int iCategory;
	if (!PyTuple_GetInteger(poArgs, 0, &iCategory))
		return Py_BadArgument();

	int iRace;
	if (!PyTuple_GetInteger(poArgs, 1, &iRace))
		return Py_BadArgument();

	int iGender;
	if (!PyTuple_GetInteger(poArgs, 2, &iGender))
		return Py_BadArgument();

	// Category mapping:
	// 0: Costume Body
	// 1: Costume Hair
	// 2: Weapon Skin (Costume Weapon)
	// 3: Mount
	// 4: Pet
	// 5: Weapon Effect (Shining Weapon)
	// 6: Costume Effect (Shining Armor)
	// 7: Mount Skin
	// 8: Aura
	// 9: Aura Skin
	// 10: Pet Skin

	std::vector<DWORD> vnumList;
	const auto& itemMap = CItemManager::Instance().GetItems();

	// Determine anti-flags based on race
	DWORD dwAntiRaceFlag = 0;
	switch (iRace)
	{
		case 0: case 4: // Warrior M/W
			dwAntiRaceFlag = ITEM_ANTIFLAG_WARRIOR;
			break;
		case 1: case 5: // Assassin M/W
			dwAntiRaceFlag = ITEM_ANTIFLAG_ASSASSIN;
			break;
		case 2: case 6: // Sura M/W
			dwAntiRaceFlag = ITEM_ANTIFLAG_SURA;
			break;
		case 3: case 7: // Shaman M/W
			dwAntiRaceFlag = ITEM_ANTIFLAG_SHAMAN;
			break;
#ifdef ENABLE_WOLFMAN_CHARACTER
		case 8: // Wolfman
			dwAntiRaceFlag = ITEM_ANTIFLAG_WOLFMAN;
			break;
#endif
	}

	DWORD dwAntiGenderFlag = (iGender == 0) ? ITEM_ANTIFLAG_MALE : ITEM_ANTIFLAG_FEMALE;

	for (auto& it : itemMap)
	{
		CItemData* pItemData = it.second;
		if (!pItemData)
			continue;

		const CItemData::TItemTable* pTable = pItemData->GetTable();
		if (!pTable)
			continue;

		BYTE bType = pTable->bType;
		BYTE bSubType = pTable->bSubType;
		bool bMatch = false;

		switch (iCategory)
		{
			case 0: // Costume Body
				if (bType == CItemData::ITEM_TYPE_COSTUME && bSubType == CItemData::COSTUME_BODY)
					bMatch = true;
				break;
			case 1: // Costume Hair
				if (bType == CItemData::ITEM_TYPE_COSTUME && bSubType == CItemData::COSTUME_HAIR)
					bMatch = true;
				break;
			case 2: // Weapon Skin (Costume Weapon)
#ifdef ENABLE_WEAPON_COSTUME_SYSTEM
				if (bType == CItemData::ITEM_TYPE_COSTUME && bSubType == CItemData::COSTUME_WEAPON)
					bMatch = true;
#endif
				break;
			case 3: // Mount (ITEM_TYPE_COSTUME + COSTUME_MOUNT)
#ifdef ENABLE_MOUNT_COSTUME_SYSTEM
				if (bType == CItemData::ITEM_TYPE_COSTUME && bSubType == CItemData::COSTUME_MOUNT)
					bMatch = true;
#endif
				break;
			case 4: // Pet (ITEM_TYPE_PET or ITEM_TYPE_COSTUME + COSTUME_PET)
#ifdef ENABLE_NEW_PET_SYSTEM
				// Check ITEM_TYPE_PET with PET_LEVELABLE subtype (growth pets)
				if (bType == CItemData::ITEM_TYPE_PET && bSubType == CItemData::PET_LEVELABLE)
					bMatch = true;
				// Also check costume pet type
				if (bType == CItemData::ITEM_TYPE_COSTUME && bSubType == CItemData::COSTUME_PET)
					bMatch = true;
#endif
				break;
			case 5: // Weapon Effect (Shining Weapon)
#ifdef ENABLE_SHINING_SYSTEM
				if (bType == CItemData::ITEM_TYPE_SHINING && bSubType == CItemData::SHINING_WEAPON)
					bMatch = true;
#endif
				break;
			case 6: // Costume Effect (Shining Armor)
#ifdef ENABLE_SHINING_SYSTEM
				if (bType == CItemData::ITEM_TYPE_SHINING && bSubType == CItemData::SHINING_ARMOR)
					bMatch = true;
#endif
				break;
			case 7: // Mount Skin
#ifdef ENABLE_MOUNT_SKIN
				if (bType == CItemData::ITEM_TYPE_COSTUME && bSubType == CItemData::COSTUME_MOUNT_SKIN)
					bMatch = true;
#endif
				break;
			case 8: // Aura
#ifdef ENABLE_AURA_SYSTEM
				if (bType == CItemData::ITEM_TYPE_COSTUME && bSubType == CItemData::COSTUME_AURA)
					bMatch = true;
#endif
				break;
			case 9: // Aura Skin
#ifdef ENABLE_AURA_SKIN
				if (bType == CItemData::ITEM_TYPE_COSTUME && bSubType == CItemData::COSTUME_AURA_SKIN)
					bMatch = true;
#endif
				break;
			case 10: // Pet Skin
#ifdef ENABLE_PET_SKIN
				if (bType == CItemData::ITEM_TYPE_COSTUME && bSubType == CItemData::COSTUME_PET_SKIN)
					bMatch = true;
#endif
				break;
			case 11: // Sash Skin (COSTUME_NEW_SASH)
				if (bType == CItemData::ITEM_TYPE_COSTUME && bSubType == CItemData::COSTUME_NEW_SASH)
					bMatch = true;
				break;
                        case 12: // Skill Costume
#ifdef __SKILL_COSTUME__
                                if (bType == CItemData::ITEM_TYPE_SKILL_COSTUME)
                                        bMatch = true;
#endif
                                break;
                        case 13: // Mount Costumes (COSTUME_MOUNT + COSTUME_MOUNT_SKIN combined)
#ifdef ENABLE_MOUNT_SKIN
                                if (bType == CItemData::ITEM_TYPE_COSTUME && bSubType == CItemData::COSTUME_MOUNT_SKIN)
                                        bMatch = true;
#endif
                                break;
                        case 14: // Pet Costumes (COSTUME_PET + COSTUME_PET_SKIN + PET_LEVELABLE combined)
#ifdef ENABLE_PET_SKIN
                                if (bType == CItemData::ITEM_TYPE_COSTUME && bSubType == CItemData::COSTUME_PET_SKIN)
                                        bMatch = true;
#endif
                                break;
		}

		// Skip items that don't match the requested category
		if (!bMatch)
			continue;

		// Check anti-flags for race and gender
		if (pTable->dwAntiFlags & dwAntiRaceFlag)
			continue;

		if (pTable->dwAntiFlags & dwAntiGenderFlag)
			continue;

		// Check if both male and female are blocked
		if ((pTable->dwAntiFlags & ITEM_ANTIFLAG_MALE) && (pTable->dwAntiFlags & ITEM_ANTIFLAG_FEMALE))
			continue;

		vnumList.push_back(pTable->dwVnum);
	}

	PyObject* poList = PyList_New(vnumList.size());
	for (size_t i = 0; i < vnumList.size(); ++i)
	{
		PyList_SetItem(poList, i, PyLong_FromUnsignedLong(vnumList[i]));
	}

	return poList;
}
#endif

#ifdef __SKILL_COSTUME__
PyObject* itemGetSkillCostumeMotionPath(PyObject* poSelf, PyObject* poArgs)
{
	DWORD dwVnum;
	if (!PyTuple_GetUnsignedLong(poArgs, 0, &dwVnum))
		return Py_BadArgument();

	const std::string& strPath = CPythonSkillCostume::Instance().GetMotionPath(dwVnum);
	return Py_BuildValue("s", strPath.c_str());
}

PyObject* itemGetSkillCostumeSlot(PyObject* poSelf, PyObject* poArgs)
{
	DWORD dwVnum;
	if (!PyTuple_GetUnsignedLong(poArgs, 0, &dwVnum))
		return Py_BadArgument();

	BYTE bSlot = CPythonSkillCostume::Instance().GetSkillSlot(dwVnum);
	return Py_BuildValue("i", bSlot);
}

PyObject* itemHasSkillCostumeData(PyObject* poSelf, PyObject* poArgs)
{
	DWORD dwVnum;
	if (!PyTuple_GetUnsignedLong(poArgs, 0, &dwVnum))
		return Py_BadArgument();

	const CPythonSkillCostume::TSkillCostumeData* pData = CPythonSkillCostume::Instance().GetSkillCostumeData(dwVnum);
	return Py_BuildValue("i", pData != nullptr ? 1 : 0);
}
#endif

#ifdef ENABLE_STACK_ATTR
PyObject* itemIsStackAttr(PyObject* poSelf, PyObject* poArgs)
{
	int iItemVnum;
	if (!PyTuple_GetInteger(poArgs, 0, &iItemVnum))
		return Py_BadArgument();
	return Py_BuildValue("i", CPythonItemStackAttr::Instance().IsItemStackAttr(iItemVnum));
}

PyObject* itemGetTypeBonus(PyObject* poSelf, PyObject* poArgs)
{
	int iItemVnum;
	int iIndex;
	if (!PyTuple_GetInteger(poArgs, 0, &iItemVnum))
		return Py_BadArgument();
	if (!PyTuple_GetInteger(poArgs, 1, &iIndex))
		return Py_BadArgument();
	return Py_BuildValue("i", CPythonItemStackAttr::Instance().GetTypeBonus(iItemVnum, iIndex));
}

PyObject* itemGetBonusType(PyObject* poSelf, PyObject* poArgs)
{
	int iItemVnum;
	int iIndex;
	if (!PyTuple_GetInteger(poArgs, 0, &iItemVnum))
		return Py_BadArgument();
	if (!PyTuple_GetInteger(poArgs, 1, &iIndex))
		return Py_BadArgument();
	return Py_BuildValue("i", CPythonItemStackAttr::Instance().GetBonusType(iItemVnum, iIndex));
}

PyObject* itemGetBonusRewardProgress(PyObject* poSelf, PyObject* poArgs)
{
	int iItemVnum;
	int iIndex;
	if (!PyTuple_GetInteger(poArgs, 0, &iItemVnum))
		return Py_BadArgument();
	if (!PyTuple_GetInteger(poArgs, 1, &iIndex))
		return Py_BadArgument();
	return Py_BuildValue("i", CPythonItemStackAttr::Instance().GetBonusRewardProgress(iItemVnum, iIndex));
}

PyObject* itemGetBonusMaxStack(PyObject* poSelf, PyObject* poArgs)
{
	int iItemVnum;
	int iIndex;
	if (!PyTuple_GetInteger(poArgs, 0, &iItemVnum))
		return Py_BadArgument();
	if (!PyTuple_GetInteger(poArgs, 1, &iIndex))
		return Py_BadArgument();
	return Py_BuildValue("i", CPythonItemStackAttr::Instance().GetBonusMaxStack(iItemVnum, iIndex));
}

PyObject* itemGetBonusVnum(PyObject* poSelf, PyObject* poArgs)
{
	int iItemVnum;
	int iIndex;
	if (!PyTuple_GetInteger(poArgs, 0, &iItemVnum))
		return Py_BadArgument();
	if (!PyTuple_GetInteger(poArgs, 1, &iIndex))
		return Py_BadArgument();
	return Py_BuildValue("i", CPythonItemStackAttr::Instance().GetBonusVnum(iItemVnum, iIndex));
}

PyObject* itemGetMaxBonus(PyObject* poSelf, PyObject* poArgs)
{
	int iItemVnum;
	int iIndex;
	if (!PyTuple_GetInteger(poArgs, 0, &iItemVnum))
		return Py_BadArgument();
	if (!PyTuple_GetInteger(poArgs, 1, &iIndex))
		return Py_BadArgument();
	return Py_BuildValue("i", CPythonItemStackAttr::Instance().GetMaxBonus(iItemVnum, iIndex));
}
#endif

void initItem()
{
	static PyMethodDef s_methods[] =
	{
		{ "SetUseSoundFileName",			itemSetUseSoundFileName,				METH_VARARGS },
		{ "SetDropSoundFileName",			itemSetDropSoundFileName,				METH_VARARGS },
		{ "IsValidItem",					itemIsValidItem,						METH_VARARGS },
		{ "SelectItem",						itemSelectItem,							METH_VARARGS },
		{ "GetItemName",					itemGetItemName,						METH_VARARGS },
		{ "GetItemDescription",				itemGetItemDescription,					METH_VARARGS },
		{ "GetItemSummary",					itemGetItemSummary,						METH_VARARGS },
		{ "GetItemRed",						itemGetItemRed,							METH_VARARGS },
		{ "GetItemBlue",					itemGetItemBlue,						METH_VARARGS },
		{ "GetItemGreen",					itemGetItemGreen,						METH_VARARGS },
		{ "GetItemYellow",					itemGetItemYellow,						METH_VARARGS },
		{ "GetItemOrange",					itemGetItemOrange,						METH_VARARGS },
		{ "GetItemPink",					itemGetItemPink,						METH_VARARGS },
		{ "GetItemPurple",					itemGetItemPurple,						METH_VARARGS },
		{ "GetIconImage",					itemGetIconImage,						METH_VARARGS },
		{ "GetIconImageFileName",			itemGetIconImageFileName,				METH_VARARGS },
		{ "GetItemSize",					itemGetItemSize,						METH_VARARGS },
		{ "GetItemType",					itemGetItemType,						METH_VARARGS },
		{ "GetItemSubType",					itemGetItemSubType,						METH_VARARGS },
		{ "GetIBuyItemPrice",				itemGetIBuyItemPrice,					METH_VARARGS },
		{ "GetISellItemPrice",				itemGetISellItemPrice,					METH_VARARGS },
		{ "IsAntiFlag",						itemIsAntiFlag,							METH_VARARGS },
		{ "IsFlag",							itemIsFlag,								METH_VARARGS },
		{ "IsWearableFlag",					itemIsWearableFlag,						METH_VARARGS },
		{ "Is1GoldItem",					itemIs1GoldItem,						METH_VARARGS },
		{ "GetLimit",						itemGetLimit,							METH_VARARGS },
		{ "GetAffect",						itemGetAffect,							METH_VARARGS },
		{ "GetValue",						itemGetValue,							METH_VARARGS },
		{ "GetSocket",						itemGetSocket,							METH_VARARGS },
		{ "GetIconInstance",				itemGetIconInstance,					METH_VARARGS },
		{ "GetUseType",						itemGetUseType,							METH_VARARGS },
#ifdef ENABLE_ITEM_STICKER_SYSTEM
		{ "GetStickerTextureFileName",		itemGetStickerTextureFileName,			METH_VARARGS },
#endif
		{ "DeleteIconInstance",				itemDeleteIconInstance,					METH_VARARGS },
		{ "IsEquipmentVID",					itemIsEquipmentVID,						METH_VARARGS },
		{ "IsRefineScroll",					itemIsRefineScroll,						METH_VARARGS },
		{ "IsDetachScroll",					itemIsDetachScroll,						METH_VARARGS },
		{ "IsKey",							itemIsKey,								METH_VARARGS },
		{ "IsMetin",						itemIsMetin,							METH_VARARGS },
		{ "CanAddToQuickSlotItem",			itemCanAddToQuickSlotItem,				METH_VARARGS },
		{ "IsWeddingItem",					itemIsWeddingItem,						METH_VARARGS },
		{ "GetItemNameByVnum",				itemGetItemNameByVnum,					METH_VARARGS },
		{ "GetItemNames",					itemGetItemNamesFull,					METH_VARARGS },

		{ "Update",							itemUpdate,								METH_VARARGS },
		{ "Render",							itemRender,								METH_VARARGS },
		{ "CreateItem",						itemCreateItem,							METH_VARARGS },
		{ "DeleteItem",						itemDeleteItem,							METH_VARARGS },
		{ "Pick",							itemPick,								METH_VARARGS },

		{ "LoadItemTable",					itemLoadItemTable,						METH_VARARGS },

#ifdef ENABLE_SEALBIND_SYSTEM
		{ "IsSealScroll",					itemIsSealScroll,						METH_VARARGS },
		{ "GetDefaultSealDate",				itemGetDefaultSealDate,					METH_VARARGS },
		{ "GetUnlimitedSealDate",			itemGetUnlimitedSealDate,				METH_VARARGS },
#endif
#ifdef ENABLE_DROP_ITEM_WORLDARD
		{ "GetNames", 						itemGetItemNames, 						METH_VARARGS },
#endif
		{ "GetPointTypeByApplyType", itemGetPointTypeByApplyType, METH_VARARGS },
		{ "GetApplyTypeByPointType", itemGetApplyTypeByPointType, METH_VARARGS },
		{"GetItemsByName", itemGetItemsByName, METH_VARARGS},
#if defined(ENABLE_SHOW_CHEST_DROP)
		{ "HasDropInfo",					itemHasDropInfo,						METH_VARARGS },
		{ "GetDropInfo",					itemGetDropInfo,						METH_VARARGS },
		{ "GetDropClear",					itemGetDropClear,						METH_VARARGS },
#endif
#ifdef ENABLE_WIKI
		{"SelectItemWiki", itemSelectItemWiki,											METH_VARARGS},
		{ "GetRefineSet",					itemGetRefineSet,							METH_VARARGS },
		{ "GetRefinedVnum",					itemGetRefinedVnum,							METH_VARARGS },
#endif

#ifdef USE_OFFLINESHOP_SEARCH_V2
        { "GetItemDataByNamePart", itemGetItemDataByNamePart, METH_VARARGS},
#endif
#ifdef USE_DROP_AFFECT_BONUSES
		{ "IsDropAffectBonus", itemIsDropAffectBonus, METH_VARARGS },
#endif
#ifdef USE_PREMIUM_AFFECT
		{ "IsPremiumUser", itemIsPremiumUser, METH_VARARGS },
#endif
		{ "GetApplyPoint",					itemGetApplyPoint,						METH_VARARGS },

#ifdef ENABLE_PREVIEW_COSTUME
		{ "GetAllPreviewItems",				itemGetAllPreviewItems,					METH_VARARGS },
#endif

#ifdef __SKILL_COSTUME__
		{ "GetSkillCostumeMotionPath",		itemGetSkillCostumeMotionPath,			METH_VARARGS },
		{ "GetSkillCostumeSlot",			itemGetSkillCostumeSlot,				METH_VARARGS },
		{ "HasSkillCostumeData",			itemHasSkillCostumeData,				METH_VARARGS },
#endif
#ifdef ENABLE_STACK_ATTR
		{ "IsItemStackAttr",				itemIsStackAttr,						METH_VARARGS },
		{ "GetTypeBonus",					itemGetTypeBonus,						METH_VARARGS },
		{ "GetBonusType",					itemGetBonusType,						METH_VARARGS },
		{ "GetBonusRewardProgress",			itemGetBonusRewardProgress,				METH_VARARGS },
		{ "GetBonusMaxStack",				itemGetBonusMaxStack,					METH_VARARGS },
		{ "GetBonusVnum",					itemGetBonusVnum,						METH_VARARGS },
		{ "GetMaxBonus",					itemGetMaxBonus,						METH_VARARGS },
#endif

		{ NULL,								NULL,									NULL		 },
	};

	//PyObject * poModule = Py_InitModule("item", s_methods);
	PyObject* poModule = Py_InitModule ("item", s_methods);
	
#ifdef ENABLE_AURA_SYSTEM
	PyModule_AddIntConstant(poModule, "COSTUME_TYPE_AURA",			CItemData::COSTUME_AURA);
	PyModule_AddIntConstant(poModule, "COSTUME_SLOT_AURA",			c_Costume_Slot_Aura);
	PyModule_AddIntConstant(poModule, "USE_PUT_INTO_AURA_SOCKET",	USE_PUT_INTO_AURA_SOCKET);
	PyModule_AddIntConstant(poModule, "RESOURCE_AURA",				CItemData::RESOURCE_AURA);
	PyModule_AddIntConstant(poModule, "AURA_GRADE_NONE",			CItemData::AURA_GRADE_NONE);
	PyModule_AddIntConstant(poModule, "AURA_GRADE_ORDINARY",		CItemData::AURA_GRADE_ORDINARY);
	PyModule_AddIntConstant(poModule, "AURA_GRADE_SIMPLE",			CItemData::AURA_GRADE_SIMPLE);
	PyModule_AddIntConstant(poModule, "AURA_GRADE_NOBLE",			CItemData::AURA_GRADE_NOBLE);
	PyModule_AddIntConstant(poModule, "AURA_GRADE_SPARKLING",		CItemData::AURA_GRADE_SPARKLING);
	PyModule_AddIntConstant(poModule, "AURA_GRADE_MAGNIFICENT",		CItemData::AURA_GRADE_MAGNIFICENT);
	PyModule_AddIntConstant(poModule, "AURA_GRADE_RADIANT",			CItemData::AURA_GRADE_RADIANT);
	PyModule_AddIntConstant(poModule, "AURA_GRADE_MAX_NUM",			CItemData::AURA_GRADE_MAX_NUM);
	PyModule_AddIntConstant(poModule, "AURA_BOOST_ITEM_VNUM_BASE",	CItemData::AURA_BOOST_ITEM_VNUM_BASE);
	PyModule_AddIntConstant(poModule, "ITEM_AURA_BOOST_ERASER",		CItemData::ITEM_AURA_BOOST_ERASER);
	PyModule_AddIntConstant(poModule, "ITEM_AURA_BOOST_WEAK",		CItemData::ITEM_AURA_BOOST_WEAK);
	PyModule_AddIntConstant(poModule, "ITEM_AURA_BOOST_NORMAL",		CItemData::ITEM_AURA_BOOST_NORMAL);
	PyModule_AddIntConstant(poModule, "ITEM_AURA_BOOST_STRONG",		CItemData::ITEM_AURA_BOOST_STRONG);
	PyModule_AddIntConstant(poModule, "ITEM_AURA_BOOST_ULTIMATE",	CItemData::ITEM_AURA_BOOST_ULTIMATE);
	PyModule_AddIntConstant(poModule, "ITEM_AURA_BOOST_MAX",		CItemData::ITEM_AURA_BOOST_MAX);
#endif

	PyModule_AddIntConstant(poModule, "ITEM_TYPE_GIFTBOX",					CItemData::ITEM_TYPE_GIFTBOX);
	PyModule_AddIntConstant(poModule, "USESOUND_ACCESSORY",			CPythonItem::USESOUND_ACCESSORY);
	PyModule_AddIntConstant(poModule, "USESOUND_ARMOR",				CPythonItem::USESOUND_ARMOR);
	PyModule_AddIntConstant(poModule, "USESOUND_BOW",				CPythonItem::USESOUND_BOW);
	PyModule_AddIntConstant(poModule, "USESOUND_DEFAULT",			CPythonItem::USESOUND_DEFAULT);
	PyModule_AddIntConstant(poModule, "USESOUND_WEAPON",			CPythonItem::USESOUND_WEAPON);
	PyModule_AddIntConstant(poModule, "USESOUND_POTION",			CPythonItem::USESOUND_POTION);
	PyModule_AddIntConstant(poModule, "USESOUND_PORTAL",			CPythonItem::USESOUND_PORTAL);

	PyModule_AddIntConstant(poModule, "DROPSOUND_ACCESSORY",		CPythonItem::DROPSOUND_ACCESSORY);
	PyModule_AddIntConstant(poModule, "DROPSOUND_ARMOR",			CPythonItem::DROPSOUND_ARMOR);
	PyModule_AddIntConstant(poModule, "DROPSOUND_BOW",				CPythonItem::DROPSOUND_BOW);
	PyModule_AddIntConstant(poModule, "DROPSOUND_DEFAULT",			CPythonItem::DROPSOUND_DEFAULT);
	PyModule_AddIntConstant(poModule, "DROPSOUND_WEAPON",			CPythonItem::DROPSOUND_WEAPON);

	PyModule_AddIntConstant(poModule, "EQUIPMENT_COUNT",			c_Equipment_Count);
	PyModule_AddIntConstant(poModule, "EQUIPMENT_HEAD",				c_Equipment_Head);
	PyModule_AddIntConstant(poModule, "EQUIPMENT_BODY",				c_Equipment_Body);
	PyModule_AddIntConstant(poModule, "EQUIPMENT_WEAPON",			c_Equipment_Weapon);
	PyModule_AddIntConstant(poModule, "EQUIPMENT_WRIST",			c_Equipment_Wrist);
	PyModule_AddIntConstant(poModule, "EQUIPMENT_SHOES",			c_Equipment_Shoes);
	PyModule_AddIntConstant(poModule, "EQUIPMENT_NECK",				c_Equipment_Neck);
	PyModule_AddIntConstant(poModule, "EQUIPMENT_EAR",				c_Equipment_Ear);
	PyModule_AddIntConstant(poModule, "EQUIPMENT_UNIQUE1",			c_Equipment_Unique1);
	PyModule_AddIntConstant(poModule, "EQUIPMENT_UNIQUE2",			c_Equipment_Unique2);
	PyModule_AddIntConstant(poModule, "EQUIPMENT_ARROW",			c_Equipment_Arrow);
	PyModule_AddIntConstant(poModule, "EQUIPMENT_SHIELD",			c_Equipment_Shield);

#ifdef ITEM_TALISMAN_EQUIPMENT
	PyModule_AddIntConstant(poModule, "EQUIPMENT_PENDANT", c_Equipment_Pendant);
#endif
#ifdef ENABLE_NEW_PET_SYSTEM
	PyModule_AddIntConstant(poModule, "EQUIPMENT_OLDPET", c_Equipment_OldPet);
	PyModule_AddIntConstant(poModule, "EQUIPMENT_PET", c_Equipment_Pet);
#endif

	PyModule_AddIntConstant(poModule, "RINGS_SLOT_START",			c_Rings_Slot_Start);
	PyModule_AddIntConstant(poModule, "RINGS_SLOT_COUNT",			c_Rings_Slot_Count);
	PyModule_AddIntConstant(poModule, "ITEM_TYPE_RINGS", 			CItemData::ITEM_TYPE_RINGS);
	
	PyModule_AddIntConstant(poModule, "ITEM_TYPE_SPECIAL_RING", 			CItemData::ITEM_TYPE_SPECIAL_RING);
	PyModule_AddIntConstant(poModule, "SPECIAL_RING_SLOT1", CItemData::SPECIAL_RING_SLOT1);
	PyModule_AddIntConstant(poModule, "SPECIAL_RING_SLOT2", CItemData::SPECIAL_RING_SLOT2);
	PyModule_AddIntConstant(poModule, "EQUIPMENT_SPECIAL_RING1", c_Equipment_Special_Ring1);
	PyModule_AddIntConstant(poModule, "EQUIPMENT_SPECIAL_RING2", c_Equipment_Special_Ring2);

#ifdef ENABLE_SASH_COSTUME_SYSTEM
	PyModule_AddIntConstant(poModule, "SKIN_SASH_SLOT_START",			c_sash_skin_Slot_Start);
	PyModule_AddIntConstant(poModule, "SKIN_SASH_SLOT_COUNT",			c_sash_sking_Slot_Count);
	PyModule_AddIntConstant(poModule, "COSTUME_TYPE_SKIN_SASH", 		CItemData::COSTUME_NEW_SASH);

#endif

#ifdef ENABLE_MOUNT_SKIN
	PyModule_AddIntConstant(poModule, "COSTUME_TYPE_MOUNT_SKIN", CItemData::COSTUME_MOUNT_SKIN);
	PyModule_AddIntConstant(poModule, "SLOT_MOUNT_SKIN", c_Equipment_MountSkin);
#endif

#ifdef ENABLE_AURA_SKIN
	PyModule_AddIntConstant(poModule, "SLOT_AURA_SKIN_START",			c_Equipment_AuraSkin_Slot_Start);
	PyModule_AddIntConstant(poModule, "SLOT_AURA_SKIN_COUNT",			c_Equipment_AuraSkin_Slot_Count);
	PyModule_AddIntConstant(poModule, "COSTUME_TYPE_AURA_SKIN", 		CItemData::COSTUME_AURA_SKIN);
#endif

#ifdef ENABLE_PET_SKIN
	PyModule_AddIntConstant(poModule, "SLOT_PET_SKIN_START",			c_Equipment_PetSkin_Slot_Start);
	PyModule_AddIntConstant(poModule, "SLOT_PET_SKIN_COUNT",			c_Equipment_PetSkin_Slot_Count);
	PyModule_AddIntConstant(poModule, "COSTUME_TYPE_PET_SKIN", 		CItemData::COSTUME_PET_SKIN);
#endif

#ifdef ENABLE_NEW_EQUIPMENT_SYSTEM
	PyModule_AddIntConstant(poModule, "EQUIPMENT_RING1",			c_Equipment_Ring1);
	PyModule_AddIntConstant(poModule, "EQUIPMENT_RING2",			c_Equipment_Ring2);
	PyModule_AddIntConstant(poModule, "EQUIPMENT_BELT",				c_Equipment_Belt);
#endif
#ifdef ELEMENT_NEW_BONUSES
	PyModule_AddIntConstant(poModule, "APPLY_ATTBONUS_ELEC", CItemData::APPLY_ATTBONUS_ELEC);
	PyModule_AddIntConstant(poModule, "APPLY_ATTBONUS_FIRE", CItemData::APPLY_ATTBONUS_FIRE);
	PyModule_AddIntConstant(poModule, "APPLY_ATTBONUS_ICE", CItemData::APPLY_ATTBONUS_ICE);
	PyModule_AddIntConstant(poModule, "APPLY_ATTBONUS_WIND", CItemData::APPLY_ATTBONUS_WIND);
	PyModule_AddIntConstant(poModule, "APPLY_ATTBONUS_EARTH", CItemData::APPLY_ATTBONUS_EARTH);
	PyModule_AddIntConstant(poModule, "APPLY_ATTBONUS_DARK", CItemData::APPLY_ATTBONUS_DARK);

#endif
#ifdef ENABLE_YOHARA_SYSTEM
	PyModule_AddIntConstant(poModule, "APPLY_SUNGMA_STR", CItemData::APPLY_SUNGMA_STR);
	PyModule_AddIntConstant(poModule, "APPLY_SUNGMA_HP", CItemData::APPLY_SUNGMA_HP);
	PyModule_AddIntConstant(poModule, "APPLY_SUNGMA_MOVE", CItemData::APPLY_SUNGMA_MOVE);
	PyModule_AddIntConstant(poModule, "APPLY_SUNGMA_IMMUNE", CItemData::APPLY_SUNGMA_IMMUNE);
#endif
#ifdef ENABLE_YOHARA_SYSTEM
	PyModule_AddIntConstant(poModule, "EQUIPMENT_GLOVE", c_Equipment_Glove);
#endif

#ifdef ELEMENT_NEW_BONUSES
	PyModule_AddIntConstant(poModule, "APPLY_ENCHANT_ELEC", CItemData::APPLY_ENCHANT_ELEC);
	PyModule_AddIntConstant(poModule, "APPLY_ENCHANT_FIRE", CItemData::APPLY_ENCHANT_FIRE);
	PyModule_AddIntConstant(poModule, "APPLY_ENCHANT_ICE", CItemData::APPLY_ENCHANT_ICE);
	PyModule_AddIntConstant(poModule, "APPLY_ENCHANT_WIND", CItemData::APPLY_ENCHANT_WIND);
	PyModule_AddIntConstant(poModule, "APPLY_ENCHANT_EARTH", CItemData::APPLY_ENCHANT_EARTH);
	PyModule_AddIntConstant(poModule, "APPLY_ENCHANT_DARK", CItemData::APPLY_ENCHANT_DARK);
	
	PyModule_AddIntConstant(poModule, "APPLY_RESIST_HUMAN", CItemData::APPLY_RESIST_HUMAN);
	PyModule_AddIntConstant(poModule, "APPLY_ATTBONUS_SWORD", CItemData::APPLY_ATTBONUS_SWORD);
	PyModule_AddIntConstant(poModule, "APPLY_ATTBONUS_TWOHAND", CItemData::APPLY_ATTBONUS_TWOHAND);
	PyModule_AddIntConstant(poModule, "APPLY_ATTBONUS_DAGGER", CItemData::APPLY_ATTBONUS_DAGGER);
	PyModule_AddIntConstant(poModule, "APPLY_ATTBONUS_BELL", CItemData::APPLY_ATTBONUS_BELL);
	PyModule_AddIntConstant(poModule, "APPLY_ATTBONUS_FAN", CItemData::APPLY_ATTBONUS_FAN);
	PyModule_AddIntConstant(poModule, "APPLY_ATTBONUS_BOW", CItemData::APPLY_ATTBONUS_BOW);
	PyModule_AddIntConstant(poModule, "APPLY_ATTBONUS_ZODIAC", CItemData::APPLY_ATTBONUS_ZODIAC);
	PyModule_AddIntConstant(poModule, "APPLY_ATTBONUS_DESERT", CItemData::APPLY_ATTBONUS_DESERT);
	PyModule_AddIntConstant(poModule, "APPLY_ATTBONUS_INSECT", CItemData::APPLY_ATTBONUS_INSECT);
#ifdef ENABLE_WOLFMAN_CHARACTER
	PyModule_AddIntConstant(poModule, "APPLY_ATTBONUS_CLAW", CItemData::APPLY_ATTBONUS_CLAW);
#endif
#endif

	PyModule_AddIntConstant(poModule, "ITEM_TYPE_NONE",				CItemData::ITEM_TYPE_NONE);
	PyModule_AddIntConstant(poModule, "ITEM_TYPE_WEAPON",			CItemData::ITEM_TYPE_WEAPON);
	PyModule_AddIntConstant(poModule, "ITEM_TYPE_ARMOR",			CItemData::ITEM_TYPE_ARMOR);
	PyModule_AddIntConstant(poModule, "ITEM_TYPE_USE",				CItemData::ITEM_TYPE_USE);
	PyModule_AddIntConstant(poModule, "ITEM_TYPE_AUTOUSE",			CItemData::ITEM_TYPE_AUTOUSE);
	PyModule_AddIntConstant(poModule, "ITEM_TYPE_MATERIAL",			CItemData::ITEM_TYPE_MATERIAL);
	PyModule_AddIntConstant(poModule, "ITEM_TYPE_SPECIAL",			CItemData::ITEM_TYPE_SPECIAL);
	PyModule_AddIntConstant(poModule, "ITEM_TYPE_TOOL",				CItemData::ITEM_TYPE_TOOL);
	PyModule_AddIntConstant(poModule, "ITEM_TYPE_LOTTERY",			CItemData::ITEM_TYPE_LOTTERY);
	PyModule_AddIntConstant(poModule, "ITEM_TYPE_ELK",				CItemData::ITEM_TYPE_ELK);
	PyModule_AddIntConstant(poModule, "ITEM_TYPE_METIN",			CItemData::ITEM_TYPE_METIN);
	PyModule_AddIntConstant(poModule, "ITEM_TYPE_CONTAINER",		CItemData::ITEM_TYPE_CONTAINER);
	PyModule_AddIntConstant(poModule, "ITEM_TYPE_FISH",				CItemData::ITEM_TYPE_FISH);
	PyModule_AddIntConstant(poModule, "ITEM_TYPE_ROD",				CItemData::ITEM_TYPE_ROD);
	PyModule_AddIntConstant(poModule, "ITEM_TYPE_RESOURCE",			CItemData::ITEM_TYPE_RESOURCE);
	PyModule_AddIntConstant(poModule, "ITEM_TYPE_CAMPFIRE",			CItemData::ITEM_TYPE_CAMPFIRE);
	PyModule_AddIntConstant(poModule, "ITEM_TYPE_UNIQUE",			CItemData::ITEM_TYPE_UNIQUE);
	PyModule_AddIntConstant(poModule, "ITEM_TYPE_SKILLBOOK",		CItemData::ITEM_TYPE_SKILLBOOK);
	PyModule_AddIntConstant(poModule, "ITEM_TYPE_QUEST",			CItemData::ITEM_TYPE_QUEST);
	PyModule_AddIntConstant(poModule, "ITEM_TYPE_POLYMORPH",		CItemData::ITEM_TYPE_POLYMORPH);
	PyModule_AddIntConstant(poModule, "ITEM_TYPE_TREASURE_BOX",		CItemData::ITEM_TYPE_TREASURE_BOX);
	PyModule_AddIntConstant(poModule, "ITEM_TYPE_TREASURE_KEY",		CItemData::ITEM_TYPE_TREASURE_KEY);
	PyModule_AddIntConstant(poModule, "ITEM_TYPE_PICK",				CItemData::ITEM_TYPE_PICK);
	PyModule_AddIntConstant(poModule, "ITEM_TYPE_BLEND",			CItemData::ITEM_TYPE_BLEND);
	PyModule_AddIntConstant(poModule, "ITEM_TYPE_DS",				CItemData::ITEM_TYPE_DS);
	PyModule_AddIntConstant(poModule, "ITEM_TYPE_SPECIAL_DS",		CItemData::ITEM_TYPE_SPECIAL_DS);
	PyModule_AddIntConstant(poModule, "ITEM_TYPE_RING",				CItemData::ITEM_TYPE_RING);
	PyModule_AddIntConstant(poModule, "ITEM_TYPE_BELT",				CItemData::ITEM_TYPE_BELT);
	
#ifdef ENABLE_SHINING_SYSTEM
	PyModule_AddIntConstant(poModule, "ITEM_TYPE_SHINING", CItemData::ITEM_TYPE_SHINING);
	PyModule_AddIntConstant(poModule, "SHINING_SLOT_START", c_Shining_Slot_Start);
	PyModule_AddIntConstant(poModule, "SHINING_SLOT_COUNT", c_Shining_Slot_Count);
	PyModule_AddIntConstant(poModule, "SHINING_WEAPON_1", c_Shining_Weapon);
	PyModule_AddIntConstant(poModule, "SHINING_ARMOR_1", c_Shining_Armor);
	PyModule_AddIntConstant(poModule, "SHINING_SPECIAL_1", c_Shining_Special);
#endif


	PyModule_AddIntConstant(poModule, "MATERIAL_LEATHER", 			CItemData::MATERIAL_LEATHER);
#ifdef ENABLE_NEW_PET_SYSTEM
	PyModule_AddIntConstant(poModule, "ITEM_TYPE_PET", CItemData::ITEM_TYPE_PET);
	PyModule_AddIntConstant(poModule, "COSTUME_TYPE_PET", CItemData::COSTUME_PET);
	PyModule_AddIntConstant(poModule, "PET_LEVELABLE", CItemData::PET_LEVELABLE);
	PyModule_AddIntConstant(poModule, "PET_EGG", CItemData::PET_EGG);
	PyModule_AddIntConstant(poModule, "PET_TRANSPORTBOX", CItemData::PET_TRANSPORTBOX);
	PyModule_AddIntConstant(poModule, "PET_PROTEIN", CItemData::PET_PROTEIN);
	PyModule_AddIntConstant(poModule, "PET_CHANGE_NAME_ITEM", CItemData::PET_CHANGE_NAME_ITEM);
	PyModule_AddIntConstant(poModule, "PET_DEW", CItemData::PET_DEW);
	PyModule_AddIntConstant(poModule, "PET_SKILL", CItemData::PET_SKILL);
	PyModule_AddIntConstant(poModule, "PET_PRIMIUM_FEEDSTUFF", CItemData::PET_PRIMIUM_FEEDSTUFF);
	PyModule_AddIntConstant(poModule, "PET_ATTR_CHANGE", CItemData::PET_ATTR_CHANGE);
	PyModule_AddIntConstant(poModule, "PET_ATTR_DETERMINE", CItemData::PET_ATTR_DETERMINE);
	PyModule_AddIntConstant(poModule, "PET_EXPFOOD_PER", CItemData::PET_EXPFOOD_PER);
	PyModule_AddIntConstant(poModule, "PET_SKILL_DEL_BOOK", CItemData::PET_SKILL_DEL_BOOK);
	PyModule_AddIntConstant(poModule, "PET_SKILL_ALL_DEL_BOOK", CItemData::PET_SKILL_ALL_DEL_BOOK);
	PyModule_AddIntConstant(poModule, "PET_EXPFOOD", CItemData::PET_EXPFOOD);
	PyModule_AddIntConstant(poModule, "PET_FEEDSTUFF", CItemData::PET_FEEDSTUFF);
	// Aliases for growth pet system compatibility
	PyModule_AddIntConstant(poModule, "ITEM_TYPE_GROWTHPET", CItemData::ITEM_TYPE_PET);
	PyModule_AddIntConstant(poModule, "GROWTHPET_SEAL", CItemData::PET_LEVELABLE);
	PyModule_AddIntConstant(poModule, "PET_PAY", CItemData::PET_LEVELABLE);
#endif

#ifdef ENABLE_COSTUME_SYSTEM
	PyModule_AddIntConstant(poModule, "ITEM_TYPE_COSTUME",			CItemData::ITEM_TYPE_COSTUME);

	// Item Sub Type
	PyModule_AddIntConstant(poModule, "COSTUME_TYPE_BODY",			CItemData::COSTUME_BODY);
	PyModule_AddIntConstant(poModule, "COSTUME_TYPE_HAIR",			CItemData::COSTUME_HAIR);
#ifdef ENABLE_MOUNT_COSTUME_SYSTEM
	PyModule_AddIntConstant(poModule, "COSTUME_TYPE_MOUNT",			CItemData::COSTUME_MOUNT);
#endif
#ifdef ENABLE_SASH_SYSTEM
	PyModule_AddIntConstant(poModule, "COSTUME_TYPE_SASH", CItemData::COSTUME_SASH);
	PyModule_AddIntConstant(poModule, "COSTUME_SLOT_SASH", c_Costume_Slot_Sash);
#endif

#ifdef __BUFFI_SUPPORT__
	PyModule_AddIntConstant(poModule, "ITEM_TYPE_BUFFI", CItemData::ITEM_TYPE_BUFFI);
	PyModule_AddIntConstant(poModule, "BUFFI_SCROLL", CItemData::BUFFI_SCROLL);
	PyModule_AddIntConstant(poModule, "BUFFI_NAME_SCROLL", CItemData::BUFFI_NAME_SCROLL);
	
	PyModule_AddIntConstant(poModule, "BUFFI_SLOT_BODY", c_Buffi_Slot_Body);
	PyModule_AddIntConstant(poModule, "BUFFI_SLOT_HEAD", c_Buffi_Slot_Head);
	PyModule_AddIntConstant(poModule, "BUFFI_SLOT_WEAPON", c_Buffi_Slot_Weapon);
	PyModule_AddIntConstant(poModule, "BUFFI_SLOT_SASH", c_Buffi_Slot_Sash);
	PyModule_AddIntConstant(poModule, "BUFFI_SLOT_AURA", c_Buffi_Slot_Aura);
#ifdef __BUFFI_SHINING__
	PyModule_AddIntConstant(poModule, "BUFFI_SLOT_SHININGWEAPON", c_Buffi_Slot_ShiningWeapon);
	PyModule_AddIntConstant(poModule, "BUFFI_SLOT_SHININGARMOR", c_Buffi_Slot_ShiningArmor);
#endif
	PyModule_AddIntConstant(poModule, "BUFFI_SLOT_RING_0", c_Buffi_Slot_Ring0);
	PyModule_AddIntConstant(poModule, "BUFFI_SLOT_RING_1", c_Buffi_Slot_Ring1);
	PyModule_AddIntConstant(poModule, "BUFFI_SLOT_RING_2", c_Buffi_Slot_Ring2);
#endif

#ifdef __SKILL_COSTUME__
	PyModule_AddIntConstant(poModule, "ITEM_TYPE_SKILL_COSTUME", CItemData::ITEM_TYPE_SKILL_COSTUME);
	PyModule_AddIntConstant(poModule, "SKILL_COSTUME_SLOT_1", c_SkillCostume_Slot_1);
	PyModule_AddIntConstant(poModule, "SKILL_COSTUME_SLOT_2", c_SkillCostume_Slot_2);
	PyModule_AddIntConstant(poModule, "SKILL_COSTUME_SLOT_3", c_SkillCostume_Slot_3);
	PyModule_AddIntConstant(poModule, "SKILL_COSTUME_SLOT_4", c_SkillCostume_Slot_4);
	PyModule_AddIntConstant(poModule, "SKILL_COSTUME_SLOT_5", c_SkillCostume_Slot_5);
	PyModule_AddIntConstant(poModule, "SKILL_COSTUME_SLOT_6", c_SkillCostume_Slot_6);
#endif

#ifdef ENABLE_WEAPON_COSTUME_SYSTEM
	PyModule_AddIntConstant(poModule, "COSTUME_TYPE_WEAPON",		CItemData::COSTUME_WEAPON);
#endif

	// �κ��丮 �� ���â������ ���� ��ȣ
	PyModule_AddIntConstant(poModule, "COSTUME_SLOT_START",			c_Costume_Slot_Start);
	PyModule_AddIntConstant(poModule, "COSTUME_SLOT_COUNT",			c_Costume_Slot_Count);
	PyModule_AddIntConstant(poModule, "COSTUME_SLOT_BODY",			c_Costume_Slot_Body);
	PyModule_AddIntConstant(poModule, "COSTUME_SLOT_HAIR",			c_Costume_Slot_Hair);
#ifdef ENABLE_MOUNT_COSTUME_SYSTEM
	PyModule_AddIntConstant(poModule, "COSTUME_SLOT_MOUNT",			c_Costume_Slot_Mount);
#endif
#ifdef ENABLE_WEAPON_COSTUME_SYSTEM
	PyModule_AddIntConstant(poModule, "COSTUME_SLOT_WEAPON",		c_Costume_Slot_Weapon);
#endif
	PyModule_AddIntConstant(poModule, "COSTUME_SLOT_END",			c_Costume_Slot_End);
#endif

#ifdef ENABLE_NEW_EQUIPMENT_SYSTEM
	PyModule_AddIntConstant(poModule, "BELT_INVENTORY_SLOT_START",			c_Belt_Inventory_Slot_Start);
	PyModule_AddIntConstant(poModule, "BELT_INVENTORY_SLOT_COUNT",			c_Belt_Inventory_Slot_Count);
	PyModule_AddIntConstant(poModule, "BELT_INVENTORY_SLOT_END",			c_Belt_Inventory_Slot_End);

#endif
	PyModule_AddIntConstant(poModule, "WEAPON_SWORD",				CItemData::WEAPON_SWORD);
	PyModule_AddIntConstant(poModule, "WEAPON_DAGGER",				CItemData::WEAPON_DAGGER);
	PyModule_AddIntConstant(poModule, "WEAPON_BOW",					CItemData::WEAPON_BOW);
	PyModule_AddIntConstant(poModule, "WEAPON_TWO_HANDED",			CItemData::WEAPON_TWO_HANDED);
	PyModule_AddIntConstant(poModule, "WEAPON_BELL",				CItemData::WEAPON_BELL);
	PyModule_AddIntConstant(poModule, "WEAPON_FAN",					CItemData::WEAPON_FAN);
	PyModule_AddIntConstant(poModule, "WEAPON_ARROW",				CItemData::WEAPON_ARROW);
	PyModule_AddIntConstant(poModule, "WEAPON_MOUNT_SPEAR",			CItemData::WEAPON_MOUNT_SPEAR);
#ifdef ENABLE_WOLFMAN_CHARACTER
	PyModule_AddIntConstant(poModule, "WEAPON_CLAW",				CItemData::WEAPON_CLAW);
#endif
	PyModule_AddIntConstant(poModule, "WEAPON_NUM_TYPES",			CItemData::WEAPON_NUM_TYPES);

	PyModule_AddIntConstant(poModule, "WEAPON_QUIVER", 				CItemData::WEAPON_QUIVER);


	PyModule_AddIntConstant(poModule, "USE_POTION",					USE_POTION);
	PyModule_AddIntConstant(poModule, "USE_TALISMAN",				USE_TALISMAN);
	PyModule_AddIntConstant(poModule, "USE_TUNING",					USE_TUNING);
	PyModule_AddIntConstant(poModule, "USE_MOVE",					USE_MOVE);
	PyModule_AddIntConstant(poModule, "USE_TREASURE_BOX",			USE_TREASURE_BOX);
	PyModule_AddIntConstant(poModule, "USE_MONEYBAG",				USE_MONEYBAG);
	PyModule_AddIntConstant(poModule, "USE_BAIT",					USE_BAIT);
	PyModule_AddIntConstant(poModule, "USE_ABILITY_UP",				USE_ABILITY_UP);
	PyModule_AddIntConstant(poModule, "USE_AFFECT",					USE_AFFECT);
	PyModule_AddIntConstant(poModule, "USE_CREATE_STONE",			USE_CREATE_STONE);
	PyModule_AddIntConstant(poModule, "USE_SPECIAL",				USE_SPECIAL);
	PyModule_AddIntConstant(poModule, "USE_POTION_NODELAY",			USE_POTION_NODELAY);
	PyModule_AddIntConstant(poModule, "USE_CLEAR",					USE_CLEAR);
	PyModule_AddIntConstant(poModule, "USE_INVISIBILITY",			USE_INVISIBILITY);
	PyModule_AddIntConstant(poModule, "USE_DETACHMENT",				USE_DETACHMENT);
	PyModule_AddIntConstant(poModule, "USE_TIME_CHARGE_PER",		USE_TIME_CHARGE_PER);
	PyModule_AddIntConstant(poModule, "USE_TIME_CHARGE_FIX",		USE_TIME_CHARGE_FIX);

#ifdef ENABLE_SHINING_SYSTEM
	PyModule_AddIntConstant(poModule, "SHINING_WEAPON", CItemData::SHINING_WEAPON);
	PyModule_AddIntConstant(poModule, "SHINING_ARMOR", CItemData::SHINING_ARMOR);
	PyModule_AddIntConstant(poModule, "SHINING_SPECIAL", CItemData::SHINING_SPECIAL);
#endif


	PyModule_AddIntConstant(poModule, "MATERIAL_DS_REFINE_NORMAL",	CItemData::MATERIAL_DS_REFINE_NORMAL);
	PyModule_AddIntConstant(poModule, "MATERIAL_DS_REFINE_BLESSED",	CItemData::MATERIAL_DS_REFINE_BLESSED);
	PyModule_AddIntConstant(poModule, "MATERIAL_DS_REFINE_HOLLY",	CItemData::MATERIAL_DS_REFINE_HOLLY);

	PyModule_AddIntConstant(poModule, "METIN_NORMAL",				CItemData::METIN_NORMAL);
	PyModule_AddIntConstant(poModule, "METIN_GOLD",					CItemData::METIN_GOLD);

	PyModule_AddIntConstant(poModule, "LIMIT_NONE",					CItemData::LIMIT_NONE);
	PyModule_AddIntConstant(poModule, "LIMIT_LEVEL",				CItemData::LIMIT_LEVEL);
	PyModule_AddIntConstant(poModule, "LIMIT_STR",					CItemData::LIMIT_STR);
	PyModule_AddIntConstant(poModule, "LIMIT_DEX",					CItemData::LIMIT_DEX);
	PyModule_AddIntConstant(poModule, "LIMIT_INT",					CItemData::LIMIT_INT);
	PyModule_AddIntConstant(poModule, "LIMIT_CON",					CItemData::LIMIT_CON);
	PyModule_AddIntConstant(poModule, "LIMIT_REAL_TIME",			CItemData::LIMIT_REAL_TIME);
	PyModule_AddIntConstant(poModule, "LIMIT_REAL_TIME_START_FIRST_USE",	CItemData::LIMIT_REAL_TIME_START_FIRST_USE);
	PyModule_AddIntConstant(poModule, "LIMIT_TIMER_BASED_ON_WEAR",	CItemData::LIMIT_TIMER_BASED_ON_WEAR);
#ifdef ENABLE_YOHARA_SYSTEM
	PyModule_AddIntConstant(poModule, "LIMIT_CONQUEROR_LEVEL", CItemData::LIMIT_CONQUEROR_LEVEL);
#endif
	PyModule_AddIntConstant(poModule, "LIMIT_TYPE_MAX_NUM",			CItemData::LIMIT_MAX_NUM);
	PyModule_AddIntConstant(poModule, "LIMIT_MAX_NUM",				CItemData::ITEM_LIMIT_MAX_NUM);

	PyModule_AddIntConstant(poModule, "ITEM_ANTIFLAG_FEMALE",		ITEM_ANTIFLAG_FEMALE);
	PyModule_AddIntConstant(poModule, "ITEM_ANTIFLAG_MALE",			ITEM_ANTIFLAG_MALE);
	PyModule_AddIntConstant(poModule, "ITEM_ANTIFLAG_WARRIOR",		ITEM_ANTIFLAG_WARRIOR);
	PyModule_AddIntConstant(poModule, "ITEM_ANTIFLAG_ASSASSIN",		ITEM_ANTIFLAG_ASSASSIN);
	PyModule_AddIntConstant(poModule, "ITEM_ANTIFLAG_SURA",			ITEM_ANTIFLAG_SURA);
	PyModule_AddIntConstant(poModule, "ITEM_ANTIFLAG_SHAMAN",		ITEM_ANTIFLAG_SHAMAN);
#ifdef ENABLE_WOLFMAN_CHARACTER
	PyModule_AddIntConstant(poModule, "ITEM_ANTIFLAG_WOLFMAN",		ITEM_ANTIFLAG_WOLFMAN);
#endif
	PyModule_AddIntConstant(poModule, "ITEM_ANTIFLAG_GET",			ITEM_ANTIFLAG_GET);
	PyModule_AddIntConstant(poModule, "ITEM_ANTIFLAG_DROP",			ITEM_ANTIFLAG_DROP);
	PyModule_AddIntConstant(poModule, "ITEM_ANTIFLAG_SELL",			ITEM_ANTIFLAG_SELL);
	PyModule_AddIntConstant(poModule, "ITEM_ANTIFLAG_EMPIRE_A",		ITEM_ANTIFLAG_EMPIRE_A);
	PyModule_AddIntConstant(poModule, "ITEM_ANTIFLAG_EMPIRE_B",		ITEM_ANTIFLAG_EMPIRE_B);
	PyModule_AddIntConstant(poModule, "ITEM_ANTIFLAG_EMPIRE_C",		ITEM_ANTIFLAG_EMPIRE_C);
	PyModule_AddIntConstant(poModule, "ITEM_ANTIFLAG_SAVE",			ITEM_ANTIFLAG_SAVE);
	PyModule_AddIntConstant(poModule, "ITEM_ANTIFLAG_GIVE",			ITEM_ANTIFLAG_GIVE);
	PyModule_AddIntConstant(poModule, "ITEM_ANTIFLAG_PKDROP",		ITEM_ANTIFLAG_PKDROP);
	PyModule_AddIntConstant(poModule, "ITEM_ANTIFLAG_STACK",		ITEM_ANTIFLAG_STACK);
	PyModule_AddIntConstant(poModule, "ITEM_ANTIFLAG_MYSHOP",		ITEM_ANTIFLAG_MYSHOP);
	PyModule_AddIntConstant(poModule, "ITEM_ANTIFLAG_SAFEBOX",		ITEM_ANTIFLAG_SAFEBOX);
#ifdef ENABLE_SOULBIND_SYSTEM
	PyModule_AddIntConstant(poModule, "USE_BIND", USE_BIND);
	PyModule_AddIntConstant(poModule, "USE_UNBIND", USE_UNBIND);
	PyModule_AddIntConstant(poModule, "ANTIFLAG_BIND", ITEM_ANTIFLAG_BIND);
	PyModule_AddIntConstant(poModule, "ITEM_ANTIFLAG_BIND", ITEM_ANTIFLAG_BIND);
#endif
	//PyModule_AddIntConstant(poModule, "ITEM_FLAG_RARE",				ITEM_FLAG_RARE);
	PyModule_AddIntConstant(poModule, "ITEM_FLAG_UNIQUE",			ITEM_FLAG_UNIQUE);
	PyModule_AddIntConstant(poModule, "ITEM_FLAG_CONFIRM_WHEN_USE",	ITEM_FLAG_CONFIRM_WHEN_USE);
#ifdef ENABLE_ITEMSHOP
	PyModule_AddIntConstant(poModule, "ITEM_FLAG_STACKABLE", ITEM_FLAG_STACKABLE);
#endif

	PyModule_AddIntConstant(poModule, "ANTIFLAG_FEMALE",			ITEM_ANTIFLAG_FEMALE);
	PyModule_AddIntConstant(poModule, "ANTIFLAG_MALE",				ITEM_ANTIFLAG_MALE);
	PyModule_AddIntConstant(poModule, "ANTIFLAG_WARRIOR",			ITEM_ANTIFLAG_WARRIOR);
	PyModule_AddIntConstant(poModule, "ANTIFLAG_ASSASSIN",			ITEM_ANTIFLAG_ASSASSIN);
	PyModule_AddIntConstant(poModule, "ANTIFLAG_SURA",				ITEM_ANTIFLAG_SURA);
	PyModule_AddIntConstant(poModule, "ANTIFLAG_SHAMAN",			ITEM_ANTIFLAG_SHAMAN);
#ifdef ENABLE_WOLFMAN_CHARACTER
	PyModule_AddIntConstant(poModule, "ANTIFLAG_WOLFMAN",			ITEM_ANTIFLAG_WOLFMAN);
#endif
	PyModule_AddIntConstant(poModule, "ANTIFLAG_GET",				ITEM_ANTIFLAG_GET);
	PyModule_AddIntConstant(poModule, "ANTIFLAG_DROP",				ITEM_ANTIFLAG_DROP);
	PyModule_AddIntConstant(poModule, "ANTIFLAG_SELL",				ITEM_ANTIFLAG_SELL);
	PyModule_AddIntConstant(poModule, "ANTIFLAG_EMPIRE_A",			ITEM_ANTIFLAG_EMPIRE_A);
	PyModule_AddIntConstant(poModule, "ANTIFLAG_EMPIRE_B",			ITEM_ANTIFLAG_EMPIRE_B);
	PyModule_AddIntConstant(poModule, "ANTIFLAG_EMPIRE_C",			ITEM_ANTIFLAG_EMPIRE_C);
	PyModule_AddIntConstant(poModule, "ANTIFLAG_SAVE",				ITEM_ANTIFLAG_SAVE);
	PyModule_AddIntConstant(poModule, "ANTIFLAG_GIVE",				ITEM_ANTIFLAG_GIVE);
	PyModule_AddIntConstant(poModule, "ANTIFLAG_PKDROP",			ITEM_ANTIFLAG_PKDROP);
	PyModule_AddIntConstant(poModule, "ANTIFLAG_STACK",				ITEM_ANTIFLAG_STACK);
	PyModule_AddIntConstant(poModule, "ANTIFLAG_MYSHOP",			ITEM_ANTIFLAG_MYSHOP);
	PyModule_AddIntConstant(poModule, "ANTIFLAG_SAFEBOX",			ITEM_ANTIFLAG_SAFEBOX);

	PyModule_AddIntConstant(poModule, "WEARABLE_BODY",				CItemData::WEARABLE_BODY);
	PyModule_AddIntConstant(poModule, "WEARABLE_HEAD",				CItemData::WEARABLE_HEAD);
	PyModule_AddIntConstant(poModule, "WEARABLE_FOOTS",				CItemData::WEARABLE_FOOTS);
	PyModule_AddIntConstant(poModule, "WEARABLE_WRIST",				CItemData::WEARABLE_WRIST);
	PyModule_AddIntConstant(poModule, "WEARABLE_WEAPON",			CItemData::WEARABLE_WEAPON);
	PyModule_AddIntConstant(poModule, "WEARABLE_NECK",				CItemData::WEARABLE_NECK);
	PyModule_AddIntConstant(poModule, "WEARABLE_EAR",				CItemData::WEARABLE_EAR);
	PyModule_AddIntConstant(poModule, "WEARABLE_UNIQUE",			CItemData::WEARABLE_UNIQUE);
	PyModule_AddIntConstant(poModule, "WEARABLE_SHIELD",			CItemData::WEARABLE_SHIELD);
	PyModule_AddIntConstant(poModule, "WEARABLE_ARROW",				CItemData::WEARABLE_ARROW);

#ifdef ENABLE_YOHARA_SYSTEM
	PyModule_AddIntConstant(poModule, "WEARABLE_GLOVE",				CItemData::WEARABLE_GLOVE);
#endif
#ifdef ITEM_TALISMAN_EQUIPMENT
	PyModule_AddIntConstant(poModule, "WEARABLE_PENDANT",				CItemData::WEARABLE_PENDANT);
#endif
	PyModule_AddIntConstant(poModule, "ARMOR_BODY",					CItemData::ARMOR_BODY);
	PyModule_AddIntConstant(poModule, "ARMOR_HEAD",					CItemData::ARMOR_HEAD);
	PyModule_AddIntConstant(poModule, "ARMOR_SHIELD",				CItemData::ARMOR_SHIELD);
	PyModule_AddIntConstant(poModule, "ARMOR_WRIST",				CItemData::ARMOR_WRIST);
	PyModule_AddIntConstant(poModule, "ARMOR_FOOTS",				CItemData::ARMOR_FOOTS);
	PyModule_AddIntConstant(poModule, "ARMOR_NECK",					CItemData::ARMOR_NECK);
	PyModule_AddIntConstant(poModule, "ARMOR_EAR",					CItemData::ARMOR_EAR);
#ifdef ENABLE_YOHARA_SYSTEM
	PyModule_AddIntConstant(poModule,	"ARMOR_GLOVE",	CItemData::ARMOR_GLOVE);
	PyModule_AddIntConstant(poModule,	"ARMOR_PENDANT",	CItemData::ARMOR_PENDANT);
#endif

	PyModule_AddIntConstant(poModule, "ITEM_APPLY_MAX_NUM",			CItemData::ITEM_APPLY_MAX_NUM);
	PyModule_AddIntConstant(poModule, "ITEM_SOCKET_MAX_NUM",		CItemData::ITEM_SOCKET_MAX_NUM);

	PyModule_AddIntConstant(poModule, "APPLY_NONE",					CItemData::APPLY_NONE);
	PyModule_AddIntConstant(poModule, "APPLY_STR",					CItemData::APPLY_STR);
	PyModule_AddIntConstant(poModule, "APPLY_DEX",					CItemData::APPLY_DEX);
	PyModule_AddIntConstant(poModule, "APPLY_CON",					CItemData::APPLY_CON);
	PyModule_AddIntConstant(poModule, "APPLY_INT",					CItemData::APPLY_INT);
	PyModule_AddIntConstant(poModule, "APPLY_MAX_HP",				CItemData::APPLY_MAX_HP);
	PyModule_AddIntConstant(poModule, "APPLY_MAX_SP",				CItemData::APPLY_MAX_SP);
	PyModule_AddIntConstant(poModule, "APPLY_HP_REGEN",				CItemData::APPLY_HP_REGEN);
	PyModule_AddIntConstant(poModule, "APPLY_SP_REGEN",				CItemData::APPLY_SP_REGEN);
	PyModule_AddIntConstant(poModule, "APPLY_DEF_GRADE_BONUS",		CItemData::APPLY_DEF_GRADE_BONUS);
	PyModule_AddIntConstant(poModule, "APPLY_ATT_GRADE_BONUS",		CItemData::APPLY_ATT_GRADE_BONUS);
	PyModule_AddIntConstant(poModule, "APPLY_ATT_SPEED",			CItemData::APPLY_ATT_SPEED);
	PyModule_AddIntConstant(poModule, "APPLY_MOV_SPEED",			CItemData::APPLY_MOV_SPEED);
	PyModule_AddIntConstant(poModule, "APPLY_CAST_SPEED",			CItemData::APPLY_CAST_SPEED);
	PyModule_AddIntConstant(poModule, "APPLY_MAGIC_ATT_GRADE",		CItemData::APPLY_MAGIC_ATT_GRADE);
	PyModule_AddIntConstant(poModule, "APPLY_MAGIC_DEF_GRADE",		CItemData::APPLY_MAGIC_DEF_GRADE);
	PyModule_AddIntConstant(poModule, "APPLY_SKILL",				CItemData::APPLY_SKILL);
    PyModule_AddIntConstant(poModule, "APPLY_ATTBONUS_ANIMAL",		CItemData::APPLY_ATTBONUS_ANIMAL);
    PyModule_AddIntConstant(poModule, "APPLY_ATTBONUS_UNDEAD",		CItemData::APPLY_ATTBONUS_UNDEAD);
    PyModule_AddIntConstant(poModule, "APPLY_ATTBONUS_DEVIL", 		CItemData::APPLY_ATTBONUS_DEVIL);
    PyModule_AddIntConstant(poModule, "APPLY_ATTBONUS_HUMAN",		CItemData::APPLY_ATTBONUS_HUMAN);
    PyModule_AddIntConstant(poModule, "APPLY_BOW_DISTANCE", 		CItemData::APPLY_BOW_DISTANCE);
    PyModule_AddIntConstant(poModule, "APPLY_RESIST_BOW", 			CItemData::APPLY_RESIST_BOW);
    PyModule_AddIntConstant(poModule, "APPLY_RESIST_FIRE", 			CItemData::APPLY_RESIST_FIRE);
    PyModule_AddIntConstant(poModule, "APPLY_RESIST_ELEC", 			CItemData::APPLY_RESIST_ELEC);
    PyModule_AddIntConstant(poModule, "APPLY_RESIST_MAGIC", 		CItemData::APPLY_RESIST_MAGIC);
    PyModule_AddIntConstant(poModule, "APPLY_POISON_PCT",			CItemData::APPLY_POISON_PCT);
    PyModule_AddIntConstant(poModule, "APPLY_SLOW_PCT", 			CItemData::APPLY_SLOW_PCT);
    PyModule_AddIntConstant(poModule, "APPLY_STUN_PCT", 			CItemData::APPLY_STUN_PCT);
	PyModule_AddIntConstant(poModule, "APPLY_CRITICAL_PCT",			CItemData::APPLY_CRITICAL_PCT);			// n% Ȯ���� �ι� Ÿ��
	PyModule_AddIntConstant(poModule, "APPLY_PENETRATE_PCT",		CItemData::APPLY_PENETRATE_PCT);		// n% Ȯ���� ���� ���� ����
	PyModule_AddIntConstant(poModule, "APPLY_ATTBONUS_ORC",			CItemData::APPLY_ATTBONUS_ORC);			// ���Ϳ��� n% �߰� ������
	PyModule_AddIntConstant(poModule, "APPLY_ATTBONUS_MILGYO",		CItemData::APPLY_ATTBONUS_MILGYO);		// �б����� n% �߰� ������
	PyModule_AddIntConstant(poModule, "APPLY_ATTBONUS_UNDEAD",		CItemData::APPLY_ATTBONUS_UNDEAD);		// ��ü���� n% �߰� ������
	PyModule_AddIntConstant(poModule, "APPLY_ATTBONUS_DEVIL",		CItemData::APPLY_ATTBONUS_DEVIL);		// �Ǹ����� n% �߰� ������
	PyModule_AddIntConstant(poModule, "APPLY_STEAL_HP",				CItemData::APPLY_STEAL_HP);				// n% Ȯ���� Ÿ���� 10% �� ���������� ����
	PyModule_AddIntConstant(poModule, "APPLY_STEAL_SP",				CItemData::APPLY_STEAL_SP);				// n% Ȯ���� Ÿ���� 10% �� ���ŷ����� ����
	PyModule_AddIntConstant(poModule, "APPLY_MANA_BURN_PCT",		CItemData::APPLY_MANA_BURN_PCT);		// n% Ȯ���� ����� ������ ��´�
	PyModule_AddIntConstant(poModule, "APPLY_DAMAGE_SP_RECOVER",	CItemData::APPLY_DAMAGE_SP_RECOVER);	// n% Ȯ���� ���ŷ� 2 ȸ��
	PyModule_AddIntConstant(poModule, "APPLY_BLOCK",				CItemData::APPLY_BLOCK);				// n% Ȯ���� �������� �Ϻ� ���
	PyModule_AddIntConstant(poModule, "APPLY_DODGE",				CItemData::APPLY_DODGE);				// n% Ȯ���� �������� �Ϻ� ȸ��
	PyModule_AddIntConstant(poModule, "APPLY_RESIST_SWORD",			CItemData::APPLY_RESIST_SWORD);			// �Ѽհ˿� ���� ���ظ� n% ����
	PyModule_AddIntConstant(poModule, "APPLY_RESIST_TWOHAND",		CItemData::APPLY_RESIST_TWOHAND);		// ��հ˿� ���� ���ظ� n% ����
	PyModule_AddIntConstant(poModule, "APPLY_RESIST_DAGGER",		CItemData::APPLY_RESIST_DAGGER);		// �ܵ��� ���� ���ظ� n% ����
	PyModule_AddIntConstant(poModule, "APPLY_RESIST_BELL",			CItemData::APPLY_RESIST_BELL);			// ��￡ ���� ���ظ� n% ����
	PyModule_AddIntConstant(poModule, "APPLY_RESIST_FAN",			CItemData::APPLY_RESIST_FAN);			// ��ä�� ���� ���ظ� n% ����
	PyModule_AddIntConstant(poModule, "APPLY_RESIST_WIND",			CItemData::APPLY_RESIST_WIND);			// �ٶ��� ���� ���ظ� n% ����
	PyModule_AddIntConstant(poModule, "APPLY_REFLECT_MELEE",		CItemData::APPLY_REFLECT_MELEE);		// ���� Ÿ�� n% �� ������ �ǵ�����
	PyModule_AddIntConstant(poModule, "APPLY_REFLECT_CURSE",		CItemData::APPLY_REFLECT_CURSE);		// ���� ������ ���� ���� n% Ȯ���� �ǵ�����
	PyModule_AddIntConstant(poModule, "APPLY_POISON_REDUCE",		CItemData::APPLY_POISON_REDUCE);		// ���� ���� ������ ����
	PyModule_AddIntConstant(poModule, "APPLY_KILL_SP_RECOVER",		CItemData::APPLY_KILL_SP_RECOVER);		// ���� �׿����� n% Ȯ���� ���ŷ� 10 ȸ��
	PyModule_AddIntConstant(poModule, "APPLY_EXP_DOUBLE_BONUS",		CItemData::APPLY_EXP_DOUBLE_BONUS);		// n% Ȯ���� ����ġ ȹ�淮 2��
	PyModule_AddIntConstant(poModule, "APPLY_GOLD_DOUBLE_BONUS",	CItemData::APPLY_GOLD_DOUBLE_BONUS);	// n% Ȯ���� �� ȹ�淮 2��
	PyModule_AddIntConstant(poModule, "APPLY_ITEM_DROP_BONUS",		CItemData::APPLY_ITEM_DROP_BONUS);		// n% Ȯ���� ������ ȹ�淮 2��
	PyModule_AddIntConstant(poModule, "APPLY_POTION_BONUS",			CItemData::APPLY_POTION_BONUS);			// ���� ����� n% ��ŭ ���� ����
	PyModule_AddIntConstant(poModule, "APPLY_KILL_HP_RECOVER",		CItemData::APPLY_KILL_HP_RECOVER);		// ���϶����� ������ ȸ��
	PyModule_AddIntConstant(poModule, "APPLY_IMMUNE_STUN",			CItemData::APPLY_IMMUNE_STUN);			// ���� ���� �ʴ´�
	PyModule_AddIntConstant(poModule, "APPLY_IMMUNE_SLOW",			CItemData::APPLY_IMMUNE_SLOW);			// �������� �ʴ´�
	PyModule_AddIntConstant(poModule, "APPLY_IMMUNE_FALL",			CItemData::APPLY_IMMUNE_FALL);			// �Ѿ����� �ʴ´�
	PyModule_AddIntConstant(poModule, "APPLY_MAX_STAMINA",			CItemData::APPLY_MAX_STAMINA);			// �ִ� ���׹̳� ����
	PyModule_AddIntConstant(poModule, "APPLY_ATTBONUS_WARRIOR",		CItemData::APPLY_ATT_BONUS_TO_WARRIOR);
	PyModule_AddIntConstant(poModule, "APPLY_ATTBONUS_ASSASSIN",	CItemData::APPLY_ATT_BONUS_TO_ASSASSIN);
	PyModule_AddIntConstant(poModule, "APPLY_ATTBONUS_SURA",		CItemData::APPLY_ATT_BONUS_TO_SURA);
	PyModule_AddIntConstant(poModule, "APPLY_ATTBONUS_SHAMAN",		CItemData::APPLY_ATT_BONUS_TO_SHAMAN);
	PyModule_AddIntConstant(poModule, "APPLY_ATTBONUS_MONSTER",		CItemData::APPLY_ATT_BONUS_TO_MONSTER);
	PyModule_AddIntConstant(poModule, "APPLY_MALL_ATTBONUS",		CItemData::APPLY_MALL_ATTBONUS);
	PyModule_AddIntConstant(poModule, "APPLY_MALL_DEFBONUS",		CItemData::APPLY_MALL_DEFBONUS);
	PyModule_AddIntConstant(poModule, "APPLY_MALL_EXPBONUS",		CItemData::APPLY_MALL_EXPBONUS);
	PyModule_AddIntConstant(poModule, "APPLY_MALL_ITEMBONUS",		CItemData::APPLY_MALL_ITEMBONUS);
	PyModule_AddIntConstant(poModule, "APPLY_MALL_GOLDBONUS",		CItemData::APPLY_MALL_GOLDBONUS);
	PyModule_AddIntConstant(poModule, "APPLY_MAX_HP_PCT",			CItemData::APPLY_MAX_HP_PCT);
	PyModule_AddIntConstant(poModule, "APPLY_MAX_SP_PCT",			CItemData::APPLY_MAX_SP_PCT);
	PyModule_AddIntConstant(poModule, "APPLY_SKILL_DAMAGE_BONUS",		CItemData::APPLY_SKILL_DAMAGE_BONUS);
	PyModule_AddIntConstant(poModule, "APPLY_NORMAL_HIT_DAMAGE_BONUS",	CItemData::APPLY_NORMAL_HIT_DAMAGE_BONUS);
	PyModule_AddIntConstant(poModule, "APPLY_SKILL_DEFEND_BONUS",		CItemData::APPLY_SKILL_DEFEND_BONUS);
	PyModule_AddIntConstant(poModule, "APPLY_NORMAL_HIT_DEFEND_BONUS",	CItemData::APPLY_NORMAL_HIT_DEFEND_BONUS);
	PyModule_AddIntConstant(poModule, "APPLY_MINING_SUCCESS",			CItemData::APPLY_MINING_SUCCESS);
	PyModule_AddIntConstant(poModule, "APPLY_UNUSED_75", CItemData::APPLY_UNUSED_75);
	PyModule_AddIntConstant(poModule, "APPLY_UNUSED_76", CItemData::APPLY_UNUSED_76);

#ifdef NEW_BONUS
	PyModule_AddIntConstant(poModule, "APPLY_ATTBONUS_STONE",	CItemData::APPLY_ATTBONUS_STONE);
	PyModule_AddIntConstant(poModule, "APPLY_ATTBONUS_BOSS",	CItemData::APPLY_ATTBONUS_BOSS);

#endif

	PyModule_AddIntConstant(poModule, "APPLY_RESIST_WARRIOR",	CItemData::APPLY_RESIST_WARRIOR );
	PyModule_AddIntConstant(poModule, "APPLY_RESIST_ASSASSIN",	CItemData::APPLY_RESIST_ASSASSIN );
	PyModule_AddIntConstant(poModule, "APPLY_RESIST_SURA",		CItemData::APPLY_RESIST_SURA );
	PyModule_AddIntConstant(poModule, "APPLY_RESIST_SHAMAN",	CItemData::APPLY_RESIST_SHAMAN );
	PyModule_AddIntConstant(poModule, "APPLY_ENERGY",	CItemData::APPLY_ENERGY );		// ���
	PyModule_AddIntConstant(poModule, "APPLY_COSTUME_ATTR_BONUS",	CItemData::APPLY_COSTUME_ATTR_BONUS );

	PyModule_AddIntConstant(poModule, "APPLY_MAGIC_ATTBONUS_PER",	CItemData::APPLY_MAGIC_ATTBONUS_PER );
	PyModule_AddIntConstant(poModule, "APPLY_MELEE_MAGIC_ATTBONUS_PER",	CItemData::APPLY_MELEE_MAGIC_ATTBONUS_PER );
	PyModule_AddIntConstant(poModule, "APPLY_RESIST_ICE",	CItemData::APPLY_RESIST_ICE );
	PyModule_AddIntConstant(poModule, "APPLY_RESIST_EARTH",	CItemData::APPLY_RESIST_EARTH );
	PyModule_AddIntConstant(poModule, "APPLY_RESIST_DARK",	CItemData::APPLY_RESIST_DARK );
	PyModule_AddIntConstant(poModule, "APPLY_ANTI_CRITICAL_PCT",	CItemData::APPLY_ANTI_CRITICAL_PCT );
	PyModule_AddIntConstant(poModule, "APPLY_ANTI_PENETRATE_PCT",	CItemData::APPLY_ANTI_PENETRATE_PCT );
	PyModule_AddIntConstant(poModule, "APPLY_EXTRACT_HP_PCT", CItemData::APPLY_EXTRACT_HP_PCT );
	PyModule_AddIntConstant(poModule, "APPLY_BLEEDING_PCT",	CItemData::APPLY_BLEEDING_PCT );
	PyModule_AddIntConstant(poModule, "APPLY_BLEEDING_REDUCE",	CItemData::APPLY_BLEEDING_REDUCE );
	PyModule_AddIntConstant(poModule, "APPLY_ATTBONUS_WOLFMAN",	CItemData::APPLY_ATT_BONUS_TO_WOLFMAN );
	PyModule_AddIntConstant(poModule, "APPLY_RESIST_WOLFMAN",	CItemData::APPLY_RESIST_WOLFMAN );
	PyModule_AddIntConstant(poModule, "APPLY_RESIST_CLAW",	CItemData::APPLY_RESIST_CLAW );
#ifdef ENABLE_YOHARA_SYSTEM
	PyModule_AddIntConstant(poModule, "APPLY_RANDOM",	CItemData::APPLY_RANDOM);
	PyModule_AddIntConstant(poModule, "APPLY_HIT_PCT", CItemData::APPLY_HIT_PCT);
	PyModule_AddIntConstant(poModule, "APPLY_RESIST_MOUNT_FALL", CItemData::APPLY_RESIST_MOUNT_FALL);
	PyModule_AddIntConstant(poModule, "APPLY_MONSTER_DEFEND_BONUS", CItemData::APPLY_MONSTER_DEFEND_BONUS);
#endif

#ifdef ENABLE_ACCE_COSTUME_SYSTEM
	PyModule_AddIntConstant(poModule, "APPLY_ACCEDRAIN_RATE",			CItemData::APPLY_ACCEDRAIN_RATE);
#endif
#ifdef ENABLE_MAGIC_REDUCTION_SYSTEM
	PyModule_AddIntConstant(poModule, "APPLY_RESIST_MAGIC_REDUCTION",	CItemData::APPLY_RESIST_MAGIC_REDUCTION);
#endif

#ifdef ENABLE_SEALBIND_SYSTEM
	PyModule_AddIntConstant(poModule, "E_SEAL_DATE_DEFAULT_TIMESTAMP",		CItemData::SEAL_DATE_DEFAULT_TIMESTAMP);
	PyModule_AddIntConstant(poModule, "E_SEAL_DATE_UNLIMITED_TIMESTAMP",	CItemData::SEAL_DATE_UNLIMITED_TIMESTAMP);
#endif

#ifdef ENABLE_NEW_BONUS_WORLDARD
	PyModule_AddIntConstant(poModule, "APPLY_RESIST_HUMAN",	CItemData::APPLY_RESIST_HUMAN);
#endif
	PyModule_AddIntConstant(poModule, "EQUIPMENT_NEW_RING1", c_Equipment_New_Ring1);
	PyModule_AddIntConstant(poModule, "EQUIPMENT_NEW_RING2", c_Equipment_New_Ring2);
	PyModule_AddIntConstant(poModule, "EQUIPMENT_NEW_RING3", c_Equipment_New_Ring3);
	PyModule_AddIntConstant(poModule, "EQUIPMENT_NEW_RING4", c_Equipment_New_Ring4);
	PyModule_AddIntConstant(poModule, "EQUIPMENT_NEW_RING5", c_Equipment_New_Ring5);
	PyModule_AddIntConstant(poModule, "EQUIPMENT_NEW_RING6", c_Equipment_New_Ring6);
	PyModule_AddIntConstant(poModule, "EQUIPMENT_NEW_RING7", c_Equipment_New_Ring7);
#ifdef ENABLE_SPECIAL_COSTUME_ATTR
	PyModule_AddIntConstant(poModule, "SPECIAL_ATTR_COSTUME_BODY_LIMIT", CItemData::SPECIAL_ATTR_COSTUME_BODY_LIMIT);
	PyModule_AddIntConstant(poModule, "SPECIAL_ATTR_COSTUME_HAIR_LIMIT", CItemData::SPECIAL_ATTR_COSTUME_HAIR_LIMIT);
	PyModule_AddIntConstant(poModule, "SPECIAL_ATTR_COSTUME_WEAPON_LIMIT", CItemData::SPECIAL_ATTR_COSTUME_WEAPON_LIMIT);
	PyModule_AddIntConstant(poModule, "SPECIAL_ATTR_COSTUME_MOUNT_SKIN_LIMIT", CItemData::SPECIAL_ATTR_COSTUME_MOUNT_SKIN_LIMIT);
	PyModule_AddIntConstant(poModule, "SPECIAL_ATTR_COSTUME_SHINING_LIMIT", CItemData::SPECIAL_ATTR_COSTUME_SHINING_LIMIT);
	PyModule_AddIntConstant(poModule, "SPECIAL_ATTR_COSTUME_SASH_SKIN_LIMIT", CItemData::SPECIAL_ATTR_COSTUME_SASH_SKIN_LIMIT);
#endif
	PyModule_AddIntConstant(poModule, "ITEM_TYPE_NEWRING", CItemData::ITEM_TYPE_NEWRING);
#ifdef USE_OFFLINESHOP_SEARCH_V2
    PyModule_AddIntConstant(poModule, "DS_WHITE", CItemData::DS_SLOT1);
    PyModule_AddIntConstant(poModule, "DS_RED", CItemData::DS_SLOT2);
    PyModule_AddIntConstant(poModule, "DS_GREEN", CItemData::DS_SLOT3);
    PyModule_AddIntConstant(poModule, "DS_BLUE", CItemData::DS_SLOT4);
    PyModule_AddIntConstant(poModule, "DS_YELLOW", CItemData::DS_SLOT5);
    PyModule_AddIntConstant(poModule, "DS_BLACK", CItemData::DS_SLOT6);
#endif
#ifdef USE_BOOST_POTIONS
	PyModule_AddIntConstant(poModule, "USE_SPECIAL_BOOST", USE_SPECIAL_BOOST);
	PyModule_AddIntConstant(poModule, "BOOST_POTION_AFFECT_VALUE", ITEM_BOOST_POTION_AFFECT_VALUE);
	PyModule_AddIntConstant(poModule, "BOOST_POTION_STATUS", ITEM_BOOST_POTION_STATUS);
#endif
	PyModule_AddIntConstant(poModule, "ITEM_TYPE_BOOSTER", CItemData::ITEM_TYPE_BOOSTER);

	PyModule_AddIntConstant(poModule, "ATTRIBUTE_NORM_NUM", ITEM_ATTRIBUTE_NORM_NUM);
	PyModule_AddIntConstant(poModule, "ATTRIBUTE_RARE_NUM", ITEM_ATTRIBUTE_RARE_NUM);

#ifdef USE_CRYSTAL_SYSTEM
	PyModule_AddIntConstant(poModule, "ITEM_TYPE_CRYSTAL", CItemData::ITEM_TYPE_CRYSTAL);

	PyModule_AddIntConstant(poModule, "USE_ADD_ATTR_CRYSTAL", USE_ADD_ATTR_CRYSTAL);
	PyModule_AddIntConstant(poModule, "USE_CHANGE_ATTR_CRYSTAL", USE_CHANGE_ATTR_CRYSTAL);
	PyModule_AddIntConstant(poModule, "USE_RECHARGE_CRYSTAL", USE_RECHARGE_CRYSTAL);

	PyModule_AddIntConstant(poModule, "CRYSTAL_BONUS_TYPE_PVM", CRYSTAL_BONUS_TYPE_PVM);
	PyModule_AddIntConstant(poModule, "CRYSTAL_BONUS_TYPE_PVP", CRYSTAL_BONUS_TYPE_PVP);

	PyModule_AddIntConstant(poModule, "CRYSTAL_BONUS_TYPE_VALUE_SLOT", CRYSTAL_BONUS_TYPE_VALUE_SLOT);

	PyModule_AddIntConstant(poModule, "CRYSTAL_BONUS_TYPE_SOCKET_SLOT", CRYSTAL_BONUS_TYPE_SOCKET_SLOT);

	PyModule_AddIntConstant(poModule, "CRYSTAL_ADD_BONUS_UPGRADE_PRICE", CRYSTAL_ADD_BONUS_UPGRADE_PRICE);
	PyModule_AddIntConstant(poModule, "CRYSTAL_ADD_BONUS_UPGRADE_RESULT_VNUM", CRYSTAL_ADD_BONUS_UPGRADE_RESULT_VNUM);

	PyModule_AddIntConstant(poModule, "CRYSTAL_STATUS_SOCKET_SLOT", CRYSTAL_STATUS_SOCKET_SLOT);

	PyModule_AddIntConstant(poModule, "CRYSTAL_ADD_TIME_SLOT_VALUE_SLOT", CRYSTAL_ADD_TIME_SLOT_VALUE_SLOT);
	PyModule_AddIntConstant(poModule, "CRYSTAL_LEFT_TIME_SOCKET_SLOT", CRYSTAL_LEFT_TIME_SOCKET_SLOT);
#endif
#ifdef ENABLE_ITEM_STICKER_SYSTEM
	PyModule_AddIntConstant(poModule, "USE_STICKER", USE_STICKER);
	PyModule_AddIntConstant(poModule, "USE_STICKER_REMOVER", USE_STICKER_REMOVER);
#endif
	PyModule_AddIntConstant(poModule, "USE_REMOTE_NPC", USE_REMOTE_NPC);
	PyModule_AddIntConstant(poModule, "ITEM_FLAG_CI_BOOK", ITEM_FLAG_CI_BOOK);
	PyModule_AddIntConstant(poModule, "ITEM_FLAG_CI_UPGRADE", ITEM_FLAG_CI_UPGRADE);
	PyModule_AddIntConstant(poModule, "ITEM_FLAG_CI_STONE", ITEM_FLAG_CI_STONE);
	PyModule_AddIntConstant(poModule, "ITEM_FLAG_CI_USE", ITEM_FLAG_CI_USE);
	PyModule_AddIntConstant(poModule, "ITEM_FLAG_CI_COSTUME", ITEM_FLAG_CI_COSTUME);
	PyModule_AddIntConstant(poModule, "ITEM_FLAG_CI_CHEST", ITEM_FLAG_CI_CHEST);
#ifdef USE_DROP_AFFECT_BONUSES
	PyModule_AddIntConstant(poModule, "APPLY_DOUBLE_DROP_METIN", CItemData::APPLY_DOUBLE_DROP_METIN);
	PyModule_AddIntConstant(poModule, "APPLY_DOUBLE_DROP_BOSS", CItemData::APPLY_DOUBLE_DROP_BOSS);

	PyModule_AddIntConstant(poModule, "DOUBLE_DROP_BONUSES_AFFECT_VALUE_SLOT", DOUBLE_DROP_BONUSES_AFFECT_VALUE_SLOT);
	PyModule_AddIntConstant(poModule, "DOUBLE_DROP_BONUSES_TIME_VALUE_SLOT", DOUBLE_DROP_BONUSES_TIME_VALUE_SLOT);
#endif
	PyModule_AddIntConstant(poModule, "APPLY_FISHING_SUCCESS", CItemData::APPLY_FISHING_SUCCESS);
	PyModule_AddIntConstant(poModule, "APPLY_DOUBLE_FISSING_DROP_CHANCE", CItemData::APPLY_DOUBLE_FISSING_DROP_CHANCE);
	PyModule_AddIntConstant(poModule, "APPLY_DOUBLE_DAMAGE_CHANCE", CItemData::APPLY_DOUBLE_DAMAGE_CHANCE);
#ifdef ENABLE_EXTRA_APPLY_BONUS
	PyModule_AddIntConstant(poModule, "APPLY_ATTBONUS_PVM_STR",CItemData::APPLY_ATTBONUS_PVM_STR);
	PyModule_AddIntConstant(poModule, "APPLY_ATTBONUS_PVM_AVG",CItemData::APPLY_ATTBONUS_PVM_AVG);
	PyModule_AddIntConstant(poModule, "APPLY_ATTBONUS_PVM_BERSERKER",CItemData::APPLY_ATTBONUS_PVM_BERSERKER);
	PyModule_AddIntConstant(poModule, "APPLY_ATTBONUS_ELEMENT",CItemData::APPLY_ATTBONUS_ELEMENT);
	PyModule_AddIntConstant(poModule, "APPLY_DEFBONUS_PVM",CItemData::APPLY_DEFBONUS_PVM);
	PyModule_AddIntConstant(poModule, "APPLY_DEFBONUS_ELEMENT",CItemData::APPLY_DEFBONUS_ELEMENT);
	PyModule_AddIntConstant(poModule, "APPLY_ATTBONUS_PVP",CItemData::APPLY_ATTBONUS_PVP);
	PyModule_AddIntConstant(poModule, "APPLY_DEFBONUS_PVP",CItemData::APPLY_DEFBONUS_PVP);
#endif
}

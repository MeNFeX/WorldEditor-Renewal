#include "stdafx.h"
#include "PythonShop.h"

#include "PythonNetworkStream.h"
#include "../GameLib/ItemManager.h"
//#include "PythonStackCheck.h"

void CPythonShop::SetTabCoinType(BYTE tabIdx, BYTE coinType)
{
	if (tabIdx >= m_bTabCount)
	{
		TraceError("Out of Index. tabIdx(%d) must be less than %d.", tabIdx, SHOP_TAB_COUNT_MAX);
		return;
	}
	m_aShoptabs[tabIdx].coinType = coinType;
}

BYTE CPythonShop::GetTabCoinType(BYTE tabIdx)
{
	if (tabIdx >= m_bTabCount)
	{
		TraceError("Out of Index. tabIdx(%d) must be less than %d.", tabIdx, SHOP_TAB_COUNT_MAX);
		return 0xff;
	}
	return m_aShoptabs[tabIdx].coinType;
}

void CPythonShop::SetTabName(BYTE tabIdx, const char* name)
{
	if (tabIdx >= m_bTabCount)
	{
		TraceError("Out of Index. tabIdx(%d) must be less than %d.", tabIdx, SHOP_TAB_COUNT_MAX);
		return;
	}
	m_aShoptabs[tabIdx].name = name;
}

const char* CPythonShop::GetTabName(BYTE tabIdx)
{
	if (tabIdx >= m_bTabCount)
	{
		TraceError("Out of Index. tabIdx(%d) must be less than %d.", tabIdx, SHOP_TAB_COUNT_MAX);
		return NULL;
	}

	return m_aShoptabs[tabIdx].name.c_str();
}

void CPythonShop::SetTabIcon(BYTE tabIdx, const char* icon)
{
	if (tabIdx >= m_bTabCount)
	{
		TraceError("Out of Index. tabIdx(%d) must be less than %d.", tabIdx, SHOP_TAB_COUNT_MAX);
		return;
	}
	m_aShoptabs[tabIdx].icon = icon ? icon : "";
}

const char* CPythonShop::GetTabIcon(BYTE tabIdx)
{
	if (tabIdx >= m_bTabCount)
	{
		TraceError("Out of Index. tabIdx(%d) must be less than %d.", tabIdx, SHOP_TAB_COUNT_MAX);
		return NULL;
	}

	return m_aShoptabs[tabIdx].icon.c_str();
}

void CPythonShop::SetTabShopVnum(BYTE tabIdx, DWORD shopVnum)
{
	if (tabIdx >= m_bTabCount)
		return;
	m_aShoptabs[tabIdx].shopVnum = shopVnum;
}

DWORD CPythonShop::GetTabShopVnum(BYTE tabIdx)
{
	if (tabIdx >= m_bTabCount)
		return 0;
	return m_aShoptabs[tabIdx].shopVnum;
}

void CPythonShop::SetTabGrid(BYTE tabIdx, BYTE gridX, BYTE gridY)
{
	if (tabIdx >= m_bTabCount)
		return;

	if (gridX == 0)
		gridX = 10;

	m_aShoptabs[tabIdx].gridX = gridX;
	m_aShoptabs[tabIdx].gridY = gridY;
}

BYTE CPythonShop::GetTabGridX(BYTE tabIdx)
{
	if (tabIdx >= m_bTabCount)
		return 10;
	return m_aShoptabs[tabIdx].gridX ? m_aShoptabs[tabIdx].gridX : 10;
}

BYTE CPythonShop::GetTabGridY(BYTE tabIdx)
{
	if (tabIdx >= m_bTabCount)
		return 1;
	return m_aShoptabs[tabIdx].gridY ? m_aShoptabs[tabIdx].gridY : 1;
}

void CPythonShop::UpdateTabGridMetrics(BYTE tabIdx)
{
	if (tabIdx >= m_bTabCount)
		return;

	if (m_aShoptabs[tabIdx].gridY > 0)
		return;

	const BYTE gridWidth = GetTabGridX(tabIdx);
	BYTE maxRow = 1;

	for (DWORD slot = 0; slot < SHOP_HOST_ITEM_MAX_NUM; ++slot)
	{
		const TShopItemData& itemData = m_aShoptabs[tabIdx].items[slot];
		if (itemData.vnum == 0)
			continue;

		CItemData* pItemData;
		if (!CItemManager::Instance().GetItemDataPointer(itemData.vnum, &pItemData))
			continue;

		const int row = slot / gridWidth;
		const int bottomRow = row + pItemData->GetSize();
		if (bottomRow > maxRow)
			maxRow = (BYTE)bottomRow;
	}

	m_aShoptabs[tabIdx].gridY = maxRow;
}

void CPythonShop::SetItemData(DWORD dwIndex, const TShopItemData & c_rShopItemData)
{
	BYTE tabIdx = dwIndex / SHOP_HOST_ITEM_MAX_NUM;
	DWORD dwSlotPos = dwIndex % SHOP_HOST_ITEM_MAX_NUM;

	SetItemData(tabIdx, dwSlotPos, c_rShopItemData);
}

BOOL CPythonShop::GetItemData(DWORD dwIndex, const TShopItemData ** c_ppItemData)
{
	BYTE tabIdx = dwIndex / SHOP_HOST_ITEM_MAX_NUM;
	DWORD dwSlotPos = dwIndex % SHOP_HOST_ITEM_MAX_NUM;

	return GetItemData(tabIdx, dwSlotPos, c_ppItemData);
}

void CPythonShop::SetItemData(BYTE tabIdx, DWORD dwSlotPos, const TShopItemData & c_rShopItemData)
{
	if (tabIdx >= SHOP_TAB_COUNT_MAX || dwSlotPos >= SHOP_HOST_ITEM_MAX_NUM)
	{
		TraceError("Out of Index. tabIdx(%d) must be less than %d. dwSlotPos(%d) must be less than %d", tabIdx, SHOP_TAB_COUNT_MAX, dwSlotPos, SHOP_HOST_ITEM_MAX_NUM);
		return;
	}

	m_aShoptabs[tabIdx].items[dwSlotPos] = c_rShopItemData;
}

BOOL CPythonShop::GetItemData(BYTE tabIdx, DWORD dwSlotPos, const TShopItemData ** c_ppItemData)
{
	if (tabIdx >= SHOP_TAB_COUNT_MAX || dwSlotPos >= SHOP_HOST_ITEM_MAX_NUM)
	{
		TraceError("Out of Index. tabIdx(%d) must be less than %d. dwSlotPos(%d) must be less than %d", tabIdx, SHOP_TAB_COUNT_MAX, dwSlotPos, SHOP_HOST_ITEM_MAX_NUM);
		return FALSE;
	}

	*c_ppItemData = &m_aShoptabs[tabIdx].items[dwSlotPos];

	return TRUE;
}

void CPythonShop::Open()
{
	m_isShoping = TRUE;
}

void CPythonShop::Close()
{
	m_isShoping = FALSE;
}

BOOL CPythonShop::IsOpen()
{
	return m_isShoping;
}

void CPythonShop::Clear()
{
	m_isShoping = FALSE;

	m_bTabCount = 1;

	for (int i = 0; i < SHOP_TAB_COUNT_MAX; i++)
		memset (m_aShoptabs[i].items, 0, sizeof(TShopItemData) * SHOP_HOST_ITEM_MAX_NUM);
}

CPythonShop::CPythonShop(void)
{
	Clear();
}

CPythonShop::~CPythonShop(void)
{
}

PyObject * shopOpen(PyObject * poSelf, PyObject * poArgs)
{
	CPythonShop& rkShop=CPythonShop::Instance();
	rkShop.Open();
	return Py_BuildNone();
}

PyObject * shopClose(PyObject * poSelf, PyObject * poArgs)
{
	CPythonShop& rkShop=CPythonShop::Instance();
	rkShop.Close();
	return Py_BuildNone();
}

PyObject * shopClear(PyObject * poSelf, PyObject * poArgs)
{
	CPythonShop& rkShop=CPythonShop::Instance();
	rkShop.Clear();
	return Py_BuildNone();
}

PyObject * shopIsOpen(PyObject * poSelf, PyObject * poArgs)
{
	CPythonShop& rkShop=CPythonShop::Instance();
	return Py_BuildValue("i", rkShop.IsOpen());
}

PyObject * shopGetItemID(PyObject * poSelf, PyObject * poArgs)
{
	//CPythonStackController::Instance().CheckStackReference(CHEAT_TYPE_shop_GetItemID, PY_REF_FILE, PY_REF_FUNC);

	int nPos;
	if (!PyTuple_GetInteger(poArgs, 0, &nPos))
		return Py_BuildException();

	const TShopItemData * c_pItemData;
	if (CPythonShop::Instance().GetItemData(nPos, &c_pItemData))
		return Py_BuildValue("i", c_pItemData->vnum);

	return Py_BuildValue("i", 0);
}

#ifdef ENABLE_COLOR_SLOT_ITEM
PyObject * shopGetItemSlotColor(PyObject * poSelf, PyObject * poArgs)
{
	int nPos;
	if (!PyTuple_GetInteger(poArgs, 0, &nPos))
		return Py_BuildException();

	const TShopItemData * c_pItemData;
	if (CPythonShop::Instance().GetItemData(nPos, &c_pItemData))
		return Py_BuildValue("i", c_pItemData->color);

	return Py_BuildValue("i", 0);
}
#endif

PyObject * shopGetItemCount(PyObject * poSelf, PyObject * poArgs)
{

	//CPythonStackController::Instance().CheckStackReference(CHEAT_TYPE_shop_GetItemCount, PY_REF_FILE, PY_REF_FUNC);

	int iIndex;
	if (!PyTuple_GetInteger(poArgs, 0, &iIndex))
		return Py_BuildException();

	const TShopItemData * c_pItemData;
	if (CPythonShop::Instance().GetItemData(iIndex, &c_pItemData))
		return Py_BuildValue("i", c_pItemData->count);

	return Py_BuildValue("i", 0);
}

PyObject * shopGetItemPrice(PyObject * poSelf, PyObject * poArgs)
{

	//CPythonStackController::Instance().CheckStackReference(CHEAT_TYPE_shop_GetItemPrice, PY_REF_FILE, PY_REF_FUNC);

	int iIndex;
	if (!PyTuple_GetInteger(poArgs, 0, &iIndex))
		return Py_BuildException();

	const TShopItemData * c_pItemData;
	if (CPythonShop::Instance().GetItemData(iIndex, &c_pItemData))
#ifdef ENABLE_FULL_YANG
		return Py_BuildValue("L", c_pItemData->price);
#else
		return Py_BuildValue("i", c_pItemData->price);
#endif

	return Py_BuildValue("i", 0);
}
PyObject * shopGetItemMetinSocket(PyObject * poSelf, PyObject * poArgs)
{

	//CPythonStackController::Instance().CheckStackReference(CHEAT_TYPE_shop_GetItemMetinSocket, PY_REF_FILE, PY_REF_FUNC);

	int iIndex;
	if (!PyTuple_GetInteger(poArgs, 0, &iIndex))
		return Py_BuildException();
	int iMetinSocketIndex;
	if (!PyTuple_GetInteger(poArgs, 1, &iMetinSocketIndex))
		return Py_BuildException();

	const TShopItemData * c_pItemData;
	if (CPythonShop::Instance().GetItemData(iIndex, &c_pItemData))
		return Py_BuildValue("i", c_pItemData->alSockets[iMetinSocketIndex]);

	return Py_BuildValue("i", 0);
}

PyObject * shopGetItemAttribute(PyObject * poSelf, PyObject * poArgs)
{
	int iIndex;
	if (!PyTuple_GetInteger(poArgs, 0, &iIndex))
		return Py_BuildException();
	int iAttrSlotIndex;
	if (!PyTuple_GetInteger(poArgs, 1, &iAttrSlotIndex))
		return Py_BuildException();

	if (iAttrSlotIndex >= 0 && iAttrSlotIndex < ITEM_ATTRIBUTE_SLOT_MAX_NUM)
	{
		const TShopItemData * c_pItemData;
		if (CPythonShop::Instance().GetItemData(iIndex, &c_pItemData))
			return Py_BuildValue("ii", c_pItemData->aAttr[iAttrSlotIndex].bType, c_pItemData->aAttr[iAttrSlotIndex].sValue);
	}

	return Py_BuildValue("ii", 0, 0);
}

#ifdef ENABLE_YOHARA_SYSTEM
PyObject* shopGetItemApplyRandom(PyObject* poSelf, PyObject* poArgs)
{
	int iIndex;
	if (!PyTuple_GetInteger(poArgs, 0, &iIndex))
		return Py_BuildException();
	int iAttrSlotIndex;
	if (!PyTuple_GetInteger(poArgs, 1, &iAttrSlotIndex))
		return Py_BuildException();

	if (iAttrSlotIndex >= 0 && iAttrSlotIndex < APPLY_RANDOM_SLOT_MAX_NUM)
	{
		const TShopItemData* c_pItemData;
		if (CPythonShop::Instance().GetItemData(iIndex, &c_pItemData))
			return Py_BuildValue("ii", c_pItemData->aApplyRandom[iAttrSlotIndex].bType, c_pItemData->aApplyRandom[iAttrSlotIndex].sValue);
	}

	return Py_BuildValue("ii", 0, 0);
}
#endif

PyObject * shopGetTabCount(PyObject * poSelf, PyObject * poArgs)
{
	return Py_BuildValue("i", CPythonShop::instance().GetTabCount());
}

PyObject * shopGetTabName(PyObject * poSelf, PyObject * poArgs)
{
	BYTE bTabIdx;
	if (!PyTuple_GetInteger(poArgs, 0, &bTabIdx))
		return Py_BuildException();

	return Py_BuildValue("s", CPythonShop::instance().GetTabName(bTabIdx));
}

PyObject * shopGetTabIcon(PyObject * poSelf, PyObject * poArgs)
{
	BYTE bTabIdx;
	if (!PyTuple_GetInteger(poArgs, 0, &bTabIdx))
		return Py_BuildException();

	return Py_BuildValue("s", CPythonShop::instance().GetTabIcon(bTabIdx));
}

PyObject * shopGetSubShopTableSize(PyObject * poSelf, PyObject * poArgs)
{
	return Py_BuildValue("i", CPythonShop::instance().GetTabCount());
}

PyObject * shopGetSubShopTableInfo(PyObject * poSelf, PyObject * poArgs)
{
	int iTabIdx;
	if (!PyTuple_GetInteger(poArgs, 0, &iTabIdx))
		return Py_BuildException();

	BYTE bTabIdx = (BYTE)iTabIdx;
	CPythonShop& rkShop = CPythonShop::instance();

	if (bTabIdx >= rkShop.GetTabCount())
		return Py_BuildValue("issii", 0, "", "", 10, 1);

	return Py_BuildValue("issii",
		rkShop.GetTabShopVnum(bTabIdx),
		rkShop.GetTabName(bTabIdx),
		rkShop.GetTabIcon(bTabIdx),
		rkShop.GetTabGridX(bTabIdx),
		rkShop.GetTabGridY(bTabIdx));
}

PyObject * shopGetTabCoinType(PyObject * poSelf, PyObject * poArgs)
{
	BYTE bTabIdx;
	if (!PyTuple_GetInteger(poArgs, 0, &bTabIdx))
		return Py_BuildException();

	return Py_BuildValue("i", CPythonShop::instance().GetTabCoinType(bTabIdx));
}

#ifdef ENABLE_BUY_WITH_ITEM
PyObject* shopGetBuyWithItem(PyObject* poSelf, PyObject* poArgs)
{
	int idx;
	if (!PyTuple_GetInteger(poArgs, 0, &idx))
		return Py_BuildException();

	int type;
	if (!PyTuple_GetInteger(poArgs, 1, &type))
		return Py_BuildException();

	if (type >= MAX_SHOP_PRICES)
		return Py_BuildValue("ii", 0, 0);

	const TShopItemData* c_pItemData;
	if (CPythonShop::Instance().GetItemData(idx, &c_pItemData))
		return Py_BuildValue("ii", c_pItemData->itemprice[type].vnum, c_pItemData->itemprice[type].count);

	return Py_BuildValue("ii", 0, 0);
}
#endif


#if defined(ENABLE_RENEWAL_SHOPEX)
PyObject* shopGetItemPriceType(PyObject* poSelf, PyObject* poArgs)
{
	int nPos;
	if (!PyTuple_GetInteger(poArgs, 0, &nPos))
		return Py_BuildException();

	const TShopItemData* c_pItemData;
	if (CPythonShop::Instance().GetItemData(nPos, &c_pItemData))
		return Py_BuildValue("i", c_pItemData->price_type);

	return Py_BuildValue("i", 1);
}
PyObject* shopGetItemPriceVnum(PyObject* poSelf, PyObject* poArgs)
{
	int nPos;
	if (!PyTuple_GetInteger(poArgs, 0, &nPos))
		return Py_BuildException();

	const TShopItemData* c_pItemData;
	if (CPythonShop::Instance().GetItemData(nPos, &c_pItemData))
		return Py_BuildValue("i", c_pItemData->price_vnum);

	return Py_BuildValue("i", 0);
}
#endif

void initshop()
{
	static PyMethodDef s_methods[] =
	{
		// Shop
		{ "Open",						shopOpen,						METH_VARARGS },
		{ "Close",						shopClose,						METH_VARARGS },
		{ "Clear",						shopClear,						METH_VARARGS },
		{ "IsOpen",						shopIsOpen,						METH_VARARGS },

		{ "GetItemID",					shopGetItemID,					METH_VARARGS },
#ifdef ENABLE_COLOR_SLOT_ITEM
		{ "GetItemSlotColor",			shopGetItemSlotColor,			METH_VARARGS },
#endif
		{ "GetItemCount",				shopGetItemCount,				METH_VARARGS },
		{ "GetItemPrice",				shopGetItemPrice,				METH_VARARGS },
		{ "GetItemMetinSocket",			shopGetItemMetinSocket,			METH_VARARGS },
		{ "GetItemAttribute",			shopGetItemAttribute,			METH_VARARGS },
		{ "GetTabCount",				shopGetTabCount,				METH_VARARGS },
		{ "GetTabName",					shopGetTabName,					METH_VARARGS },
		{ "GetTabIcon",					shopGetTabIcon,					METH_VARARGS },
		{ "GetSubShopTableSize",		shopGetSubShopTableSize,		METH_VARARGS },
		{ "GetSubShopTableInfo",		shopGetSubShopTableInfo,		METH_VARARGS },
		{ "GetTabCoinType",				shopGetTabCoinType,				METH_VARARGS },

#ifdef ENABLE_YOHARA_SYSTEM
		{ "GetItemApplyRandom", shopGetItemApplyRandom, METH_VARARGS },
#endif
#ifdef ENABLE_BUY_WITH_ITEM
		{"GetBuyWithItem",				shopGetBuyWithItem,				METH_VARARGS },
#endif
#if defined(ENABLE_RENEWAL_SHOPEX)
		{ "GetItemPriceType",			shopGetItemPriceType,			METH_VARARGS },
		{ "GetItemPriceVnum",			shopGetItemPriceVnum,			METH_VARARGS },
#endif
		{ NULL,							NULL,							NULL },
	};

	PyObject * poModule = Py_InitModule("shop", s_methods);

	PyModule_AddIntConstant(poModule, "SHOP_SLOT_COUNT", SHOP_HOST_ITEM_MAX_NUM);
	PyModule_AddIntConstant(poModule, "SHOP_COIN_TYPE_GOLD", SHOP_COIN_TYPE_GOLD);
	PyModule_AddIntConstant(poModule, "SHOP_COIN_TYPE_SECONDARY_COIN", SHOP_COIN_TYPE_SECONDARY_COIN);
#if defined(WJ_COMBAT_ZONE)
	PyModule_AddIntConstant(poModule, "SHOP_COIN_TYPE_COMBAT_ZONE", SHOP_COIN_TYPE_COMBAT_ZONE);
#endif
#ifdef ENABLE_BUY_WITH_ITEM
	PyModule_AddIntConstant(poModule, "MAX_SHOP_PRICES", MAX_SHOP_PRICES);
#endif
#if defined(ENABLE_RENEWAL_SHOPEX)
	PyModule_AddIntConstant(poModule, "SHOPEX_GOLD", SHOPEX_GOLD);
	PyModule_AddIntConstant(poModule, "SHOPEX_SECONDCOIN", SHOPEX_SECONDARY);
	PyModule_AddIntConstant(poModule, "SHOPEX_ITEM", SHOPEX_ITEM);
	PyModule_AddIntConstant(poModule, "SHOPEX_EXP", SHOPEX_EXP);
	PyModule_AddIntConstant(poModule, "SHOPEX_MAX", SHOPEX_MAX);
#endif
}

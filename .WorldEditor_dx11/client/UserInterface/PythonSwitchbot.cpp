#include "StdAfx.h"

#ifdef ENABLE_SWITCHBOT

#include "PythonSwitchbot.h"
#include "PythonNetworkStream.h"
#include "PythonPlayer.h"
#include "../GameLib/ItemManager.h"

CPythonSwitchbot::CPythonSwitchbot()
{
	Initialize();
}

CPythonSwitchbot::~CPythonSwitchbot()
{
	Initialize();
}

void CPythonSwitchbot::Initialize()
{
	m_SwitchbotTable = {};
	m_map_AttributesBySet.clear();
}

void CPythonSwitchbot::Update(const TSwitchbotTable& table)
{
	memcpy_s(m_SwitchbotTable.active, sizeof(m_SwitchbotTable.active), table.active, sizeof(table.active));
	memcpy_s(m_SwitchbotTable.finished, sizeof(m_SwitchbotTable.finished), table.finished, sizeof(table.finished));
	memcpy_s(m_SwitchbotTable.alternatives, sizeof(m_SwitchbotTable.alternatives), table.alternatives, sizeof(table.alternatives));
	memcpy_s(m_SwitchbotTable.items, sizeof(m_SwitchbotTable.items), table.items, sizeof(table.items));
	memcpy_s(m_SwitchbotTable.changer_mask, sizeof(m_SwitchbotTable.changer_mask), table.changer_mask, sizeof(table.changer_mask));
	m_SwitchbotTable.player_id = table.player_id;
}

void CPythonSwitchbot::SetAttribute(BYTE slot, BYTE alternative, BYTE attrIdx, BYTE attrType, int attrValue)
{
	if (slot >= SWITCHBOT_SLOT_COUNT)
	{
		return;
	}

	if (alternative >= SWITCHBOT_ALTERNATIVE_COUNT)
	{
		return;
	}

	m_SwitchbotTable.alternatives[slot][alternative].attributes[attrIdx].bType = attrType;
	m_SwitchbotTable.alternatives[slot][alternative].attributes[attrIdx].sValue = attrValue;
}

TPlayerItemAttribute CPythonSwitchbot::GetAttribute(BYTE slot, BYTE alternative, BYTE attrIdx)
{
	TPlayerItemAttribute attr = {};

	if (slot >= SWITCHBOT_SLOT_COUNT)
	{
		return attr;
	}

	if (alternative >= SWITCHBOT_ALTERNATIVE_COUNT)
	{
		return attr;
	}

	attr.bType = m_SwitchbotTable.alternatives[slot][alternative].attributes[attrIdx].bType;
	attr.sValue = m_SwitchbotTable.alternatives[slot][alternative].attributes[attrIdx].sValue;

	return attr;
}

void CPythonSwitchbot::SetChangerMask(BYTE slot, BYTE mask)
{
	if (slot >= SWITCHBOT_SLOT_COUNT)
	{
		return;
	}

	m_SwitchbotTable.changer_mask[slot] = mask;
}

BYTE CPythonSwitchbot::GetChangerMask(BYTE slot)
{
	if (slot >= SWITCHBOT_SLOT_COUNT)
	{
		return 0;
	}

	return m_SwitchbotTable.changer_mask[slot];
}

void CPythonSwitchbot::GetAlternatives(BYTE slot, std::vector<TSwitchbotAttributeAlternativeTable>& vec_alternatives)
{
	if (slot >= SWITCHBOT_SLOT_COUNT)
	{
		return;
	}

	for (const auto& it : m_SwitchbotTable.alternatives[slot])
	{
		vec_alternatives.emplace_back(it);
	}
}

int CPythonSwitchbot::GetAttibuteSet(BYTE slot)
{
	if (slot >= SWITCHBOT_SLOT_COUNT)
	{
		TraceError("SWITCHBOT: invalid slot %d", slot);
		return -1;
	}

	TItemPos pos(SWITCHBOT, slot);
	DWORD vnum = CPythonPlayer::Instance().GetItemIndex(pos);

	if (vnum == 0)
	{
		TraceError("SWITCHBOT: empty slot %d", slot);
		return -1;
	}

	CItemData* pItemData = nullptr;
	if (!CItemManager::Instance().GetItemDataPointer(vnum, &pItemData))
	{
		TraceError("SWITCHBOT: item data not found vnum=%u", vnum);
		return -1;
	}

	BYTE type = pItemData->GetType();
	BYTE subtype = pItemData->GetSubType();

	int attributeSet = -1;

	// === WEAPON ===
	if (type == CItemData::ITEM_TYPE_WEAPON)
	{
		if (subtype == CItemData::WEAPON_ARROW ||
			subtype == CItemData::WEAPON_QUIVER)
		{
			attributeSet = -1;
		}
		else
		{
			attributeSet = ATTRIBUTE_SET_WEAPON;
		}
	}

	// === BOOSTER ===
	else if (type == CItemData::ITEM_TYPE_BOOSTER)
	{
		attributeSet = ATTRIBUTE_SET_BOOSTER;
	}

	// === ARMOR ===
	else if (type == CItemData::ITEM_TYPE_ARMOR)
	{
		switch (subtype)
		{
		case CItemData::ARMOR_BODY:   attributeSet = ATTRIBUTE_SET_BODY; break;
		case CItemData::ARMOR_WRIST:  attributeSet = ATTRIBUTE_SET_WRIST; break;
		case CItemData::ARMOR_FOOTS:  attributeSet = ATTRIBUTE_SET_FOOTS; break;
		case CItemData::ARMOR_NECK:   attributeSet = ATTRIBUTE_SET_NECK; break;
		case CItemData::ARMOR_HEAD:   attributeSet = ATTRIBUTE_SET_HEAD; break;
		case CItemData::ARMOR_SHIELD: attributeSet = ATTRIBUTE_SET_SHIELD; break;
		case CItemData::ARMOR_EAR:    attributeSet = ATTRIBUTE_SET_EAR; break;

#ifdef ENABLE_YOHARA_SYSTEM
		case CItemData::ARMOR_GLOVE:  attributeSet = ATTRIBUTE_SET_GLOVE; break;
#endif
		case CItemData::ARMOR_PENDANT:
			attributeSet = ATTRIBUTE_SET_PENDANT;
			break;

		case CItemData::ARMOR_PENDANT_SOUL:
			attributeSet = ATTRIBUTE_SET_PENDANT_SOUL;
			break;
		}
	}

	// === COSTUME ===
	else if (type == CItemData::ITEM_TYPE_COSTUME)
	{
		switch (subtype)
		{
		case CItemData::COSTUME_BODY:
#ifdef ADD_NEW_BONUS_INTO_COSTUME
			attributeSet = ATTRIBUTE_SET_COSTUME_BODY;
#else
			attributeSet = ATTRIBUTE_SET_BODY;
#endif
			break;

		case CItemData::COSTUME_HAIR:
#ifdef ADD_NEW_BONUS_INTO_COSTUME
			attributeSet = ATTRIBUTE_SET_COSTUME_HEAD;
#else
			attributeSet = ATTRIBUTE_SET_HEAD;
#endif
			break;

		case CItemData::COSTUME_WEAPON:
#ifdef ADD_NEW_BONUS_INTO_COSTUME
			attributeSet = ATTRIBUTE_SET_COSTUME_WEAPON;
#else
			attributeSet = ATTRIBUTE_SET_WEAPON;
#endif
			break;

		case CItemData::COSTUME_AURA:
			attributeSet = ATTRIBUTE_SET_COSTUME_AURA;
			break;
		}
	}

	// TraceError(
	// 	"SWITCHBOT OK | slot=%d vnum=%u type=%d subtype=%d attributeSet=%d",
	// 	slot, vnum, type, subtype, attributeSet
	// );

	return attributeSet;
}

bool CPythonSwitchbot::IsActive(BYTE slot)
{
	if (slot >= SWITCHBOT_SLOT_COUNT)
	{
		return false;
	}

	return m_SwitchbotTable.active[slot];
}

bool CPythonSwitchbot::IsFinished(BYTE slot)
{
	if (slot >= SWITCHBOT_SLOT_COUNT)
	{
		return false;
	}

	return m_SwitchbotTable.finished[slot];
}

void CPythonSwitchbot::ClearSlot(BYTE slot)
{
	if (slot >= SWITCHBOT_SLOT_COUNT)
	{
		return;
	}

	m_SwitchbotTable.active[slot] = false;
	m_SwitchbotTable.items[slot] = 0;
	m_SwitchbotTable.changer_mask[slot] = 0;
	memset(&m_SwitchbotTable.alternatives[slot], 0, sizeof(m_SwitchbotTable.alternatives[slot]));
}

void CPythonSwitchbot::ClearAttributeMap()
{
	m_map_AttributesBySet.clear();
}

void CPythonSwitchbot::AddAttributeToMap(const TSwitchbottAttributeTable& table)
{
	const auto& it = m_map_AttributesBySet.find(table.attribute_set);
	if (it == m_map_AttributesBySet.end())
	{
		std::map<BYTE, long> attribute_map;
		attribute_map.insert(std::make_pair(table.apply_num, table.max_value));

		m_map_AttributesBySet.insert(std::make_pair(table.attribute_set, attribute_map));
	}
	else
	{
		auto& it2 = it->second.find(table.apply_num);
		if (it2 == it->second.end())
		{
			it->second.insert(std::make_pair(table.apply_num, table.max_value));
		}
		else
		{
			it2->second = table.max_value;
		}
	}
}

void CPythonSwitchbot::GetAttributesBySet(int iAttributeSet, std::vector<TPlayerItemAttribute>& vec_attributes)
{
	if (iAttributeSet == -1)
	{
		return;
	}

	const auto& it = m_map_AttributesBySet.find(iAttributeSet);
	if (it == m_map_AttributesBySet.end())
	{
		return;
	}

	for (const auto& it2 : it->second)
	{
		TPlayerItemAttribute attr;
		attr.bType = it2.first;
		attr.sValue = it2.second;

		vec_attributes.emplace_back(attr);
	}
}

long CPythonSwitchbot::GetAttributeMaxValue(int iAttributeSet, BYTE attrType)
{
	if (iAttributeSet == -1)
	{
		return 0;
	}

	const auto& it = m_map_AttributesBySet.find(iAttributeSet);
	if (it == m_map_AttributesBySet.end())
	{
		return 0;
	}

	const auto& it2 = it->second.find(attrType);
	if (it2 == it->second.end())
	{
		return 0;
	}

	return it2->second;
}

// --- Switch Modus pending-decision cache -----------------------------------
void CPythonSwitchbot::SetPendingDecision(const TPacketGCSwitchbotPendingDecision& dec)
{
	// TraceError("SWITCHMODUS BRIDGE SetPendingDecision slot=%d hasPending=%d itemID=%u revision=%u", dec.slot, dec.hasPending, (unsigned)dec.itemID, (unsigned)dec.revision);
	if (dec.slot >= SWITCHBOT_SLOT_COUNT)
	{
		// TraceError("SWITCHMODUS BRIDGE SetPendingDecision REJECT slot=%d >= SLOT_COUNT=%d", dec.slot, SWITCHBOT_SLOT_COUNT);
		return;
	}

	if (!dec.hasPending)
	{
		m_map_PendingDecision.erase(dec.slot);
		return;
	}

	TSwitchbotPendingDecisionCache cache;
	memset(&cache, 0, sizeof(cache));
	cache.valid = true;
	cache.itemID = dec.itemID;
	cache.revision = dec.revision;
	for (int i = 0; i < MAX_NORM_ATTR_NUM; ++i)
	{
		cache.oldType[i] = dec.oldAttr[i].bType;
		cache.oldValue[i] = dec.oldAttr[i].sValue;
		cache.newType[i] = dec.newAttr[i].bType;
		cache.newValue[i] = dec.newAttr[i].sValue;
	}

	m_map_PendingDecision[dec.slot] = cache;
}

void CPythonSwitchbot::ClearPendingDecision(BYTE slot)
{
	m_map_PendingDecision.erase(slot);
}

bool CPythonSwitchbot::HasPendingDecision(BYTE slot)
{
	const auto& it = m_map_PendingDecision.find(slot);
	return it != m_map_PendingDecision.end() && it->second.valid;
}

const CPythonSwitchbot::TSwitchbotPendingDecisionCache* CPythonSwitchbot::GetPendingDecision(BYTE slot)
{
	const auto& it = m_map_PendingDecision.find(slot);
	if (it == m_map_PendingDecision.end() || !it->second.valid)
	{
		return nullptr;
	}

	return &it->second;
}

PyObject* switchbotIsActive(PyObject* poSelf, PyObject* poArgs)
{
	BYTE bSlot;
	if (!PyTuple_GetByte(poArgs, 0, &bSlot))
	{
		return Py_BuildException();
	}

	return Py_BuildValue("i", CPythonSwitchbot::Instance().IsActive(bSlot));
}

PyObject* switchbotIsFinished(PyObject* poSelf, PyObject* poArgs)
{
	BYTE bSlot;
	if (!PyTuple_GetByte(poArgs, 0, &bSlot))
	{
		return Py_BuildException();
	}

	return Py_BuildValue("i", CPythonSwitchbot::Instance().IsFinished(bSlot));
}

PyObject* switchbotGetAttribute(PyObject* poSelf, PyObject* poArgs)
{
	BYTE bSlot;
	if (!PyTuple_GetByte(poArgs, 0, &bSlot))
	{
		return Py_BuildException();
	}

	BYTE bAlternative;
	if (!PyTuple_GetByte(poArgs, 1, &bAlternative))
	{
		return Py_BuildException();
	}

	BYTE bAttrIndex;
	if (!PyTuple_GetByte(poArgs, 2, &bAttrIndex))
	{
		return Py_BuildException();
	}

	TPlayerItemAttribute attr = CPythonSwitchbot::Instance().GetAttribute(bSlot, bAlternative, bAttrIndex);
	return Py_BuildValue("ii", attr.bType, attr.sValue);
}

PyObject* switchbotSetAttribute(PyObject* poSelf, PyObject* poArgs)
{
	BYTE bSlot;
	if (!PyTuple_GetByte(poArgs, 0, &bSlot))
	{
		return Py_BuildException();
	}

	BYTE bAlternative;
	if (!PyTuple_GetByte(poArgs, 1, &bAlternative))
	{
		return Py_BuildException();
	}

	BYTE bAttrIndex;
	if (!PyTuple_GetByte(poArgs, 2, &bAttrIndex))
	{
		return Py_BuildException();
	}

	BYTE bType;
	if (!PyTuple_GetByte(poArgs, 3, &bType))
	{
		return Py_BuildException();
	}

	int iValue;
	if (!PyTuple_GetInteger(poArgs, 4, &iValue))
	{
		return Py_BuildException();
	}

	CPythonSwitchbot::Instance().SetAttribute(bSlot, bAlternative, bAttrIndex, bType, iValue);
	CPythonNetworkStream::Instance().SendSwitchbotSetAttrPacket(bSlot, bAlternative, bAttrIndex, bType, static_cast<short>(iValue));
	return Py_BuildNone();
}

PyObject* switchbotGetChangerMask(PyObject* poSelf, PyObject* poArgs)
{
	BYTE bSlot;
	if (!PyTuple_GetByte(poArgs, 0, &bSlot))
	{
		return Py_BuildException();
	}

	return Py_BuildValue("i", CPythonSwitchbot::Instance().GetChangerMask(bSlot));
}

PyObject* switchbotSetChangerMask(PyObject* poSelf, PyObject* poArgs)
{
	BYTE bSlot;
	if (!PyTuple_GetByte(poArgs, 0, &bSlot))
	{
		return Py_BuildException();
	}

	int iMask;
	if (!PyTuple_GetInteger(poArgs, 1, &iMask))
	{
		return Py_BuildException();
	}

	if (bSlot >= SWITCHBOT_SLOT_COUNT)
	{
		return Py_BuildNone();
	}

	const BYTE bMask = static_cast<BYTE>(iMask);
	CPythonSwitchbot::Instance().SetChangerMask(bSlot, bMask);
	CPythonNetworkStream::Instance().SendSwitchbotSetChangerMaskPacket(bSlot, bMask);
	return Py_BuildNone();
}

PyObject* switchbotClearSlot(PyObject* poSelf, PyObject* poArgs)
{
	BYTE bSlot;
	if (!PyTuple_GetByte(poArgs, 0, &bSlot))
	{
		return Py_BuildException();
	}

	CPythonSwitchbot::Instance().ClearSlot(bSlot);
	return Py_BuildNone();
}

PyObject* switchbotGetAttributesForSet(PyObject* poSelf, PyObject* poArgs)
{
	BYTE bSlot;
	if (!PyTuple_GetByte(poArgs, 0, &bSlot))
	{
		return Py_BuildException();
	}

	PyObject* list = PyList_New(0);

	int iAttributeSet = CPythonSwitchbot::Instance().GetAttibuteSet(bSlot);
	if (iAttributeSet == -1)
	{
		return list;
	}

	std::vector<TPlayerItemAttribute> vec_attributes;
	CPythonSwitchbot::Instance().GetAttributesBySet(iAttributeSet, vec_attributes);

	struct
	{
		bool operator()(TPlayerItemAttribute a, TPlayerItemAttribute b) const
		{
			return a.bType < b.bType;
		}
	} SortAttributes;

	std::sort(vec_attributes.begin(), vec_attributes.end(), SortAttributes);

	for (TPlayerItemAttribute attr : vec_attributes)
	{
		PyList_Append(list, Py_BuildValue("(ii)", attr.bType, attr.sValue));
	}

	return list;
}

PyObject* switchbotGetAttributeMaxValue(PyObject* poSelf, PyObject* poArgs)
{
	BYTE bSlot;
	if (!PyTuple_GetByte(poArgs, 0, &bSlot))
	{
		return Py_BuildException();
	}

	BYTE bAttrType;
	if (!PyTuple_GetByte(poArgs, 1, &bAttrType))
	{
		return Py_BuildException();
	}

	int iAttributeSet = CPythonSwitchbot::Instance().GetAttibuteSet(bSlot);
	if (iAttributeSet == -1)
	{
		return Py_BuildValue("i", 0);
	}
	
	long maxValue = CPythonSwitchbot::Instance().GetAttributeMaxValue(iAttributeSet, bAttrType);
	return Py_BuildValue("i", maxValue);
}

PyObject* switchbotStart(PyObject* poSelf, PyObject* poArgs)
{
	BYTE bSlot;
	if (!PyTuple_GetByte(poArgs, 0, &bSlot))
	{
		return Py_BuildException();
	}

	if (bSlot > SWITCHBOT_SLOT_COUNT)
	{
		return Py_BuildNone();
	}

	std::vector<CPythonSwitchbot::TSwitchbotAttributeAlternativeTable> vec_alternatives;
	CPythonSwitchbot::Instance().GetAlternatives(bSlot, vec_alternatives);

	CPythonNetworkStream::Instance().SendSwitchbotStartPacket(bSlot, vec_alternatives);
	return Py_BuildNone();
}

PyObject* switchbotStop(PyObject* poSelf, PyObject* poArgs)
{
	BYTE bSlot;
	if (!PyTuple_GetByte(poArgs, 0, &bSlot))
	{
		return Py_BuildException();
	}

	if (bSlot > SWITCHBOT_SLOT_COUNT)
	{
		return Py_BuildNone();
	}

	CPythonNetworkStream::Instance().SendSwitchbotStopPacket(bSlot);
	return Py_BuildNone();
}

PyObject* switchbotInstant(PyObject* poSelf, PyObject* poArgs)
{
	BYTE bSlot;
	if (!PyTuple_GetByte(poArgs, 0, &bSlot))
	{
		return Py_BuildException();
	}

	int iMaxChanges = 1000;
	if (PyTuple_Size(poArgs) >= 2)
	{
		if (!PyTuple_GetInteger(poArgs, 1, &iMaxChanges))
		{
			return Py_BuildException();
		}
	}

	WORD wMaxChanges = 1000;
	if (iMaxChanges < 1)
	{
		wMaxChanges = 1;
	}
	else if (iMaxChanges > 1000)
	{
		wMaxChanges = 1000;
	}
	else
	{
		wMaxChanges = static_cast<WORD>(iMaxChanges);
	}

	if (bSlot > SWITCHBOT_SLOT_COUNT)
	{
		return Py_BuildNone();
	}

	CPythonNetworkStream::Instance().SendSwitchbotInstantPacket(bSlot, wMaxChanges);
	return Py_BuildNone();
}

PyObject* switchbotSetProtector(PyObject* poSelf, PyObject* poArgs)
{
	BYTE bSlot;
	if (!PyTuple_GetByte(poArgs, 0, &bSlot))
	{
		return Py_BuildException();
	}

	int iEnabled;
	if (!PyTuple_GetInteger(poArgs, 1, &iEnabled))
	{
		return Py_BuildException();
	}

	if (bSlot > SWITCHBOT_SLOT_COUNT)
	{
		return Py_BuildNone();
	}

	CPythonNetworkStream::Instance().SendSwitchbotSetProtectorPacket(bSlot, iEnabled ? 1 : 0);
	return Py_BuildNone();
}

PyObject* switchbotRestoreInitial(PyObject* poSelf, PyObject* poArgs)
{
	BYTE bSlot;
	if (!PyTuple_GetByte(poArgs, 0, &bSlot))
	{
		return Py_BuildException();
	}

	if (bSlot > SWITCHBOT_SLOT_COUNT)
	{
		return Py_BuildNone();
	}

	CPythonNetworkStream::Instance().SendSwitchbotRestoreInitialPacket(bSlot);
	return Py_BuildNone();
}

PyObject* switchbotHasPendingDecision(PyObject* poSelf, PyObject* poArgs)
{
	BYTE bSlot;
	if (!PyTuple_GetByte(poArgs, 0, &bSlot))
	{
		return Py_BuildException();
	}

	return Py_BuildValue("i", CPythonSwitchbot::Instance().HasPendingDecision(bSlot) ? 1 : 0);
}

PyObject* switchbotGetPendingDecision(PyObject* poSelf, PyObject* poArgs)
{
	BYTE bSlot;
	if (!PyTuple_GetByte(poArgs, 0, &bSlot))
	{
		return Py_BuildException();
	}

	const CPythonSwitchbot::TSwitchbotPendingDecisionCache* pCache = CPythonSwitchbot::Instance().GetPendingDecision(bSlot);
	if (!pCache)
	{
		// TraceError("SWITCHMODUS BRIDGE GetPendingDecision slot=%d -> None (no cache) -> python early return", bSlot);
		return Py_BuildNone();
	}
	// TraceError("SWITCHMODUS BRIDGE GetPendingDecision slot=%d -> itemID=%u revision=%u (returning tuple)", bSlot, (unsigned)pCache->itemID, (unsigned)pCache->revision);

	PyObject* poOld = PyList_New(0);
	PyObject* poNew = PyList_New(0);
	for (int i = 0; i < MAX_NORM_ATTR_NUM; ++i)
	{
		PyList_Append(poOld, Py_BuildValue("(ii)", pCache->oldType[i], pCache->oldValue[i]));
		PyList_Append(poNew, Py_BuildValue("(ii)", pCache->newType[i], pCache->newValue[i]));
	}

	// (itemID, revision, [ (type, value) ... old ], [ (type, value) ... new ])
	PyObject* poResult = Py_BuildValue("(iiOO)", pCache->itemID, pCache->revision, poOld, poNew);
	Py_DECREF(poOld);
	Py_DECREF(poNew);
	return poResult;
}

PyObject* switchbotCommitDecision(PyObject* poSelf, PyObject* poArgs)
{
	BYTE bSlot;
	if (!PyTuple_GetByte(poArgs, 0, &bSlot))
	{
		return Py_BuildException();
	}

	int iItemID;
	if (!PyTuple_GetInteger(poArgs, 1, &iItemID))
	{
		return Py_BuildException();
	}

	int iChoice;
	if (!PyTuple_GetInteger(poArgs, 2, &iChoice))
	{
		return Py_BuildException();
	}

	int iRevision;
	if (!PyTuple_GetInteger(poArgs, 3, &iRevision))
	{
		return Py_BuildException();
	}

	if (bSlot >= SWITCHBOT_SLOT_COUNT)
	{
		return Py_BuildNone();
	}

	CPythonNetworkStream::Instance().SendSwitchbotCommitDecisionPacket(bSlot,
		static_cast<DWORD>(iItemID), static_cast<BYTE>(iChoice ? 1 : 0), static_cast<DWORD>(iRevision));
	// Optimistically clear the local cache; the server confirms with a hasPending=0 packet.
	CPythonSwitchbot::Instance().ClearPendingDecision(bSlot);
	return Py_BuildNone();
}

void initSwitchbot()
{
	static PyMethodDef s_methods[] =
	{
		{ "IsActive",				switchbotIsActive,				METH_VARARGS },
		{ "IsFinished",				switchbotIsFinished,			METH_VARARGS },	
		{ "GetAttribute",			switchbotGetAttribute,			METH_VARARGS },
		{ "SetAttribute",			switchbotSetAttribute,			METH_VARARGS },
		{ "GetChangerMask", 		switchbotGetChangerMask, 		METH_VARARGS },
		{ "SetChangerMask", 		switchbotSetChangerMask, 		METH_VARARGS },
		{ "GetAttributesForSet",	switchbotGetAttributesForSet,	METH_VARARGS },
		{ "GetAttributeMaxValue",	switchbotGetAttributeMaxValue,	METH_VARARGS },
		{ "ClearSlot",				switchbotClearSlot,				METH_VARARGS },
		{ "Start",					switchbotStart,					METH_VARARGS },
		{ "Stop",					switchbotStop,					METH_VARARGS },
		{ "Instant",				switchbotInstant,				METH_VARARGS },
		{ "SetProtector", 			switchbotSetProtector,			METH_VARARGS },
		{ "RestoreInitial", 		switchbotRestoreInitial,		METH_VARARGS },
		{ "HasPendingDecision",		switchbotHasPendingDecision,	METH_VARARGS },
		{ "GetPendingDecision",		switchbotGetPendingDecision,	METH_VARARGS },
		{ "CommitDecision",			switchbotCommitDecision,		METH_VARARGS },

		{ NULL, NULL, NULL },
	};

	PyObject * poModule = Py_InitModule("switchbot", s_methods);
	PyModule_AddIntConstant(poModule, "SLOT_COUNT", SWITCHBOT_SLOT_COUNT);
	PyModule_AddIntConstant(poModule, "ALTERNATIVE_COUNT", SWITCHBOT_ALTERNATIVE_COUNT);
}

#endif

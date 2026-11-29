/**
 * @file PythonHorseMgrModule.cpp
 * @brief Horse Rework System - Python Module
 * @author SPINU DEV
 * @date 2026
 */

#include "StdAfx.h"

#ifdef ENABLE_HORSE_REWORK

#include "PythonHorseMgr.h"
#include "PythonNetworkStream.h"
#include "Packet.h"

PyObject* horsemgrGetInfoLevel(PyObject* poSelf, PyObject* poArgs)
{
	return Py_BuildValue("i", CPythonHorseMgr::Instance().GetHorseLevel());
}

PyObject* horsemgrGetInfoRequiredYang(PyObject* poSelf, PyObject* poArgs)
{
	return Py_BuildValue("I", CPythonHorseMgr::Instance().GetRequiredYang());
}

PyObject* horsemgrGetInfoCooldown(PyObject* poSelf, PyObject* poArgs)
{
	DWORD dwCooldownEnd = CPythonHorseMgr::Instance().GetCooldownEnd();
	DWORD dwCooldownDuration = CPythonHorseMgr::Instance().GetCooldownDuration();
	return Py_BuildValue("(II)", dwCooldownDuration, dwCooldownEnd);
}

PyObject* horsemgrGetInfoRequiredItems(PyObject* poSelf, PyObject* poArgs)
{
	const std::vector<CPythonHorseMgr::SRequiredItem>& items = CPythonHorseMgr::Instance().GetRequiredItems();
	
	PyObject* poList = PyList_New(items.size());
	for (size_t i = 0; i < items.size(); ++i)
	{
		PyObject* poTuple = Py_BuildValue("(II)", items[i].dwVnum, items[i].dwCount);
		PyList_SetItem(poList, i, poTuple);
	}
	
	return poList;
}

PyObject* horsemgrSendPacket(PyObject* poSelf, PyObject* poArgs)
{
	int iAction;
	if (!PyTuple_GetInteger(poArgs, 0, &iAction))
		return Py_BuildException();

	TPacketCGHorseManager packet;
	packet.bHeader = HEADER_CG_HORSE_MANAGER;
	packet.bAction = static_cast<BYTE>(iAction);
	
	CPythonNetworkStream::Instance().Send(sizeof(packet), &packet);

	return Py_BuildNone();
}

PyObject* horsemgrSendPacketItem(PyObject* poSelf, PyObject* poArgs)
{
	TPacketCGHorseManager packet;
	packet.bHeader = HEADER_CG_HORSE_MANAGER;
	packet.bAction = HORSE_MANAGER_UPGRADE;
	
	CPythonNetworkStream::Instance().Send(sizeof(packet), &packet);

	return Py_BuildNone();
}

PyObject* horsemgrSendResetCooldown(PyObject* poSelf, PyObject* poArgs)
{
	TPacketCGHorseManager packet;
	packet.bHeader = HEADER_CG_HORSE_MANAGER;
	packet.bAction = HORSE_MANAGER_RESET_COOLDOWN;
	
	CPythonNetworkStream::Instance().Send(sizeof(packet), &packet);

	return Py_BuildNone();
}

void inithorsemgr()
{
	static PyMethodDef s_methods[] =
	{
		{ "GetInfoLevel",			horsemgrGetInfoLevel,			METH_VARARGS },
		{ "GetInfoRequiredYang",	horsemgrGetInfoRequiredYang,	METH_VARARGS },
		{ "GetInfoCooldown",		horsemgrGetInfoCooldown,		METH_VARARGS },
		{ "GetInfoRequiredItems",	horsemgrGetInfoRequiredItems,	METH_VARARGS },
		{ "SendPacket",				horsemgrSendPacket,				METH_VARARGS },
		{ "SendPacketItem",			horsemgrSendPacketItem,			METH_VARARGS },
		{ "SendResetCooldown",		horsemgrSendResetCooldown,		METH_VARARGS },
		{ NULL, NULL, NULL },
	};

	PyObject* poModule = Py_InitModule("horsemgr", s_methods);

	// Export constants
	PyModule_AddIntConstant(poModule, "HORSE_MANAGER_OPEN", HORSE_MANAGER_OPEN);
	PyModule_AddIntConstant(poModule, "HORSE_MANAGER_UPGRADE", HORSE_MANAGER_UPGRADE);
	PyModule_AddIntConstant(poModule, "HORSE_MANAGER_RESET_COOLDOWN", HORSE_MANAGER_RESET_COOLDOWN);
}

#endif // ENABLE_HORSE_REWORK

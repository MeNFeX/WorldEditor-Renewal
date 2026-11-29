#include "StdAfx.h"

#ifdef ENABLE_INVENTORY_VIEWER

#include "PythonNetworkStream.h"
#include "Packet.h"

static PyObject* BuildInventoryViewerItemDict(const TInventoryViewerItemData& item)
{
	PyObject* poSockets = PyTuple_New(ITEM_SOCKET_SLOT_MAX_NUM);
	for (int i = 0; i < ITEM_SOCKET_SLOT_MAX_NUM; ++i)
		PyTuple_SetItem(poSockets, i, PyLong_FromLong(item.alSockets[i]));

	PyObject* poAttr = PyTuple_New(ITEM_ATTRIBUTE_SLOT_MAX_NUM);
	for (int i = 0; i < ITEM_ATTRIBUTE_SLOT_MAX_NUM; ++i)
	{
		PyObject* poAttrEntry = PyTuple_New(2);
		PyTuple_SetItem(poAttrEntry, 0, PyLong_FromLong(item.aAttr[i].bType));
		PyTuple_SetItem(poAttrEntry, 1, PyLong_FromLong(item.aAttr[i].sValue));
		PyTuple_SetItem(poAttr, i, poAttrEntry);
	}

	PyObject* poDict = PyDict_New();
	PyDict_SetItemString(poDict, "vnum", PyLong_FromLong(item.vnum));
	PyDict_SetItemString(poDict, "count", PyLong_FromLong(item.count));
	PyDict_SetItemString(poDict, "alSockets", poSockets);
	PyDict_SetItemString(poDict, "aAttr", poAttr);

	Py_DECREF(poSockets);
	Py_DECREF(poAttr);
	return poDict;
}

bool CPythonNetworkStream::SendRequestInventory(DWORD dwVID)
{
	TPacketCGInventoryViewer pack;
	pack.header = HEADER_CG_INVENTORY_VIEWER;
	pack.subheader = IV_SUBHEADER_CG_REQUEST;
	pack.vid = dwVID;

	if (!Send(sizeof(pack), &pack))
		return false;

	return SendSequence();
}

bool CPythonNetworkStream::RecvInventoryViewerPacket()
{
	TPacketGCInventoryViewer pack;
	memset(&pack, 0, sizeof(pack));

	if (!Recv(sizeof(pack), &pack))
		return false;

	if (pack.header != HEADER_GC_INVENTORY_VIEWER)
	{
		TraceError("RecvInventoryViewerPacket: unexpected header %u", pack.header);
		return true;
	}

	switch (pack.subheader)
	{
		case IV_SUBHEADER_GC_OPEN:
			PyCallClassMemberFunc(
				m_apoPhaseWnd[PHASE_WINDOW_GAME],
				"BINARY_OpenInventoryViewer",
				Py_BuildValue("(iL)", pack.vid, pack.gold));
			break;

		case IV_SUBHEADER_GC_ITEM:
		{
			PyObject* poItemDict = BuildInventoryViewerItemDict(pack.item);
			PyCallClassMemberFunc(
				m_apoPhaseWnd[PHASE_WINDOW_GAME],
				"BINARY_InventoryViewerAddItem",
				Py_BuildValue("(iiO)", pack.item.window_type, pack.item.cell, poItemDict));
			Py_DECREF(poItemDict);
			break;
		}

		case IV_SUBHEADER_GC_END:
			PyCallClassMemberFunc(
				m_apoPhaseWnd[PHASE_WINDOW_GAME],
				"BINARY_RefreshInventoryViewer",
				Py_BuildValue("()"));
			break;

		default:
			TraceError("RecvInventoryViewerPacket: unknown subheader %d", pack.subheader);
			break;
	}

	return true;
}

#endif

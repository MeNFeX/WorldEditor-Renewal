#include "StdAfx.h"

#ifdef ENABLE_PATH_FINDING

#include "PythonPathFinding.h"
#include "PythonChat.h"
#include "Packet.h"

PyObject* pathFindingFindAndGo(PyObject* poSelf, PyObject* poArgs)
{
	int iX;
	if (!PyTuple_GetInteger(poArgs, 0, &iX))
		return Py_BadArgument();

	int iY;
	if (!PyTuple_GetInteger(poArgs, 1, &iY))
		return Py_BadArgument();

#ifdef ENABLE_PATH_FINDING_DEBUG
	TraceError("[PathFind] Python FindAndGo(%d, %d)", iX, iY);
	CPythonChat::Instance().AppendChat(CHAT_TYPE_INFO, "[PathFind] Python -> FindAndGo called");
#endif

	bool bOk = CPythonPathFinding::Instance().FindAndGo(iX, iY);
#ifdef ENABLE_PATH_FINDING_DEBUG
	TraceError("[PathFind] Python FindAndGo result=%d", bOk ? 1 : 0);
#endif
	return Py_BuildValue("i", bOk ? 1 : 0);
}

PyObject* pathFindingCancel(PyObject* poSelf, PyObject* poArgs)
{
#ifdef ENABLE_PATH_FINDING_DEBUG
	TraceError("[PathFind] Python Cancel()");
#endif
	CPythonPathFinding::Instance().Cancel();
	return Py_BuildNone();
}

PyObject* pathFindingIsActive(PyObject* poSelf, PyObject* poArgs)
{
	return Py_BuildValue("i", CPythonPathFinding::Instance().IsActive() ? 1 : 0);
}

PyObject* pathFindingPreview(PyObject* poSelf, PyObject* poArgs)
{
	int iX;
	if (!PyTuple_GetInteger(poArgs, 0, &iX))
		return Py_BadArgument();

	int iY;
	if (!PyTuple_GetInteger(poArgs, 1, &iY))
		return Py_BadArgument();

	bool bOk = CPythonPathFinding::Instance().PreviewTo(iX, iY);
	return Py_BuildValue("i", bOk ? 1 : 0);
}

PyObject* pathFindingClearPreview(PyObject* poSelf, PyObject* poArgs)
{
	CPythonPathFinding::Instance().ClearPreview();
	return Py_BuildNone();
}

void initPathFinding()
{
	static PyMethodDef s_methods[] =
	{
		{ "FindAndGo",		pathFindingFindAndGo,		METH_VARARGS },
		{ "Cancel",			pathFindingCancel,			METH_VARARGS },
		{ "IsActive",		pathFindingIsActive,		METH_VARARGS },
		{ "Preview",		pathFindingPreview,			METH_VARARGS },
		{ "ClearPreview",	pathFindingClearPreview,	METH_VARARGS },
		{ NULL, NULL, NULL },
	};

	PyObject* poModule = Py_InitModule("pathFinding", s_methods);
	PyModule_AddIntConstant(poModule, "ENABLE_PATH_FINDING", 1);
#ifdef ENABLE_PATH_FINDING_DEBUG
	TraceError("[PathFind] module pathFinding initialized");
#endif
}

#else

void initPathFinding()
{
}

#endif // ENABLE_PATH_FINDING

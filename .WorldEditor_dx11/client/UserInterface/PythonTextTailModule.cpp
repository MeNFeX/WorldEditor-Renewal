#include "StdAfx.h"
#include "PythonTextTail.h"
#include "PythonCharacterManager.h"
#include "../UserInterface/Locale_inc.h"

PyObject * textTailClear(PyObject * poSelf, PyObject * poArgs)
{
	CPythonTextTail::Instance().Clear();
	return Py_BuildNone();
}

PyObject * textTailUpdateAllTextTail(PyObject * poSelf, PyObject * poArgs)
{
	CPythonTextTail::Instance().UpdateAllTextTail();
	return Py_BuildNone();
}

PyObject * textTailUpdateShowingTextTail(PyObject * poSelf, PyObject * poArgs)
{
	CPythonTextTail::Instance().UpdateShowingTextTail();
	return Py_BuildNone();
}

PyObject * textTailRender(PyObject * poSelf, PyObject * poArgs)
{
	CPythonTextTail::Instance().Render();
	return Py_BuildNone();
}

PyObject * textTailRegisterCharacterTextTail(PyObject * poSelf, PyObject * poArgs)
{
	int iGuildID;
	if (!PyTuple_GetInteger(poArgs, 0, &iGuildID))
		return Py_BuildException();
#ifdef ENABLE_SHOW_LIDER_AND_GENERAL_GUILD
	int iNewIsGuildName;
	if (!PyTuple_GetInteger(poArgs, 1, &iNewIsGuildName))
		return Py_BuildException();
	int iVirtualID;
	if (!PyTuple_GetInteger(poArgs, 2, &iVirtualID))
		return Py_BuildException();
#else
	int iVirtualID;
	if (!PyTuple_GetInteger(poArgs, 1, &iVirtualID))
		return Py_BuildException();
#endif

#ifdef ENABLE_SHOW_LIDER_AND_GENERAL_GUILD
	CPythonTextTail::Instance().RegisterCharacterTextTail(iGuildID, iNewIsGuildName, iVirtualID, Color(1.0f, 1.0f, 1.0f, 1.0f));
#else
	CPythonTextTail::Instance().RegisterCharacterTextTail(iGuildID, iVirtualID, Color(1.0f, 1.0f, 1.0f, 1.0f));
#endif

	return Py_BuildNone();
}

PyObject * textTailGetPosition(PyObject * poSelf, PyObject * poArgs)
{
	int VirtualID;
	if (!PyTuple_GetInteger(poArgs, 0, &VirtualID))
		return Py_BuildException();

	float x=0.0f;
	float y=0.0f;
	float z=0.0f;
	bool isData=CPythonTextTail::Instance().GetTextTailPosition(VirtualID, &x, &y, &z);
	if (!isData)
	{
		CPythonCharacterManager& rkChrMgr=CPythonCharacterManager::Instance();
		CInstanceBase* pkInstMain=rkChrMgr.GetMainInstancePtr();
		if (pkInstMain)
		{
			const Vector3 & c_rv3Position = pkInstMain->GetGraphicThingInstanceRef().GetPosition();
			CPythonGraphic::Instance().ProjectPosition(c_rv3Position.x, c_rv3Position.y, c_rv3Position.z, &x, &y);
		}
	}

	return Py_BuildValue("fff", x, y, z);
}

PyObject * textTailIsChat(PyObject * poSelf, PyObject * poArgs)
{
	int VirtualID;
	if (!PyTuple_GetInteger(poArgs, 0, &VirtualID))
		return Py_BuildException();

	return Py_BuildValue("i", CPythonTextTail::Instance().IsChatTextTail(VirtualID));
}

PyObject * textTailRegisterChatTail(PyObject * poSelf, PyObject * poArgs)
{
	int VirtualID;
	if (!PyTuple_GetInteger(poArgs, 0, &VirtualID))
		return Py_BuildException();

	char * szText;
	if (!PyTuple_GetString(poArgs, 1, &szText))
		return Py_BuildException();

	CPythonTextTail::Instance().RegisterChatTail(VirtualID, szText);

	return Py_BuildNone();
}

PyObject * textTailRegisterInfoTail(PyObject * poSelf, PyObject * poArgs)
{
	int VirtualID;
	if (!PyTuple_GetInteger(poArgs, 0, &VirtualID))
		return Py_BuildException();

	char * szText;
	if (!PyTuple_GetString(poArgs, 1, &szText))
		return Py_BuildException();

	CPythonTextTail::Instance().RegisterInfoTail(VirtualID, szText);

	return Py_BuildNone();
}

PyObject * textTailSetShadowBanMark(PyObject * poSelf, PyObject * poArgs)
{
	int iVirtualID;
	if (!PyTuple_GetInteger(poArgs, 0, &iVirtualID))
		return Py_BuildException();

	int iFlag;
	if (!PyTuple_GetInteger(poArgs, 1, &iFlag))
		return Py_BuildException();

	CPythonTextTail::Instance().SetShadowBanMark(iVirtualID, iFlag != 0);
	return Py_BuildNone();
}

PyObject * textTailAttachTitle(PyObject * poSelf, PyObject * poArgs)
{
	int iVirtualID;
	if (!PyTuple_GetInteger(poArgs, 0, &iVirtualID))
		return Py_BuildException();
	char * szName;
	if (!PyTuple_GetString(poArgs, 1, &szName))
		return Py_BuildException();
	float fr;
	if (!PyTuple_GetFloat(poArgs, 2, &fr))
		return Py_BuildException();
	float fg;
	if (!PyTuple_GetFloat(poArgs, 3, &fg))
		return Py_BuildException();
	float fb;
	if (!PyTuple_GetFloat(poArgs, 4, &fb))
		return Py_BuildException();

	CPythonTextTail::Instance().AttachTitle(iVirtualID, szName, Color(fr, fg, fb, 1.0f));

	return Py_BuildNone();
}

PyObject * textTailShowCharacterTextTail(PyObject * poSelf, PyObject * poArgs)
{
	int VirtualID;
	if (!PyTuple_GetInteger(poArgs, 0, &VirtualID))
		return Py_BuildException();

	CPythonTextTail::Instance().ShowCharacterTextTail(VirtualID);
	return Py_BuildNone();
}

PyObject * textTailShowItemTextTail(PyObject * poSelf, PyObject * poArgs)
{
	int VirtualID;
	if (!PyTuple_GetInteger(poArgs, 0, &VirtualID))
		return Py_BuildException();

	CPythonTextTail::Instance().ShowItemTextTail(VirtualID);
	return Py_BuildNone();
}

PyObject * textTailArrangeTextTail(PyObject * poSelf, PyObject * poArgs)
{
	CPythonTextTail::Instance().ArrangeTextTail();
	return Py_BuildNone();
}

PyObject * textTailHideAllTextTail(PyObject * poSelf, PyObject * poArgs)
{
	CPythonTextTail::Instance().HideAllTextTail();
	return Py_BuildNone();
}

PyObject * textTailShowAllTextTail(PyObject * poSelf, PyObject * poArgs)
{
	CPythonTextTail::Instance().ShowAllTextTail();
	return Py_BuildNone();
}

PyObject * textTailSetNamesVisible(PyObject * poSelf, PyObject * poArgs)
{
	int iVisible;
	if (!PyTuple_GetInteger(poArgs, 0, &iVisible))
		return Py_BuildException();
	CPythonTextTail::Instance().SetNamesVisible(iVisible != 0);
	return Py_BuildNone();
}

PyObject * textTailIsNamesVisible(PyObject * poSelf, PyObject * poArgs)
{
	return Py_BuildValue("i", CPythonTextTail::Instance().IsNamesVisible() ? 1 : 0);
}

PyObject * textTailPick(PyObject * poSelf, PyObject * poArgs)
{
	int ix;
	if (!PyTuple_GetInteger(poArgs, 0, &ix))
		return Py_BuildException();
	int iy;
	if (!PyTuple_GetInteger(poArgs, 1, &iy))
		return Py_BuildException();

	int iValue = CPythonTextTail::Instance().Pick(ix, iy);
	return Py_BuildValue("i", iValue);
}

PyObject * textTailSelectItemName(PyObject * poSelf, PyObject * poArgs)
{
	int iVirtualID;
	if (!PyTuple_GetInteger(poArgs, 0, &iVirtualID))
		return Py_BuildException();

	CPythonTextTail::Instance().SelectItemName(iVirtualID);
	return Py_BuildNone();
}

PyObject * textTailEnablePKTitle(PyObject * poSelf, PyObject * poArgs)
{
	int iFlag;
	if (!PyTuple_GetInteger(poArgs, 0, &iFlag))
		return Py_BuildException();

	CPythonTextTail::Instance().EnablePKTitle(iFlag);
	return Py_BuildNone();
}

#ifdef ENABLE_AFK_SYSTEM
PyObject * textTailSetAfkTag(PyObject * poSelf, PyObject * poArgs)
{
	char * szText;
	if (!PyTuple_GetString(poArgs, 0, &szText))
		return Py_BuildException();

	CPythonTextTail::Instance().SetAfkTag(szText);
	return Py_BuildNone();
}
#endif

#ifdef __GUILD_NAMECOLOR_SYSTEM__
PyObject* textTailUpdateGuildNameColor(PyObject* poSelf, PyObject* poArgs)
{
	int iGuildID;
	if (!PyTuple_GetInteger(poArgs, 0, &iGuildID))
		return Py_BuildException();
	
	CPythonTextTail::Instance().UpdateGuildNameColor(iGuildID);
	return Py_BuildNone();
}
#endif

#ifdef __ARENA_LEAGUE__
PyObject* textTailSetArenaLeagueDivision(PyObject* poSelf, PyObject* poArgs)
{
	int iVirtualID;
	if (!PyTuple_GetInteger(poArgs, 0, &iVirtualID))
		return Py_BuildException();

	int bShow;
	if (!PyTuple_GetInteger(poArgs, 1, &bShow))
		return Py_BuildException();

	int iDivision;
	if (!PyTuple_GetInteger(poArgs, 2, &iDivision))
		return Py_BuildException();

	if (bShow)
		CPythonTextTail::Instance().AttachArenaLeagueDivision(iVirtualID, iDivision);
	else
		CPythonTextTail::Instance().DetachArenaLeagueDivision(iVirtualID);

	return Py_BuildNone();
}
#endif

void initTextTail()
{
	static PyMethodDef s_methods[] =
	{
		{ "Clear",						textTailClear,						METH_VARARGS },

		{ "UpdateAllTextTail",			textTailUpdateAllTextTail,			METH_VARARGS },
		{ "UpdateShowingTextTail",		textTailUpdateShowingTextTail,		METH_VARARGS },
		{ "Render",						textTailRender,						METH_VARARGS },

		{ "ShowCharacterTextTail",		textTailShowCharacterTextTail,		METH_VARARGS },
		{ "ShowItemTextTail",			textTailShowItemTextTail,			METH_VARARGS },

		{ "GetPosition",				textTailGetPosition,				METH_VARARGS },
		{ "IsChat",						textTailIsChat,						METH_VARARGS },

		{ "ArrangeTextTail",			textTailArrangeTextTail,			METH_VARARGS },
		{ "HideAllTextTail",			textTailHideAllTextTail,			METH_VARARGS },
		{ "ShowAllTextTail",			textTailShowAllTextTail,			METH_VARARGS },
		{ "SetNamesVisible",			textTailSetNamesVisible,			METH_VARARGS },
		{ "IsNamesVisible",				textTailIsNamesVisible,				METH_VARARGS },

		{ "Pick",						textTailPick,						METH_VARARGS },
		{ "SelectItemName",				textTailSelectItemName,				METH_VARARGS },

		{ "EnablePKTitle",				textTailEnablePKTitle,				METH_VARARGS },
#ifdef ENABLE_AFK_SYSTEM
		{ "SetAfkTag",					textTailSetAfkTag,					METH_VARARGS },
#endif

#ifdef __GUILD_NAMECOLOR_SYSTEM__
		{ "UpdateGuildNameColor",		textTailUpdateGuildNameColor,		METH_VARARGS },
#endif

#ifdef __ARENA_LEAGUE__
		{ "SetArenaLeagueDivision",		textTailSetArenaLeagueDivision,		METH_VARARGS },
#endif

		// For Test
		{ "RegisterCharacterTextTail",	textTailRegisterCharacterTextTail,	METH_VARARGS },
		{ "RegisterChatTail",			textTailRegisterChatTail,			METH_VARARGS },
		{ "RegisterInfoTail",			textTailRegisterInfoTail,			METH_VARARGS },
		{ "AttachTitle",				textTailAttachTitle,				METH_VARARGS },
		{ "SetShadowBanMark",			textTailSetShadowBanMark,			METH_VARARGS },

		{ NULL, NULL, NULL },
	};

	Py_InitModule("textTail", s_methods);
}
#include "StdAfx.h"
#include "PythonMiniMap.h"

PyObject * miniMapSetScale(PyObject * poSelf, PyObject * poArgs)
{
	float fScale;
	if (!PyTuple_GetFloat(poArgs, 0, &fScale))
		return Py_BuildException();

	CPythonMiniMap::Instance().SetScale(fScale);
	return Py_BuildNone();
}

PyObject * miniMapSetCenterPosition(PyObject * poSelf, PyObject * poArgs)
{
	float fCenterX;
	if (!PyTuple_GetFloat(poArgs, 0, &fCenterX))
		return Py_BuildException();

	float fCenterY;
	if (!PyTuple_GetFloat(poArgs, 1, &fCenterY))
		return Py_BuildException();

	CPythonMiniMap::Instance().SetCenterPosition(fCenterX, fCenterY);
	return Py_BuildNone();
}


PyObject * miniMapSetMiniMapSize(PyObject * poSelf, PyObject * poArgs)
{
	float fWidth;
	if (!PyTuple_GetFloat(poArgs, 0, &fWidth))
		return Py_BuildException();

	float fHeight;
	if (!PyTuple_GetFloat(poArgs, 1, &fHeight))
		return Py_BuildException();

	CPythonMiniMap::Instance().SetMiniMapSize(fWidth, fHeight);
	return Py_BuildNone();
}

PyObject * miniMapDestroy(PyObject * poSelf, PyObject * poArgs)
{
	CPythonMiniMap::Instance().Destroy();
	return Py_BuildNone();
}

PyObject * miniMapCreate(PyObject * poSelf, PyObject * poArgs)
{
	CPythonMiniMap::Instance().Create();
	return Py_BuildNone();
}

PyObject * miniMapUpdate(PyObject * poSelf, PyObject * poArgs)
{
	float fCenterX;
	if (!PyTuple_GetFloat(poArgs, 0, &fCenterX))
		return Py_BuildException();

	float fCenterY;
	if (!PyTuple_GetFloat(poArgs, 1, &fCenterY))
		return Py_BuildException();

	CPythonMiniMap::Instance().Update(fCenterX, fCenterY);
	return Py_BuildNone();
}

PyObject * miniMapRender(PyObject * poSelf, PyObject * poArgs)
{
	float fScrrenX;
	if (!PyTuple_GetFloat(poArgs, 0, &fScrrenX))
		return Py_BuildException();

	float fScrrenY;
	if (!PyTuple_GetFloat(poArgs, 1, &fScrrenY))
		return Py_BuildException();

	CPythonMiniMap::Instance().Render(fScrrenX, fScrrenY);
	return Py_BuildNone();
}

PyObject * miniMapShow(PyObject * poSelf, PyObject * poArgs)
{
	CPythonMiniMap::Instance().Show();
	return Py_BuildNone();
}

PyObject * miniMapHide(PyObject * poSelf, PyObject * poArgs)
{
	CPythonMiniMap::Instance().Hide();
	return Py_BuildNone();
}

PyObject * miniMapisShow(PyObject * poSelf, PyObject * poArgs)
{
	bool bShow = CPythonMiniMap::Instance().CanShow();
	return Py_BuildValue("b", bShow);
}

PyObject * miniMapScaleUp(PyObject * poSelf, PyObject * poArgs)
{
	CPythonMiniMap::Instance().ScaleUp();
	return Py_BuildNone();
}

PyObject * miniMapScaleDown(PyObject * poSelf, PyObject * poArgs)
{
	CPythonMiniMap::Instance().ScaleDown();
	return Py_BuildNone();
}

PyObject * miniMapGetInfo(PyObject * poSelf, PyObject * poArgs)
{
	float fScrrenX;
	if (!PyTuple_GetFloat(poArgs, 0, &fScrrenX))
		return Py_BuildException();

	float fScrrenY;
	if (!PyTuple_GetFloat(poArgs, 1, &fScrrenY))
		return Py_BuildException();

	std::string aString;
	float fPosX, fPosY;
	DWORD dwTextColor;
	bool bFind = CPythonMiniMap::Instance().GetPickedInstanceInfo(fScrrenX, fScrrenY, aString, &fPosX, &fPosY, &dwTextColor);
	int iPosX, iPosY;
	PR_FLOAT_TO_INT(fPosX, iPosX);
	PR_FLOAT_TO_INT(fPosY, iPosY);
	iPosX /= 100;
	iPosY /= 100;
	return Py_BuildValue("isiil", (int)bFind, aString.c_str(), iPosX, iPosY, (signed) dwTextColor);
}

//////////////////////////////////////////////////////////////////////////
// Atlas
PyObject * miniMapLoadAtlas(PyObject * poSelf, PyObject * poArgs)
{
	if (!CPythonMiniMap::Instance().LoadAtlas())
		TraceError("CPythonMiniMap::Instance().LoadAtlas() Failed");
	return Py_BuildNone();
}

PyObject * miniMapUpdateAtlas(PyObject * poSelf, PyObject * poArgs)
{
	CPythonMiniMap::Instance().UpdateAtlas();
	return Py_BuildNone();
}

PyObject * miniMapRenderAtlas(PyObject * poSelf, PyObject * poArgs)
{
	float fScrrenX;
	if (!PyTuple_GetFloat(poArgs, 0, &fScrrenX))
		return Py_BuildException();

	float fScrrenY;
	if (!PyTuple_GetFloat(poArgs, 1, &fScrrenY))
		return Py_BuildException();

	CPythonMiniMap::Instance().RenderAtlas(fScrrenX, fScrrenY);
	return Py_BuildNone();
}

PyObject * miniMapShowAtlas(PyObject * poSelf, PyObject * poArgs)
{
	CPythonMiniMap::Instance().ShowAtlas();
	return Py_BuildNone();
}

PyObject * miniMapHideAtlas(PyObject * poSelf, PyObject * poArgs)
{
	CPythonMiniMap::Instance().HideAtlas();
	return Py_BuildNone();
}

PyObject * miniMapisShowAtlas(PyObject * poSelf, PyObject * poArgs)
{
	bool bShow = CPythonMiniMap::Instance().CanShowAtlas();
	return Py_BuildValue("b", bShow);
}

// GM Atlas Functions
PyObject * miniMapShowAtlasMetinStones(PyObject * poSelf, PyObject * poArgs)
{
	CPythonMiniMap::Instance().ShowAtlasMetinStones();
	return Py_BuildNone();
}

PyObject * miniMapHideAtlasMetinStones(PyObject * poSelf, PyObject * poArgs)
{
	CPythonMiniMap::Instance().HideAtlasMetinStones();
	return Py_BuildNone();
}

PyObject * miniMapIsShowAtlasMetinStones(PyObject * poSelf, PyObject * poArgs)
{
	bool bShow = CPythonMiniMap::Instance().IsShowAtlasMetinStones();
	return Py_BuildValue("b", bShow);
}

PyObject * miniMapShowAtlasPlayers(PyObject * poSelf, PyObject * poArgs)
{
	CPythonMiniMap::Instance().ShowAtlasPlayers();
	return Py_BuildNone();
}

PyObject * miniMapHideAtlasPlayers(PyObject * poSelf, PyObject * poArgs)
{
	CPythonMiniMap::Instance().HideAtlasPlayers();
	return Py_BuildNone();
}

PyObject * miniMapIsShowAtlasPlayers(PyObject * poSelf, PyObject * poArgs)
{
	bool bShow = CPythonMiniMap::Instance().IsShowAtlasPlayers();
	return Py_BuildValue("b", bShow);
}

PyObject * miniMapSetAtlasFilter(PyObject * poSelf, PyObject * poArgs)
{
	int iFilter;
	if (!PyTuple_GetInteger(poArgs, 0, &iFilter))
		return Py_BuildException();

	CPythonMiniMap::Instance().SetAtlasFilter((DWORD)iFilter);
	return Py_BuildNone();
}

PyObject * miniMapGetAtlasFilter(PyObject * poSelf, PyObject * poArgs)
{
	return Py_BuildValue("i", (int)CPythonMiniMap::Instance().GetAtlasFilter());
}

PyObject * miniMapIsAtlas(PyObject * poSelf, PyObject * poArgs)
{
	bool isData = CPythonMiniMap::Instance().IsAtlas();
	return Py_BuildValue("b", isData);
}

#ifdef ENABLE_ATLAS_BOSS_DEBUG
PyObject * miniMapGetAtlasBossDebug(PyObject * poSelf, PyObject * poArgs)
{
	return Py_BuildValue("s", CPythonMiniMap::Instance().GetAtlasBossDebug());
}
#endif

PyObject * miniMapGetAtlasInfo(PyObject * poSelf, PyObject * poArgs)
{
	float fScrrenX;
	if (!PyTuple_GetFloat(poArgs, 0, &fScrrenX))
		return Py_BuildException();
	float fScrrenY;
	if (!PyTuple_GetFloat(poArgs, 1, &fScrrenY))
		return Py_BuildException();

	std::string aString = "";
	float fPosX = 0.0f;
	float fPosY = 0.0f;
	DWORD dwTextColor = 0;
	DWORD dwGuildID = 0;
#ifdef ENABLE_DUNGEON_BOSS_ICON_IN_MAP
	bool isBoss = false;
	DWORD remaining = 0;
	DWORD regenInterval = 0;
	bool bFind = CPythonMiniMap::Instance().GetAtlasInfo(fScrrenX, fScrrenY, aString, &fPosX, &fPosY, &dwTextColor, &dwGuildID, &remaining, &isBoss, &regenInterval);
#else
	bool bFind = CPythonMiniMap::Instance().GetAtlasInfo(fScrrenX, fScrrenY, aString, &fPosX, &fPosY, &dwTextColor, &dwGuildID);
#endif
	int iPosX, iPosY;
	PR_FLOAT_TO_INT(fPosX, iPosX);
	PR_FLOAT_TO_INT(fPosY, iPosY);
	iPosX /= 100;
	iPosY /= 100;
#ifdef ENABLE_DUNGEON_BOSS_ICON_IN_MAP
	return Py_BuildValue("isiiliiii", (int)bFind, aString.c_str(), iPosX, iPosY, (signed) dwTextColor, dwGuildID, remaining, isBoss, regenInterval);
#else
	return Py_BuildValue("isiili", (int)bFind, aString.c_str(), iPosX, iPosY, (signed) dwTextColor, dwGuildID);
#endif
}

PyObject * miniMapGetAtlasSize(PyObject * poSelf, PyObject * poArgs)
{
	float fSizeX, fSizeY;
	bool bGet = CPythonMiniMap::Instance().GetAtlasSize(&fSizeX, &fSizeY);

/*
	float fSizeXoo256 = fSizeX / 256.0f;
	float fSizeYoo256 = fSizeY / 256.0f;

	if (fSizeXoo256 >= fSizeYoo256)
	{
		fSizeX /= fSizeYoo256;
		fSizeY = 256.0f;
	}
	else
	{
		fSizeX = 256.0f;
		fSizeY /= fSizeXoo256;
	}
*/

	int iSizeX, iSizeY;
	PR_FLOAT_TO_INT(fSizeX, iSizeX);
	PR_FLOAT_TO_INT(fSizeY, iSizeY);

	return Py_BuildValue("bii", (int)bGet, iSizeX, iSizeY);
}

PyObject * miniMapAddWayPoint(PyObject * poSelf, PyObject * poArgs)
{
	int iID;
	if (!PyTuple_GetInteger(poArgs, 0, &iID))
		return Py_BuildException();

	float fX;
	if (!PyTuple_GetFloat(poArgs, 1, &fX))
		return Py_BuildException();

	float fY;
	if (!PyTuple_GetFloat(poArgs, 2, &fY))
		return Py_BuildException();

	char * buf;
	if (!PyTuple_GetString(poArgs, 3, &buf))
		return Py_BuildException();

	CPythonMiniMap::Instance().AddWayPoint(CPythonMiniMap::TYPE_WAYPOINT, (DWORD)iID, fX, fY, buf);

	return Py_BuildNone();
}

PyObject * miniMapRemoveWayPoint(PyObject * poSelf, PyObject * poArgs)
{
	int iID;
	if (!PyTuple_GetInteger(poArgs, 0, &iID))
		return Py_BuildException();

	CPythonMiniMap::Instance().RemoveWayPoint((DWORD)iID);

	return Py_BuildNone();
}

PyObject* miniMapRegisterAtlasWindow(PyObject* poSelf, PyObject* poArgs)
{
	PyObject * poHandler;
	if (!PyTuple_GetObject(poArgs, 0, &poHandler))
		return Py_BuildException();
	CPythonMiniMap::Instance().RegisterAtlasWindow(poHandler);
	return Py_BuildNone();
}

PyObject* miniMapUnregisterAtlasWindow(PyObject* poSelf, PyObject* poArgs)
{
	CPythonMiniMap::Instance().UnregisterAtlasWindow();
	return Py_BuildNone();
}

PyObject* miniMapGetGuildAreaID(PyObject* poSelf, PyObject* poArgs)
{
	float fx;
	if (!PyTuple_GetFloat(poArgs, 0, &fx))
		return Py_BuildException();
	float fy;
	if (!PyTuple_GetFloat(poArgs, 1, &fy))
		return Py_BuildException();

	DWORD dwGuildID = CPythonMiniMap::Instance().GetGuildAreaID(fx, fy);
	return Py_BuildValue("i", dwGuildID);
}

#ifdef ENABLE_ATLAS_SCALE
PyObject* miniMapSetAtlasScale(PyObject* poSelf, PyObject* poArgs)
{
	float fx;
	if (!PyTuple_GetFloat(poArgs, 0, &fx))
		return Py_BuildException();

	float fy;
	if (!PyTuple_GetFloat(poArgs, 1, &fy))
		return Py_BuildException();

	CPythonMiniMap::Instance().SetAtlasScale(fx, fy);
	return Py_BuildNone();
}

PyObject* miniMapGetAtlasScale(PyObject* poSelf, PyObject* poArgs)
{
	float fx, fy;
	CPythonMiniMap::Instance().GetAtlasScale(&fx, &fy);
	return Py_BuildValue("ff", fx, fy);
}

PyObject* miniMapResetAtlasScale(PyObject* poSelf, PyObject* poArgs)
{
	CPythonMiniMap::Instance().ResetAtlasScale();
	return Py_BuildNone();
}

PyObject* miniMapGetAtlasOriginalSize(PyObject* poSelf, PyObject* poArgs)
{
	float fx, fy;
	CPythonMiniMap::Instance().GetAtlasOriginalSize(&fx, &fy);
	return Py_BuildValue("ff", fx, fy);
}
#endif

#ifdef __AUTO_HUNT__
PyObject* miniMapSetAutoHuntRangeStatus(PyObject* poSelf, PyObject* poArgs)
{
	bool bStatus;
	if (!PyTuple_GetBoolean(poArgs, 0, &bStatus))
		return Py_BuildException();
	CPythonMiniMap::Instance().SetAutoHuntRange(bStatus);
	return Py_BuildNone();
}

PyObject* miniMapSetAutoHuntRange(PyObject* poSelf, PyObject* poArgs)
{
	float fVal;
	if (!PyTuple_GetFloat(poArgs, 0, &fVal))
		return Py_BuildException();
	CPythonMiniMap::Instance().ChangeAutoHuntRange(fVal);
	return Py_BuildNone();
}
#endif

// Tile-based atlas support
PyObject* miniMapSetAtlasImageVisible(PyObject* poSelf, PyObject* poArgs)
{
	bool bVisible;
	if (!PyTuple_GetBoolean(poArgs, 0, &bVisible))
		return Py_BuildException();
	CPythonMiniMap::Instance().SetAtlasImageVisible(bVisible);
	return Py_BuildNone();
}

PyObject* miniMapSetAtlasPixelSize(PyObject* poSelf, PyObject* poArgs)
{
	float fWidth;
	if (!PyTuple_GetFloat(poArgs, 0, &fWidth))
		return Py_BuildException();
	float fHeight;
	if (!PyTuple_GetFloat(poArgs, 1, &fHeight))
		return Py_BuildException();
	CPythonMiniMap::Instance().SetAtlasPixelSize(fWidth, fHeight);
	return Py_BuildNone();
}

PyObject* miniMapGetTerrainCount(PyObject* poSelf, PyObject* poArgs)
{
	short sCountX, sCountY;
	CPythonMiniMap::Instance().GetTerrainCount(&sCountX, &sCountY);
	return Py_BuildValue("ii", sCountX, sCountY);
}

void initMiniMap()
{
	static PyMethodDef s_methods[] =
	{
		{ "SetScale",						miniMapSetScale,								METH_VARARGS },
		{ "ScaleUp",						miniMapScaleUp,									METH_VARARGS },
		{ "ScaleDown",						miniMapScaleDown,								METH_VARARGS },
		{ "SetMiniMapSize",					miniMapSetMiniMapSize,							METH_VARARGS },

		{ "SetCenterPosition",				miniMapSetCenterPosition,						METH_VARARGS },

		{ "Destroy",						miniMapDestroy,									METH_VARARGS },
		{ "Create",							miniMapCreate,									METH_VARARGS },
		{ "Update",							miniMapUpdate,									METH_VARARGS },
		{ "Render",							miniMapRender,									METH_VARARGS },

		{ "Show",							miniMapShow,									METH_VARARGS },
		{ "Hide",							miniMapHide,									METH_VARARGS },

		{ "isShow",							miniMapisShow,									METH_VARARGS },

		{ "GetInfo",						miniMapGetInfo,									METH_VARARGS },

		{ "LoadAtlas",						miniMapLoadAtlas,								METH_VARARGS },
		{ "UpdateAtlas",					miniMapUpdateAtlas,								METH_VARARGS },
		{ "RenderAtlas",					miniMapRenderAtlas,								METH_VARARGS },
		{ "ShowAtlas",						miniMapShowAtlas,								METH_VARARGS },
		{ "HideAtlas",						miniMapHideAtlas,								METH_VARARGS },
		{ "isShowAtlas",					miniMapisShowAtlas,								METH_VARARGS },
		{ "IsAtlas",						miniMapIsAtlas,									METH_VARARGS },
		{ "GetAtlasInfo",					miniMapGetAtlasInfo,							METH_VARARGS },
#ifdef ENABLE_ATLAS_BOSS_DEBUG
		{ "GetAtlasBossDebug",				miniMapGetAtlasBossDebug,						METH_VARARGS },
#endif
		{ "GetAtlasSize",					miniMapGetAtlasSize,							METH_VARARGS },

		// GM Atlas Functions
		{ "ShowAtlasMetinStones",			miniMapShowAtlasMetinStones,					METH_VARARGS },
		{ "HideAtlasMetinStones",			miniMapHideAtlasMetinStones,					METH_VARARGS },
		{ "IsShowAtlasMetinStones",			miniMapIsShowAtlasMetinStones,					METH_VARARGS },
		{ "ShowAtlasPlayers",				miniMapShowAtlasPlayers,						METH_VARARGS },
		{ "HideAtlasPlayers",				miniMapHideAtlasPlayers,						METH_VARARGS },
		{ "IsShowAtlasPlayers",				miniMapIsShowAtlasPlayers,						METH_VARARGS },
		{ "SetAtlasFilter",					miniMapSetAtlasFilter,							METH_VARARGS },
		{ "GetAtlasFilter",					miniMapGetAtlasFilter,							METH_VARARGS },

		{ "AddWayPoint",					miniMapAddWayPoint,								METH_VARARGS },
		{ "RemoveWayPoint",					miniMapRemoveWayPoint,							METH_VARARGS },

		{ "RegisterAtlasWindow",			miniMapRegisterAtlasWindow,						METH_VARARGS },
		{ "UnregisterAtlasWindow",			miniMapUnregisterAtlasWindow,					METH_VARARGS },

		{ "GetGuildAreaID",					miniMapGetGuildAreaID,							METH_VARARGS },

#ifdef ENABLE_ATLAS_SCALE
		{ "SetAtlasScale",					miniMapSetAtlasScale,							METH_VARARGS },
		{ "GetAtlasScale",					miniMapGetAtlasScale,							METH_VARARGS },
		{ "GetAtlasOriginalSize",			miniMapGetAtlasOriginalSize,					METH_VARARGS },
		{ "ResetAtlasScale",				miniMapResetAtlasScale,							METH_VARARGS },
#endif

#ifdef __AUTO_HUNT__
		{ "SetAutoHuntRangeStatus",			miniMapSetAutoHuntRangeStatus,					METH_VARARGS },
		{ "SetAutoHuntRange",				miniMapSetAutoHuntRange,						METH_VARARGS },
#endif

		// Tile-based atlas support
		{ "SetAtlasImageVisible",			miniMapSetAtlasImageVisible,					METH_VARARGS },
		{ "SetAtlasPixelSize",				miniMapSetAtlasPixelSize,						METH_VARARGS },
		{ "GetTerrainCount",				miniMapGetTerrainCount,							METH_VARARGS },

		{ NULL, NULL },
	};

	PyObject * poModule = Py_InitModule("miniMap", s_methods);

	PyModule_AddIntConstant(poModule, "TYPE_OPC",			CPythonMiniMap::TYPE_OPC);
	PyModule_AddIntConstant(poModule, "TYPE_OPCPVP",		CPythonMiniMap::TYPE_OPCPVP);
	PyModule_AddIntConstant(poModule, "TYPE_OPCPVPSELF",	CPythonMiniMap::TYPE_OPCPVPSELF);
	PyModule_AddIntConstant(poModule, "TYPE_NPC",			CPythonMiniMap::TYPE_NPC);
	PyModule_AddIntConstant(poModule, "TYPE_MONSTER",		CPythonMiniMap::TYPE_MONSTER);
	PyModule_AddIntConstant(poModule, "TYPE_WARP",			CPythonMiniMap::TYPE_WARP);
	PyModule_AddIntConstant(poModule, "TYPE_WAYPOINT",		CPythonMiniMap::TYPE_WAYPOINT);
	PyModule_AddIntConstant(poModule, "TYPE_PARTY",		CPythonMiniMap::TYPE_PARTY);
	PyModule_AddIntConstant(poModule, "TYPE_EMPIRE",		CPythonMiniMap::TYPE_EMPIRE);

	PyModule_AddIntConstant(poModule, "ATLAS_FILTER_NPC",		CPythonMiniMap::ATLAS_FILTER_NPC);
	PyModule_AddIntConstant(poModule, "ATLAS_FILTER_WARP",		CPythonMiniMap::ATLAS_FILTER_WARP);
	PyModule_AddIntConstant(poModule, "ATLAS_FILTER_MARK",		CPythonMiniMap::ATLAS_FILTER_MARK);
	PyModule_AddIntConstant(poModule, "ATLAS_FILTER_SELF",		CPythonMiniMap::ATLAS_FILTER_SELF);
	PyModule_AddIntConstant(poModule, "ATLAS_FILTER_GUILD",		CPythonMiniMap::ATLAS_FILTER_GUILD);
	PyModule_AddIntConstant(poModule, "ATLAS_FILTER_LEADER",	CPythonMiniMap::ATLAS_FILTER_LEADER);
	PyModule_AddIntConstant(poModule, "ATLAS_FILTER_STONE",		CPythonMiniMap::ATLAS_FILTER_STONE);
	PyModule_AddIntConstant(poModule, "ATLAS_FILTER_ORE",		CPythonMiniMap::ATLAS_FILTER_ORE);
}
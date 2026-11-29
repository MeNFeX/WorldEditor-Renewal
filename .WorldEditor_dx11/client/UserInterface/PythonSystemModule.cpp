#include "StdAfx.h"
#include "PythonSystem.h"

PyObject * systemGetWidth(PyObject* poSelf, PyObject* poArgs)
{
	return Py_BuildValue("i", CPythonSystem::Instance().GetWidth());
}

PyObject * systemGetHeight(PyObject* poSelf, PyObject* poArgs)
{
	return Py_BuildValue("i", CPythonSystem::Instance().GetHeight());
}

PyObject * systemSetInterfaceHandler(PyObject* poSelf, PyObject* poArgs)
{
	PyObject* poHandler;
	if (!PyTuple_GetObject(poArgs, 0, &poHandler))
		return Py_BuildException();

	CPythonSystem::Instance().SetInterfaceHandler(poHandler);
	return Py_BuildNone();
}

PyObject * systemDestroyInterfaceHandler(PyObject* poSelf, PyObject* poArgs)
{
	CPythonSystem::Instance().DestroyInterfaceHandler();
	return Py_BuildNone();
}

PyObject * systemReserveResource(PyObject* poSelf, PyObject* poArgs)
{
	return Py_BuildNone();
}

PyObject * systemisInterfaceConfig(PyObject* poSelf, PyObject* poArgs)
{
	int isInterfaceConfig = CPythonSystem::Instance().isInterfaceConfig();
	return Py_BuildValue("i", isInterfaceConfig);
}

PyObject * systemSaveWindowStatus(PyObject* poSelf, PyObject* poArgs)
{
	int iIndex;
	if (!PyTuple_GetInteger(poArgs, 0, &iIndex))
		return Py_BuildException();

	int iVisible;
	if (!PyTuple_GetInteger(poArgs, 1, &iVisible))
		return Py_BuildException();

	int iMinimized;
	if (!PyTuple_GetInteger(poArgs, 2, &iMinimized))
		return Py_BuildException();

	int ix;
	if (!PyTuple_GetInteger(poArgs, 3, &ix))
		return Py_BuildException();

	int iy;
	if (!PyTuple_GetInteger(poArgs, 4, &iy))
		return Py_BuildException();

	int iHeight;
	if (!PyTuple_GetInteger(poArgs, 5, &iHeight))
		return Py_BuildException();

	CPythonSystem::Instance().SaveWindowStatus(iIndex, iVisible, iMinimized, ix, iy, iHeight);
	return Py_BuildNone();
}

PyObject * systemGetWindowStatus(PyObject* poSelf, PyObject* poArgs)
{
	int iIndex;
	if (!PyTuple_GetInteger(poArgs, 0, &iIndex))
		return Py_BuildException();

	const CPythonSystem::TWindowStatus & c_rWindowStatus = CPythonSystem::Instance().GetWindowStatusReference(iIndex);
	return Py_BuildValue("iiiii", c_rWindowStatus.isVisible,
								  c_rWindowStatus.isMinimized,
								  c_rWindowStatus.ixPosition,
								  c_rWindowStatus.iyPosition,
								  c_rWindowStatus.iHeight);
}

PyObject * systemGetConfig(PyObject * poSelf, PyObject * poArgs)
{
	CPythonSystem::TConfig *tmp = CPythonSystem::Instance().GetConfig();

	int iRes = CPythonSystem::Instance().GetResolutionIndex(tmp->width, tmp->height, tmp->bpp);
	int iFrequency = CPythonSystem::Instance().GetFrequencyIndex(iRes, tmp->frequency);

	return Py_BuildValue("iiiiiiii",  iRes,
									  iFrequency,
									  tmp->is_software_cursor,
									  tmp->is_object_culling,
									  tmp->music_volume,
									  tmp->voice_volume,
									  tmp->gamma,
									  tmp->iDistance);
}

PyObject * systemSetSaveID(PyObject * poSelf, PyObject * poArgs)
{
	int iValue;
	if (!PyTuple_GetInteger(poArgs, 0, &iValue))
		return Py_BuildException();

	char * szSaveID;
	if (!PyTuple_GetString(poArgs, 1, &szSaveID))
		return Py_BuildException();

	CPythonSystem::Instance().SetSaveID(iValue, szSaveID);
	return Py_BuildNone();
}

PyObject * systemisSaveID(PyObject * poSelf, PyObject * poArgs)
{
	int value = CPythonSystem::Instance().IsSaveID();
	return Py_BuildValue("i", value);
}

PyObject * systemGetSaveID(PyObject * poSelf, PyObject * poArgs)
{
	const char * c_szSaveID = CPythonSystem::Instance().GetSaveID();
	return Py_BuildValue("s", c_szSaveID);
}

PyObject * systemGetMusicVolume(PyObject * poSelf, PyObject * poArgs)
{
	return Py_BuildValue("f", CPythonSystem::Instance().GetMusicVolume());
}

PyObject * systemGetSoundVolume(PyObject * poSelf, PyObject * poArgs)
{
	return Py_BuildValue("i", CPythonSystem::Instance().GetSoundVolume());
}

PyObject * systemSetMusicVolume(PyObject * poSelf, PyObject * poArgs)
{
	float fVolume;
	if (!PyTuple_GetFloat(poArgs, 0, &fVolume))
		return Py_BuildException();

	CPythonSystem::Instance().SetMusicVolume(fVolume);
	return Py_BuildNone();
}

PyObject * systemSetSoundVolumef(PyObject * poSelf, PyObject * poArgs)
{
	float fVolume;
	if (!PyTuple_GetFloat(poArgs, 0, &fVolume))
		return Py_BuildException();

	CPythonSystem::Instance().SetSoundVolumef(fVolume);
	return Py_BuildNone();
}

PyObject * systemIsSoftwareCursor(PyObject * poSelf, PyObject * poArgs)
{
	return Py_BuildValue("i", CPythonSystem::Instance().IsSoftwareCursor());
}

PyObject * systemSetViewChatFlag(PyObject * poSelf, PyObject * poArgs)
{
	int iFlag;
	if (!PyTuple_GetInteger(poArgs, 0, &iFlag))
		return Py_BuildException();

	CPythonSystem::Instance().SetViewChatFlag(iFlag);

	return Py_BuildNone();
}

PyObject * systemIsViewChat(PyObject * poSelf, PyObject * poArgs)
{
	return Py_BuildValue("i", CPythonSystem::Instance().IsViewChat());
}

PyObject * systemSetViewDropInfo(PyObject * poSelf, PyObject * poArgs)
{
	int iFlag;
	if (!PyTuple_GetInteger(poArgs, 0, &iFlag))
		return Py_BuildException();

	CPythonSystem::Instance().SetViewDropInfo(iFlag);
	return Py_BuildNone();
}

PyObject * systemIsViewDropInfo(PyObject * poSelf, PyObject * poArgs)
{
	return Py_BuildValue("i", CPythonSystem::Instance().IsViewDropInfo());
}

#ifdef ENABLE_DROPINFO_REWORK
PyObject* systemSetDropInfomation(PyObject* poSelf, PyObject* poArgs)
{
	int bMode;
	if (!PyTuple_GetInteger(poArgs, 0, &bMode))
		return Py_BuildException();

	CPythonSystem::Instance().SetDropInfomation(bMode);
	return Py_BuildNone();
}

PyObject* systemGetDropInfomation(PyObject* poSelf, PyObject* poArgs)
{
	return Py_BuildValue("i", CPythonSystem::Instance().GetDropInfomation());
}

PyObject* systemSetShowYang(PyObject* poSelf, PyObject* poArgs)
{
	int iFlag;
	if (!PyTuple_GetInteger(poArgs, 0, &iFlag))
		return Py_BuildException();

	CPythonSystem::Instance().SetShowYang(iFlag == 1);
	return Py_BuildNone();
}

PyObject* systemIsShowYang(PyObject* poSelf, PyObject* poArgs)
{
	return Py_BuildValue("i", CPythonSystem::Instance().IsShowYang());
}
#endif

PyObject * systemSetAlwaysShowNameFlag(PyObject * poSelf, PyObject * poArgs)
{
	int iFlag;
	if (!PyTuple_GetInteger(poArgs, 0, &iFlag))
		return Py_BuildException();

	CPythonSystem::Instance().SetAlwaysShowNameFlag(iFlag);

	return Py_BuildNone();
}

PyObject * systemSetShowDamageFlag(PyObject * poSelf, PyObject * poArgs)
{
	int iFlag;
	if (!PyTuple_GetInteger(poArgs, 0, &iFlag))
		return Py_BuildException();

	CPythonSystem::Instance().SetShowDamageFlag(iFlag);

	return Py_BuildNone();
}

PyObject * systemSetShowSalesTextFlag(PyObject * poSelf, PyObject * poArgs)
{
	int iFlag;
	if (!PyTuple_GetInteger(poArgs, 0, &iFlag))
		return Py_BuildException();

	CPythonSystem::Instance().SetShowSalesTextFlag(iFlag);

	return Py_BuildNone();
}

#ifdef WJ_SHOW_MOB_INFO
#include "PythonCharacterManager.h"
#include "PythonNonPlayer.h"
#include "PythonSystem.h"
#if defined(WJ_SHOW_MOB_INFO) && defined(ENABLE_SHOW_MOBAIFLAG)
PyObject * systemIsShowMobAIFlag(PyObject * poSelf, PyObject * poArgs)
{
	return Py_BuildValue("i", CPythonSystem::Instance().IsShowMobAIFlag());
}
PyObject * systemSetShowMobAIFlag(PyObject * poSelf, PyObject * poArgs)
{
	int iFlag;
	if (!PyTuple_GetInteger(poArgs, 0, &iFlag))
		return Py_BuildException();

	CPythonSystem::Instance().SetShowMobAIFlagFlag(iFlag);

	for (CPythonCharacterManager::CharacterIterator it=CPythonCharacterManager::Instance().CharacterInstanceBegin(), ti=CPythonCharacterManager::Instance().CharacterInstanceEnd();
			it!=ti;
			++it)
	{
		CInstanceBase * pkInst = *it;
		if (pkInst && pkInst->IsEnemy())
			pkInst->MobInfoAiFlagRefresh();
	}
	return Py_BuildNone();
}
#endif
#if defined(WJ_SHOW_MOB_INFO) && defined(ENABLE_SHOW_MOBLEVEL)
PyObject * systemIsShowMobLevel(PyObject * poSelf, PyObject * poArgs)
{
	return Py_BuildValue("i", CPythonSystem::Instance().IsShowMobLevel());
}
PyObject * systemSetShowMobLevel(PyObject * poSelf, PyObject * poArgs)
{
	int iFlag;
	if (!PyTuple_GetInteger(poArgs, 0, &iFlag))
		return Py_BuildException();

	CPythonSystem::Instance().SetShowMobLevelFlag(iFlag);

	for (CPythonCharacterManager::CharacterIterator it=CPythonCharacterManager::Instance().CharacterInstanceBegin(), ti=CPythonCharacterManager::Instance().CharacterInstanceEnd();
			it!=ti;
			++it)
	{
		CInstanceBase * pkInst = *it;
		if (pkInst && pkInst->IsEnemy())
			pkInst->MobInfoLevelRefresh();
	}
	return Py_BuildNone();
}
#endif
#endif
#ifdef ENABLE_IKASHOP_RENEWAL
#ifdef EXTEND_IKASHOP_PRO
PyObject* systemGetShopRangeView(PyObject* poSelf, PyObject* poArgs)
{
	return PyFloat_FromDouble(CPythonSystem::instance().GetShopRangeView());
}

PyObject* systemSetShopRangeView(PyObject* poSelf, PyObject* poArgs)
{
	float view = 0.0f;
	if(!PyTuple_GetFloat(poArgs, 0, &view))
		return Py_BadArgument();

	CPythonSystem::instance().SetShopRangeView(view);
	return Py_BuildNone();
}
#endif
#endif

PyObject * systemIsAlwaysShowName(PyObject * poSelf, PyObject * poArgs)
{
	return Py_BuildValue("i", CPythonSystem::Instance().IsAlwaysShowName());
}

PyObject * systemIsShowDamage(PyObject * poSelf, PyObject * poArgs)
{
	return Py_BuildValue("i", CPythonSystem::Instance().IsShowDamage());
}

PyObject* systemIsShowOutline(PyObject* poSelf, PyObject* poArgs)
{
	static auto& system = CPythonSystem::Instance();
	return Py_BuildValue("b", system.IsShowOutline());
}

PyObject* systemSetShowOutlineFlag(PyObject* poSelf, PyObject* poArgs)
{
	bool isShow;
	PyTuple_GetBoolean(poArgs, 0, &isShow);

	static auto& system = CPythonSystem::Instance();
	system.SetShowOutlineFlag(isShow);
	return Py_BuildNone();
}

#ifdef ENABLE_ENTITY_OUTLINE
PyObject* systemIsEntityOutline(PyObject* poSelf, PyObject* poArgs)
{
	return Py_BuildValue("b", CPythonSystem::Instance().IsEntityOutline());
}

PyObject* systemSetEntityOutlineFlag(PyObject* poSelf, PyObject* poArgs)
{
	bool isShow;
	PyTuple_GetBoolean(poArgs, 0, &isShow);
	CPythonSystem::Instance().SetEntityOutlineFlag(isShow);
	return Py_BuildNone();
}
#endif

PyObject * systemIsShowSalesText(PyObject * poSelf, PyObject * poArgs)
{
	return Py_BuildValue("i", CPythonSystem::Instance().IsShowSalesText());
}

PyObject * systemSetConfig(PyObject * poSelf, PyObject * poArgs)
{
	int res_index;
	int width;
	int height;
	int bpp;
	int frequency_index;
	int frequency;
	int software_cursor;
	int shadow;
	int object_culling;
	int music_volume;
	int voice_volume;
	int gamma;
	int distance;

	if (!PyTuple_GetInteger(poArgs, 0, &res_index))
		return Py_BuildException();

	if (!PyTuple_GetInteger(poArgs, 1, &frequency_index))
		return Py_BuildException();

	if (!PyTuple_GetInteger(poArgs, 2, &software_cursor))
		return Py_BuildException();

	if (!PyTuple_GetInteger(poArgs, 3, &shadow))
		return Py_BuildException();

	if (!PyTuple_GetInteger(poArgs, 4, &object_culling))
		return Py_BuildException();

	if (!PyTuple_GetInteger(poArgs, 5, &music_volume))
		return Py_BuildException();

	if (!PyTuple_GetInteger(poArgs, 6, &voice_volume))
		return Py_BuildException();

	if (!PyTuple_GetInteger(poArgs, 7, &gamma))
		return Py_BuildException();

	if (!PyTuple_GetInteger(poArgs, 8, &distance))
		return Py_BuildException();

	if (!CPythonSystem::Instance().GetResolution(res_index, (DWORD *) &width, (DWORD *) &height, (DWORD *) &bpp))
		return Py_BuildNone();

	if (!CPythonSystem::Instance().GetFrequency(res_index,frequency_index, (DWORD *) &frequency))
		return Py_BuildNone();

	CPythonSystem::TConfig tmp;

	memcpy(&tmp, CPythonSystem::Instance().GetConfig(), sizeof(tmp));

	tmp.width				= width;
	tmp.height				= height;
	tmp.bpp					= bpp;
	tmp.frequency			= frequency;
	tmp.is_software_cursor	= software_cursor ? true : false;
	tmp.is_object_culling	= object_culling ? true : false;
	tmp.music_volume		= (char) music_volume;
	tmp.voice_volume		= (char) voice_volume;
	tmp.gamma				= gamma;
	tmp.iDistance			= distance;

	CPythonSystem::Instance().SetConfig(&tmp);
	return Py_BuildNone();
}

PyObject * systemApplyConfig(PyObject * poSelf, PyObject * poArgs)
{
	CPythonSystem::Instance().ApplyConfig();
	return Py_BuildNone();
}

PyObject * systemSaveConfig(PyObject * poSelf, PyObject * poArgs)
{
	int ret = CPythonSystem::Instance().SaveConfig();
	return Py_BuildValue("i", ret);
}

PyObject * systemGetResolutionCount(PyObject * poSelf, PyObject * poArgs)
{
	return Py_BuildValue("i", CPythonSystem::Instance().GetResolutionCount());
}

PyObject * systemGetFrequencyCount(PyObject * poSelf, PyObject * poArgs)
{
	int	index;

	if (!PyTuple_GetInteger(poArgs, 0, &index))
		return Py_BuildException();

	return Py_BuildValue("i", CPythonSystem::Instance().GetFrequencyCount(index));
}

PyObject * systemGetResolution(PyObject * poSelf, PyObject * poArgs)
{
	int	index;
	DWORD width = 0, height = 0, bpp = 0;

	if (!PyTuple_GetInteger(poArgs, 0, &index))
		return Py_BuildException();

	CPythonSystem::Instance().GetResolution(index, &width, &height, &bpp);
	return Py_BuildValue("iii", width, height, bpp);
}

PyObject * systemGetCurrentResolution(PyObject * poSelf, PyObject *poArgs)
{
	CPythonSystem::TConfig *tmp = CPythonSystem::Instance().GetConfig();
	return Py_BuildValue("iii", tmp->width, tmp->height, tmp->bpp);
}

PyObject * systemGetFrequency(PyObject * poSelf, PyObject * poArgs)
{
	int	index, frequency_index;
	DWORD frequency = 0;

	if (!PyTuple_GetInteger(poArgs, 0, &index))
		return Py_BuildException();

	if (!PyTuple_GetInteger(poArgs, 1, &frequency_index))
		return Py_BuildException();

	CPythonSystem::Instance().GetFrequency(index, frequency_index, &frequency);
	return Py_BuildValue("i", frequency);
}

#ifdef ENABLE_ADVANCED_GAME_OPTIONS
PyObject* systemSetQuestIconMode(PyObject* poSelf, PyObject* poArgs)
{
	int iValue;
	if (!PyTuple_GetInteger(poArgs, 0, &iValue))
		return Py_BuildException();
	CPythonSystem::Instance().SetQuestLetter(iValue ? true:false);
	return Py_BuildNone();
}
PyObject* systemGetQuestIconMode(PyObject* poSelf, PyObject* poArgs)
{
	return Py_BuildValue("i", CPythonSystem::Instance().GetQuestLetter());
}
PyObject* systemSetCountryFlag(PyObject* poSelf, PyObject* poArgs)
{
	int iValue;
	if (!PyTuple_GetInteger(poArgs, 0, &iValue))
		return Py_BuildException();
	CPythonSystem::Instance().SetCountryFlag(iValue ? true : false);
	return Py_BuildNone();
}
PyObject* systemGetCountryFlag(PyObject* poSelf, PyObject* poArgs)
{
	return Py_BuildValue("i", CPythonSystem::Instance().GetCountryFlag());
}
PyObject* systemSetAffectIcons(PyObject* poSelf, PyObject* poArgs)
{
	int iValue;
	if (!PyTuple_GetInteger(poArgs, 0, &iValue))
		return Py_BuildException();
	CPythonSystem::Instance().SetAffectIcons(iValue ? true : false);
	return Py_BuildNone();
}
PyObject* systemGetAffectIcons(PyObject* poSelf, PyObject* poArgs)
{
	return Py_BuildValue("i", CPythonSystem::Instance().GetAffectIcons());
}
#endif

PyObject* systemSetFOVLevel(PyObject* poSelf, PyObject* poArgs)
{
	float fFOV;
	if (!PyTuple_GetFloat(poArgs, 0, &fFOV))
		return Py_BuildException();
	CPythonSystem::Instance().SetFOVLevel(fFOV);
	return Py_BuildNone();
}
PyObject* systemGetFOVLevel(PyObject* poSelf, PyObject* poArgs)
{
	return Py_BuildValue("f", CPythonSystem::Instance().GetFOVLevel());
}

#ifdef ENABLE_UI_SCALE
PyObject* systemSetUIScale(PyObject* poSelf, PyObject* poArgs)
{
	float fScale;
	if (!PyTuple_GetFloat(poArgs, 0, &fScale))
		return Py_BuildException();
	CPythonSystem::Instance().SetUIScale(fScale);
	return Py_BuildNone();
}
PyObject* systemGetUIScale(PyObject* poSelf, PyObject* poArgs)
{
	return Py_BuildValue("f", CPythonSystem::Instance().GetUIScale());
}
#endif

#ifdef ENABLE_GRAPHIC_ON_OFF
PyObject* systemSetEffectLevel(PyObject* poSelf, PyObject* poArgs)
{
	BYTE iIndex;
	if (!PyTuple_GetByte(poArgs, 0, &iIndex))
		return Py_BuildException();
	CPythonSystem::Instance().SetEffectLevel(iIndex);
	return Py_BuildNone();
}
PyObject* systemGetEffectLevel(PyObject* poSelf, PyObject* poArgs)
{
	return Py_BuildValue("i", CPythonSystem::Instance().GetEffectLevel());
}
PyObject* systemSetPetRender(PyObject* poSelf, PyObject* poArgs)
{
	bool bFlag;
	if (!PyTuple_GetBoolean(poArgs, 0, &bFlag))
		return Py_BuildException();
	CPythonSystem::Instance().SetPetRender(bFlag);
	return Py_BuildNone();
}
PyObject* systemGetPetRender(PyObject* poSelf, PyObject* poArgs)
{
	return Py_BuildValue("i", CPythonSystem::Instance().GetPetRender());
}
PyObject* systemSetMountRender(PyObject* poSelf, PyObject* poArgs)
{
	bool bFlag;
	if (!PyTuple_GetBoolean(poArgs, 0, &bFlag))
		return Py_BuildException();
	CPythonSystem::Instance().SetMountRender(bFlag);
	return Py_BuildNone();
}
PyObject* systemGetMountRender(PyObject* poSelf, PyObject* poArgs)
{
	return Py_BuildValue("i", CPythonSystem::Instance().GetMountRender());
}
PyObject* systemSetShopRender(PyObject* poSelf, PyObject* poArgs)
{
	bool bFlag;
	if (!PyTuple_GetBoolean(poArgs, 0, &bFlag))
		return Py_BuildException();
	CPythonSystem::Instance().SetShopRender(bFlag);
	return Py_BuildNone();
}
PyObject* systemGetShopRender(PyObject* poSelf, PyObject* poArgs)
{
	return Py_BuildValue("i", CPythonSystem::Instance().GetShopRender());
}
PyObject* systemSetShaderCacheEnable(PyObject* poSelf, PyObject* poArgs)
{
	bool bFlag;
	if (!PyTuple_GetBoolean(poArgs, 0, &bFlag))
		return Py_BuildException();
	CPythonSystem::Instance().SetShaderCacheEnable(bFlag);
	return Py_BuildNone();
}
PyObject* systemGetShaderCacheEnable(PyObject* poSelf, PyObject* poArgs)
{
	return Py_BuildValue("i", CPythonSystem::Instance().GetShaderCacheEnable());
}

PyObject* systemSetShopNameStatus(PyObject* poSelf, PyObject* poArgs)
{
	bool bFlag;
	if (!PyTuple_GetBoolean(poArgs, 0, &bFlag))
		return Py_BuildException();
	CPythonSystem::Instance().SetShopNameStatus(bFlag);
	return Py_BuildNone();
}
PyObject* systemGetShopNameStatus(PyObject* poSelf, PyObject* poArgs)
{
	return Py_BuildValue("i", CPythonSystem::Instance().GetShopNameStatus());
}
#endif

#ifdef ENABLE_DISCORD_STUFF
PyObject* systemSetStuffMessage(PyObject* poSelf, PyObject* poArgs)
{
	int iValue;
	if (!PyTuple_GetInteger(poArgs, 0, &iValue))
		return Py_BuildException();
	CPythonSystem::Instance().SetStuffMessage(iValue);
	return Py_BuildNone();
}
PyObject* systemGetStuffMessage(PyObject* poSelf, PyObject* poArgs)
{
	return Py_BuildValue("i", CPythonSystem::Instance().GetStuffMessage());
}
#endif

#ifdef ENABLE_TRACK_WINDOW
PyObject* systemSetDungeonTrack(PyObject* poSelf, PyObject* poArgs)
{
	int iValue;
	if (!PyTuple_GetInteger(poArgs, 0, &iValue))
		return Py_BuildException();
	CPythonSystem::Instance().SetDungeonTrack(iValue);
	return Py_BuildNone();
}
PyObject* systemGetDungeonTrack(PyObject* poSelf, PyObject* poArgs)
{
	return Py_BuildValue("i", CPythonSystem::Instance().GetDungeonTrack());
}
PyObject* systemSetBossTrack(PyObject* poSelf, PyObject* poArgs)
{
	int iValue;
	if (!PyTuple_GetInteger(poArgs, 0, &iValue))
		return Py_BuildException();
	CPythonSystem::Instance().SetBossTrack(iValue);
	return Py_BuildNone();
}
PyObject* systemGetBossTrack(PyObject* poSelf, PyObject* poArgs)
{
	return Py_BuildValue("i", CPythonSystem::Instance().GetBossTrack());
}
#endif

#ifdef ENABLE_MAP_OBJECT_OPTIMIZATION
PyObject* systemSetMapObjectDistance(PyObject* poSelf, PyObject* poArgs)
{
	float fValue;
	if (!PyTuple_GetFloat(poArgs, 0, &fValue))
		return Py_BuildException();
	CPythonSystem::Instance().SetObjectDistance(fValue);
	return Py_BuildNone();
}
PyObject* systemGetMapObjectDistance(PyObject* poSelf, PyObject* poArgs)
{
	return Py_BuildValue("f", CPythonSystem::Instance().GetObjectDistance());
}
#endif

PyObject* systemSetDamageScale(PyObject* poSelf, PyObject* poArgs)
{
	float fVal;
	if (!PyTuple_GetFloat(poArgs, 0, &fVal))
		return Py_BuildException();
	CPythonSystem::Instance().SetScaleDamage(fVal);
	return Py_BuildNone();
}
PyObject* systemGetDamageScale(PyObject* poSelf, PyObject* poArgs)
{
	return Py_BuildValue("f", CPythonSystem::Instance().GetScaleDamage());
}

#ifdef ENABLE_SELECT_DAMAGE_TYPE
PyObject* systemSetDamageType(PyObject* poSelf, PyObject* poArgs)
{
	int iVal;
	if (!PyTuple_GetInteger(poArgs, 0, &iVal))
		return Py_BuildException();
	CPythonSystem::Instance().SetDamageType(iVal);
	return Py_BuildNone();
}

PyObject* systemGetDamageType(PyObject* poSelf, PyObject* poArgs)
{
	return Py_BuildValue("i", CPythonSystem::Instance().GetDamageType());
}

PyObject* systemSetDamageTypeRenewal(PyObject* poSelf, PyObject* poArgs)
{
	bool bVal;
	if (!PyTuple_GetBoolean(poArgs, 0, &bVal))
		return Py_BuildException();
	CPythonSystem::Instance().SetDamageTypeRenewal(bVal);
	return Py_BuildNone();
}

PyObject* systemGetDamageTypeRenewal(PyObject* poSelf, PyObject* poArgs)
{
	return Py_BuildValue("i", CPythonSystem::Instance().GetDamageTypeRenewal());
}
#endif

#ifdef ENABLE_DAMAGE_TARGET_MODE
PyObject* systemSetDamageTargetMode(PyObject* poSelf, PyObject* poArgs)
{
	int iVal;
	if (!PyTuple_GetInteger(poArgs, 0, &iVal))
		return Py_BuildException();
	CPythonSystem::Instance().SetDamageTargetMode(iVal);
	return Py_BuildNone();
}

PyObject* systemGetDamageTargetMode(PyObject* poSelf, PyObject* poArgs)
{
	return Py_BuildValue("i", CPythonSystem::Instance().GetDamageTargetMode());
}
#endif

#ifdef ENABLE_LOADING_WINDOW_RENEWAL
PyObject* systemSetLoadingWindowType(PyObject* poSelf, PyObject* poArgs)
{
	bool bVal;
	if (!PyTuple_GetBoolean(poArgs, 0, &bVal))
		return Py_BuildException();
	CPythonSystem::Instance().SetLoadingWindowType(bVal);
	return Py_BuildNone();
}

PyObject* systemIsLoadingAnimated(PyObject* poSelf, PyObject* poArgs)
{
	return Py_BuildValue("i", CPythonSystem::Instance().IsLoadingAnimated() ? 1 : 0);
}
#endif

#ifdef ENABLE_HIDE_TOOLTIP_EMOJI
PyObject* systemSetEmojiStatus(PyObject* poSelf, PyObject* poArgs)
{
	bool bVal;
	if (!PyTuple_GetBoolean(poArgs, 0, &bVal))
		return Py_BuildException();
	CPythonSystem::Instance().SetEmojiStatus(bVal);
	return Py_BuildNone();
}

PyObject* systemGetEmojiStatus(PyObject* poSelf, PyObject* poArgs)
{
	return Py_BuildValue("i", CPythonSystem::Instance().GetEmojiStatus() ? 1 : 0);
}
#endif

#ifdef ENABLE_EVENT_MANAGER
PyObject* systemSetEventIconShow(PyObject* poSelf, PyObject* poArgs)
{
	bool bVal;
	if (!PyTuple_GetBoolean(poArgs, 0, &bVal))
		return Py_BuildException();
	CPythonSystem::Instance().SetEventIconShow(bVal);
	return Py_BuildNone();
}

PyObject* systemIsEventIconShow(PyObject* poSelf, PyObject* poArgs)
{
	return Py_BuildValue("i", CPythonSystem::Instance().IsEventIconShow() ? 1 : 0);
}
#endif

#ifdef ENABLE_ANIMATION_SELECT
PyObject* systemSetAnimation(PyObject* poSelf, PyObject* poArgs)
{
	int iFlag;
	if (!PyTuple_GetInteger(poArgs, 0, &iFlag))
		return Py_BuildException();
	CPythonSystem::Instance().SetAnimation(iFlag);
	return Py_BuildNone();
}

PyObject* systemGetCurrentAnimation(PyObject* poSelf, PyObject* poArgs)
{
	return Py_BuildValue("i", CPythonSystem::Instance().GetAnimation());
}
#endif

#ifdef STONE_SCALE
PyObject* systemGetScaleStone(PyObject* poSelf, PyObject* poArgs)
{
	return Py_BuildValue("f", CPythonSystem::Instance().GetStoneScale());
}

PyObject* systemSetScaleStone(PyObject* poSelf, PyObject* poArgs)
{
	float fScale;
	if (!PyTuple_GetFloat(poArgs, 0, &fScale))
		return Py_BuildException();

	CPythonSystem::Instance().SetStoneScale(fScale);
	return Py_BuildNone();
}
#endif

#ifdef BOSS_SCALE_SYSTEM
PyObject* systemGetBossScale(PyObject* poSelf, PyObject* poArgs)
{
	return Py_BuildValue("f", CPythonSystem::Instance().GetBossScale());
}

PyObject* systemSetBossScale(PyObject* poSelf, PyObject* poArgs)
{
	float fScale;
	if (!PyTuple_GetFloat(poArgs, 0, &fScale))
		return Py_BuildException();

	CPythonSystem::Instance().SetBossScale(fScale);
	return Py_BuildNone();
}
#endif

#ifdef ENABLE_RAINBOW_WEAPON_TRACE
PyObject* systemIsWeaponTraceRainbow(PyObject* poSelf, PyObject* poArgs)
{
	return Py_BuildValue("i", CPythonSystem::Instance().IsWeaponTraceRainbow() ? 1 : 0);
}

PyObject* systemSetWeaponTraceRainbow(PyObject* poSelf, PyObject* poArgs)
{
	int iFlag;
	if (!PyTuple_GetInteger(poArgs, 0, &iFlag))
		return Py_BuildException();

	CPythonSystem::Instance().SetWeaponTraceRainbow(iFlag == 1);
	return Py_BuildNone();
}

PyObject* systemIsWindowed(PyObject* poSelf, PyObject* poArgs)
{
	return Py_BuildValue("i", CPythonSystem::Instance().IsWindowed() ? 1 : 0);
}

PyObject* systemSetWindowed(PyObject* poSelf, PyObject* poArgs)
{
	int iFlag;
	if (!PyTuple_GetInteger(poArgs, 0, &iFlag))
		return Py_BuildException();

	CPythonSystem::Instance().SetWindowed(iFlag == 1);
	return Py_BuildNone();
}
#endif

#ifdef ENABLE_HIDE_HIGHLIGHT
PyObject* systemIsHighlightShow(PyObject* poSelf, PyObject* poArgs)
{
	return Py_BuildValue("i", CPythonSystem::Instance().IsHighlightShow() ? 1 : 0);
}

PyObject* systemSetHighlightShow(PyObject* poSelf, PyObject* poArgs)
{
	int iFlag;
	if (!PyTuple_GetInteger(poArgs, 0, &iFlag))
		return Py_BuildException();

	CPythonSystem::Instance().SetHighlightShow(iFlag);
	return Py_BuildNone();
}
#endif

PyObject* systemSetInventoryChange(PyObject* poSelf, PyObject* poArgs)
{
	BYTE iIndex;
	if (!PyTuple_GetByte(poArgs, 0, &iIndex))
		return Py_BuildException();
	CPythonSystem::Instance().SetInventoryChange(iIndex);
	return Py_BuildNone();
}

PyObject* systemGetInventoryChange(PyObject* poSelf, PyObject* poArgs)
{
	return Py_BuildValue("i", CPythonSystem::Instance().GetInventoryChange());
}

PyObject* systemSetFogEnvironment(PyObject*/* poSelf*/, PyObject* poArgs)
{
	bool bFlag;
	if (!PyTuple_GetBoolean(poArgs, 0, &bFlag))
	{
		return Py_BuildException();
	}

	CPythonSystem::Instance().SetFogEnvironment(bFlag);
	return Py_BuildNone();
}

PyObject* systemIsFogEnvironment(PyObject*/* poSelf*/, PyObject* poArgs)
{
	return Py_BuildValue("i", CPythonSystem::Instance().IsFogEnvironment());
}

PyObject* systemSetFogDistance(PyObject*/* poSelf*/, PyObject* poArgs)
{
	float fDist;
	if (!PyTuple_GetFloat(poArgs, 0, &fDist))
	{
		return Py_BuildException();
	}

	CPythonSystem::Instance().SetFogDistance(fDist);
	return Py_BuildNone();
}

PyObject* systemGetFogDistance(PyObject*/* poSelf*/, PyObject* poArgs)
{
	return Py_BuildValue("f", CPythonSystem::Instance().GetFogDistance());
}

#ifdef ENABLE_ORIGINS_FPS_SYSTEM
PyObject* systemGetTargetFps(PyObject*/* poSelf*/, PyObject* poArgs)
{
	return Py_BuildValue("i", CPythonSystem::Instance().GetTargetFps());
}

PyObject* systemSetTargetFps(PyObject* poSelf, PyObject* poArgs)
{
	int fps;
	if (!PyTuple_GetInteger(poArgs, 0, &fps))
		return Py_BuildException();

	CPythonSystem::Instance().SetTargetFps(fps);
	return Py_BuildNone();
}
#endif

PyObject* systemSetNightEnvironment(PyObject*/* poSelf*/, PyObject* poArgs)
{
	bool bFlag;
	if (!PyTuple_GetBoolean(poArgs, 0, &bFlag))
	{
		return Py_BuildException();
	}

	CPythonSystem::Instance().SetNightEnvironment(bFlag);
	return Py_BuildNone();
}

PyObject* systemIsNightEnvironment(PyObject*/* poSelf*/, PyObject* poArgs)
{
	return Py_BuildValue("i", CPythonSystem::Instance().IsNightEnvironment());
}

PyObject* systemSetSkyboxIndex(PyObject*/* poSelf*/, PyObject* poArgs)
{
	int iIndex;
	if (!PyTuple_GetInteger(poArgs, 0, &iIndex))
	{
		return Py_BuildException();
	}

	CPythonSystem::Instance().SetSkyboxIndex(iIndex);
	return Py_BuildNone();
}

PyObject* systemGetSkyboxIndex(PyObject*/* poSelf*/, PyObject* poArgs)
{
	return Py_BuildValue("i", CPythonSystem::Instance().GetSkyboxIndex());
}

PyObject* systemSetSkyModus(PyObject*/* poSelf*/, PyObject* poArgs)
{
	int iMode;
	if (!PyTuple_GetInteger(poArgs, 0, &iMode))
	{
		return Py_BuildException();
	}

	CPythonSystem::Instance().SetSkyModus(iMode);
	return Py_BuildNone();
}

PyObject* systemGetSkyModus(PyObject*/* poSelf*/, PyObject* poArgs)
{
	return Py_BuildValue("i", CPythonSystem::Instance().GetSkyModus());
}

PyObject* systemSetSnowingEnvironment(PyObject*/* poSelf*/, PyObject* poArgs)
{
	bool bFlag;
	if (!PyTuple_GetBoolean(poArgs, 0, &bFlag))
	{
		return Py_BuildException();
	}

	CPythonSystem::Instance().SetSnowingEnvironment(bFlag);
	return Py_BuildNone();
}

PyObject* systemIsSnowingEnvironment(PyObject*/* poSelf*/, PyObject* poArgs)
{
	return Py_BuildValue("i", CPythonSystem::Instance().IsSnowingEnvironment());
}

PyObject* systemSetSnowTerrainTexture(PyObject*/* poSelf*/, PyObject* poArgs)
{
	bool bFlag;
	if (!PyTuple_GetBoolean(poArgs, 0, &bFlag))
	{
		return Py_BuildException();
	}

	CPythonSystem::Instance().SetSnowTerrainTexture(bFlag);
	return Py_BuildNone();
}

PyObject* systemIsSnowTerrainTexture(PyObject*/* poSelf*/, PyObject* poArgs)
{
	return Py_BuildValue("i", CPythonSystem::Instance().IsSnowTerrainTexture());
}

PyObject* systemSetShadowLevel(PyObject*/* poSelf*/, PyObject* poArgs)
{
	BYTE bLevel;
	if (!PyTuple_GetByte(poArgs, 0, &bLevel))
		return Py_BuildException();

	return Py_BuildValue("b", CPythonSystem::Instance().SetShadowLevel(bLevel));
}

PyObject* systemGetShadowLevel(PyObject*/* poSelf*/, PyObject* poArgs)
{
	return Py_BuildValue("i", CPythonSystem::Instance().GetShadowLevel());
}

#ifdef AETHERUM2_SYSTEM_GRAFIC
PyObject* systemSetGraphicsEnabled(PyObject*/* poSelf*/, PyObject* poArgs)
{
	BYTE bEnable;
	if (!PyTuple_GetByte(poArgs, 0, &bEnable))
		return Py_BuildException();

	CPythonSystem::Instance().SetGraphicsEnabled(bEnable != 0);
	return Py_BuildNone();
}

PyObject* systemIsGraphicsEnabled(PyObject*/* poSelf*/, PyObject* poArgs)
{
	return Py_BuildValue("i", CPythonSystem::Instance().IsGraphicsEnabled() ? 1 : 0);
}
#endif

PyObject* systemGetWaterShaderEnable(PyObject* poSelf, PyObject* poArgs)
{
	return Py_BuildValue("i", CPythonSystem::Instance().GetWaterShaderEnable() ? 1 : 0);
}

PyObject* systemSetWaterShaderEnable(PyObject* poSelf, PyObject* poArgs)
{
	int iFlag;
	if (!PyTuple_GetInteger(poArgs, 0, &iFlag))
		return Py_BuildException();
	CPythonSystem::Instance().SetWaterShaderEnable(iFlag != 0);
	return Py_BuildNone();
}

PyObject* systemGetGlowLightingReflection(PyObject* poSelf, PyObject* poArgs)
{
	return Py_BuildValue("i", CPythonSystem::Instance().GetGlowLightingReflection() ? 1 : 0);
}

PyObject* systemSetGlowLightingReflection(PyObject* poSelf, PyObject* poArgs)
{
	int iFlag;
	if (!PyTuple_GetInteger(poArgs, 0, &iFlag))
		return Py_BuildException();
	CPythonSystem::Instance().SetGlowLightingReflection(iFlag != 0);
	return Py_BuildNone();
}

PyObject* systemGetTerrainNormalMapEnable(PyObject* poSelf, PyObject* poArgs)
{
	return Py_BuildValue("i", CPythonSystem::Instance().GetTerrainNormalMapEnable() ? 1 : 0);
}

PyObject* systemSetTerrainNormalMapEnable(PyObject* poSelf, PyObject* poArgs)
{
	int iFlag;
	if (!PyTuple_GetInteger(poArgs, 0, &iFlag))
		return Py_BuildException();
	CPythonSystem::Instance().SetTerrainNormalMapEnable(iFlag != 0);
	return Py_BuildNone();
}

PyObject* systemGetTerrainNormalStrength(PyObject* poSelf, PyObject* poArgs)
{
	return Py_BuildValue("f", CPythonSystem::Instance().GetTerrainNormalStrength());
}

PyObject* systemSetTerrainNormalStrength(PyObject* poSelf, PyObject* poArgs)
{
	float fStrength;
	if (!PyTuple_GetFloat(poArgs, 0, &fStrength))
		return Py_BuildException();
	CPythonSystem::Instance().SetTerrainNormalStrength(fStrength);
	return Py_BuildNone();
}

PyObject* systemGetTreeNormalStrength(PyObject* poSelf, PyObject* poArgs)
{
	return Py_BuildValue("f", CPythonSystem::Instance().GetTreeNormalStrength());
}

PyObject* systemSetTreeNormalStrength(PyObject* poSelf, PyObject* poArgs)
{
	float fStrength;
	if (!PyTuple_GetFloat(poArgs, 0, &fStrength))
		return Py_BuildException();
	CPythonSystem::Instance().SetTreeNormalStrength(fStrength);
	return Py_BuildNone();
}

PyObject* systemGetTerrainLightScale(PyObject* poSelf, PyObject* poArgs)
{
	return Py_BuildValue("f", CPythonSystem::Instance().GetTerrainLightScale());
}

PyObject* systemSetTerrainLightScale(PyObject* poSelf, PyObject* poArgs)
{
	float fScale;
	if (!PyTuple_GetFloat(poArgs, 0, &fScale))
		return Py_BuildException();
	CPythonSystem::Instance().SetTerrainLightScale(fScale);
	return Py_BuildNone();
}

PyObject* systemGetSpecularLightPower(PyObject* poSelf, PyObject* poArgs)
{
	return Py_BuildValue("f", CPythonSystem::Instance().GetSpecularLightPower());
}

PyObject* systemSetSpecularLightPower(PyObject* poSelf, PyObject* poArgs)
{
	float fPower;
	if (!PyTuple_GetFloat(poArgs, 0, &fPower))
		return Py_BuildException();
	CPythonSystem::Instance().SetSpecularLightPower(fPower);
	return Py_BuildNone();
}

PyObject* systemGetShadowOpacity(PyObject* poSelf, PyObject* poArgs)
{
	return Py_BuildValue("f", CPythonSystem::Instance().GetShadowOpacity());
}

PyObject* systemSetShadowOpacity(PyObject* poSelf, PyObject* poArgs)
{
	float fOpacity;
	if (!PyTuple_GetFloat(poArgs, 0, &fOpacity))
		return Py_BuildException();
	CPythonSystem::Instance().SetShadowOpacity(fOpacity);
	return Py_BuildNone();
}

PyObject* systemGetLeafShadowOpacity(PyObject* poSelf, PyObject* poArgs)
{
	return Py_BuildValue("f", CPythonSystem::Instance().GetLeafShadowOpacity());
}

PyObject* systemSetLeafShadowOpacity(PyObject* poSelf, PyObject* poArgs)
{
	float fOpacity;
	if (!PyTuple_GetFloat(poArgs, 0, &fOpacity))
		return Py_BuildException();
	CPythonSystem::Instance().SetLeafShadowOpacity(fOpacity);
	return Py_BuildNone();
}

PyObject* systemGetPuddleReflectOpacity(PyObject* poSelf, PyObject* poArgs)
{
	return Py_BuildValue("f", CPythonSystem::Instance().GetPuddleReflectOpacity());
}

PyObject* systemSetPuddleReflectOpacity(PyObject* poSelf, PyObject* poArgs)
{
	float fOpacity;
	if (!PyTuple_GetFloat(poArgs, 0, &fOpacity))
		return Py_BuildException();
	CPythonSystem::Instance().SetPuddleReflectOpacity(fOpacity);
	return Py_BuildNone();
}

PyObject* systemGetPuddleEnable(PyObject* poSelf, PyObject* poArgs)
{
	return Py_BuildValue("f", CPythonSystem::Instance().GetPuddleEnable());
}

PyObject* systemSetPuddleEnable(PyObject* poSelf, PyObject* poArgs)
{
	float fEnable;
	if (!PyTuple_GetFloat(poArgs, 0, &fEnable))
		return Py_BuildException();
	CPythonSystem::Instance().SetPuddleEnable(fEnable);
	return Py_BuildNone();
}

PyObject* systemGetWaterReflectOpacity(PyObject* poSelf, PyObject* poArgs)
{
	return Py_BuildValue("f", CPythonSystem::Instance().GetWaterReflectOpacity());
}

PyObject* systemSetWaterReflectOpacity(PyObject* poSelf, PyObject* poArgs)
{
	float fOpacity;
	if (!PyTuple_GetFloat(poArgs, 0, &fOpacity))
		return Py_BuildException();
	CPythonSystem::Instance().SetWaterReflectOpacity(fOpacity);
	return Py_BuildNone();
}

PyObject* systemGetWaterReflectEnable(PyObject* poSelf, PyObject* poArgs)
{
	return Py_BuildValue("f", CPythonSystem::Instance().GetWaterReflectEnable());
}

PyObject* systemSetWaterReflectEnable(PyObject* poSelf, PyObject* poArgs)
{
	float fEnable;
	if (!PyTuple_GetFloat(poArgs, 0, &fEnable))
		return Py_BuildException();
	CPythonSystem::Instance().SetWaterReflectEnable(fEnable);
	return Py_BuildNone();
}

PyObject* systemGetWaterWaveIntensity(PyObject* poSelf, PyObject* poArgs)
{
	return Py_BuildValue("f", CPythonSystem::Instance().GetWaterWaveIntensity());
}

PyObject* systemSetWaterWaveIntensity(PyObject* poSelf, PyObject* poArgs)
{
	float fIntensity;
	if (!PyTuple_GetFloat(poArgs, 0, &fIntensity))
		return Py_BuildException();
	CPythonSystem::Instance().SetWaterWaveIntensity(fIntensity);
	return Py_BuildNone();
}

PyObject* systemGetWaterColorContrast(PyObject* poSelf, PyObject* poArgs)
{
	return Py_BuildValue("f", CPythonSystem::Instance().GetWaterColorContrast());
}

PyObject* systemSetWaterColorContrast(PyObject* poSelf, PyObject* poArgs)
{
	float fContrast;
	if (!PyTuple_GetFloat(poArgs, 0, &fContrast))
		return Py_BuildException();
	CPythonSystem::Instance().SetWaterColorContrast(fContrast);
	return Py_BuildNone();
}

PyObject* systemGetWaterColorTint(PyObject* poSelf, PyObject* poArgs)
{
	return Py_BuildValue("f", CPythonSystem::Instance().GetWaterColorTint());
}

PyObject* systemSetWaterColorTint(PyObject* poSelf, PyObject* poArgs)
{
	float fTint;
	if (!PyTuple_GetFloat(poArgs, 0, &fTint))
		return Py_BuildException();
	CPythonSystem::Instance().SetWaterColorTint(fTint);
	return Py_BuildNone();
}

PyObject* systemGetGrassDensity(PyObject* poSelf, PyObject* poArgs)
{
	return Py_BuildValue("f", CPythonSystem::Instance().GetGrassDensity());
}

PyObject* systemSetGrassDensity(PyObject* poSelf, PyObject* poArgs)
{
	float fDensity;
	if (!PyTuple_GetFloat(poArgs, 0, &fDensity))
		return Py_BuildException();
	CPythonSystem::Instance().SetGrassDensity(fDensity);
	return Py_BuildNone();
}

PyObject* systemGetGrassViewDistance(PyObject* poSelf, PyObject* poArgs)
{
	return Py_BuildValue("f", CPythonSystem::Instance().GetGrassViewDistance());
}

PyObject* systemSetGrassViewDistance(PyObject* poSelf, PyObject* poArgs)
{
	float fDistance;
	if (!PyTuple_GetFloat(poArgs, 0, &fDistance))
		return Py_BuildException();
	CPythonSystem::Instance().SetGrassViewDistance(fDistance);
	return Py_BuildNone();
}

PyObject* systemGetGrassHeight(PyObject* poSelf, PyObject* poArgs)
{
	return Py_BuildValue("f", CPythonSystem::Instance().GetGrassHeight());
}

PyObject* systemSetGrassHeight(PyObject* poSelf, PyObject* poArgs)
{
	float fHeight;
	if (!PyTuple_GetFloat(poArgs, 0, &fHeight))
		return Py_BuildException();
	CPythonSystem::Instance().SetGrassHeight(fHeight);
	return Py_BuildNone();
}

PyObject* systemGetGrassEnable(PyObject* poSelf, PyObject* poArgs)
{
	return Py_BuildValue("f", CPythonSystem::Instance().GetGrassEnable());
}

PyObject* systemSetGrassEnable(PyObject* poSelf, PyObject* poArgs)
{
	float fEnable;
	if (!PyTuple_GetFloat(poArgs, 0, &fEnable))
		return Py_BuildException();
	CPythonSystem::Instance().SetGrassEnable(fEnable);
	return Py_BuildNone();
}

PyObject* systemGetBloomEnabled(PyObject* poSelf, PyObject* poArgs)
{
	return Py_BuildValue("i", CPythonSystem::Instance().GetBloomEnabled() ? 1 : 0);
}

PyObject* systemSetBloomEnabled(PyObject* poSelf, PyObject* poArgs)
{
	int iFlag;
	if (!PyTuple_GetInteger(poArgs, 0, &iFlag))
		return Py_BuildException();
	CPythonSystem::Instance().SetBloomEnabled(iFlag != 0);
	return Py_BuildNone();
}

PyObject* systemGetBloomIntensity(PyObject* poSelf, PyObject* poArgs)
{
	return Py_BuildValue("f", CPythonSystem::Instance().GetBloomIntensity());
}

PyObject* systemSetBloomIntensity(PyObject* poSelf, PyObject* poArgs)
{
	float fIntensity;
	if (!PyTuple_GetFloat(poArgs, 0, &fIntensity))
		return Py_BuildException();
	CPythonSystem::Instance().SetBloomIntensity(fIntensity);
	return Py_BuildNone();
}

PyObject* systemGetGodRaysEnabled(PyObject* poSelf, PyObject* poArgs)
{
	return Py_BuildValue("i", CPythonSystem::Instance().GetGodRaysEnabled() ? 1 : 0);
}

PyObject* systemSetGodRaysEnabled(PyObject* poSelf, PyObject* poArgs)
{
	int iFlag;
	if (!PyTuple_GetInteger(poArgs, 0, &iFlag))
		return Py_BuildException();
	CPythonSystem::Instance().SetGodRaysEnabled(iFlag != 0);
	return Py_BuildNone();
}

PyObject* systemGetGodRaysIntensity(PyObject* poSelf, PyObject* poArgs)
{
	return Py_BuildValue("f", CPythonSystem::Instance().GetGodRaysIntensity());
}

PyObject* systemSetGodRaysIntensity(PyObject* poSelf, PyObject* poArgs)
{
	float fIntensity;
	if (!PyTuple_GetFloat(poArgs, 0, &fIntensity))
		return Py_BuildException();
	CPythonSystem::Instance().SetGodRaysIntensity(fIntensity);
	return Py_BuildNone();
}

PyObject* systemGetSSAOEnabled(PyObject* poSelf, PyObject* poArgs)
{
	return Py_BuildValue("i", CPythonSystem::Instance().GetSSAOEnabled() ? 1 : 0);
}

PyObject* systemSetSSAOEnabled(PyObject* poSelf, PyObject* poArgs)
{
	int iFlag;
	if (!PyTuple_GetInteger(poArgs, 0, &iFlag))
		return Py_BuildException();
	CPythonSystem::Instance().SetSSAOEnabled(iFlag != 0);
	CPythonSystem::Instance().SaveConfig();
	return Py_BuildNone();
}

PyObject* systemGetSSAOIntensity(PyObject* poSelf, PyObject* poArgs)
{
	return Py_BuildValue("f", CPythonSystem::Instance().GetSSAOIntensity());
}

PyObject* systemSetSSAOIntensity(PyObject* poSelf, PyObject* poArgs)
{
	float fIntensity;
	if (!PyTuple_GetFloat(poArgs, 0, &fIntensity))
		return Py_BuildException();
	CPythonSystem::Instance().SetSSAOIntensity(fIntensity);
	CPythonSystem::Instance().SaveConfig();
	return Py_BuildNone();
}

#ifdef AET2_BLOOD_EFFECT
PyObject* systemGetBloodLevel(PyObject* poSelf, PyObject* poArgs)
{
	return Py_BuildValue("i", CPythonSystem::Instance().GetBloodLevel());
}

PyObject* systemSetBloodLevel(PyObject* poSelf, PyObject* poArgs)
{
	int iLevel;
	if (!PyTuple_GetInteger(poArgs, 0, &iLevel))
		return Py_BuildException();
	CPythonSystem::Instance().SetBloodLevel(iLevel);
	return Py_BuildNone();
}
#endif

#ifdef ENABLE_FONT_SELECT
PyObject* systemSetFontType(PyObject* poSelf, PyObject* poArgs)
{
	int iFlag;
	if (!PyTuple_GetInteger(poArgs, 0, &iFlag))
		return Py_BuildException();
	CPythonSystem::Instance().SetFontType(iFlag);
	return Py_BuildNone();
}

PyObject* systemGetFontType(PyObject* poSelf, PyObject* poArgs)
{
	return Py_BuildValue("i", CPythonSystem::Instance().GetFontType());
}

PyObject* systemSetFontSize(PyObject* poSelf, PyObject* poArgs)
{
	int iSize;
	if (!PyTuple_GetInteger(poArgs, 0, &iSize))
		return Py_BuildException();
	CPythonSystem::Instance().SetFontSize(iSize);
	return Py_BuildNone();
}

PyObject* systemGetFontSize(PyObject* poSelf, PyObject* poArgs)
{
	return Py_BuildValue("i", CPythonSystem::Instance().GetFontSize());
}

PyObject* systemSetFontStyle(PyObject* poSelf, PyObject* poArgs)
{
	int iStyle;
	if (!PyTuple_GetInteger(poArgs, 0, &iStyle))
		return Py_BuildException();
	CPythonSystem::Instance().SetFontStyle(iStyle);
	return Py_BuildNone();
}

PyObject* systemGetFontStyle(PyObject* poSelf, PyObject* poArgs)
{
	return Py_BuildValue("i", CPythonSystem::Instance().GetFontStyle());
}
#endif

#ifdef ENABLE_SETTING_COLOR
PyObject* systemSetColorBrightness(PyObject* poSelf, PyObject* poArgs)
{
	float fValue;
	if (!PyTuple_GetFloat(poArgs, 0, &fValue))
		return Py_BuildException();
	CPythonSystem::Instance().SetColorBrightness(fValue);
	return Py_BuildNone();
}

PyObject* systemGetColorBrightness(PyObject* poSelf, PyObject* poArgs)
{
	return Py_BuildValue("f", CPythonSystem::Instance().GetColorBrightness());
}

PyObject* systemSetColorSaturation(PyObject* poSelf, PyObject* poArgs)
{
	float fValue;
	if (!PyTuple_GetFloat(poArgs, 0, &fValue))
		return Py_BuildException();
	CPythonSystem::Instance().SetColorSaturation(fValue);
	return Py_BuildNone();
}

PyObject* systemGetColorSaturation(PyObject* poSelf, PyObject* poArgs)
{
	return Py_BuildValue("f", CPythonSystem::Instance().GetColorSaturation());
}

PyObject* systemSetColorContrast(PyObject* poSelf, PyObject* poArgs)
{
	float fValue;
	if (!PyTuple_GetFloat(poArgs, 0, &fValue))
		return Py_BuildException();
	CPythonSystem::Instance().SetColorContrast(fValue);
	return Py_BuildNone();
}

PyObject* systemGetColorContrast(PyObject* poSelf, PyObject* poArgs)
{
	return Py_BuildValue("f", CPythonSystem::Instance().GetColorContrast());
}

PyObject* systemSetColorHue(PyObject* poSelf, PyObject* poArgs)
{
	float fValue;
	if (!PyTuple_GetFloat(poArgs, 0, &fValue))
		return Py_BuildException();
	CPythonSystem::Instance().SetColorHue(fValue);
	return Py_BuildNone();
}

PyObject* systemGetColorHue(PyObject* poSelf, PyObject* poArgs)
{
	return Py_BuildValue("f", CPythonSystem::Instance().GetColorHue());
}

PyObject* systemSetColorVibrance(PyObject* poSelf, PyObject* poArgs)
{
	float fValue;
	if (!PyTuple_GetFloat(poArgs, 0, &fValue))
		return Py_BuildException();
	CPythonSystem::Instance().SetColorVibrance(fValue);
	return Py_BuildNone();
}

PyObject* systemGetColorVibrance(PyObject* poSelf, PyObject* poArgs)
{
	return Py_BuildValue("f", CPythonSystem::Instance().GetColorVibrance());
}

PyObject* systemSetColorSharpness(PyObject* poSelf, PyObject* poArgs)
{
	float fValue;
	if (!PyTuple_GetFloat(poArgs, 0, &fValue))
		return Py_BuildException();
	CPythonSystem::Instance().SetColorSharpness(fValue);
	return Py_BuildNone();
}

PyObject* systemGetColorSharpness(PyObject* poSelf, PyObject* poArgs)
{
	return Py_BuildValue("f", CPythonSystem::Instance().GetColorSharpness());
}
#endif

// Wind Settings
PyObject* systemSetEnvWindStrength(PyObject* poSelf, PyObject* poArgs)
{
	float fValue;
	if (!PyTuple_GetFloat(poArgs, 0, &fValue))
		return Py_BuildException();
	CPythonSystem::Instance().SetEnvWindStrength(fValue);
	CPythonSystem::Instance().ApplyWindStrength();
	return Py_BuildNone();
}

PyObject* systemGetEnvWindStrength(PyObject* poSelf, PyObject* poArgs)
{
	return Py_BuildValue("f", CPythonSystem::Instance().GetEnvWindStrength());
}

PyObject* systemSetTreeWindMultiplier(PyObject* poSelf, PyObject* poArgs)
{
	float fValue;
	if (!PyTuple_GetFloat(poArgs, 0, &fValue))
		return Py_BuildException();
	CPythonSystem::Instance().SetTreeWindMultiplier(fValue);
	CPythonSystem::Instance().ApplyWindStrength();
	return Py_BuildNone();
}

PyObject* systemGetTreeWindMultiplier(PyObject* poSelf, PyObject* poArgs)
{
	return Py_BuildValue("f", CPythonSystem::Instance().GetTreeWindMultiplier());
}

#ifdef ENABLE_ADVANCED_GAME_OPTIONS
PyObject* systemGetMSAALevel(PyObject* poSelf, PyObject* poArgs)
{
	return Py_BuildValue("i", CPythonSystem::Instance().GetMSAALevel());
}

PyObject* systemSetMSAALevel(PyObject* poSelf, PyObject* poArgs)
{
	BYTE level;
	if (!PyTuple_GetByte(poArgs, 0, &level))
		return Py_BuildException();
	CPythonSystem::Instance().SetMSAALevel(level);
	CPythonSystem::Instance().ApplyMSAALive();
	CPythonSystem::Instance().ApplyRuntimeGraphicsSettings();
	CPythonSystem::Instance().SaveConfig();
	return Py_BuildNone();
}


PyObject* systemGetSMAAEnable(PyObject* poSelf, PyObject* poArgs)
{
	return Py_BuildValue("i", CPythonSystem::Instance().GetSMAAEnable());
}

PyObject* systemSetSMAAEnable(PyObject* poSelf, PyObject* poArgs)
{
	BYTE v;
	if (!PyTuple_GetByte(poArgs, 0, &v))
		return Py_BuildException();
	CPythonSystem::Instance().SetSMAAEnable(v);
	CPythonSystem::Instance().ApplyRuntimeGraphicsSettings();  // takes effect immediately
	CPythonSystem::Instance().SaveConfig();
	return Py_BuildNone();
}

PyObject* systemGetGPUSelection(PyObject* poSelf, PyObject* poArgs)
{
	return Py_BuildValue("i", CPythonSystem::Instance().GetGPUSelection());
}

PyObject* systemSetGPUSelection(PyObject* poSelf, PyObject* poArgs)
{
	BYTE sel;
	if (!PyTuple_GetByte(poArgs, 0, &sel))
		return Py_BuildException();
	CPythonSystem::Instance().SetGPUSelection(sel);
	CPythonSystem::Instance().SaveConfig();
	return Py_BuildNone();
}

PyObject* systemIsVSync(PyObject* poSelf, PyObject* poArgs)
{
	return Py_BuildValue("i", CPythonSystem::Instance().IsVSync() ? 1 : 0);
}

PyObject* systemSetVSync(PyObject* poSelf, PyObject* poArgs)
{
	BYTE bEnable;
	if (!PyTuple_GetByte(poArgs, 0, &bEnable))
		return Py_BuildException();
	CPythonSystem::Instance().SetVSync(bEnable != 0);
	return Py_BuildNone();
}

PyObject* systemGetAnisotropicLevel(PyObject* poSelf, PyObject* poArgs)
{
	return Py_BuildValue("i", CPythonSystem::Instance().GetAnisotropicLevel());
}

PyObject* systemSetAnisotropicLevel(PyObject* poSelf, PyObject* poArgs)
{
	BYTE level;
	if (!PyTuple_GetByte(poArgs, 0, &level))
		return Py_BuildException();
	CPythonSystem::Instance().SetAnisotropicLevel(level);
	CPythonSystem::Instance().ApplyAnisotropicFiltering();
	CPythonSystem::Instance().SaveConfig();
	return Py_BuildNone();
}

PyObject* systemGetDoFEnable(PyObject* poSelf, PyObject* poArgs)
{
	return Py_BuildValue("i", CPythonSystem::Instance().GetDoFEnable());
}

PyObject* systemSetDoFEnable(PyObject* poSelf, PyObject* poArgs)
{
	BYTE v;
	if (!PyTuple_GetByte(poArgs, 0, &v))
		return Py_BuildException();
	CPythonSystem::Instance().SetDoFEnable(v);
	CPythonSystem::Instance().ApplyRuntimeGraphicsSettings();  // takes effect live
	CPythonSystem::Instance().SaveConfig();
	return Py_BuildNone();
}

PyObject* systemGetDoFDensity(PyObject* poSelf, PyObject* poArgs)
{
	return Py_BuildValue("f", CPythonSystem::Instance().GetDoFDensity());
}

PyObject* systemSetDoFDensity(PyObject* poSelf, PyObject* poArgs)
{
	float v;
	if (!PyTuple_GetFloat(poArgs, 0, &v))
		return Py_BuildException();
	CPythonSystem::Instance().SetDoFDensity(v);
	CPythonSystem::Instance().SaveConfig();
	return Py_BuildNone();
}

PyObject* systemGetTextureFilter(PyObject* poSelf, PyObject* poArgs)
{
	return Py_BuildValue("i", CPythonSystem::Instance().GetTextureFilter());
}

PyObject* systemSetTextureFilter(PyObject* poSelf, PyObject* poArgs)
{
	BYTE v;
	if (!PyTuple_GetByte(poArgs, 0, &v))
		return Py_BuildException();
	CPythonSystem::Instance().SetTextureFilter(v);
	CPythonSystem::Instance().ApplyAnisotropicFiltering();  // same apply path, takes effect live
	CPythonSystem::Instance().SaveConfig();
	return Py_BuildNone();
}

PyObject* systemGetTextureQuality(PyObject* poSelf, PyObject* poArgs)
{
	return Py_BuildValue("i", CPythonSystem::Instance().GetTextureQuality());
}

PyObject* systemSetTextureQuality(PyObject* poSelf, PyObject* poArgs)
{
	BYTE level;
	if (!PyTuple_GetByte(poArgs, 0, &level))
		return Py_BuildException();
	CPythonSystem::Instance().SetTextureQuality(level);
	CPythonSystem::Instance().SaveConfig();
	return Py_BuildNone();
}

PyObject* systemGetRenderPreset(PyObject* poSelf, PyObject* poArgs)
{
	return Py_BuildValue("i", CPythonSystem::Instance().GetRenderPreset());
}

PyObject* systemSetRenderPreset(PyObject* poSelf, PyObject* poArgs)
{
	BYTE preset;
	if (!PyTuple_GetByte(poArgs, 0, &preset))
		return Py_BuildException();
	CPythonSystem::Instance().SetRenderPreset(preset);
	return Py_BuildNone();
}

PyObject* systemGetGPUAdapterCount(PyObject* poSelf, PyObject* poArgs)
{
	return Py_BuildValue("i", (int)CPythonSystem::Instance().GetGPUAdapterCount());
}

PyObject* systemGetGPUAdapterName(PyObject* poSelf, PyObject* poArgs)
{
	int index;
	if (!PyTuple_GetInteger(poArgs, 0, &index))
		return Py_BuildException();
	char szName[256];
	if (!CPythonSystem::Instance().GetGPUAdapterName((UINT)index, szName, sizeof(szName)))
		return Py_BuildValue("s", "");
	return Py_BuildValue("s", szName);
}

PyObject* systemIsGPUAdapterIntegrated(PyObject* poSelf, PyObject* poArgs)
{
	int index;
	if (!PyTuple_GetInteger(poArgs, 0, &index))
		return Py_BuildException();
	return Py_BuildValue("i", CPythonSystem::Instance().IsGPUAdapterIntegrated((UINT)index) ? 1 : 0);
}

PyObject* systemGetDetectedGPUName(PyObject* poSelf, PyObject* poArgs)
{
	const UINT idx = CPythonSystem::Instance().ResolveGPUAdapterIndex();
	char szName[256];
	if (!CPythonSystem::Instance().GetGPUAdapterName(idx, szName, sizeof(szName)))
		return Py_BuildValue("s", "");
	return Py_BuildValue("s", szName);
}
#endif

void initsystemSetting()
{
	static PyMethodDef s_methods[] =
	{
		{ "GetWidth",					systemGetWidth,					METH_VARARGS },
		{ "GetHeight",					systemGetHeight,				METH_VARARGS },

		{ "SetInterfaceHandler",		systemSetInterfaceHandler,		METH_VARARGS },
		{ "DestroyInterfaceHandler",	systemDestroyInterfaceHandler,	METH_VARARGS },
		{ "ReserveResource",			systemReserveResource,			METH_VARARGS },

		{ "isInterfaceConfig",			systemisInterfaceConfig,		METH_VARARGS },
		{ "SaveWindowStatus",			systemSaveWindowStatus,			METH_VARARGS },
		{ "GetWindowStatus",			systemGetWindowStatus,			METH_VARARGS },

		{ "GetResolutionCount",			systemGetResolutionCount,		METH_VARARGS },
		{ "GetFrequencyCount",			systemGetFrequencyCount,		METH_VARARGS },

		{ "GetCurrentResolution",		systemGetCurrentResolution,		METH_VARARGS },

		{ "GetResolution",				systemGetResolution,			METH_VARARGS },
		{ "GetFrequency",				systemGetFrequency,				METH_VARARGS },

		{ "ApplyConfig",				systemApplyConfig,				METH_VARARGS },
		{ "SetConfig",					systemSetConfig,				METH_VARARGS },
		{ "SaveConfig",					systemSaveConfig,				METH_VARARGS },
		{ "GetConfig",					systemGetConfig,				METH_VARARGS },

		{ "SetSaveID",					systemSetSaveID,				METH_VARARGS },
		{ "isSaveID",					systemisSaveID,					METH_VARARGS },
		{ "GetSaveID",					systemGetSaveID,				METH_VARARGS },

		{ "GetMusicVolume",				systemGetMusicVolume,			METH_VARARGS },
		{ "GetSoundVolume",				systemGetSoundVolume,			METH_VARARGS },

		{ "SetMusicVolume",				systemSetMusicVolume,			METH_VARARGS },
		{ "SetSoundVolumef",			systemSetSoundVolumef,			METH_VARARGS },
		{ "IsSoftwareCursor",			systemIsSoftwareCursor,			METH_VARARGS },

		{ "SetViewChatFlag",			systemSetViewChatFlag,			METH_VARARGS },
		{ "IsViewChat",					systemIsViewChat,				METH_VARARGS },
		{ "SetViewDropInfo",			systemSetViewDropInfo,			METH_VARARGS },
		{ "IsViewDropInfo",				systemIsViewDropInfo,			METH_VARARGS },

#ifdef ENABLE_DROPINFO_REWORK
		{ "SetDropInfomation",			systemSetDropInfomation,		METH_VARARGS },
		{ "GetDropInfomation",			systemGetDropInfomation,		METH_VARARGS },
		{ "SetShowYang",				systemSetShowYang,				METH_VARARGS },
		{ "IsShowYang",					systemIsShowYang,				METH_VARARGS },
#endif

		{ "SetAlwaysShowNameFlag",		systemSetAlwaysShowNameFlag,	METH_VARARGS },
		{ "IsAlwaysShowName",			systemIsAlwaysShowName,			METH_VARARGS },

		{ "SetShowDamageFlag",			systemSetShowDamageFlag,		METH_VARARGS },
		{ "IsShowDamage",				systemIsShowDamage,				METH_VARARGS },

		{ "SetShowSalesTextFlag",		systemSetShowSalesTextFlag,		METH_VARARGS },
		{ "IsShowSalesText",			systemIsShowSalesText,			METH_VARARGS },
		{"SetShowOutlineFlag",			systemSetShowOutlineFlag,		METH_VARARGS},
		{"IsShowOutline",				systemIsShowOutline,			METH_VARARGS},
#ifdef ENABLE_ENTITY_OUTLINE
		{"SetEntityOutlineFlag",		systemSetEntityOutlineFlag,		METH_VARARGS},
		{"IsEntityOutline",				systemIsEntityOutline,			METH_VARARGS},
#endif

#ifdef WJ_SHOW_MOB_INFO
		{ "IsShowMobAIFlag",			systemIsShowMobAIFlag,			METH_VARARGS },
		{ "SetShowMobAIFlag",			systemSetShowMobAIFlag,			METH_VARARGS },

		{ "IsShowMobLevel",				systemIsShowMobLevel,			METH_VARARGS },
		{ "SetShowMobLevel",			systemSetShowMobLevel,			METH_VARARGS },
#endif

#ifdef ENABLE_ADVANCED_GAME_OPTIONS
		{ "SetQuestIconMode",			systemSetQuestIconMode, METH_VARARGS },
		{ "GetQuestIconMode",			systemGetQuestIconMode, METH_VARARGS },
		{ "SetCountryFlag",			systemSetCountryFlag, METH_VARARGS },
		{ "GetCountryFlag",			systemGetCountryFlag, METH_VARARGS },
		{ "SetAffectIcons",			systemSetAffectIcons, METH_VARARGS },
		{ "GetAffectIcons",			systemGetAffectIcons, METH_VARARGS },
#endif

		{ "GetFOVLevel",                systemGetFOVLevel,                METH_VARARGS },
		{ "SetFOVLevel",                systemSetFOVLevel,                METH_VARARGS },
#ifdef ENABLE_UI_SCALE
		{ "GetUIScale",                 systemGetUIScale,                 METH_VARARGS },
		{ "SetUIScale",                 systemSetUIScale,                 METH_VARARGS },
#endif
#ifdef ENABLE_GRAPHIC_ON_OFF
		{ "SetEffectLevel",                systemSetEffectLevel,                METH_VARARGS },
		{ "GetEffectLevel",                systemGetEffectLevel,                METH_VARARGS },

		{ "GetPetRender",                systemGetPetRender,                METH_VARARGS },
		{ "SetPetRender",                systemSetPetRender,                METH_VARARGS },
		{ "GetMountRender",                systemGetMountRender,                METH_VARARGS },
		{ "SetMountRender",                systemSetMountRender,                METH_VARARGS },
		{ "GetShopRender",                 systemGetShopRender,                 METH_VARARGS },
		{ "SetShopRender",                 systemSetShopRender,                 METH_VARARGS },
		{ "GetShaderCacheEnable",          systemGetShaderCacheEnable,          METH_VARARGS },
		{ "SetShaderCacheEnable",          systemSetShaderCacheEnable,          METH_VARARGS },
		{ "SetShopNameStatus",                systemSetShopNameStatus,                METH_VARARGS },
		{ "GetShopNameStatus",                systemGetShopNameStatus,                METH_VARARGS },
#endif

#ifdef ENABLE_DISCORD_STUFF
		{ "SetStuffMessage",                systemSetStuffMessage,                METH_VARARGS },
		{ "GetStuffMessage",                systemGetStuffMessage,                METH_VARARGS },
#endif
#ifdef ENABLE_TRACK_WINDOW
		{ "SetDungeonTrack",			systemSetDungeonTrack,                METH_VARARGS },
		{ "GetDungeonTrack",			systemGetDungeonTrack,                METH_VARARGS },
		{ "SetBossTrack",                systemSetBossTrack,                METH_VARARGS },
		{ "GetBossTrack",                systemGetBossTrack,                METH_VARARGS },
#endif

#ifdef ENABLE_MAP_OBJECT_OPTIMIZATION
		{ "SetMapObjectDistance",	systemSetMapObjectDistance,                METH_VARARGS },
		{ "GetMapObjectDistance",	systemGetMapObjectDistance,                METH_VARARGS },
#endif
#ifdef ENABLE_IKASHOP_RENEWAL
#ifdef EXTEND_IKASHOP_PRO
		{"GetShopRangeView",			systemGetShopRangeView,			METH_VARARGS },
		{"SetShopRangeView",			systemSetShopRangeView,			METH_VARARGS },
#endif
#endif

		{ "SetDamageScale",                systemSetDamageScale,                METH_VARARGS },
		{ "GetDamageScale",                systemGetDamageScale,                METH_VARARGS },

#ifdef ENABLE_SELECT_DAMAGE_TYPE
		{ "SetDamageType",				systemSetDamageType,			METH_VARARGS },
		{ "GetDamageType",				systemGetDamageType,			METH_VARARGS },
		{ "SetDamageTypeRenewal",		systemSetDamageTypeRenewal,		METH_VARARGS },
		{ "GetDamageTypeRenewal",		systemGetDamageTypeRenewal,		METH_VARARGS },
#endif

#ifdef ENABLE_DAMAGE_TARGET_MODE
		{ "SetDamageTargetMode",		systemSetDamageTargetMode,		METH_VARARGS },
		{ "GetDamageTargetMode",		systemGetDamageTargetMode,		METH_VARARGS },
#endif

#ifdef ENABLE_LOADING_WINDOW_RENEWAL
		{ "SetLoadingWindowType",		systemSetLoadingWindowType,		METH_VARARGS },
		{ "IsLoadingAnimated",			systemIsLoadingAnimated,		METH_VARARGS },
#endif

#ifdef ENABLE_HIDE_TOOLTIP_EMOJI
		{ "SetEmojiStatus",				systemSetEmojiStatus,			METH_VARARGS },
		{ "GetEmojiStatus",				systemGetEmojiStatus,			METH_VARARGS },
#endif

#ifdef ENABLE_EVENT_MANAGER
		{ "SetEventIconShow",			systemSetEventIconShow,			METH_VARARGS },
		{ "IsEventIconShow",			systemIsEventIconShow,			METH_VARARGS },
#endif

#ifdef ENABLE_ANIMATION_SELECT
		{ "SetAnimation",				systemSetAnimation,				METH_VARARGS },
		{ "GetCurrentAnimation",		systemGetCurrentAnimation,		METH_VARARGS },
#endif

#ifdef STONE_SCALE
		{ "GetStoneScale",				systemGetScaleStone,			METH_VARARGS },
		{ "SetStoneScale",				systemSetScaleStone,			METH_VARARGS },
#endif
#ifdef BOSS_SCALE_SYSTEM
		{ "GetBossScale",				systemGetBossScale,				METH_VARARGS },
		{ "SetBossScale",				systemSetBossScale,				METH_VARARGS },
#endif
#ifdef ENABLE_RAINBOW_WEAPON_TRACE
		{ "IsWeaponTraceRainbow",		systemIsWeaponTraceRainbow,		METH_VARARGS },
		{ "SetWeaponTraceRainbow",		systemSetWeaponTraceRainbow,	METH_VARARGS },
		{ "IsWindowed",					systemIsWindowed,				METH_VARARGS },
		{ "SetWindowed",				systemSetWindowed,				METH_VARARGS },
#endif
#ifdef ENABLE_HIDE_HIGHLIGHT
		{ "IsHighlightShow",			systemIsHighlightShow,			METH_VARARGS },
		{ "SetHighlightShow",			systemSetHighlightShow,			METH_VARARGS },
#endif
		{"SetInventoryChange",			systemSetInventoryChange,			METH_VARARGS },
		{"GetInventoryChange",			systemGetInventoryChange,			METH_VARARGS },

		{ "SetFogEnvironment", systemSetFogEnvironment, METH_VARARGS },
		{ "IsFogEnvironment", systemIsFogEnvironment, METH_VARARGS },

		{ "SetFogDistance", systemSetFogDistance, METH_VARARGS },
		{ "GetFogDistance", systemGetFogDistance, METH_VARARGS },
#ifdef ENABLE_ORIGINS_FPS_SYSTEM
		{ "GetTargetFps", systemGetTargetFps, METH_VARARGS },
		{ "SetTargetFps", systemSetTargetFps, METH_VARARGS },
#endif

		{ "SetNightEnvironment", systemSetNightEnvironment, METH_VARARGS },
		{ "IsNightEnvironment", systemIsNightEnvironment, METH_VARARGS },

		{ "SetSkyboxIndex", systemSetSkyboxIndex, METH_VARARGS },
		{ "GetSkyboxIndex", systemGetSkyboxIndex, METH_VARARGS },
		{ "SetSkyModus", systemSetSkyModus, METH_VARARGS },
		{ "GetSkyModus", systemGetSkyModus, METH_VARARGS },

		{ "SetSnowingEnvironment", systemSetSnowingEnvironment, METH_VARARGS },
		{ "IsSnowingEnvironment", systemIsSnowingEnvironment, METH_VARARGS },

		{ "SetSnowTerrainTexture", systemSetSnowTerrainTexture, METH_VARARGS },
		{ "IsSnowTerrainTexture", systemIsSnowTerrainTexture, METH_VARARGS },

		{ "SetShadowLevel", systemSetShadowLevel, METH_VARARGS },
		{ "GetShadowLevel", systemGetShadowLevel, METH_VARARGS },
#ifdef AETHERUM2_SYSTEM_GRAFIC
		{ "SetGraphicsEnabled", systemSetGraphicsEnabled, METH_VARARGS },
		{ "IsGraphicsEnabled", systemIsGraphicsEnabled, METH_VARARGS },
#endif
		{ "GetWaterShaderEnable", systemGetWaterShaderEnable, METH_VARARGS },
		{ "SetWaterShaderEnable", systemSetWaterShaderEnable, METH_VARARGS },
		{ "GetGlowLightingReflection", systemGetGlowLightingReflection, METH_VARARGS },
		{ "SetGlowLightingReflection", systemSetGlowLightingReflection, METH_VARARGS },
		{ "GetTerrainNormalMapEnable", systemGetTerrainNormalMapEnable, METH_VARARGS },
		{ "SetTerrainNormalMapEnable", systemSetTerrainNormalMapEnable, METH_VARARGS },
		{ "GetTerrainNormalStrength", systemGetTerrainNormalStrength, METH_VARARGS },
		{ "SetTerrainNormalStrength", systemSetTerrainNormalStrength, METH_VARARGS },
		{ "GetTreeNormalStrength", systemGetTreeNormalStrength, METH_VARARGS },
		{ "SetTreeNormalStrength", systemSetTreeNormalStrength, METH_VARARGS },
		{ "GetTerrainLightScale", systemGetTerrainLightScale, METH_VARARGS },
		{ "SetTerrainLightScale", systemSetTerrainLightScale, METH_VARARGS },
		{ "GetSpecularLightPower", systemGetSpecularLightPower, METH_VARARGS },
		{ "SetSpecularLightPower", systemSetSpecularLightPower, METH_VARARGS },
		{ "GetShadowOpacity", systemGetShadowOpacity, METH_VARARGS },
		{ "SetShadowOpacity", systemSetShadowOpacity, METH_VARARGS },
		{ "GetLeafShadowOpacity", systemGetLeafShadowOpacity, METH_VARARGS },
		{ "SetLeafShadowOpacity", systemSetLeafShadowOpacity, METH_VARARGS },
		{ "GetPuddleReflectOpacity", systemGetPuddleReflectOpacity, METH_VARARGS },
		{ "SetPuddleReflectOpacity", systemSetPuddleReflectOpacity, METH_VARARGS },
		{ "GetPuddleEnable", systemGetPuddleEnable, METH_VARARGS },
		{ "SetPuddleEnable", systemSetPuddleEnable, METH_VARARGS },
		{ "GetWaterReflectOpacity", systemGetWaterReflectOpacity, METH_VARARGS },
		{ "SetWaterReflectOpacity", systemSetWaterReflectOpacity, METH_VARARGS },
		{ "GetWaterReflectEnable", systemGetWaterReflectEnable, METH_VARARGS },
		{ "SetWaterReflectEnable", systemSetWaterReflectEnable, METH_VARARGS },
		{ "GetWaterWaveIntensity", systemGetWaterWaveIntensity, METH_VARARGS },
		{ "SetWaterWaveIntensity", systemSetWaterWaveIntensity, METH_VARARGS },
		{ "GetWaterColorContrast", systemGetWaterColorContrast, METH_VARARGS },
		{ "SetWaterColorContrast", systemSetWaterColorContrast, METH_VARARGS },
		{ "GetWaterColorTint", systemGetWaterColorTint, METH_VARARGS },
		{ "SetWaterColorTint", systemSetWaterColorTint, METH_VARARGS },
		{ "GetGrassDensity", systemGetGrassDensity, METH_VARARGS },
		{ "SetGrassDensity", systemSetGrassDensity, METH_VARARGS },
		{ "GetGrassViewDistance", systemGetGrassViewDistance, METH_VARARGS },
		{ "SetGrassViewDistance", systemSetGrassViewDistance, METH_VARARGS },
		{ "GetGrassHeight", systemGetGrassHeight, METH_VARARGS },
		{ "SetGrassHeight", systemSetGrassHeight, METH_VARARGS },
		{ "GetGrassEnable", systemGetGrassEnable, METH_VARARGS },
		{ "SetGrassEnable", systemSetGrassEnable, METH_VARARGS },
		{ "GetBloomEnabled", systemGetBloomEnabled, METH_VARARGS },
		{ "SetBloomEnabled", systemSetBloomEnabled, METH_VARARGS },
		{ "GetBloomIntensity", systemGetBloomIntensity, METH_VARARGS },
		{ "SetBloomIntensity", systemSetBloomIntensity, METH_VARARGS },
		{ "GetGodRaysEnabled", systemGetGodRaysEnabled, METH_VARARGS },
		{ "SetGodRaysEnabled", systemSetGodRaysEnabled, METH_VARARGS },
		{ "GetGodRaysIntensity", systemGetGodRaysIntensity, METH_VARARGS },
		{ "SetGodRaysIntensity", systemSetGodRaysIntensity, METH_VARARGS },
		{ "GetSSAOEnabled", systemGetSSAOEnabled, METH_VARARGS },
		{ "SetSSAOEnabled", systemSetSSAOEnabled, METH_VARARGS },
		{ "GetSSAOIntensity", systemGetSSAOIntensity, METH_VARARGS },
		{ "SetSSAOIntensity", systemSetSSAOIntensity, METH_VARARGS },
#ifdef AET2_BLOOD_EFFECT
		{ "GetBloodLevel", systemGetBloodLevel, METH_VARARGS },
		{ "SetBloodLevel", systemSetBloodLevel, METH_VARARGS },
#endif
#ifdef ENABLE_ADVANCED_GAME_OPTIONS
		{ "GetMSAALevel", systemGetMSAALevel, METH_VARARGS },
		{ "SetMSAALevel", systemSetMSAALevel, METH_VARARGS },
		{ "GetSMAAEnable", systemGetSMAAEnable, METH_VARARGS },
		{ "SetSMAAEnable", systemSetSMAAEnable, METH_VARARGS },
		{ "GetDoFEnable", systemGetDoFEnable, METH_VARARGS },
		{ "SetDoFEnable", systemSetDoFEnable, METH_VARARGS },
		{ "GetDoFDensity", systemGetDoFDensity, METH_VARARGS },
		{ "SetDoFDensity", systemSetDoFDensity, METH_VARARGS },
		{ "GetGPUSelection", systemGetGPUSelection, METH_VARARGS },
		{ "SetGPUSelection", systemSetGPUSelection, METH_VARARGS },
		{ "IsVSync", systemIsVSync, METH_VARARGS },
		{ "SetVSync", systemSetVSync, METH_VARARGS },
		{ "GetAnisotropicLevel", systemGetAnisotropicLevel, METH_VARARGS },
		{ "SetAnisotropicLevel", systemSetAnisotropicLevel, METH_VARARGS },
		{ "GetTextureFilter", systemGetTextureFilter, METH_VARARGS },
		{ "SetTextureFilter", systemSetTextureFilter, METH_VARARGS },
		{ "GetTextureQuality", systemGetTextureQuality, METH_VARARGS },
		{ "SetTextureQuality", systemSetTextureQuality, METH_VARARGS },
		{ "GetRenderPreset", systemGetRenderPreset, METH_VARARGS },
		{ "SetRenderPreset", systemSetRenderPreset, METH_VARARGS },
		{ "GetGPUAdapterCount", systemGetGPUAdapterCount, METH_VARARGS },
		{ "GetGPUAdapterName", systemGetGPUAdapterName, METH_VARARGS },
		{ "IsGPUAdapterIntegrated", systemIsGPUAdapterIntegrated, METH_VARARGS },
		{ "GetDetectedGPUName", systemGetDetectedGPUName, METH_VARARGS },
#endif

#ifdef ENABLE_FONT_SELECT
		{ "SetFontType",				systemSetFontType,				METH_VARARGS },
		{ "GetFontType",				systemGetFontType,				METH_VARARGS },
		{ "SetFontSize",				systemSetFontSize,				METH_VARARGS },
		{ "GetFontSize",				systemGetFontSize,				METH_VARARGS },
		{ "SetFontStyle",				systemSetFontStyle,				METH_VARARGS },
		{ "GetFontStyle",				systemGetFontStyle,				METH_VARARGS },
#endif

#ifdef ENABLE_SETTING_COLOR
		{ "SetColorBrightness",			systemSetColorBrightness,		METH_VARARGS },
		{ "GetColorBrightness",			systemGetColorBrightness,		METH_VARARGS },
		{ "SetColorSaturation",			systemSetColorSaturation,		METH_VARARGS },
		{ "GetColorSaturation",			systemGetColorSaturation,		METH_VARARGS },
		{ "SetColorContrast",			systemSetColorContrast,			METH_VARARGS },
		{ "GetColorContrast",			systemGetColorContrast,			METH_VARARGS },
		{ "SetColorHue",				systemSetColorHue,				METH_VARARGS },
		{ "GetColorHue",				systemGetColorHue,				METH_VARARGS },
		{ "SetColorVibrance",			systemSetColorVibrance,			METH_VARARGS },
		{ "GetColorVibrance",			systemGetColorVibrance,			METH_VARARGS },
		{ "SetColorSharpness",			systemSetColorSharpness,		METH_VARARGS },
		{ "GetColorSharpness",			systemGetColorSharpness,		METH_VARARGS },
#endif

		// Wind Settings
		{ "SetEnvWindStrength",			systemSetEnvWindStrength,		METH_VARARGS },
		{ "GetEnvWindStrength",			systemGetEnvWindStrength,		METH_VARARGS },
		{ "SetTreeWindMultiplier",		systemSetTreeWindMultiplier,		METH_VARARGS },
		{ "GetTreeWindMultiplier",		systemGetTreeWindMultiplier,		METH_VARARGS },

		{ NULL,							NULL,							NULL }
	};

	PyObject * poModule = Py_InitModule("systemSetting", s_methods);

	PyModule_AddIntConstant(poModule, "WINDOW_STATUS",		CPythonSystem::WINDOW_STATUS);
	PyModule_AddIntConstant(poModule, "WINDOW_INVENTORY",	CPythonSystem::WINDOW_INVENTORY);
	PyModule_AddIntConstant(poModule, "WINDOW_ABILITY",		CPythonSystem::WINDOW_ABILITY);
	PyModule_AddIntConstant(poModule, "WINDOW_SOCIETY",		CPythonSystem::WINDOW_SOCIETY);
	PyModule_AddIntConstant(poModule, "WINDOW_JOURNAL",		CPythonSystem::WINDOW_JOURNAL);
	PyModule_AddIntConstant(poModule, "WINDOW_COMMAND",		CPythonSystem::WINDOW_COMMAND);

	PyModule_AddIntConstant(poModule, "WINDOW_QUICK",		CPythonSystem::WINDOW_QUICK);
	PyModule_AddIntConstant(poModule, "WINDOW_GAUGE",		CPythonSystem::WINDOW_GAUGE);
	PyModule_AddIntConstant(poModule, "WINDOW_MINIMAP",		CPythonSystem::WINDOW_MINIMAP);
	PyModule_AddIntConstant(poModule, "WINDOW_CHAT",		CPythonSystem::WINDOW_CHAT);
}

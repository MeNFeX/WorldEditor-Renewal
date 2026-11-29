#include "StdAfx.h"
#include "PythonApplication.h"
#include "../GameLib/RaceMotionData.h"

PyObject* renderTargetSelectModel(PyObject* poSelf, PyObject* poArgs)
{
	int iIndex;
	if (!PyTuple_GetInteger(poArgs, 0, &iIndex))
		return Py_BadArgument();
	int modelIndex;
	if (!PyTuple_GetInteger(poArgs, 1, &modelIndex))
		return Py_BadArgument();
	const std::shared_ptr<CRenderTarget> target = CRenderTargetManager::Instance().GetRenderTarget(iIndex);
	if (target)
		target->SelectModel(modelIndex);
	return Py_BuildNone();
}

PyObject* renderTargetFitPreviewCamera(PyObject* poSelf, PyObject* poArgs)
{
	int iIndex;
	if (!PyTuple_GetInteger(poArgs, 0, &iIndex))
		return Py_BadArgument();
	const std::shared_ptr<CRenderTarget> target = CRenderTargetManager::Instance().GetRenderTarget(iIndex);
	if (target)
		target->FitPreviewCamera();
	return Py_BuildNone();
}

PyObject* renderTargetSelectModelPC(PyObject* poSelf, PyObject* poArgs)
{
	int iIndex;
	if (!PyTuple_GetInteger(poArgs, 0, &iIndex))
		return Py_BadArgument();
	int race;
	if (!PyTuple_GetInteger(poArgs, 1, &race))
		return Py_BadArgument();

	int armor = 0, weapon = 0, hair = 0, sash = 0;
	if (PyTuple_Size(poArgs) > 2)
		PyTuple_GetInteger(poArgs, 2, &armor);
	if (PyTuple_Size(poArgs) > 3)
		PyTuple_GetInteger(poArgs, 3, &weapon);
	if (PyTuple_Size(poArgs) > 4)
		PyTuple_GetInteger(poArgs, 4, &hair);
	if (PyTuple_Size(poArgs) > 5)
		PyTuple_GetInteger(poArgs, 5, &sash);

	const std::shared_ptr<CRenderTarget> target = CRenderTargetManager::Instance().GetRenderTarget(iIndex);
	int ok = 0;
	if (target)
		ok = target->SelectModelPC(race, (DWORD)armor, (DWORD)weapon, (DWORD)hair, (DWORD)sash) ? 1 : 0;
	return Py_BuildValue("i", ok);
}

PyObject* renderTargetHasModel(PyObject* poSelf, PyObject* poArgs)
{
	int iIndex;
	if (!PyTuple_GetInteger(poArgs, 0, &iIndex))
		return Py_BadArgument();
	const std::shared_ptr<CRenderTarget> target = CRenderTargetManager::Instance().GetRenderTarget(iIndex);
	return Py_BuildValue("i", (target && target->HasModel()) ? 1 : 0);
}

PyObject* renderTargetSetArmor(PyObject* poSelf, PyObject* poArgs)
{
	int iIndex;
	if (!PyTuple_GetInteger(poArgs, 0, &iIndex))
		return Py_BadArgument();
	int iItemVnum;
	if (!PyTuple_GetInteger(poArgs, 1, &iItemVnum))
		return Py_BadArgument();
	const std::shared_ptr<CRenderTarget> target = CRenderTargetManager::Instance().GetRenderTarget(iIndex);
	if (target)
	{
		if (target->IsReady())
		{
			target->GetModel()->ChangeArmor(iItemVnum);
			target->EnsurePreviewFlags();
			target->GetModel()->Refresh(CRaceMotionData::NAME_WAIT, true);
			target->GetModel()->SetLoopMotion(CRaceMotionData::NAME_WAIT);
		}
	}
	return Py_BuildNone();
}

PyObject* renderTargetSetWeapon(PyObject* poSelf, PyObject* poArgs)
{
	int iIndex;
	if (!PyTuple_GetInteger(poArgs, 0, &iIndex))
		return Py_BadArgument();
	int iItemVnum;
	if (!PyTuple_GetInteger(poArgs, 1, &iItemVnum))
		return Py_BadArgument();
	const std::shared_ptr<CRenderTarget> target = CRenderTargetManager::Instance().GetRenderTarget(iIndex);
	if (target)
	{
		if (target->IsReady())
		{
			target->GetModel()->ChangeWeapon(iItemVnum);
			target->EnsurePreviewFlags();
			target->GetModel()->Refresh(CRaceMotionData::NAME_WAIT, true);
			target->GetModel()->SetLoopMotion(CRaceMotionData::NAME_WAIT);
		}
	}
	return Py_BuildNone();
}

PyObject* renderTargetSetHair(PyObject* poSelf, PyObject* poArgs)
{
	int iIndex;
	if (!PyTuple_GetInteger(poArgs, 0, &iIndex))
		return Py_BadArgument();
	int iItemVnum;
	if (!PyTuple_GetInteger(poArgs, 1, &iItemVnum))
		return Py_BadArgument();

	bool isValue = false;

	const std::shared_ptr<CRenderTarget> target = CRenderTargetManager::Instance().GetRenderTarget(iIndex);
	if (target)
	{
		PyTuple_GetBoolean(poArgs, 2, &isValue);

		if (!isValue)
		{
			CItemData* pItemData;
			if (!CItemManager::Instance().GetItemDataPointer(iItemVnum, &pItemData))
				return Py_BuildNone();
			iItemVnum = pItemData->GetValue(3);
		}

		if (target->IsReady())
		{
			// ChangeHair-equivalent: SetHair alone leaves detached/floating hair
			// (ninja/shaman especially) until Refresh rebinds bones.
			target->GetModel()->SetHair(iItemVnum);
			target->EnsurePreviewFlags();
			target->GetModel()->Refresh(CRaceMotionData::NAME_WAIT, true);
			target->GetModel()->SetLoopMotion(CRaceMotionData::NAME_WAIT);
		}
	}
	return Py_BuildNone();
}

PyObject* renderTargetSetAcce(PyObject* poSelf, PyObject* poArgs)
{
	int iIndex;
	if (!PyTuple_GetInteger(poArgs, 0, &iIndex))
		return Py_BadArgument();
	int iItemVnum;
	if (!PyTuple_GetInteger(poArgs, 1, &iItemVnum))
		return Py_BadArgument();
	const std::shared_ptr<CRenderTarget> target = CRenderTargetManager::Instance().GetRenderTarget(iIndex);
	if (target)
	{
		if (target->IsReady())
		{
			target->GetModel()->SetSash(iItemVnum);
			target->EnsurePreviewFlags();
		}
	}
	return Py_BuildNone();
}

PyObject* renderTargetSetAura(PyObject* poSelf, PyObject* poArgs)
{
	int iIndex;
	if (!PyTuple_GetInteger(poArgs, 0, &iIndex))
		return Py_BadArgument();
	int iItemVnum;
	if (!PyTuple_GetInteger(poArgs, 1, &iItemVnum))
		return Py_BadArgument();
	const std::shared_ptr<CRenderTarget> target = CRenderTargetManager::Instance().GetRenderTarget(iIndex);
	if (target)
	{
		if (target->IsReady())
			target->GetModel()->SetAura(iItemVnum);
	}
	return Py_BuildNone();
}

PyObject* renderTargetSetMount(PyObject* poSelf, PyObject* poArgs)
{
	int iIndex;
	if (!PyTuple_GetInteger(poArgs, 0, &iIndex))
		return Py_BadArgument();
	int iMobVnum;
	if (!PyTuple_GetInteger(poArgs, 1, &iMobVnum))
		return Py_BadArgument();
	const std::shared_ptr<CRenderTarget> target = CRenderTargetManager::Instance().GetRenderTarget(iIndex);
	if (target)
		target->SetMountModel(iMobVnum);
	return Py_BuildNone();
}

PyObject* renderTargetClearMount(PyObject* poSelf, PyObject* poArgs)
{
	int iIndex;
	if (!PyTuple_GetInteger(poArgs, 0, &iIndex))
		return Py_BadArgument();
	const std::shared_ptr<CRenderTarget> target = CRenderTargetManager::Instance().GetRenderTarget(iIndex);
	if (target)
		target->ClearMountModel();
	return Py_BuildNone();
}

PyObject* renderTargetSetPet(PyObject* poSelf, PyObject* poArgs)
{
	int iIndex;
	if (!PyTuple_GetInteger(poArgs, 0, &iIndex))
		return Py_BadArgument();
	int iMobVnum;
	if (!PyTuple_GetInteger(poArgs, 1, &iMobVnum))
		return Py_BadArgument();
	const std::shared_ptr<CRenderTarget> target = CRenderTargetManager::Instance().GetRenderTarget(iIndex);
	if (target)
		target->SetPetModel(iMobVnum);
	return Py_BuildNone();
}

PyObject* renderTargetClearPet(PyObject* poSelf, PyObject* poArgs)
{
	int iIndex;
	if (!PyTuple_GetInteger(poArgs, 0, &iIndex))
		return Py_BadArgument();
	const std::shared_ptr<CRenderTarget> target = CRenderTargetManager::Instance().GetRenderTarget(iIndex);
	if (target)
		target->ClearPetModel();
	return Py_BuildNone();
}

PyObject* renderTargetSetRotation(PyObject* poSelf, PyObject* poArgs)
{
	int iIndex;
	if (!PyTuple_GetInteger(poArgs, 0, &iIndex))
		return Py_BadArgument();
	bool bRot;
	if (!PyTuple_GetBoolean(poArgs, 1, &bRot))
		return Py_BadArgument();
	const std::shared_ptr<CRenderTarget> target = CRenderTargetManager::Instance().GetRenderTarget(iIndex);
	if (target)
		target->SetRotation(bRot);
	return Py_BuildNone();
}

PyObject* renderTargetSetVisibility(PyObject* poSelf, PyObject* poArgs)
{
	int iIndex;
	if (!PyTuple_GetInteger(poArgs, 0, &iIndex))
		return Py_BadArgument();
	bool isShow;
	if (!PyTuple_GetBoolean(poArgs, 1, &isShow))
		return Py_BadArgument();
	const std::shared_ptr<CRenderTarget> target = CRenderTargetManager::Instance().GetRenderTarget(iIndex);
	if (target)
		target->SetVisibility(isShow);
	return Py_BuildNone();
}

PyObject* renderTargetSetBackground(PyObject* poSelf, PyObject* poArgs)
{
	int iIndex;
	if (!PyTuple_GetInteger(poArgs, 0, &iIndex))
		return Py_BadArgument();
	char* szPathName;
	if (!PyTuple_GetString(poArgs, 1, &szPathName))
		return Py_BadArgument();

	int iWidth = 0;
	int iHeight = 0;
	if (PyTuple_Size(poArgs) >= 3)
		PyTuple_GetInteger(poArgs, 2, &iWidth);
	if (PyTuple_Size(poArgs) >= 4)
		PyTuple_GetInteger(poArgs, 3, &iHeight);

	const std::shared_ptr<CRenderTarget> target = CRenderTargetManager::Instance().GetRenderTarget(iIndex);
	if (!target)
		return Py_BuildValue("i", 0);

	return Py_BuildValue("i", target->CreateBackground(szPathName, iWidth, iHeight) ? 1 : 0);
}

PyObject* renderTargetSetClearColor(PyObject* poSelf, PyObject* poArgs)
{
	int iIndex;
	if (!PyTuple_GetInteger(poArgs, 0, &iIndex))
		return Py_BadArgument();
	float r = 0.0f, g = 0.0f, b = 0.0f, a = 1.0f;
	if (!PyTuple_GetFloat(poArgs, 1, &r))
		return Py_BadArgument();
	if (!PyTuple_GetFloat(poArgs, 2, &g))
		return Py_BadArgument();
	if (!PyTuple_GetFloat(poArgs, 3, &b))
		return Py_BadArgument();
	if (PyTuple_Size(poArgs) > 4)
		PyTuple_GetFloat(poArgs, 4, &a);

	const std::shared_ptr<CRenderTarget> target = CRenderTargetManager::Instance().GetRenderTarget(iIndex);
	if (target)
		target->SetClearColor(r, g, b, a);
	return Py_BuildNone();
}

PyObject* renderTargetSetTransparentBackground(PyObject* poSelf, PyObject* poArgs)
{
	int iIndex;
	if (!PyTuple_GetInteger(poArgs, 0, &iIndex))
		return Py_BadArgument();
	int enabled = 1;
	if (PyTuple_Size(poArgs) > 1)
		PyTuple_GetInteger(poArgs, 1, &enabled);

	const std::shared_ptr<CRenderTarget> target = CRenderTargetManager::Instance().GetRenderTarget(iIndex);
	if (target)
		target->SetTransparentBackground(enabled != 0);
	return Py_BuildNone();
}

PyObject* renderTargetClearBackground(PyObject* poSelf, PyObject* poArgs)
{
	int iIndex;
	if (!PyTuple_GetInteger(poArgs, 0, &iIndex))
		return Py_BadArgument();

	const std::shared_ptr<CRenderTarget> target = CRenderTargetManager::Instance().GetRenderTarget(iIndex);
	if (target)
		target->ClearBackground();
	return Py_BuildNone();
}

PyObject* renderTargetResetModel(PyObject* poSelf, PyObject* poArgs)
{
	int iIndex;
	if (!PyTuple_GetInteger(poArgs, 0, &iIndex))
		return Py_BadArgument();
	const std::shared_ptr<CRenderTarget> target = CRenderTargetManager::Instance().GetRenderTarget(iIndex);
	if(target)
		target->ResetModel();
	return Py_BuildNone();
}

PyObject* renderTargetDestroy(PyObject* poSelf, PyObject* poArgs)
{
	CRenderTargetManager::Instance().Destroy();
	return Py_BuildNone();
}

PyObject* renderSetModelV3Eye(PyObject* poSelf, PyObject* poArgs)
{
	int iIndex;
	if (!PyTuple_GetInteger(poArgs, 0, &iIndex))
		return Py_BadArgument();

	float x, y, z;
	if (!PyTuple_GetFloat(poArgs, 1, &x))
		return Py_BadArgument();
	if (!PyTuple_GetFloat(poArgs, 2, &y))
		return Py_BadArgument();
	if (!PyTuple_GetFloat(poArgs, 3, &z))
		return Py_BadArgument();

	const std::shared_ptr<CRenderTarget> target = CRenderTargetManager::Instance().GetRenderTarget(iIndex);
	if (target)
		target->SetModelV3Eye(x, y, z);
	return Py_BuildNone();
}

PyObject* renderSetModelV3Target(PyObject* poSelf, PyObject* poArgs)
{
	int iIndex;
	if (!PyTuple_GetInteger(poArgs, 0, &iIndex))
		return Py_BadArgument();

	float x, y, z;
	if (!PyTuple_GetFloat(poArgs, 1, &x))
		return Py_BadArgument();
	if (!PyTuple_GetFloat(poArgs, 2, &y))
		return Py_BadArgument();
	if (!PyTuple_GetFloat(poArgs, 3, &z))
		return Py_BadArgument();

	const std::shared_ptr<CRenderTarget> target = CRenderTargetManager::Instance().GetRenderTarget(iIndex);
	if (target)
		target->SetModelV3Target(x, y, z);
	return Py_BuildNone();
}

PyObject* renderGetFreeIndex(PyObject* poSelf, PyObject* poArgs)
{
	int iMin;
	if (!PyTuple_GetInteger(poArgs, 0, &iMin))
		return Py_BadArgument();
	int iMax;
	if (!PyTuple_GetInteger(poArgs, 1, &iMax))
		return Py_BadArgument();
	for (int j = iMin; j < iMax; ++j)
	{
		if(!CRenderTargetManager::Instance().GetRenderTarget(j))
			return Py_BuildValue("i", j);
	}
	TraceError("renderGetFreeIndex: no free slot in [%d, %d)", iMin, iMax);
	return Py_BuildValue("i", -1);
}

PyObject* renderTargetRemove(PyObject* poSelf, PyObject* poArgs)
{
	int iIndex;
	if (!PyTuple_GetInteger(poArgs, 0, &iIndex))
		return Py_BadArgument();

	CRenderTargetManager::Instance().RemoveRenderTarget(iIndex);
	return Py_BuildNone();
}

PyObject* renderTargetGetSize(PyObject* poSelf, PyObject* poArgs)
{
	int iIndex;
	if (!PyTuple_GetInteger(poArgs, 0, &iIndex))
		return Py_BadArgument();

	const std::shared_ptr<CRenderTarget> target = CRenderTargetManager::Instance().GetRenderTarget(iIndex);
	if (!target)
		return Py_BuildValue("ii", 0, 0);

	return Py_BuildValue("ii", target->GetWidth(), target->GetHeight());
}

PyObject* renderSetModelRender(PyObject* poSelf, PyObject* poArgs)
{
	int iIndex;
	if (!PyTuple_GetInteger(poArgs, 0, &iIndex))
		return Py_BadArgument();
	bool bStatus;
	if (!PyTuple_GetBoolean(poArgs, 1, &bStatus))
		return Py_BadArgument();
	const std::shared_ptr<CRenderTarget> target = CRenderTargetManager::Instance().GetRenderTarget(iIndex);
	if (target)
		target->SetModelStatus(bStatus);
	return Py_BuildNone();
}

PyObject* renderAddAffect(PyObject* poSelf, PyObject* poArgs)
{
	int iIndex;
	if (!PyTuple_GetInteger(poArgs, 0, &iIndex))
		return Py_BadArgument();
	int iEffectIndex;
	if (!PyTuple_GetInteger(poArgs, 1, &iEffectIndex))
		return Py_BadArgument();
	const std::shared_ptr<CRenderTarget> target = CRenderTargetManager::Instance().GetRenderTarget(iIndex);
	if (target)
	{
		if (target->IsReady())
			target->GetModel()->AttachWikiAffect(iEffectIndex);
	}
	return Py_BuildNone();
}

PyObject* renderRemoveAffect(PyObject* poSelf, PyObject* poArgs)
{
	int iIndex;
	if (!PyTuple_GetInteger(poArgs, 0, &iIndex))
		return Py_BadArgument();
	int iEffectIndex;
	if (!PyTuple_GetInteger(poArgs, 1, &iEffectIndex))
		return Py_BadArgument();
	const std::shared_ptr<CRenderTarget> target = CRenderTargetManager::Instance().GetRenderTarget(iIndex);
	if (target)
	{
		if (target->IsReady())
			target->GetModel()->RemoveWikiAffect(iEffectIndex);
	}
	return Py_BuildNone();
}

PyObject* renderClearAffect(PyObject* poSelf, PyObject* poArgs)
{
	int iIndex;
	if (!PyTuple_GetInteger(poArgs, 0, &iIndex))
		return Py_BadArgument();
	const std::shared_ptr<CRenderTarget> target = CRenderTargetManager::Instance().GetRenderTarget(iIndex);
	if (target)
	{
		if (target->IsReady())
			target->GetModel()->ClearWikiAffect();
	}
	return Py_BuildNone();
}

PyObject* renderZoomCamera(PyObject* poSelf, PyObject* poArgs)
{
	int iIndex;
	if (!PyTuple_GetInteger(poArgs, 0, &iIndex))
		return Py_BadArgument();

	int iDirection;
	if (!PyTuple_GetInteger(poArgs, 1, &iDirection))
		return Py_BadArgument();

	const std::shared_ptr<CRenderTarget> target = CRenderTargetManager::Instance().GetRenderTarget(iIndex);
	if (target)
	{
		if (target->IsReady())
		{
			const float fRatio = 1.0f + CPythonApplication::Instance().GetCameraZoomSpeed() * float(iDirection);
			target->Zoom(fRatio);
		}
	}
	return Py_BuildNone();
}

PyObject* renderRotateEyeAroundTarget(PyObject* poSelf, PyObject* poArgs)
{
	int iIndex;
	if (!PyTuple_GetInteger(poArgs, 0, &iIndex))
		return Py_BadArgument();

	float fPitch;
	if (!PyTuple_GetFloat(poArgs, 1, &fPitch))
		return Py_BadArgument();

	float fRoll;
	if (!PyTuple_GetFloat(poArgs, 2, &fRoll))
		return Py_BadArgument();

	const std::shared_ptr<CRenderTarget> target = CRenderTargetManager::Instance().GetRenderTarget(iIndex);
	if (target)
	{
		if (target->IsReady())
			target->RotateEyeAroundTarget(fPitch, fRoll);
	}
	return Py_BuildNone();
}

PyObject* renderSetScale(PyObject* poSelf, PyObject* poArgs)
{
	int iIndex;
	if (!PyTuple_GetInteger(poArgs, 0, &iIndex))
		return Py_BadArgument();

	float fScale;
	if (!PyTuple_GetFloat(poArgs, 1, &fScale))
		return Py_BadArgument();

	const std::shared_ptr<CRenderTarget> target = CRenderTargetManager::Instance().GetRenderTarget(iIndex);
	if (target)
		target->SetScale(fScale);
	return Py_BuildNone();
}

PyObject* renderIsShow(PyObject* poSelf, PyObject* poArgs)
{
	int iIndex;
	if (!PyTuple_GetInteger(poArgs, 0, &iIndex))
		return Py_BadArgument();
	const std::shared_ptr<CRenderTarget> target = CRenderTargetManager::Instance().GetRenderTarget(iIndex);
	return Py_BuildValue("i", target ? target->IsShow(): 0);
}


#ifdef ENABLE_SHINING_SYSTEM
PyObject* renderSetShining(PyObject* poSelf, PyObject* poArgs)
{
	int iIndex;
	if (!PyTuple_GetInteger(poArgs, 0, &iIndex))
		return Py_BadArgument();
	int iPos;
	if (!PyTuple_GetInteger(poArgs, 1, &iPos))
		return Py_BadArgument();
	int iItemIndex;
	if (!PyTuple_GetInteger(poArgs, 2, &iItemIndex))
		return Py_BadArgument();

	const std::shared_ptr<CRenderTarget> target = CRenderTargetManager::Instance().GetRenderTarget(iIndex);
	if (target)
	{
		if (target->IsReady())
			target->GetModel()->SetShiningRender(iPos, iItemIndex);
	}
	return Py_BuildNone();
}
#endif

PyObject* renderSetMotionIndex(PyObject* poSelf, PyObject* poArgs)
{
	int iIndex;
	if (!PyTuple_GetInteger(poArgs, 0, &iIndex))
		return Py_BadArgument();
	int iMotionIndex;
	if (!PyTuple_GetInteger(poArgs, 1, &iMotionIndex))
		return Py_BadArgument();

	const std::shared_ptr<CRenderTarget> target = CRenderTargetManager::Instance().GetRenderTarget(iIndex);
	if (target)
	{
		if (target->IsReady())
		{
			// WAIT must LOOP — InterceptOnceMotion plays once then freezes (T-pose).
			if (iMotionIndex == static_cast<int>(CRaceMotionData::NAME_WAIT)
				|| iMotionIndex == static_cast<int>(CRaceMotionData::NAME_WALK)
				|| iMotionIndex == static_cast<int>(CRaceMotionData::NAME_RUN))
			{
				target->GetModel()->Refresh(static_cast<DWORD>(iMotionIndex), true);
				target->GetModel()->SetLoopMotion(static_cast<WORD>(iMotionIndex));
				return Py_BuildValue("i", 1);
			}
			return Py_BuildValue("i", target->GetModel()->SetMotionIndex(iMotionIndex));
		}
			
	}
	return Py_BuildNone();
}

#ifdef __SKILL_COSTUME__
PyObject* renderSetSkillPreview(PyObject* poSelf, PyObject* poArgs)
{
	int iIndex;
	if (!PyTuple_GetInteger(poArgs, 0, &iIndex))
		return Py_BadArgument();
	
	int iItemVnum;
	if (!PyTuple_GetInteger(poArgs, 1, &iItemVnum))
		return Py_BadArgument();

	const std::shared_ptr<CRenderTarget> target = CRenderTargetManager::Instance().GetRenderTarget(iIndex);
	if (target)
	{
		if (target->IsReady())
			target->SetSkillPreview(static_cast<DWORD>(iItemVnum));
	}
	return Py_BuildNone();
}

PyObject* renderSetSkillPreviewByMotion(PyObject* poSelf, PyObject* poArgs)
{
	int iIndex;
	if (!PyTuple_GetInteger(poArgs, 0, &iIndex))
		return Py_BadArgument();
	
	int iSkillMotionIndex;
	if (!PyTuple_GetInteger(poArgs, 1, &iSkillMotionIndex))
		return Py_BadArgument();
	
	int iSkillSet;
	if (!PyTuple_GetInteger(poArgs, 2, &iSkillSet))
		return Py_BadArgument();

	const std::shared_ptr<CRenderTarget> target = CRenderTargetManager::Instance().GetRenderTarget(iIndex);
	if (target)
	{
		if (target->IsReady())
			target->SetSkillPreviewByMotion(static_cast<UINT>(iSkillMotionIndex), static_cast<BYTE>(iSkillSet));
	}
	return Py_BuildNone();
}
#endif

#ifdef ENABLE_SKILL_COLOR_SYSTEM
PyObject* renderApplyPreviewSkillColors(PyObject* poSelf, PyObject* poArgs)
{
	int iIndex;
	if (!PyTuple_GetInteger(poArgs, 0, &iIndex))
		return Py_BadArgument();

	int iSkillSlot;
	if (!PyTuple_GetInteger(poArgs, 1, &iSkillSlot))
		return Py_BadArgument();

	int iSkillIndex;
	if (!PyTuple_GetInteger(poArgs, 2, &iSkillIndex))
		return Py_BadArgument();

	int iCol1, iCol2, iCol3, iCol4, iCol5;
	if (!PyTuple_GetInteger(poArgs, 3, &iCol1))
		return Py_BadArgument();
	if (!PyTuple_GetInteger(poArgs, 4, &iCol2))
		return Py_BadArgument();
	if (!PyTuple_GetInteger(poArgs, 5, &iCol3))
		return Py_BadArgument();
	if (!PyTuple_GetInteger(poArgs, 6, &iCol4))
		return Py_BadArgument();
	if (!PyTuple_GetInteger(poArgs, 7, &iCol5))
		return Py_BadArgument();

	int iReplayMotion = 1;
	if (PyTuple_Size(poArgs) >= 9 && !PyTuple_GetInteger(poArgs, 8, &iReplayMotion))
		return Py_BadArgument();

	const std::shared_ptr<CRenderTarget> target = CRenderTargetManager::Instance().GetRenderTarget(iIndex);
	if (target && target->IsReady())
	{
		target->ApplyPreviewSkillColors(
			static_cast<BYTE>(iSkillSlot),
			static_cast<UINT>(iSkillIndex),
			static_cast<DWORD>(iCol1),
			static_cast<DWORD>(iCol2),
			static_cast<DWORD>(iCol3),
			static_cast<DWORD>(iCol4),
			static_cast<DWORD>(iCol5),
			iReplayMotion != 0);
	}
	return Py_BuildNone();
}
#endif

#ifdef ENABLE_EFFECT_COLOR_SYSTEM
PyObject* renderApplyPreviewEffectColors(PyObject* poSelf, PyObject* poArgs)
{
	int iIndex;
	if (!PyTuple_GetInteger(poArgs, 0, &iIndex))
		return Py_BadArgument();

	int iSlot;
	if (!PyTuple_GetInteger(poArgs, 1, &iSlot))
		return Py_BadArgument();

	int iCol1, iCol2, iCol3, iCol4, iCol5;
	if (!PyTuple_GetInteger(poArgs, 2, &iCol1))
		return Py_BadArgument();
	if (!PyTuple_GetInteger(poArgs, 3, &iCol2))
		return Py_BadArgument();
	if (!PyTuple_GetInteger(poArgs, 4, &iCol3))
		return Py_BadArgument();
	if (!PyTuple_GetInteger(poArgs, 5, &iCol4))
		return Py_BadArgument();
	if (!PyTuple_GetInteger(poArgs, 6, &iCol5))
		return Py_BadArgument();

	const std::shared_ptr<CRenderTarget> target = CRenderTargetManager::Instance().GetRenderTarget(iIndex);
	if (target && target->IsReady())
	{
		target->ApplyPreviewEffectColors(
			static_cast<BYTE>(iSlot),
			static_cast<DWORD>(iCol1),
			static_cast<DWORD>(iCol2),
			static_cast<DWORD>(iCol3),
			static_cast<DWORD>(iCol4),
			static_cast<DWORD>(iCol5));
	}
	return Py_BuildNone();
}
#endif

#ifdef ENABLE_WEAPON_TRACE_COLOR_SYSTEM
PyObject* renderApplyPreviewWeaponTraceColor(PyObject* poSelf, PyObject* poArgs)
{
	int iIndex;
	if (!PyTuple_GetInteger(poArgs, 0, &iIndex))
		return Py_BadArgument();

	int iColor;
	if (!PyTuple_GetInteger(poArgs, 1, &iColor))
		return Py_BadArgument();

	int iReplayAttack = 1;
	if (PyTuple_Size(poArgs) > 2)
		PyTuple_GetInteger(poArgs, 2, &iReplayAttack);

	const std::shared_ptr<CRenderTarget> target = CRenderTargetManager::Instance().GetRenderTarget(iIndex);
	if (target && target->IsReady())
	{
		target->ApplyPreviewWeaponTraceColor(
			static_cast<DWORD>(iColor),
			iReplayAttack != 0);
	}
	return Py_BuildNone();
}
#endif

#ifdef ENABLE_ITEM_STICKER_SYSTEM
PyObject* renderTargetPickStickerSurface(PyObject* poSelf, PyObject* poArgs)
{
	int iIndex, localX, localY;
	if (!PyTuple_GetInteger(poArgs, 0, &iIndex)) return Py_BadArgument();
	if (!PyTuple_GetInteger(poArgs, 1, &localX)) return Py_BadArgument();
	if (!PyTuple_GetInteger(poArgs, 2, &localY)) return Py_BadArgument();

	const std::shared_ptr<CRenderTarget> target = CRenderTargetManager::Instance().GetRenderTarget(iIndex);
	if (!target)
		return Py_BuildValue("(iiiiiiiiifffffff)", 0, 0, 0, 0, 0, 0, 0, 0, 0, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f);

	int hit = 0, mesh = 0, tri = 0, part = 0, baryU = 0, baryV = 0, uvU = 0, uvV = 0, flipN = 0;
	float px = 0, py = 0, pz = 0, nx = 0, ny = 0, nz = 0, dist = 0;
	target->PickStickerSurface(localX, localY, &hit, &mesh, &tri, &part, &baryU, &baryV, &uvU, &uvV, &px, &py, &pz, &nx, &ny, &nz, &dist, &flipN);
	// 3rd int (materialIndex slot) carries flip-normal so placement locks the clicked blade face.
	return Py_BuildValue("(iiiiiiiiifffffff)", hit, mesh, flipN, tri, part, baryU, baryV, uvU, uvV, px, py, pz, nx, ny, nz, dist);
}

PyObject* renderTargetSetStickerPreview(PyObject* poSelf, PyObject* poArgs)
{
	int iIndex, vnum, u, v, scale, rotation, surfaceId, flags, targetType;
	if (!PyTuple_GetInteger(poArgs, 0, &iIndex)) return Py_BadArgument();
	if (!PyTuple_GetInteger(poArgs, 1, &vnum)) return Py_BadArgument();
	if (!PyTuple_GetInteger(poArgs, 2, &u)) return Py_BadArgument();
	if (!PyTuple_GetInteger(poArgs, 3, &v)) return Py_BadArgument();
	if (!PyTuple_GetInteger(poArgs, 4, &scale)) return Py_BadArgument();
	if (!PyTuple_GetInteger(poArgs, 5, &rotation)) return Py_BadArgument();
	if (!PyTuple_GetInteger(poArgs, 6, &surfaceId)) return Py_BadArgument();
	if (!PyTuple_GetInteger(poArgs, 7, &flags)) return Py_BadArgument();
	if (!PyTuple_GetInteger(poArgs, 8, &targetType)) return Py_BadArgument();

	const std::shared_ptr<CRenderTarget> target = CRenderTargetManager::Instance().GetRenderTarget(iIndex);
	if (target)
		target->SetStickerPreview((DWORD) vnum, (WORD) u, (WORD) v, (WORD) scale, (WORD) rotation, (DWORD) surfaceId, (DWORD) flags, (BYTE) targetType);
	return Py_BuildNone();
}

PyObject* renderTargetClearStickerPreview(PyObject* poSelf, PyObject* poArgs)
{
	int iIndex;
	if (!PyTuple_GetInteger(poArgs, 0, &iIndex)) return Py_BadArgument();
	const std::shared_ptr<CRenderTarget> target = CRenderTargetManager::Instance().GetRenderTarget(iIndex);
	if (target)
		target->ClearStickerPreview();
	return Py_BuildNone();
}

PyObject* renderTargetSetStickerSurfaceBias(PyObject* poSelf, PyObject* poArgs)
{
	int iIndex;
	float fBias;
	if (!PyTuple_GetInteger(poArgs, 0, &iIndex)) return Py_BadArgument();
	if (!PyTuple_GetFloat(poArgs, 1, &fBias)) return Py_BadArgument();
	const std::shared_ptr<CRenderTarget> target = CRenderTargetManager::Instance().GetRenderTarget(iIndex);
	if (target)
		target->SetStickerSurfaceBias(fBias);
	return Py_BuildNone();
}

PyObject* renderTargetGetStickerSurfaceBias(PyObject* poSelf, PyObject* poArgs)
{
	int iIndex;
	if (!PyTuple_GetInteger(poArgs, 0, &iIndex)) return Py_BadArgument();
	const std::shared_ptr<CRenderTarget> target = CRenderTargetManager::Instance().GetRenderTarget(iIndex);
	if (!target)
		return Py_BuildValue("f", 0.4f);
	return Py_BuildValue("f", target->GetStickerSurfaceBias());
}

PyObject* renderTargetGetStickerPlanePlacement(PyObject* poSelf, PyObject* poArgs)
{
	int iIndex, localX, localY;
	if (!PyTuple_GetInteger(poArgs, 0, &iIndex)) return Py_BadArgument();
	if (!PyTuple_GetInteger(poArgs, 1, &localX)) return Py_BadArgument();
	if (!PyTuple_GetInteger(poArgs, 2, &localY)) return Py_BadArgument();
	const std::shared_ptr<CRenderTarget> target = CRenderTargetManager::Instance().GetRenderTarget(iIndex);
	int ok = 0, u = 0, v = 0, surfaceId = 0;
	if (target)
		target->GetStickerPlanePlacement(localX, localY, &ok, &u, &v, &surfaceId);
	return Py_BuildValue("(iiii)", ok, u, v, surfaceId);
}

PyObject* renderTargetSetCameraMode(PyObject* poSelf, PyObject* poArgs)
{
	int iIndex, iMode, iWeaponVnum = 0;
	if (!PyTuple_GetInteger(poArgs, 0, &iIndex)) return Py_BadArgument();
	if (!PyTuple_GetInteger(poArgs, 1, &iMode)) return Py_BadArgument();
	if (PyTuple_Size(poArgs) >= 3)
		PyTuple_GetInteger(poArgs, 2, &iWeaponVnum);

	const std::shared_ptr<CRenderTarget> target = CRenderTargetManager::Instance().GetRenderTarget(iIndex);
	if (target)
		target->SetCameraMode(iMode, static_cast<DWORD>(iWeaponVnum));
	return Py_BuildNone();
}

PyObject* renderTargetGetStickerWeaponScreenRect(PyObject* poSelf, PyObject* poArgs)
{
	int iIndex;
	if (!PyTuple_GetInteger(poArgs, 0, &iIndex)) return Py_BadArgument();
	const std::shared_ptr<CRenderTarget> target = CRenderTargetManager::Instance().GetRenderTarget(iIndex);
	int ok = 0, left = 0, top = 0, right = 0, bottom = 0;
	if (target)
		target->GetStickerWeaponScreenRect(&ok, &left, &top, &right, &bottom);
	return Py_BuildValue("(iiiii)", ok, left, top, right, bottom);
}

PyObject* renderTargetGetStickerPlaneScreenPosition(PyObject* poSelf, PyObject* poArgs)
{
	int iIndex, u, v, surfaceId, bothSides;
	if (!PyTuple_GetInteger(poArgs, 0, &iIndex)) return Py_BadArgument();
	if (!PyTuple_GetInteger(poArgs, 1, &u)) return Py_BadArgument();
	if (!PyTuple_GetInteger(poArgs, 2, &v)) return Py_BadArgument();
	if (!PyTuple_GetInteger(poArgs, 3, &surfaceId)) return Py_BadArgument();
	if (!PyTuple_GetInteger(poArgs, 4, &bothSides)) return Py_BadArgument();

	const std::shared_ptr<CRenderTarget> target = CRenderTargetManager::Instance().GetRenderTarget(iIndex);
	int ok = 0, x = 0, y = 0;
	if (target)
		target->GetStickerPlaneScreenPosition(u, v, surfaceId, bothSides != 0, &ok, &x, &y);
	return Py_BuildValue("(iii)", ok, x, y);
}
#endif

void initRenderTarget()
{
	static PyMethodDef s_methods[] =
	{
		{"SelectModel", renderTargetSelectModel, METH_VARARGS},
		{"SelectModelPC", renderTargetSelectModelPC, METH_VARARGS},
		{"HasModel", renderTargetHasModel, METH_VARARGS},
		{"FitPreviewCamera", renderTargetFitPreviewCamera, METH_VARARGS},
		{"SetVisibility", renderTargetSetVisibility, METH_VARARGS},
		{"SetBackground", renderTargetSetBackground, METH_VARARGS},
		{"SetClearColor", renderTargetSetClearColor, METH_VARARGS},
		{"SetTransparentBackground", renderTargetSetTransparentBackground, METH_VARARGS},
		{"ClearBackground", renderTargetClearBackground, METH_VARARGS},
		{"SetArmor", renderTargetSetArmor, METH_VARARGS},
		{"SetWeapon", renderTargetSetWeapon, METH_VARARGS},
		{"SetHair", renderTargetSetHair, METH_VARARGS},
		{"SetRotation", renderTargetSetRotation, METH_VARARGS},
		{"SetAcce", renderTargetSetAcce, METH_VARARGS},
		{"SetAura", renderTargetSetAura, METH_VARARGS},
		{"SetMount", renderTargetSetMount, METH_VARARGS},
		{"ClearMount", renderTargetClearMount, METH_VARARGS},
		{"SetPet", renderTargetSetPet, METH_VARARGS},
		{"ClearPet", renderTargetClearPet, METH_VARARGS},
		{"ResetModel", renderTargetResetModel, METH_VARARGS},
		{"Destroy", renderTargetDestroy, METH_VARARGS},
		{"SetModelV3Eye", renderSetModelV3Eye, METH_VARARGS },
		{"SetModelV3Target", renderSetModelV3Target, METH_VARARGS },
		{"GetFreeIndex", renderGetFreeIndex, METH_VARARGS },
		{"RemoveRenderTarget", renderTargetRemove, METH_VARARGS },
		{"GetSize", renderTargetGetSize, METH_VARARGS },
		
		{"SetModelRender", renderSetModelRender, METH_VARARGS },
		{"AddAffect", renderAddAffect, METH_VARARGS },
		{"RemoveAffect", renderRemoveAffect, METH_VARARGS },
		{"ClearAffect", renderClearAffect, METH_VARARGS },

		{"IsShow", renderIsShow, METH_VARARGS },
		{"Zoom", renderZoomCamera, METH_VARARGS },
		{"SetScale", renderSetScale, METH_VARARGS },
		{"RotateEyeAroundTarget", renderRotateEyeAroundTarget, METH_VARARGS },
		{"SetMotionIndex", renderSetMotionIndex, METH_VARARGS },

#ifdef ENABLE_SHINING_SYSTEM
		{"SetShining", renderSetShining, METH_VARARGS },
#endif
#ifdef __SKILL_COSTUME__
		{"SetSkillPreview", renderSetSkillPreview, METH_VARARGS },
		{"SetSkillPreviewByMotion", renderSetSkillPreviewByMotion, METH_VARARGS },
#endif
#ifdef ENABLE_SKILL_COLOR_SYSTEM
	{"ApplyPreviewSkillColors", renderApplyPreviewSkillColors, METH_VARARGS },
#endif
#ifdef ENABLE_EFFECT_COLOR_SYSTEM
	{"ApplyPreviewEffectColors", renderApplyPreviewEffectColors, METH_VARARGS },
#endif
#ifdef ENABLE_WEAPON_TRACE_COLOR_SYSTEM
	{"ApplyPreviewWeaponTraceColor", renderApplyPreviewWeaponTraceColor, METH_VARARGS },
#endif
#ifdef ENABLE_ITEM_STICKER_SYSTEM
	{"PickStickerSurface", renderTargetPickStickerSurface, METH_VARARGS },
	{"SetStickerPreview", renderTargetSetStickerPreview, METH_VARARGS },
	{"ClearStickerPreview", renderTargetClearStickerPreview, METH_VARARGS },
	{"SetStickerSurfaceBias", renderTargetSetStickerSurfaceBias, METH_VARARGS },
	{"GetStickerSurfaceBias", renderTargetGetStickerSurfaceBias, METH_VARARGS },
	{"GetStickerPlanePlacement", renderTargetGetStickerPlanePlacement, METH_VARARGS },
	{"SetCameraMode", renderTargetSetCameraMode, METH_VARARGS },
	{"GetStickerWeaponScreenRect", renderTargetGetStickerWeaponScreenRect, METH_VARARGS },
	{"GetStickerPlaneScreenPosition", renderTargetGetStickerPlaneScreenPosition, METH_VARARGS },
#endif
		{nullptr, nullptr, 0},
	};

	PyObject* poModule = Py_InitModule("renderTarget", s_methods);
}


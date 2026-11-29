// ShaderManager.cpp
/**
 * @file   ShaderManager.cpp
 * @brief  Post-processing shader system (Clean version based on ProjectX)
 * __BL_SHADER__ / ENABLE_SETTING_COLOR
 */

#include "StdAfx.h"
#include "PythonSystem.h"

#if defined(ENABLE_SETTING_COLOR)
///////////////////////////////////////////////////////////////////////////////////////////////
// DX11: color grade lives in EterLib bloom_composite — expose shaderMgr Python API so UI
// keeps working (DX9 __BL_SHADER__ path is disabled on DX11).
///////////////////////////////////////////////////////////////////////////////////////////////

static PyObject* shaderMgrBeginDX11(PyObject* poSelf, PyObject* poArgs)
{
	return Py_BuildNone();
}

static PyObject* shaderMgrEndDX11(PyObject* poSelf, PyObject* poArgs)
{
	return Py_BuildNone();
}

static PyObject* shaderMgrShowShaderDX11(PyObject* poSelf, PyObject* poArgs)
{
	return Py_BuildNone();
}

static PyObject* shaderMgrHideShaderDX11(PyObject* poSelf, PyObject* poArgs)
{
	return Py_BuildNone();
}

static PyObject* shaderMgrSetBrightnessDX11(PyObject* poSelf, PyObject* poArgs)
{
	float fValue;
	if (!PyTuple_GetFloat(poArgs, 0, &fValue))
		return Py_BuildException();
	CPythonSystem::Instance().SetColorBrightness(fValue);
	return Py_BuildNone();
}

static PyObject* shaderMgrGetBrightnessDX11(PyObject* poSelf, PyObject* poArgs)
{
	return Py_BuildValue("f", CPythonSystem::Instance().GetColorBrightness());
}

static PyObject* shaderMgrSetSaturationDX11(PyObject* poSelf, PyObject* poArgs)
{
	float fValue;
	if (!PyTuple_GetFloat(poArgs, 0, &fValue))
		return Py_BuildException();
	CPythonSystem::Instance().SetColorSaturation(fValue);
	return Py_BuildNone();
}

static PyObject* shaderMgrGetSaturationDX11(PyObject* poSelf, PyObject* poArgs)
{
	return Py_BuildValue("f", CPythonSystem::Instance().GetColorSaturation());
}

static PyObject* shaderMgrSetContrastDX11(PyObject* poSelf, PyObject* poArgs)
{
	float fValue;
	if (!PyTuple_GetFloat(poArgs, 0, &fValue))
		return Py_BuildException();
	CPythonSystem::Instance().SetColorContrast(fValue);
	return Py_BuildNone();
}

static PyObject* shaderMgrGetContrastDX11(PyObject* poSelf, PyObject* poArgs)
{
	return Py_BuildValue("f", CPythonSystem::Instance().GetColorContrast());
}

static PyObject* shaderMgrSetHueDX11(PyObject* poSelf, PyObject* poArgs)
{
	float fValue;
	if (!PyTuple_GetFloat(poArgs, 0, &fValue))
		return Py_BuildException();
	CPythonSystem::Instance().SetColorHue(fValue);
	return Py_BuildNone();
}

static PyObject* shaderMgrGetHueDX11(PyObject* poSelf, PyObject* poArgs)
{
	return Py_BuildValue("f", CPythonSystem::Instance().GetColorHue());
}

static PyObject* shaderMgrSetVibranceDX11(PyObject* poSelf, PyObject* poArgs)
{
	float fValue;
	if (!PyTuple_GetFloat(poArgs, 0, &fValue))
		return Py_BuildException();
	CPythonSystem::Instance().SetColorVibrance(fValue);
	return Py_BuildNone();
}

static PyObject* shaderMgrGetVibranceDX11(PyObject* poSelf, PyObject* poArgs)
{
	return Py_BuildValue("f", CPythonSystem::Instance().GetColorVibrance());
}

static PyObject* shaderMgrSetSharpnessDX11(PyObject* poSelf, PyObject* poArgs)
{
	float fValue;
	if (!PyTuple_GetFloat(poArgs, 0, &fValue))
		return Py_BuildException();
	CPythonSystem::Instance().SetColorSharpness(fValue);
	return Py_BuildNone();
}

static PyObject* shaderMgrGetSharpnessDX11(PyObject* poSelf, PyObject* poArgs)
{
	return Py_BuildValue("f", CPythonSystem::Instance().GetColorSharpness());
}

static PyObject* shaderMgrGetColorSettingsDX11(PyObject* poSelf, PyObject* poArgs)
{
	CPythonSystem& s = CPythonSystem::Instance();
	return Py_BuildValue("ffffff",
		s.GetColorBrightness(),
		s.GetColorSaturation(),
		s.GetColorContrast(),
		s.GetColorHue(),
		s.GetColorVibrance(),
		s.GetColorSharpness());
}

void initshadermgr()
{
	static PyMethodDef s_methods[] =
	{
		{ "Begin",				shaderMgrBeginDX11,			METH_VARARGS },
		{ "End",				shaderMgrEndDX11,			METH_VARARGS },
		{ "ShowShader",			shaderMgrShowShaderDX11,	METH_VARARGS },
		{ "HideShader",			shaderMgrHideShaderDX11,	METH_VARARGS },
		{ "SetBrightness",		shaderMgrSetBrightnessDX11,	METH_VARARGS },
		{ "GetBrightness",		shaderMgrGetBrightnessDX11,	METH_VARARGS },
		{ "SetSaturation",		shaderMgrSetSaturationDX11,	METH_VARARGS },
		{ "GetSaturation",		shaderMgrGetSaturationDX11,	METH_VARARGS },
		{ "SetContrast",		shaderMgrSetContrastDX11,	METH_VARARGS },
		{ "GetContrast",		shaderMgrGetContrastDX11,	METH_VARARGS },
		{ "SetHue",				shaderMgrSetHueDX11,		METH_VARARGS },
		{ "GetHue",				shaderMgrGetHueDX11,		METH_VARARGS },
		{ "SetVibrance",		shaderMgrSetVibranceDX11,	METH_VARARGS },
		{ "GetVibrance",		shaderMgrGetVibranceDX11,	METH_VARARGS },
		{ "SetSharpness",		shaderMgrSetSharpnessDX11,	METH_VARARGS },
		{ "GetSharpness",		shaderMgrGetSharpnessDX11,	METH_VARARGS },
		{ "GetColorSettings",	shaderMgrGetColorSettingsDX11, METH_VARARGS },
		{ NULL,					NULL,						NULL		 },
	};

	PyObject* poModule = Py_InitModule("shaderMgr", s_methods);
	// Keep constants used by game.py ShowShader(COLOR_SETTINGS) and uitaskbar low-HP flash.
	PyModule_AddIntConstant(poModule, "SHADER_TYPE_RED_FLASH", 4);
	PyModule_AddIntConstant(poModule, "SHADER_TYPE_COLOR_SETTINGS", 5);
	PyModule_AddIntConstant(poModule, "SHADER_RENDER_TYPE_GAME_SCREEN", 0);
	PyModule_AddIntConstant(poModule, "SHADER_RENDER_TYPE_OTHER", 1);
	PyModule_AddIntConstant(poModule, "IS_DX11_COLOR_BRIDGE", 1);
}
#endif // ENABLE_SETTING_COLOR

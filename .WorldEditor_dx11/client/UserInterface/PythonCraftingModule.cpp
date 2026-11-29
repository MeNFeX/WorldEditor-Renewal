#include "stdafx.h"

#ifdef CRAFTING_SYSTEM

#include "PythonCrafting.h"

PyObject* craftingOpen(PyObject* poSelf, PyObject* poArgs)
{
	CPythonCrafting& rkCrafting = CPythonCrafting::Instance();
	
	// Load recipes only on first open (when we have no recipes at all)
	// This prevents reloading on every window open/close cycle
	static bool s_bInitialized = false;
	if (!s_bInitialized && rkCrafting.GetRecipeCount() == 0)
	{
		rkCrafting.TryLoadRecipes();
		s_bInitialized = true;
	}
	
	rkCrafting.Open();
	return Py_BuildNone();
}

PyObject* craftingClose(PyObject* poSelf, PyObject* poArgs)
{
	CPythonCrafting& rkCrafting = CPythonCrafting::Instance();
	rkCrafting.Close();
	return Py_BuildNone();
}

PyObject* craftingIsOpen(PyObject* poSelf, PyObject* poArgs)
{
	CPythonCrafting& rkCrafting = CPythonCrafting::Instance();
	return Py_BuildValue("i", rkCrafting.IsOpen());
}

PyObject* craftingOpenHandler(PyObject* poSelf, PyObject* poArgs)
{
	PyObject* poHandler;
	if (!PyTuple_GetObject(poArgs, 0, &poHandler))
		return Py_BuildException();

	CPythonCrafting& rkCrafting = CPythonCrafting::Instance();
	rkCrafting.SetOpenHandler(poHandler);
	return Py_BuildNone();
}

PyObject* craftingGetCategoryCount(PyObject* poSelf, PyObject* poArgs)
{
	CPythonCrafting& rkCrafting = CPythonCrafting::Instance();
	return Py_BuildValue("i", rkCrafting.GetCategoryCount());
}

PyObject* craftingGetCategoryName(PyObject* poSelf, PyObject* poArgs)
{
	int iCategoryID;
	if (!PyTuple_GetInteger(poArgs, 0, &iCategoryID))
		return Py_BuildException();

	CPythonCrafting& rkCrafting = CPythonCrafting::Instance();
	return Py_BuildValue("s", rkCrafting.GetCategoryName(static_cast<BYTE>(iCategoryID)));
}

PyObject* craftingGetCraftingCount(PyObject* poSelf, PyObject* poArgs)
{
	CPythonCrafting& rkCrafting = CPythonCrafting::Instance();
	return Py_BuildValue("i", rkCrafting.GetRecipeCount());
}

PyObject* craftingGetCraftingById(PyObject* poSelf, PyObject* poArgs)
{
	int iRecipeID;
	if (!PyTuple_GetInteger(poArgs, 0, &iRecipeID))
		return Py_BuildException();

	CPythonCrafting& rkCrafting = CPythonCrafting::Instance();
	CPythonCrafting::TCraftingRecipe* pRecipe = NULL;

	if (!rkCrafting.GetRecipeByIndex(iRecipeID - 1, &pRecipe))
		return Py_BuildValue("()");

	// Build material list
	PyObject* poMaterialList = PyList_New(8);
	for (int i = 0; i < 8; ++i)
	{
		if (i < (int)pRecipe->vecMaterials.size())
			PyList_SetItem(poMaterialList, i, Py_BuildValue("i", pRecipe->vecMaterials[i].dwVnum));
		else
			PyList_SetItem(poMaterialList, i, Py_BuildValue("i", 0));
	}

	// Build material count list
	PyObject* poMaterialCountList = PyList_New(8);
	for (int i = 0; i < 8; ++i)
	{
		if (i < (int)pRecipe->vecMaterials.size())
			PyList_SetItem(poMaterialCountList, i, Py_BuildValue("i", pRecipe->vecMaterials[i].dwCount));
		else
			PyList_SetItem(poMaterialCountList, i, Py_BuildValue("i", 0));
	}

	// Return format: (RecipeID, CategoryID, ResultVnum, Cost, [Materials], [MaterialCounts], Chance)
	return Py_BuildValue("(iiiiNNi)", 
		pRecipe->dwRecipeID,
		pRecipe->byCategoryID,
		pRecipe->dwResultVnum,
		pRecipe->dwCost,
		poMaterialList,
		poMaterialCountList,
		pRecipe->byChance
	);
}

PyObject* craftingMakeItem(PyObject* poSelf, PyObject* poArgs)
{
	int iRecipeID;
	if (!PyTuple_GetInteger(poArgs, 0, &iRecipeID))
		return Py_BuildException();

	int iCount;
	if (!PyTuple_GetInteger(poArgs, 1, &iCount))
		return Py_BuildException();

	int iItemVnum = 0;
	PyTuple_GetInteger(poArgs, 2, &iItemVnum);

	CPythonCrafting& rkCrafting = CPythonCrafting::Instance();
	rkCrafting.MakeItem(static_cast<DWORD>(iRecipeID), static_cast<DWORD>(iCount), static_cast<DWORD>(iItemVnum));

	return Py_BuildNone();
}

PyObject* craftingLoadFromFile(PyObject* poSelf, PyObject* poArgs)
{
	char* szPath = NULL;
	if (!PyTuple_GetString(poArgs, 0, &szPath))
		return Py_BuildException();

	CPythonCrafting& rkCrafting = CPythonCrafting::Instance();
	return Py_BuildValue("i", rkCrafting.LoadRecipesFromFile(szPath) ? 1 : 0);
}

void initcrafting()
{
	static PyMethodDef s_methods[] =
	{
		{ "Open", 				craftingOpen, 				METH_VARARGS },
		{ "Close", 				craftingClose, 				METH_VARARGS },
		{ "IsOpen", 				craftingIsOpen, 				METH_VARARGS },
		{ "OpenHandler", 		craftingOpenHandler, 		METH_VARARGS },
		{ "GetCategoryCount", 	craftingGetCategoryCount, 	METH_VARARGS },
		{ "GetCategoryName", 	craftingGetCategoryName, 	METH_VARARGS },
		{ "GetCraftingCount", 	craftingGetCraftingCount, 	METH_VARARGS },
		{ "GetCraftingById", 	craftingGetCraftingById, 	METH_VARARGS },
		{ "MakeItem", 			craftingMakeItem, 			METH_VARARGS },
		{ "LoadFromFile", 		craftingLoadFromFile, 		METH_VARARGS },
		{ NULL, NULL, NULL },
	};

	PyObject* poModule = Py_InitModule("crafting", s_methods);
}

#endif // CRAFTING_SYSTEM

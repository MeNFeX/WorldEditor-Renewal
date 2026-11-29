#include "stdafx.h"

#ifdef CRAFTING_SYSTEM

#include "PythonCrafting.h"
#include "PythonNetworkStream.h"
#include "Locale.h"
// For pack-based file loading
#include "../EterPack/EterPackManager.h"
#include "../eterLib/ResourceManager.h"

#ifdef CRAFTING_SYSTEM
// Ensure the singleton is constructed before any Instance() use
static CPythonCrafting gs_kPythonCraftingInstance;
#endif

CPythonCrafting::CPythonCrafting()
{
	Clear();
}

CPythonCrafting::~CPythonCrafting()
{
	Clear();
}

void CPythonCrafting::Clear()
{
	m_isOpen = FALSE;
	m_poOpenHandler = NULL;
	m_mapCategories.clear();
	m_mapRecipes.clear();
	m_vecRecipeIDs.clear();
}

void CPythonCrafting::ClearRecipes()
{
	m_mapRecipes.clear();
	m_vecRecipeIDs.clear();
}

void CPythonCrafting::Open()
{
	m_isOpen = TRUE;
}

void CPythonCrafting::Close()
{
	m_isOpen = FALSE;
	// Don't clear categories - they should persist for the session
	// Categories are only reloaded when locale changes
}

BOOL CPythonCrafting::IsOpen() const
{
	return m_isOpen;
}

void CPythonCrafting::SetOpenHandler(PyObject* poHandler)
{
	m_poOpenHandler = poHandler;
}

void CPythonCrafting::AddCategory(BYTE byCategoryID, const std::string& strName)
{
	m_mapCategories[byCategoryID] = strName;
}

BYTE CPythonCrafting::GetCategoryCount() const
{
	BYTE count = static_cast<BYTE>(m_mapCategories.size());
	return count;
}

const char* CPythonCrafting::GetCategoryName(BYTE byCategoryID) const
{
	TCategoryMap::const_iterator it = m_mapCategories.find(byCategoryID);
	if (it != m_mapCategories.end())
		return it->second.c_str();
	return "";
}

void CPythonCrafting::AddRecipe(const TCraftingRecipe& recipe)
{
	m_mapRecipes[recipe.dwRecipeID] = recipe;
	m_vecRecipeIDs.push_back(recipe.dwRecipeID);
}

DWORD CPythonCrafting::GetRecipeCount() const
{
	return static_cast<DWORD>(m_mapRecipes.size());
}

BOOL CPythonCrafting::GetRecipeByID(DWORD dwRecipeID, TCraftingRecipe** ppRecipe)
{
	TCraftingRecipeMap::iterator it = m_mapRecipes.find(dwRecipeID);
	if (it == m_mapRecipes.end())
		return FALSE;

	*ppRecipe = &it->second;
	return TRUE;
}

BOOL CPythonCrafting::GetRecipeByIndex(DWORD dwIndex, TCraftingRecipe** ppRecipe)
{
	if (dwIndex >= m_vecRecipeIDs.size())
		return FALSE;

	DWORD dwRecipeID = m_vecRecipeIDs[dwIndex];
	return GetRecipeByID(dwRecipeID, ppRecipe);
}

void CPythonCrafting::MakeItem(DWORD dwRecipeID, DWORD dwCount, DWORD dwItemVnum)
{
	CPythonNetworkStream& rkNetStream = CPythonNetworkStream::Instance();
	
	// Send crafting request packet to server
	TPacketCGCraftingMake packet;
	packet.header = HEADER_CG_CRAFTING_MAKE;
	packet.dwRecipeID = dwRecipeID;
	packet.dwCount = dwCount;
	packet.dwImproveItemVnum = dwItemVnum;
	
	if (!rkNetStream.Send(sizeof(packet), &packet))
	{
		return;
	}
	
	rkNetStream.SendSequence();
}

bool CPythonCrafting::LoadRecipesFromFile(const char* szFileName)
{
	FILE* fp = fopen(szFileName, "r");
	if (!fp)
		return false;

	ClearRecipes();
	// Categories should already be loaded from locale file

	char line[1024];
	while (fgets(line, sizeof(line), fp))
	{
		if (line[0] == '#' || line[0] == '\n')
			continue;

		TCraftingRecipe recipe; // local struct mirrors server

		char* token = strtok(line, " \t\n");
		if (!token) continue;
		recipe.dwRecipeID = atoi(token);

		token = strtok(NULL, " \t\n");
		if (!token) continue;
		recipe.byCategoryID = static_cast<BYTE>(atoi(token));

		token = strtok(NULL, " \t\n");
		if (!token) continue;
		recipe.dwResultVnum = atoi(token);

		token = strtok(NULL, " \t\n");
		if (!token) continue;
		recipe.dwCost = atoi(token);

		token = strtok(NULL, " \t\n");
		if (!token) continue;
		recipe.byChance = static_cast<BYTE>(atoi(token));

		recipe.vecMaterials.clear();
		while ((token = strtok(NULL, " \t\n")) != NULL)
		{
			TCraftingMaterial material;
			material.dwVnum = atoi(token);
			token = strtok(NULL, " \t\n");
			if (!token) break;
			material.dwCount = atoi(token);
			if (material.dwVnum > 0 && material.dwCount > 0)
				recipe.vecMaterials.push_back(material);
		}

		AddRecipe(recipe);
	}

	fclose(fp);
	return true;
}

bool CPythonCrafting::LoadRecipesFromPack(const char* c_szFileName)
{
	CMappedFile File;
	LPCVOID pData = nullptr;
	if (!CEterPackManager::Instance().Get(File, c_szFileName, &pData, __FUNCTION__))
		return false;

	ClearRecipes();
	// Categories should already be loaded from locale file

	CMemoryTextFileLoader textFileLoader;
	textFileLoader.Bind(File.Size(), pData);

	CTokenVector TokenVector;
	for (DWORD i = 0; i < textFileLoader.GetLineCount(); ++i)
	{
		if (!textFileLoader.SplitLine(i, &TokenVector, " \t"))
			continue;

		if (TokenVector.empty())
			continue;

		if (TokenVector[0].size() && TokenVector[0][0] == '#')
			continue;

		if (TokenVector.size() < 5)
			continue;

		TCraftingRecipe recipe;
		recipe.dwRecipeID    = strtoul(TokenVector[0].c_str(), nullptr, 10);
		recipe.byCategoryID  = static_cast<BYTE>(strtoul(TokenVector[1].c_str(), nullptr, 10));
		recipe.dwResultVnum  = strtoul(TokenVector[2].c_str(), nullptr, 10);
		recipe.dwCost        = strtoul(TokenVector[3].c_str(), nullptr, 10);
		recipe.byChance      = static_cast<BYTE>(strtoul(TokenVector[4].c_str(), nullptr, 10));

		recipe.vecMaterials.clear();
		for (size_t t = 5; t + 1 < TokenVector.size(); t += 2)
		{
			TCraftingMaterial material;
			material.dwVnum  = strtoul(TokenVector[t].c_str(), nullptr, 10);
			material.dwCount = strtoul(TokenVector[t + 1].c_str(), nullptr, 10);
			if (material.dwVnum > 0 && material.dwCount > 0)
				recipe.vecMaterials.push_back(material);
		}

		AddRecipe(recipe);
	}

	return true;
}

bool CPythonCrafting::LoadCategoriesFromPack(const char* c_szFileName)
{
	CMappedFile File;
	LPCVOID pData = nullptr;
	if (!CEterPackManager::Instance().Get(File, c_szFileName, &pData, __FUNCTION__))
		return false;

	CMemoryTextFileLoader textFileLoader;
	textFileLoader.Bind(File.Size(), pData);

	CTokenVector TokenVector;
	for (DWORD i = 0; i < textFileLoader.GetLineCount(); ++i)
	{
		if (!textFileLoader.SplitLine(i, &TokenVector, " \t"))
			continue;

		if (TokenVector.empty())
			continue;

		if (TokenVector[0].size() && TokenVector[0][0] == '#')
			continue;

		if (TokenVector.size() < 2)
			continue;

		BYTE byCategoryID = static_cast<BYTE>(strtoul(TokenVector[0].c_str(), nullptr, 10));
		std::string strCategoryName = TokenVector[1];

		// If name has multiple tokens (spaces), join them
		for (size_t t = 2; t < TokenVector.size(); ++t)
		{
			strCategoryName += " ";
			strCategoryName += TokenVector[t];
		}

		AddCategory(byCategoryID, strCategoryName);
	}

	return true;
}

bool CPythonCrafting::TryLoadRecipes()
{
	// Try current locale path first, then fallback to locale/common, then root
	char szFileName[256];

	_snprintf(szFileName, sizeof(szFileName), "%s/crafting_recipes.txt", LocaleService_GetLocalePath());
	if (LoadRecipesFromPack(szFileName))
		return true;

	_snprintf(szFileName, sizeof(szFileName), "%s/crafting_recipes.txt", "locale/common");
	if (LoadRecipesFromPack(szFileName))
		return true;

	return LoadRecipesFromPack("crafting_recipes.txt");
}

void CPythonCrafting::EnsureDefaultCategories()
{
	// Only add if categories haven't been initialized yet
	if (!m_mapCategories.empty())
	{
		return;
	}
	
	AddCategory(1, "Weapons");
	AddCategory(2, "Armor");
	AddCategory(3, "Accessories");
	AddCategory(4, "Potions");
	AddCategory(5, "Other");
}

#endif // CRAFTING_SYSTEM

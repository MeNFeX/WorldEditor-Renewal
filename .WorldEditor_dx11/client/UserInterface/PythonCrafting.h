#pragma once

#ifdef CRAFTING_SYSTEM

#include <map>
#include <vector>

class CPythonCrafting : public CSingleton<CPythonCrafting>
{
public:
	struct TCraftingMaterial
	{
		DWORD dwVnum;
		DWORD dwCount;
	};

	struct TCraftingRecipe
	{
		DWORD dwRecipeID;
		BYTE byCategoryID;
		DWORD dwResultVnum;
		DWORD dwCost;
		std::vector<TCraftingMaterial> vecMaterials;
		BYTE byChance;
	};

	typedef std::map<DWORD, TCraftingRecipe> TCraftingRecipeMap;
	typedef std::map<BYTE, std::string> TCategoryMap;

public:
	CPythonCrafting();
	virtual ~CPythonCrafting();

	void Clear();
	void ClearRecipes(); // Clear only recipes, keep categories
	void Open();
	void Close();
	BOOL IsOpen() const;

	void SetOpenHandler(PyObject* poHandler);

	// Categories
	void AddCategory(BYTE byCategoryID, const std::string& strName);
	BYTE GetCategoryCount() const;
	const char* GetCategoryName(BYTE byCategoryID) const;

	// Crafting recipes
	void AddRecipe(const TCraftingRecipe& recipe);
	DWORD GetRecipeCount() const;
	BOOL GetRecipeByID(DWORD dwRecipeID, TCraftingRecipe** ppRecipe);
	BOOL GetRecipeByIndex(DWORD dwIndex, TCraftingRecipe** ppRecipe);

	// Crafting action
	void MakeItem(DWORD dwRecipeID, DWORD dwCount, DWORD dwItemVnum);

	// Load recipes from a text file (same format as server)
	bool LoadRecipesFromFile(const char* szFileName);
	// Load recipes using the pack manager (reads from pack paths like locale/<lang>)
	bool LoadRecipesFromPack(const char* szFileName);
	// Load category names from pack file (locale/<lang>/crafting_categories.txt)
	bool LoadCategoriesFromPack(const char* szFileName);
	// Convenience: try multiple common paths and load the first that exists
	bool TryLoadRecipes();
	// Ensure default category labels exist (client-side for standalone use)
	void EnsureDefaultCategories();

private:
	BOOL m_isOpen;
	PyObject* m_poOpenHandler;

	TCategoryMap m_mapCategories;
	TCraftingRecipeMap m_mapRecipes;
	std::vector<DWORD> m_vecRecipeIDs; // For index-based access
};

#endif // CRAFTING_SYSTEM

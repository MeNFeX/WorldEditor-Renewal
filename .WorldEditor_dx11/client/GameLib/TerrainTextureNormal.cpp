#include "StdAfx.h"
#include "TerrainTextureNormal.h"
#include "TerrainNormalDebug.h"

#include "../eterBase/Filename.h"
#include "../eterLib/ResourceManager.h"
#include "../eterLib/GrpImage.h"

namespace
{
	std::string MakeTerrainNormalMapPath(const std::string& albedoPath)
	{
		if (albedoPath.empty())
			return std::string();

		std::string path = albedoPath;
		std::string ext = CFileNameHelper::GetExtension(path);
		std::string noExt = CFileNameHelper::NoExtension(path);
		if (!ext.empty())
			return noExt + "_n." + ext;
		return noExt + "_n.dds";
	}
}

const char* TerrainTextureNormal_EnsureLoaded(TTerrainTexture& rTex, int iTextureIndex)
{
	if (rTex.bNormalMapLookupDone)
		return rTex.pd3dNormalTexture ? "cached_ok" : "cached_missing";

	rTex.bNormalMapLookupDone = true;
	rTex.pd3dNormalTexture = NULL;

	std::string albedoPath = rTex.stFilename;
	if (albedoPath.empty())
	{
		CGraphicImage* pAlbedoImage = rTex.ImageInstance.GetGraphicImagePointer();
		if (pAlbedoImage)
			albedoPath = pAlbedoImage->GetFileName();
	}

	if (albedoPath.empty())
	{
		if (iTextureIndex >= 0)
			TerrainNormalDebugLogTextureLookup(rTex, iTextureIndex, NULL, NULL, "no_albedo_path");
		return "no_albedo_path";
	}

	// v130: the surface maps (_roughness / _ao / _height) load on their own.
	// Before, they were only looked up after a _n.dds was found, so every
	// terrain texture without a normal map silently had no surface maps.
	{
		const char* const suffixes[] = {"_roughness.dds", "_ao.dds", "_h.dds", "_orm.dds"};
		const auto stem = CFileNameHelper::NoExtension(albedoPath);
		auto& resources = CResourceManager::Instance();
		for (size_t i = 0; i < _countof(suffixes); ++i)
		{
			rTex.SurfaceImages[i].Destroy();
			rTex.SurfaceTextures[i] = nullptr;
			auto path = stem + suffixes[i];
		if (i == 2 && !resources.IsFileExist(path.c_str(), __FUNCTION__))
			path = stem + "_height.dds";
			if (!resources.IsFileExist(path.c_str(), __FUNCTION__))
				continue;
			auto* image = static_cast<CGraphicImage*>(resources.GetResourcePointer(path.c_str()));
			if (!image)
				continue;
			rTex.SurfaceImages[i].SetImagePointer(image);
			if (image->EnsureTextureReady(true))
				rTex.SurfaceTextures[i] = image->GetTextureReference().GetD3DTexture();
		}
	}

	const std::string normalPath = MakeTerrainNormalMapPath(albedoPath);
	CResource* pResource = CResourceManager::Instance().GetResourcePointer(normalPath.c_str());
	if (!pResource)
	{
		if (iTextureIndex >= 0)
			TerrainNormalDebugLogTextureLookup(rTex, iTextureIndex, albedoPath.c_str(), normalPath.c_str(), "not_in_pack");
		return "not_in_pack";
	}

	if (!pResource->IsType(CGraphicImage::Type()))
	{
		if (iTextureIndex >= 0)
			TerrainNormalDebugLogTextureLookup(rTex, iTextureIndex, albedoPath.c_str(), normalPath.c_str(), "wrong_type");
		return "wrong_type";
	}

	CGraphicImage* pImage = static_cast<CGraphicImage*>(pResource);
	if (pImage->IsEmpty())
		pImage->Load();

	if (pImage->IsEmpty())
	{
		if (iTextureIndex >= 0)
			TerrainNormalDebugLogTextureLookup(rTex, iTextureIndex, albedoPath.c_str(), normalPath.c_str(), "empty_after_load");
		return "empty_after_load";
	}

	if (!pImage->EnsureTextureReady(true))
	{
		if (iTextureIndex >= 0)
			TerrainNormalDebugLogTextureLookup(rTex, iTextureIndex, albedoPath.c_str(), normalPath.c_str(), "d3d_create_failed");
		return "d3d_create_failed";
	}

	rTex.NormalImageInstance.SetImagePointer(pImage);
	CGraphicTexture* pTex = rTex.NormalImageInstance.GetTexturePointer();
	if (!pTex || pTex->IsEmpty())
	{
		if (iTextureIndex >= 0)
			TerrainNormalDebugLogTextureLookup(rTex, iTextureIndex, albedoPath.c_str(), normalPath.c_str(), "d3d_null");
		return "d3d_null";
	}

	rTex.pd3dNormalTexture = pTex->GetD3DTexture();
	if (iTextureIndex >= 0)
		TerrainNormalDebugLogTextureLookup(rTex, iTextureIndex, albedoPath.c_str(), normalPath.c_str(), "ok");

	return "ok";
}

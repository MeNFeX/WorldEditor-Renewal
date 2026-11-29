#pragma once

// bool GrannyMeshGetTextureAnimation(granny_mesh* pgrnMesh, float* puVelocity, float* pvVelocity);
// bool GrannyMeshIsTextureAnimation(granny_mesh* pgrnMesh);
bool GrannyMeshIsDeform(granny_mesh* pgrnMesh);

class CGraphicImage;

struct SMaterialData
{
	CGraphicImage * pImage;
	float fSpecularPower;
	BOOL isSpecularEnable;
	BYTE bSphereMapIndex;
	// Legacy flag (unused for scroll). Armor/sash/weapon all use live sphere scroll.
	BYTE bCalmSpecular;

	SMaterialData()
		: pImage(NULL)
		, fSpecularPower(0.0f)
		, isSpecularEnable(FALSE)
		, bSphereMapIndex(0)
		, bCalmSpecular(0)
	{
	}
};


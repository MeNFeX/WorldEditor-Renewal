#pragma once
#include <SpeedTreeRT.h>
#include "AthVegConfig.h"
#include "AthTreeWrapper.h"
#include <vector>
#include <map>

#define Forest_RenderFakeShadow (1 << -1)
#define Forest_RenderBranches (1 << 0)
#define Forest_RenderLeaves (1 << 1)
#define Forest_RenderFronds (1 << 2)
#define Forest_RenderBillboards (1 << 3)
#define Forest_RenderAll ((1 << 4) - 1)
#define Forest_RenderToShadow (1 << 5)
#define Forest_RenderToMiniMap (1 << 6)

class CAthTreeForest
{
public:
	typedef std::map<DWORD, CAthTreeWrapper*> TTreeMap;

public:
	CAthTreeForest();
	virtual						~CAthTreeForest();
	void						ClearMainTree();

	BOOL						GetMainTree(DWORD dwCRC, CAthTreeWrapper** ppMainTree, const char* c_pszFileName);
	CAthTreeWrapper* GetMainTree(DWORD dwCRC);
	void						DeleteMainTree(DWORD dwCRC);

	CAthTreeWrapper* CreateInstance(float x, float y, float z, DWORD dwTreeCRC, const char* c_pszTreeName);
	void						DeleteInstance(CAthTreeWrapper* pTree);

	void						UpdateSystem(float fCurrentTime);
	void						Clear();
	void						SyncDynamicTreeLightFromFrustum();
	void						SetLight(const float* afDirection, const float* afAmbient, const float* afDiffuse);
	void						SetFog(float fFogNear, float fFogFar);
	void						ClearFog();
	const float* GetExtents(void) const { return m_afForestExtents; }
	float						GetWindStrength(void) const { return m_fWindStrength; }
	void						SetWindStrength(float fStrength);
	void						SetupWindMatrices(float fTimeInSecs);

	// wind override (game options / environment)
	void						SetEnvWindOverride(float f)					{ m_fEnvWindOverride = f; }
	void						SetTreeWindMultiplier(float f)				{ m_fTreeWindMultiplier = f; }
	float						GetEnvWindOverride(void) const				{ return m_fEnvWindOverride; }
	float						GetTreeWindMultiplier(void) const			{ return m_fTreeWindMultiplier; }
	bool						HasEnvWindOverride(void) const				{ return m_fEnvWindOverride >= 0.0f; }

	virtual	void				UploadWindMatrix(unsigned int uiLocation, const float* pMatrix) const = 0;
	void						ReuploadWindMatrices(void) const;
	virtual void				Render(unsigned long ulRenderBitVector = Forest_RenderAll) = 0;
	virtual void				Render2(unsigned long ulRenderBitVector) = 0;
#ifdef AET2_WATER_REFLECTION
	virtual void				RenderReflection(unsigned long ulRenderBitVector = Forest_RenderAll) = 0;
#endif
	virtual void				Render3(unsigned long ulRenderBitVector) = 0;
	virtual bool				SetRenderingDevice(ID3D11Device* pDevice) = 0;
	virtual	void				UpdateCompundMatrix(const Vector3& c_rEyeVec, const Matrix& c_rmatView, const Matrix& c_rmatProj) = 0;
	virtual	void				UpdateCompundMatrix2(const Vector3& c_rEyeVec, const Matrix& c_rmatView, const Matrix& c_rmatProj) = 0;
protected:
	TTreeMap					m_pMainTreeMap;
	float						m_afLighting[12];
	float						m_afFog[4];
private:
	void						AdjustExtents(float x, float y, float z);
	float						m_afForestExtents[6];
	float						m_fWindStrength;
	float						m_fEnvWindOverride = -1.0f;
	float						m_fTreeWindMultiplier = 1.0f;
	float						m_fAccumTime;
	float						m_afLastWindMatrices[c_nNumWindMatrices][16];
};
//martysama0134's 484266e236b8a7567df2ca6d4004b570

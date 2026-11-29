#pragma once
#include <granny.h>
#include <windows.h>
#include <d3d11.h>

#include "../eterlib/ReferenceObject.h"
#include "../eterlib/Ref.h"
#include "../eterlib/GrpImageInstance.h"
#include "Util.h"

class CGrannyMaterial : public CReferenceObject
{
	public:
		typedef CRef<CGrannyMaterial> TRef;

		static void CreateSphereMap(UINT uMapIndex, const char* c_szSphereMapImageFileName);
		static void DestroySphereMap();

		// State caching for performance - call at frame start
		static void ResetRenderStateCache();
		static void RestoreRenderStateCache();

	public:
		enum EType
		{
			TYPE_DIFFUSE_PNT,
			TYPE_BLEND_PNT,
			TYPE_MAX_NUM
		};

	public:
		static void TranslateSpecularMatrix(float fAddX, float fAddY, float fAddZ);

	private:
		static Matrix ms_matSpecular;
		static Vector3 ms_v3SpecularTrans;

	public:
		CGrannyMaterial();
		virtual ~CGrannyMaterial();

		void					Destroy();
		void					Copy(CGrannyMaterial& rkMtrl);
		bool					IsEqual(granny_material * pgrnMaterial) const;
		bool					IsIn(const char* c_szImageName, int* iStage);
		void					SetSpecularInfo(BOOL bFlag, float fPower, BYTE uSphereMapIndex, bool bCalm = false);

		void BindBuildingMaps() const;
		void					ApplyRenderState();
		void					RestorePipelineState();

		// Enemy/mob draws: ignore specular flag (shared palette / table leftovers).
		static void				SetForceDiffuseOnly(bool bForce);
		static bool				IsForceDiffuseOnly();

	protected:
		void					Initialize();

	public:
		bool					CreateFromGrannyMaterialPointer(granny_material* pgrnMaterial);
		void					SetImagePointer(int iStage, CGraphicImage* pImage);

		CGrannyMaterial::EType	GetType() const;
		CGraphicImage *			GetImagePointer(int iStage) const;

		const CGraphicTexture * GetDiffuseTexture() const;
		const CGraphicTexture * GetOpacityTexture() const;

		ID3D11ShaderResourceView*	GetD3DTexture(int iStage) const;
		bool					IsTextureLoaded() const;

		bool					IsTwoSided() const		{ return m_bTwoSideRender; }
		bool					IsSpecularEnable() const { return m_bSpecularEnable != FALSE; }
		// v104: identity of everything ApplyRenderState reads for this material
		// (both images + specular / sphere map / calm / two-side / type). Two
		// materials with the same key render identically.
		unsigned long long		GetRenderStateKey() const
		{
			unsigned long long h = 1469598103934665603ull;
			auto mix = [&h](unsigned long long v) { h ^= v; h *= 1099511628211ull; };
			mix((unsigned long long)(UINT_PTR)GetImagePointer(0));
			mix((unsigned long long)(UINT_PTR)GetImagePointer(1));
			mix((unsigned long long)*reinterpret_cast<const unsigned int*>(&m_fSpecularPower));
			mix((unsigned long long)(m_bSpecularEnable != FALSE));
			mix((unsigned long long)m_bCalmSpecular);
			mix((unsigned long long)m_bTwoSideRender);
			mix((unsigned long long)m_bSphereMapIndex);
			mix((unsigned long long)m_eType);
			return h;
		}
		void					BindSphereMap();
		static void ResetSpecularScrollClock();
		static void AdvanceSpecularScroll();

	protected:
		CGraphicImage *			__GetImagePointer(const char * c_szFileName);

		BOOL					__IsSpecularEnable() const;
		float					__GetSpecularPower() const;

		void					__ApplyDiffuseRenderState();
		void					__RestoreDiffuseRenderState();
		void					__ApplySpecularRenderState();
		void					__RestoreSpecularRenderState();

	protected:
		granny_material *		m_pgrnMaterial;
		CGraphicImage::TRef		m_roImage[2];
		CGraphicImage::TRef m_buildingMaps[4];
		EType					m_eType;

		float					m_fSpecularPower;
		BOOL					m_bSpecularEnable;
		bool					m_bCalmSpecular;
		bool					m_bTwoSideRender;
		DWORD					m_dwLastCullRenderStateForTwoSideRendering;
		BYTE					m_bSphereMapIndex;

		void (CGrannyMaterial::*m_pfnApplyRenderState)();
		void (CGrannyMaterial::*m_pfnRestoreRenderState)();

	private:
		enum
		{
			SPHEREMAP_NUM = 10,
		};
		static CGraphicImageInstance ms_akSphereMapInstance[SPHEREMAP_NUM];

		static thread_local ID3D11ShaderResourceView* ms_pLastTexture[2];
		static thread_local CGrannyMaterial* ms_pLastMaterial;
		static thread_local bool ms_bSpecularStateApplied;
		static thread_local bool ms_bTwoSideStateApplied;
		static thread_local bool ms_bForceDiffuseOnly;
};

class CGrannyMaterialPalette
{
	public:
		CGrannyMaterialPalette();
		virtual ~CGrannyMaterialPalette();

		void	Clear();
		void	Copy(const CGrannyMaterialPalette& rkMtrlPalSrc);

		DWORD	RegisterMaterial(granny_material* pgrnMaterial);
		void	SetMaterialImagePointer(const char* c_szMtrlName, CGraphicImage* pImage);
		void	SetMaterialData(const char* c_szMtrlName, const SMaterialData& c_rkMaterialData);
		void	SetSpecularInfo(const char* c_szMtrlName, BOOL bEnable, float fPower);

		CGrannyMaterial& GetMaterialRef(DWORD mtrlIndex);
		const CGrannyMaterial& GetMaterialRef(DWORD mtrlIndex) const;

		DWORD	GetMaterialCount() const;

	protected:
		std::vector<CGrannyMaterial::TRef> m_mtrlVector;
};
//martysama0134's dcf42890919f0da1c0e6dbb7f15bc7ec

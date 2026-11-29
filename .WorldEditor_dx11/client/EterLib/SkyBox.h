// SkyBox.h: interface for the CSkyBox class.
//
//////////////////////////////////////////////////////////////////////

#if !defined(AFX_SKYBOX_H__AB5049E1_8F1C_4C35_9406_45EC7EF4AD1B__INCLUDED_)
#define AFX_SKYBOX_H__AB5049E1_8F1C_4C35_9406_45EC7EF4AD1B__INCLUDED_

#if _MSC_VER > 1000
#pragma once
#endif // _MSC_VER > 1000

#include "GrpBase.h"
#include "GrpScreen.h"
#include "GrpImageInstance.h"
#include "ColorTransitionHelper.h"

#include <map>
#include <string>

typedef struct SColor
{
	SColor(float _r = 0.0f, float _g = 0.0f, float _b = 0.0f, float _a = 0.0f) : r(_r), g(_g), b(_b), a(_a){}
	float r, g, b, a;
} TColor;

typedef struct
{
	TColor	m_FirstColor;
	TColor	m_SecondColor;
}TGradientColor;

typedef std::vector<TGradientColor> TVectorGradientColor;
typedef TVectorGradientColor::iterator TVectorGradientIterator;

class CSkyObjectQuad
{
public:
	CSkyObjectQuad();
	virtual ~CSkyObjectQuad();

	void Clear(const unsigned char & c_rucNumVertex,
		const float & c_rfRed,
		const float & c_rfGreen,
		const float & c_rfBlue,
		const float & c_rfAlpha);
	void SetSrcColor(const unsigned char & c_rucNumVertex,
		const float & c_rfRed,
		const float & c_rfGreen,
		const float & c_rfBlue,
		const float & c_rfAlpha);
	void SetTransition(const unsigned char & c_rucNumVertex,
		const float & c_rfRed,
		const float & c_rfGreen,
		const float & c_rfBlue,
		const float & c_rfAlpha,
		DWORD dwDuration);

	void SetVertex(const unsigned char & c_rucNumVertex, const TPDTVertex & c_rPDTVertex);

	void StartTransition();
	bool Update();
	void Render();

private:
	TPDTVertex m_Vertex[4];
	TIndex m_Indices[4];					// �ε��� ����...
	CColorTransitionHelper m_Helper[4];
};

class CSkyObject : public CScreen
{
public:
	enum
	{
		SKY_RENDER_MODE_DEFAULT,	// = SKY_RENDER_MODE_TEXTURE
		SKY_RENDER_MODE_DIFFUSE,
		SKY_RENDER_MODE_TEXTURE,
		SKY_RENDER_MODE_MODULATE,
		SKY_RENDER_MODE_MODULATE2X,
		SKY_RENDER_MODE_MODULATE4X,
	};

	CSkyObject();
	virtual ~CSkyObject();

	virtual void Destroy() = 0;

	virtual void Render() = 0;
	virtual void Update() = 0;
	virtual void StartTransition();

	void SetRenderMode(unsigned char ucRenderMode) { m_ucRenderMode = ucRenderMode;	}

		void ForcePosition(const Vector3& v3Pos);

protected:
	CGraphicImageInstance * GenerateTexture(const char * szfilename);
	void DeleteTexture(CGraphicImageInstance * pGraphicImageInstance);

protected:
	//////////////////////////////////////////////////////////////////////////
	// Ÿ�� ����

	typedef std::vector<CSkyObjectQuad> TSkyObjectQuadVector;
	typedef TSkyObjectQuadVector::iterator TSkyObjectQuadIterator;

	typedef struct SSkyObjectFace
	{
		void StartTransition();
		bool Update();
		void Render();
		std::string m_strfacename;
		std::string m_strFaceTextureFileName;
		TSkyObjectQuadVector m_SkyObjectQuadVector;
	}TSkyObjectFace;

	typedef std::map <std::string, CGraphicImageInstance*> TGraphicImageInstanceMap;

	//////////////////////////////////////////////////////////////////////////

	// ����...
	TSkyObjectFace m_FaceCloud;		// ���� �ϴ� ����...
	Matrix m_matWorldCloud, m_matTranslationCloud, m_matTextureCloud;
	Vector3 m_v3PositionCloud;
	float m_fCloudScaleX, m_fCloudScaleY, m_fCloudHeight;
	float m_fCloudTextureScaleX, m_fCloudTextureScaleY;
	float m_fCloudScrollSpeedU, m_fCloudScrollSpeedV;
	float m_fCloudPositionU, m_fCloudPositionV;

	DWORD m_dwlastTime;

	// ��ī�� �ڽ� �̹���...
	TGraphicImageInstanceMap m_GraphicImageInstanceMap;

	// Transform...
	Matrix m_matWorld, m_matTranslation;
	Matrix m_matWorldReflection;
	Vector3 m_v3Position;
	float m_fScaleX, m_fScaleY, m_fScaleZ;

	// ������ ����... �ӽ� ����..
	unsigned char m_ucRenderMode;

	std::string m_strCurTime;
	bool m_bTransitionStarted;
	bool m_bSkyMatrixUpdated;

	CGraphicImageInstance m_CloudAlphaImageInstance;
};

class CSkyBox : public CSkyObject
{
public:
	CSkyBox();
	virtual ~CSkyBox();

	void Update();
	void PrepareReflectionCapture(const Vector3& v3MainEye, float fPlaneZ);
	virtual void Render();
	void RenderWithReflection(bool isReflection);   // render skybox at mirrored cam pos for the reflection
	void RenderCloud();

	// Sky-Modus: 0..7 existing, 8=Starry, 9=Cosmos Rebuilt, 10=Ice Rebuilt.
	// Static so it survives map reloads (each map builds a fresh CSkyBox) and is a global choice.
	static void SetSkyMode(int iMode) { ms_iSkyMode = iMode; }
	static int  GetSkyMode() { return ms_iSkyMode; }
	// Ceiling / dungeon maps (no skybox faces, black gradient). Blocks procedural sky + fog tint.
	static void SetEnclosedNoSky(bool b) { ms_bEnclosedNoSky = b; }
	static bool IsEnclosedNoSky() { return ms_bEnclosedNoSky; }
	static int  GetEffectiveSkyMode() { return ms_bEnclosedNoSky ? 0 : ms_iSkyMode; }
	// Horizon tint for the world fog. Standard (0) keeps the map colour.
	static bool GetSkyFogColor(float& r, float& g, float& b)
	{
		if (ms_bEnclosedNoSky)
			return false;
		switch (ms_iSkyMode)
		{
		case 1:  r = 0.20f; g = 0.42f; b = 0.32f; return true;
		case 2:  r = 0.10f; g = 0.12f; b = 0.24f; return true;
		case 3:  r = 0.28f; g = 0.08f; b = 0.09f; return true;
		case 4:  r = 0.26f; g = 0.12f; b = 0.32f; return true;
		case 5:  r = ms_fSkyHorR; g = ms_fSkyHorG; b = ms_fSkyHorB; return true;
		case 6:  r = 0.12f; g = 0.32f; b = 0.34f; return true;
		case 7:  r = 0.55f; g = 0.20f; b = 0.05f; return true;
		case 8:  r = 0.08f; g = 0.10f; b = 0.20f; return true;
		case 9:  r = 0.24f; g = 0.12f; b = 0.30f; return true;
		case 10: r = 0.50f; g = 0.64f; b = 0.80f; return true;
		case 11: r = 0.70f; g = 0.76f; b = 0.86f; return true;
		case 12: r = 0.10f; g = 0.20f; b = 0.11f; return true;
		case 13: r = 0.06f; g = 0.06f; b = 0.07f; return true;
		case 14: r = 0.40f; g = 0.40f; b = 0.44f; return true;
		default: return false;
		}
	}

	// Live procedural-cloud controls (GM "Clouds Control" panel). Static = global + live.
	static void SetCloudParams(float size, float coverage, float soft, float speed, float shadow, float windAngle, float sunGlow)
	{
		ms_fCloudSize = size; ms_fCloudCoverage = coverage; ms_fCloudSoft = soft;
		ms_fCloudSpeed = speed; ms_fCloudShadow = shadow; ms_fCloudWindAngle = windAngle; ms_fSunGlow = sunGlow;
	}
	static void GetCloudParams(float* s, float* c, float* so, float* sp, float* sh, float* wa, float* sg)
	{
		if (s) *s = ms_fCloudSize; if (c) *c = ms_fCloudCoverage; if (so) *so = ms_fCloudSoft;
		if (sp) *sp = ms_fCloudSpeed; if (sh) *sh = ms_fCloudShadow;
		if (wa) *wa = ms_fCloudWindAngle; if (sg) *sg = ms_fSunGlow;
	}
	static void SetCloudColors(float tr, float tg, float tb, float hr, float hg, float hb, float cr, float cg, float cb)
	{
		ms_fSkyTopR = tr; ms_fSkyTopG = tg; ms_fSkyTopB = tb;
		ms_fSkyHorR = hr; ms_fSkyHorG = hg; ms_fSkyHorB = hb;
		ms_fCloudR = cr; ms_fCloudG = cg; ms_fCloudB = cb;
	}
	static void GetCloudColors(float* tr, float* tg, float* tb, float* hr, float* hg, float* hb, float* cr, float* cg, float* cb)
	{
		if (tr) *tr = ms_fSkyTopR; if (tg) *tg = ms_fSkyTopG; if (tb) *tb = ms_fSkyTopB;
		if (hr) *hr = ms_fSkyHorR; if (hg) *hg = ms_fSkyHorG; if (hb) *hb = ms_fSkyHorB;
		if (cr) *cr = ms_fCloudR; if (cg) *cg = ms_fCloudG; if (cb) *cb = ms_fCloudB;
	}
	static void SetCloudSun(float az, float el, float tight, float godRays)
	{
		ms_fSunAz = az; ms_fSunEl = el; ms_fSunTight = tight; ms_fGodRays = godRays;
	}
	static void GetCloudSun(float* az, float* el, float* tight, float* godRays)
	{
		if (az) *az = ms_fSunAz; if (el) *el = ms_fSunEl; if (tight) *tight = ms_fSunTight; if (godRays) *godRays = ms_fGodRays;
	}

#ifdef ENABLE_CELESTIAL_BODY
	void SetCelestialBodyTexture(const char* szSunTexture, const char* szMoonTexture);
	void SetLightDirection(const Vector3& vLightDir, bool bIsNight);
#endif

	void Destroy();
	void Unload();

	void SetSkyBoxScale(const Vector3 & c_rv3Scale);
	void SetCloudScale(const Vector2 & c_rv2CloudScale);
	void SetCloudTextureScale(const Vector2 & c_rv2CloudTextureScale);
	void SetCloudScrollSpeed(const Vector2 & c_rv2CloudScrollSpeed);
	void SetGradientLevel(BYTE byUpper, BYTE byLower);
	void SetFaceTexture( const char* c_szFileName, int iFaceIndex );
	void SetCloudTexture(const char * c_szFileName);
	void SetCloudHeight(float fHeight);
	void SetCloudColor(const TGradientColor & c_rColor, const TGradientColor & c_rNextColor, const DWORD & dwTransitionTime);
	void Refresh();
	void SetSkyColor(const TVectorGradientColor & c_rColorVector, const TVectorGradientColor & c_rNextColorVector, long lTransitionTime);
	void StartTransition();

protected:
	void BindSkyShader();
	void SetSkyObjectQuadVertical(TSkyObjectQuadVector * pSkyObjectQuadVector, const Vector2 * c_pv2QuadPoints);
	void SetSkyObjectQuadHorizon(TSkyObjectQuadVector * pSkyObjectQuadVector, const Vector3 * c_pv3QuadPoints);

protected:
	unsigned char m_ucVirticalGradientLevelUpper;
	unsigned char m_ucVirticalGradientLevelLower;
	unsigned char m_ucOriginalGradientLevelUpper;
	unsigned char m_ucOriginalGradientLevelLower;
	TSkyObjectFace m_Faces[6];

	std::vector<TColor> m_gradientSrc;
	std::vector<TColor> m_gradientDst;
	long m_lGradientTransitionDuration;
	DWORD m_dwGradientTransitionStart;
	bool m_bGradientTransitionActive;

	static int ms_iSkyMode;   // Sky-Modus (0=Standard). Independent of graphics low/high.
	static bool ms_bEnclosedNoSky; // Map env has no open sky (dungeon / ceiling).
	static float ms_fCloudSize, ms_fCloudCoverage, ms_fCloudSoft, ms_fCloudSpeed, ms_fCloudShadow;
	static float ms_fCloudWindAngle, ms_fSunGlow;
	static float ms_fSkyTopR, ms_fSkyTopG, ms_fSkyTopB;
	static float ms_fSkyHorR, ms_fSkyHorG, ms_fSkyHorB;
	static float ms_fCloudR, ms_fCloudG, ms_fCloudB;
	static float ms_fSunAz, ms_fSunEl, ms_fSunTight, ms_fGodRays;

#ifdef ENABLE_CELESTIAL_BODY
	CGraphicImageInstance* m_pSunTextureInstance;
	CGraphicImageInstance* m_pMoonTextureInstance;
	Vector3 m_vLightDirection;
	float m_fSunSize;
	float m_fMoonSize;
	bool m_bCelestialReady;
	bool m_bIsNight;
#endif
};

#endif // !defined(AFX_SKYBOX_H__AB5049E1_8F1C_4C35_9406_45EC7EF4AD1B__INCLUDED_)

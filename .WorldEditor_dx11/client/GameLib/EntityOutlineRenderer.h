#pragma once

#ifdef ENABLE_ENTITY_OUTLINE

#include "../eterBase/Singleton.h"

class CActorInstance;


class CEntityOutlineRenderer : public CSingleton<CEntityOutlineRenderer>
{
public:
	CEntityOutlineRenderer();
	~CEntityOutlineRenderer();

	bool Initialize();
	void Destroy();

	void CreateTextures();
	void ReleaseTextures();

	bool IsAvailable() const { return m_bReady && !m_bDisabled; }
	void RenderGlow(CActorInstance& actor, DWORD dwColor, float fSpread = 1.0f);

private:
	bool __CreateRT(ID3D11Texture2D** ppTex, ID3D11RenderTargetView** ppRTV, ID3D11ShaderResourceView** ppSRV);
	void __BlurPass(ID3D11ShaderResourceView* pSrcSRV, ID3D11RenderTargetView* pDstRTV, float dirX, float dirY);
	void __RenderSilhouetteMask(CActorInstance& actor);
	void __DrawFullscreenQuad();
	bool __EnsureOutlineCB();

private:
	struct SOutlineCB
	{
		float color[4];
		float texelSize[4];
		float blurDir[4];
		float params[4];
		float params2[4];
	};

	ID3D11Texture2D* m_pMaskTex;
	ID3D11Texture2D* m_pBlurTexA;
	ID3D11Texture2D* m_pBlurTexB;
	ID3D11RenderTargetView* m_pMaskRTV;
	ID3D11RenderTargetView* m_pBlurRTVA;
	ID3D11RenderTargetView* m_pBlurRTVB;
	ID3D11ShaderResourceView* m_pMaskSRV;
	ID3D11ShaderResourceView* m_pBlurSRVA;
	ID3D11ShaderResourceView* m_pBlurSRVB;
	ID3D11Buffer* m_pOutlineCB;

	UINT m_uWidth;
	UINT m_uHeight;
	bool m_bReady;
	bool m_bDisabled;
};

#endif // ENABLE_ENTITY_OUTLINE

#pragma once
#include "GrpBase.h"
#include "GrpTexture.h"

class CGraphicRenderTargetTexture : public CGraphicTexture
{
    public:
        CGraphicRenderTargetTexture();
        virtual ~CGraphicRenderTargetTexture();

    protected:
        void Reset();

        ID3D11Texture2D* m_lpd3dRenderTexture{};
        ID3D11RenderTargetView* m_lpd3dRenderTargetSurface{};
        ID3D11DepthStencilView* m_lpd3dDepthSurface{};
        ID3D11ShaderResourceView* m_lpd3dRenderSRV{};
        ID3D11RenderTargetView* m_lpd3dOriginalRenderTarget{};
        ID3D11DepthStencilView* m_lpd3dOldDepthBufferSurface{};
        D3D11_VIEWPORT m_oldViewport{};
        UINT m_oldViewportCount;

        DXGI_FORMAT m_colorFormat;
        DXGI_FORMAT m_depthFormat;
        RECT m_renderRect{};

    public:
        bool Create(int width, int height, DXGI_FORMAT texFormat, DXGI_FORMAT depthFormat);
        void CreateTextures();
        bool CreateRenderTexture(int width, int height, DXGI_FORMAT format);
        bool CreateRenderDepthStencil(int width, int height, DXGI_FORMAT format);

        bool SetRenderTarget();
        void ResetRenderTarget();

        void SetRenderingRect(RECT* rect);
        RECT* GetRenderingRect();

        ID3D11ShaderResourceView* GetRenderTargetTexture() const;

        void ReleaseTextures();
        static void Clear();
        static void Clear(float r, float g, float b, float a);

        // bAlphaBlend: SRCALPHA blit so clear(a=0) shows UI underlay behind the RT
        void Render(bool bAlphaBlend = false) const;

        int GetWidth() const { return m_width; }
        int GetHeight() const { return m_height; }
};

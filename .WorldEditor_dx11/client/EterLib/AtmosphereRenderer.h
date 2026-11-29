#pragma once


#include <d3d11.h>

// Manages Damaris-style atmosphere LUT / sky / aerial passes on DX11.
// Shaders: atmosphere_sky_ps, atmosphere_clouds_ps, atmosphere_aerial_ps.

class CAtmosphereRenderer
{
public:
	enum EPass
	{
		PASS_SKY = 0,
		PASS_CLOUDS,
		PASS_AERIAL,
		PASS_COUNT
	};

	static CAtmosphereRenderer& Instance();

	bool Initialize(ID3D11Device* device);
	void Destroy();

	bool IsEnabled() const { return m_bEnabled; }
	void SetEnabled(bool enabled) { m_bEnabled = enabled; }

	// Bind fullscreen triangle + atmosphere PS. Caller sets CB + SRVs.
	bool BeginPass(EPass pass);
	void EndPass();

	ID3D11PixelShader* GetPixelShader(EPass pass) const;

private:
	CAtmosphereRenderer();
	~CAtmosphereRenderer();

	bool CompilePass(EPass pass, const char* hlslFile);

	ID3D11Device* m_pDevice;
	ID3D11VertexShader* m_pFullscreenVS;
	ID3D11PixelShader* m_pPS[PASS_COUNT];
	ID3D11InputLayout* m_pLayout;
	bool m_bEnabled;
	bool m_bReady;
};


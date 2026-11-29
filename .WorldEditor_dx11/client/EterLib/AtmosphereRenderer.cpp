#include "StdAfx.h"


#include "AtmosphereRenderer.h"
#include "ShaderManager.h"
#include "../EterBase/Debug.h"
#include "../EterPack/EterPackManager.h"

#include <d3dcompiler.h>
#include <stdio.h>
#include <vector>

#pragma comment(lib, "d3dcompiler.lib")

CAtmosphereRenderer& CAtmosphereRenderer::Instance()
{
	static CAtmosphereRenderer s;
	return s;
}

CAtmosphereRenderer::CAtmosphereRenderer()
	: m_pDevice(nullptr)
	, m_pFullscreenVS(nullptr)
	, m_pLayout(nullptr)
	, m_bEnabled(false)
	, m_bReady(false)
{
	for (int i = 0; i < PASS_COUNT; ++i)
		m_pPS[i] = nullptr;
}

CAtmosphereRenderer::~CAtmosphereRenderer()
{
	Destroy();
}

// Same resolve order as ShaderManager::LoadHLSLFile — cwd-relative paths
// failed from client-test/ (ASSAO worked; atmosphere logged "missing").
static bool ReadShaderFile(const char* relative, std::vector<char>& out)
{
	out.clear();
	if (!relative || !relative[0])
		return false;

	const char* szFile = relative;
	for (const char* p = relative; *p; ++p)
	{
		if (*p == '/' || *p == '\\')
			szFile = p + 1;
	}

	// 1) Packed FoxFS root first (client-test/pack/root → shaders/*.hlsl).
	char packPath[MAX_PATH] = { 0 };
	sprintf_s(packPath, "shaders/%s", szFile);
	{
		CMappedFile mapped;
		LPCVOID pData = nullptr;
		if (CEterPackManager::Instance().Get(mapped, packPath, &pData) && pData && mapped.Size())
		{
			out.resize(mapped.Size() + 1);
			memcpy(out.data(), pData, mapped.Size());
			out[mapped.Size()] = 0;
			return true;
		}
	}

	// 2) Dev fallback: walk up from exe to repo / loose shaders/.
	char exePath[MAX_PATH] = { 0 };
	GetModuleFileNameA(nullptr, exePath, MAX_PATH);
	if (char* slash = strrchr(exePath, '\\'))
		*slash = '\0';

	static const char* const s_diskShaderDirs[] = {
		"srcs\\client\\GameShaders\\DX11",
		"tools\\FoxFSArchiver\\source\\root\\shaders",
		"shaders",
	};

	char probe[MAX_PATH] = { 0 };
	strncpy_s(probe, exePath, _TRUNCATE);
	for (int up = 0; up < 8; ++up)
	{
		for (int d = 0; d < (int)(sizeof(s_diskShaderDirs) / sizeof(s_diskShaderDirs[0])); ++d)
		{
			char diskPath[MAX_PATH] = { 0 };
			sprintf_s(diskPath, "%s\\%s\\%s", probe, s_diskShaderDirs[d], szFile);
			FILE* fp = nullptr;
			if (fopen_s(&fp, diskPath, "rb") == 0 && fp)
			{
				fseek(fp, 0, SEEK_END);
				long sz = ftell(fp);
				fseek(fp, 0, SEEK_SET);
				if (sz > 0)
				{
					out.resize((size_t)sz + 1);
					fread(out.data(), 1, (size_t)sz, fp);
					out[(size_t)sz] = 0;
					fclose(fp);
					return true;
				}
				fclose(fp);
			}
		}
		char* slash = strrchr(probe, '\\');
		if (!slash)
			break;
		*slash = '\0';
	}
	return false;
}

bool CAtmosphereRenderer::CompilePass(EPass pass, const char* hlslFile)
{
	std::vector<char> src;
	if (!ReadShaderFile(hlslFile, src))
	{
		TraceError("AtmosphereRenderer: missing %s", hlslFile);
		return false;
	}

	ID3DBlob* blob = nullptr;
	ID3DBlob* errors = nullptr;
	HRESULT hr = D3DCompile(src.data(), src.size() - 1, hlslFile, nullptr, nullptr,
		"main", "ps_5_0", D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, &blob, &errors);
	if (FAILED(hr))
	{
		if (errors)
		{
			TraceError("AtmosphereRenderer compile %s: %s", hlslFile, (char*)errors->GetBufferPointer());
			errors->Release();
		}
		return false;
	}
	if (errors)
		errors->Release();

	hr = m_pDevice->CreatePixelShader(blob->GetBufferPointer(), blob->GetBufferSize(), nullptr, &m_pPS[pass]);
	blob->Release();
	return SUCCEEDED(hr);
}

bool CAtmosphereRenderer::Initialize(ID3D11Device* device)
{
	Destroy();
	m_pDevice = device;
	if (!device)
		return false;

	std::vector<char> vsSrc;
	if (!ReadShaderFile("atmosphere_vs.hlsl", vsSrc))
	{
		TraceError("AtmosphereRenderer: missing atmosphere_vs.hlsl");
		return false;
	}

	ID3DBlob* vsBlob = nullptr;
	ID3DBlob* errors = nullptr;
	HRESULT hr = D3DCompile(vsSrc.data(), vsSrc.size() - 1, "atmosphere_vs.hlsl", nullptr, nullptr,
		"main", "vs_5_0", D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, &vsBlob, &errors);
	if (FAILED(hr))
	{
		if (errors)
		{
			TraceError("AtmosphereRenderer VS: %s", (char*)errors->GetBufferPointer());
			errors->Release();
		}
		return false;
	}
	if (errors)
		errors->Release();

	hr = device->CreateVertexShader(vsBlob->GetBufferPointer(), vsBlob->GetBufferSize(), nullptr, &m_pFullscreenVS);
	vsBlob->Release();
	if (FAILED(hr))
		return false;

	bool ok = true;
	ok = CompilePass(PASS_SKY, "atmosphere_sky_ps.hlsl") && ok;
	ok = CompilePass(PASS_CLOUDS, "atmosphere_clouds_ps.hlsl") && ok;
	ok = CompilePass(PASS_AERIAL, "atmosphere_aerial_ps.hlsl") && ok;

	m_bReady = ok && m_pPS[PASS_SKY] != nullptr;
	m_bEnabled = m_bReady;
	if (m_bReady)
		Tracef("AtmosphereRenderer ready (Damaris sky/clouds/aerial)\n");
	return m_bReady;
}

void CAtmosphereRenderer::Destroy()
{
	for (int i = 0; i < PASS_COUNT; ++i)
	{
		if (m_pPS[i])
		{
			m_pPS[i]->Release();
			m_pPS[i] = nullptr;
		}
	}
	if (m_pFullscreenVS)
	{
		m_pFullscreenVS->Release();
		m_pFullscreenVS = nullptr;
	}
	if (m_pLayout)
	{
		m_pLayout->Release();
		m_pLayout = nullptr;
	}
	m_pDevice = nullptr;
	m_bReady = false;
}

ID3D11PixelShader* CAtmosphereRenderer::GetPixelShader(EPass pass) const
{
	if (pass < 0 || pass >= PASS_COUNT)
		return nullptr;
	return m_pPS[pass];
}

bool CAtmosphereRenderer::BeginPass(EPass pass)
{
	if (!m_bReady || !m_bEnabled || !m_pFullscreenVS || !m_pPS[pass])
		return false;

	ID3D11DeviceContext* ctx = nullptr;
	m_pDevice->GetImmediateContext(&ctx);
	if (!ctx)
		return false;

	ctx->IASetInputLayout(nullptr);
	ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
	ctx->VSSetShader(m_pFullscreenVS, nullptr, 0);
	ctx->PSSetShader(m_pPS[pass], nullptr, 0);
	ctx->HSSetShader(nullptr, nullptr, 0);
	ctx->DSSetShader(nullptr, nullptr, 0);
	ctx->GSSetShader(nullptr, nullptr, 0);
	ctx->Release();
	return true;
}

void CAtmosphereRenderer::EndPass()
{
}


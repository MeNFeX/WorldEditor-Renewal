#include "StdAfx.h"
#include "CRenderTargetManager.h"
#include "../EterBase/Stl.h"
#include <memory>
#include <exception>

CRenderTargetManager::CRenderTargetManager(){}
CRenderTargetManager::~CRenderTargetManager()
{
	Destroy();
}
void CRenderTargetManager::Destroy()
{
	m_renderTargets.clear();
}
void CRenderTargetManager::DeformModels()
{
	for (const auto& elem : m_renderTargets)
	{
		if (!elem.second || !elem.second->IsShow())
			continue;
		elem.second->DeformModel();
	}
}
void CRenderTargetManager::UpdateModels()
{
	for (auto& elem : m_renderTargets)
	{
		if (!elem.second || !elem.second->IsShow())
			continue;
		elem.second->UpdateModel();
	}
}
void CRenderTargetManager::RenderBackgrounds()
{
	for (const auto& elem : m_renderTargets)
	{
		if (!elem.second || !elem.second->IsShow())
			continue;
		elem.second->RenderBackground();
	}
}
void CRenderTargetManager::RenderModels()
{
	for (const auto& elem : m_renderTargets)
	{
		if (!elem.second || !elem.second->IsShow())
			continue;
		elem.second->RenderModel();
	}
}
int CRenderTargetManager::CountVisible() const
{
	int n = 0;
	for (const auto& elem : m_renderTargets)
	{
		if (elem.second && elem.second->IsShow())
			++n;
	}
	return n;
}
void CRenderTargetManager::CreateRenderTargetTextures()
{
	for (const auto& elem : m_renderTargets)
		elem.second->CreateTextures();
}
void CRenderTargetManager::ReleaseRenderTargetTextures()
{
	for (const auto& elem : m_renderTargets)
		elem.second->ReleaseTextures();
}
bool CRenderTargetManager::CreateRenderTarget(const int index, const int width, const int height)
{
	if (index < 1 || GetRenderTarget(index))
		return false;
	try
	{
		m_renderTargets.emplace(index, std::make_shared<CRenderTarget>(width, height));
	}
	catch (const std::exception& e)
	{
		TraceError("CRenderTargetManager::CreateRenderTarget: failed %dx%d index=%d (%s)", width, height, index, e.what());
		return false;
	}
	return true;
}
void CRenderTargetManager::RemoveRenderTarget(const int index)
{
	const auto it = m_renderTargets.find(index);
	if (it != m_renderTargets.end())
	{
		it->second->ResetModel();
		m_renderTargets.erase(index);
	}
}
std::shared_ptr<CRenderTarget> CRenderTargetManager::GetRenderTarget(const int index)
{
	const auto it = m_renderTargets.find(index);
	if (it != m_renderTargets.end())
		return it->second;
	return nullptr;
}

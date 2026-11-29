#include "StdAfx.h"
#include "AthTreeForestDX11.h"
#include "AthTreeWrapper.h"
#include "VegetationManager.h"
#include "../EterLib/Camera.h"
#include "../EterBase/StepTimer.h"

CAthTreeWrapper* CAthTreeForestDX11::CreateInstance(float x, float y, float z, DWORD crc, const char* model)
{
	auto& manager = CVegetationManager::Instance();
	const auto handle = manager.CreateInstance(x, y, z, crc, model);
	if (handle == CVegetationManager::INVALID_HANDLE)
		return nullptr;
	auto* tree = new CAthTreeWrapper(handle);
	tree->SetPosition(x, y, z);
	tree->RegisterBoundingSphere();
	tree->UpdateCollisionData();
	return tree;
}

void CAthTreeForestDX11::DeleteInstance(CAthTreeWrapper* tree)
{
	if (!tree)
		return;
	tree->Clear();
	delete tree;
}

void CAthTreeForestDX11::UpdateSystem()
{
	if (auto* camera = CCameraManager::Instance().GetCurrentCamera())
	{
		auto& vegetation = CVegetationManager::Instance();
		const auto& eye = camera->GetEye();
		vegetation.SetWindStrength(m_wind);
		vegetation.Update(static_cast<float>(DX::StepTimer::instance().GetTotalSeconds()), eye.x, eye.y, eye.z);
	}
}

void CAthTreeForestDX11::RenderToShadowMap(int cascade)
{
	UpdateSystem();
	CVegetationManager::Instance().Render(VEG_PASS_SHADOW, cascade);
}

void CAthTreeForestDX11::Render()
{
	UpdateSystem();
	CVegetationManager::Instance().Render(VEG_PASS_MAIN);
}

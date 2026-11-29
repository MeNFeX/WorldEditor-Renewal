#include "StdAfx.h"
#include "AthTreeWrapper.h"
#include "VegetationManager.h"

CAthTreeWrapper::~CAthTreeWrapper()
{
	if (auto* manager = CVegetationManager::InstancePtr())
		manager->DeleteInstance(m_handle);
}

void CAthTreeWrapper::SetPosition(float x, float y, float z)
{
	CGraphicObjectInstance::SetPosition(x, y, z);
	CVegetationManager::Instance().MoveInstance(m_handle, x, y, z);
}

bool CAthTreeWrapper::GetBoundingSphere(Vector3& center, float& radius)
{
	auto& manager = CVegetationManager::Instance();
	const auto* placement = manager.GetInstance(m_handle);
	const auto* type = placement ? manager.GetType(placement->typeIndex) : nullptr;
	if (!type)
		return false;
	center = GetPosition();
	center.z += type->zOffset + (type->minZ + type->height * 0.5f) * type->modelScale;
	radius = type->boundingRadius;
	return true;
}

void CAthTreeWrapper::OnUpdateCollisionData(const CStaticCollisionDataVector*)
{
	auto& manager = CVegetationManager::Instance();
	const auto* placement = manager.GetInstance(m_handle);
	const auto* shapes = placement ? manager.GetTreeCollision(placement->typeIndex) : nullptr;
	if (!shapes)
		return;
	const auto& position = GetPosition();
	Matrix transform;
	MatrixTranslation(&transform, position.x, position.y, position.z);
	for (const auto& shape : *shapes)
		AddCollision(&shape, &transform);
}

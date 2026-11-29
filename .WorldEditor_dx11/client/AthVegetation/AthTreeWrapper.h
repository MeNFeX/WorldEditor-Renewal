#pragma once
#include <cstdint>
#include <vector>
#include "../EterLib/GrpObjectInstance.h"

class CAthTreeWrapper final : public CGraphicObjectInstance
{
public:
	explicit CAthTreeWrapper(uint32_t handle) : m_handle(handle) {}
	~CAthTreeWrapper() override;
	uint32_t GetVegetationHandle() const { return m_handle; }

	void SetPosition(float x, float y, float z);
	int GetType() const override { return TREE_OBJECT; }
	bool GetBoundingSphere(Vector3& center, float& radius) override;
	bool IsHeightProvider() const override { return false; }
	void OnRender() override {}
	void OnBlendRender() override {}
	void OnRenderToShadowMap() override {}
	void OnRenderShadow() override {}
	void OnRenderPCBlocker() override {}

private:
	void OnUpdateCollisionData(const CStaticCollisionDataVector*) override;
	void OnUpdateHeighInstance(CAttributeInstance*) override {}
	bool OnGetObjectHeight(float, float, float*) override { return false; }
	uint32_t m_handle;
};

#pragma once

#include "PerfConfig.h"
#include <cstdint>

#if PERF_SYSTEM_ENABLED()

// MeshDeform CS policy (no DX11 ownership). Shared-input stays OFF unless
// ENABLE_PERF_MESH_DEFORM_SHARED_INPUT — hair/attachments must stay private.
class CPerfMeshDeformPolicy
{
public:
	CPerfMeshDeformPolicy();

	void BeginFrame();
	void NoteEnqueue();
	void NoteSkipClean();
	void NoteBatchDispatch(uint32_t entities);
	void NoteSingleDispatch();

	uint32_t GetEnqueued() const { return m_enqueued; }
	uint32_t GetSkippedClean() const { return m_skippedClean; }
	uint32_t GetBatchDispatches() const { return m_batchDispatches; }
	uint32_t GetSingleDispatches() const { return m_singleDispatches; }

	static inline uint64_t MakeSharedInputKey(const void* pModel, uint32_t bindingId, uint32_t vertexCount)
	{
		const uint64_t a = (uint64_t)(uintptr_t)pModel;
		const uint64_t b = ((uint64_t)bindingId << 32) ^ (uint64_t)vertexCount;
		return a ^ (b * 0x9E3779B97F4A7C15ULL);
	}

	static inline bool AllowSharedInput()
	{
#if PERF_MESH_DEFORM_SHARED_INPUT()
		return true;
#else
		return false;
#endif
	}

	static inline bool ShouldMarkBatchSuccess(bool hasPrivateOutputBuf, bool copySucceeded)
	{
#if PERF_MESH_DEFORM_OPT()
		return hasPrivateOutputBuf && copySucceeded;
#else
		(void)copySucceeded;
		return hasPrivateOutputBuf;
#endif
	}

	static inline bool PreferPrivateUavForSingleEntity(uint32_t entityCountInGroup)
	{
#if PERF_MESH_DEFORM_OPT()
		return entityCountInGroup == 1;
#else
		(void)entityCountInGroup;
		return false;
#endif
	}

	static inline uint32_t EffectiveBoneCopyCount(uint32_t boneCount, uint32_t bonesPerEntitySlot)
	{
		if (bonesPerEntitySlot == 0)
			return boneCount;
		if (boneCount == 0)
			return 0;
		return (boneCount < bonesPerEntitySlot) ? boneCount : bonesPerEntitySlot;
	}

private:
	uint32_t m_enqueued;
	uint32_t m_skippedClean;
	uint32_t m_batchDispatches;
	uint32_t m_singleDispatches;
};

#endif

#pragma once

#include "../eterlib/GrpScreen.h"
#include "../eterlib/GrpImageInstance.h"
#include "EffectElementBaseInstance.h"
#include "FrameController.h"
#include "EffectMesh.h"

#include "../UserInterface/Locale_inc.h"

class CEffectMeshInstance : public CEffectElementBaseInstance
{
	public:
		// NOTE : Mesh ???? ????? ??????? ?��???????.
		typedef struct STextureInstance
		{
			CFrameController							TextureFrameController;
			std::vector<CGraphicImageInstance*>			TextureInstanceVector;
		} TTextureInstance;

	public:
		CEffectMeshInstance();
		virtual ~CEffectMeshInstance();

	public:
		static void DestroySystem();

		static CEffectMeshInstance* New();
		static void Delete(CEffectMeshInstance* pkMeshInstance);

		static CDynamicPool<CEffectMeshInstance>		ms_kPool;

#ifdef ENABLE_SKILL_COLOR_SYSTEM
		void SetSkillColor(DWORD dwColor) { m_dwSkillColor = dwColor; }
		DWORD GetSkillColor() const { return m_dwSkillColor; }
#ifdef ENABLE_EFFECT_COLOR_SYSTEM
		void SetEffectColorMask(bool b) { m_bEffectColorMask = b; }
		bool GetEffectColorMask() const { return m_bEffectColorMask; }
#endif
#endif

	protected:
		void OnSetDataPointer(CEffectElementBase * pElement);

		void OnInitialize();
		void OnDestroy();

		bool OnUpdate(float fElapsedTime);
		void OnRender();

		BOOL isActive();

	protected:
		CEffectMeshScript *						m_pMeshScript;
		CEffectMesh *							m_pEffectMesh;

		CFrameController						m_MeshFrameController;
		std::vector<TTextureInstance>			m_TextureInstanceVector;

		CEffectMesh::TRef						m_roMesh;

#ifdef ENABLE_SKILL_COLOR_SYSTEM
		DWORD									m_dwSkillColor;
#ifdef ENABLE_EFFECT_COLOR_SYSTEM
		bool									m_bEffectColorMask;
#endif
#endif

#if defined(__BL_BATTLE_ROYALE__)
	public:
		void SetScale(const Vector3& c_rv3Scale);

	protected:
		Vector3	m_v3Scale;
#endif
};
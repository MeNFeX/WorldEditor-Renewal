#pragma once

#include <set>

#include "EffectInstance.h"

#include "../UserInterface/Locale_inc.h"

class CEffectManager : public CScreen, public CSingleton<CEffectManager>
{
	public:
		enum EEffectType
		{
			EFFECT_TYPE_NONE				= 0,
			EFFECT_TYPE_PARTICLE			= 1,
			EFFECT_TYPE_ANIMATION_TEXTURE	= 2,
			EFFECT_TYPE_MESH				= 3,
			EFFECT_TYPE_SIMPLE_LIGHT		= 4,

			EFFECT_TYPE_MAX_NUM				= 4,
		};

		typedef std::map<DWORD, CEffectData*> TEffectDataMap;
		typedef std::map<DWORD, CEffectInstance*> TEffectInstanceMap;

	public:
		CEffectManager();
		virtual ~CEffectManager();

		void Destroy();

		void BeginUpdateFrame();
		DWORD GetUpdateFrameId() const { return m_dwUpdateFrameId; }
		float GetFrameUpdateElapsed() const { return m_fFrameUpdateElapsed; }
#ifdef ENABLE_ORIGINS_FPS_SYSTEM
		float GetAttachedEffectUpdateElapsed() const { return m_fAttachedEffectUpdateElapsed; }
		static void ResetOriginsEffectClock();
#endif

		// Side/top/bottom frustum cull for attached FX (Update + Render). Only valid
		// while Frustum::Instance() holds the live game camera — the app enables it
		// in Game phase only (Select/Login use PushState cameras).
		static void SetAttachedFrustumCull(bool bEnable) { ms_bAttachedFrustumCull = bEnable; }
		static bool IsAttachedFrustumCull() { return ms_bAttachedFrustumCull; }

		void Update();

	protected:
		void __EraseDeadEffectsBatch(std::vector<CEffectInstance*>& rkDead);
	public:
		void Render();
		void RenderOne(DWORD id);
		void GetInfo(std::string* pstInfo);
#ifdef ENABLE_WIKI
		void RenderOneWiki(DWORD id);
#endif
		bool IsAliveEffect(DWORD dwInstanceIndex);
#ifdef __ENABLE_STEALTH_FIX__
		void ApplyAlwaysHidden();
		void ReleaseAlwaysHidden();
#endif
		// Register
#ifdef ENABLE_SKILL_COLOR_SYSTEM
		BOOL RegisterEffect(const char* c_szFileName, bool isExistDelete = false, bool isNeedCache = false, const char* name = NULL);
		BOOL RegisterEffect2(const char* c_szFileName, DWORD* pdwRetCRC, bool isNeedCache = false, const char* name = NULL);
#else
		BOOL RegisterEffect(const char* c_szFileName, bool isExistDelete = false, bool isNeedCache = false);
		BOOL RegisterEffect2(const char* c_szFileName, DWORD* pdwRetCRC, bool isNeedCache = false);
#endif

		void DeleteAllInstances();

		// Usage
#ifdef ENABLE_SKILL_COLOR_SYSTEM
		int CreateEffect(DWORD dwID, const Vector3& c_rv3Position, const Vector3& c_rv3Rotation, float fParticleScale = 1.0f, DWORD* dwSkillColor = NULL);
#else
		int CreateEffect(DWORD dwID, const Vector3& c_rv3Position, const Vector3& c_rv3Rotation, float fParticleScale = 1.0f);
#endif
		int CreateEffect(const char* c_szFileName, const Vector3& c_rv3Position, const Vector3& c_rv3Rotation, float fParticleScale = 1.0f);

#ifdef ENABLE_SKILL_COLOR_SYSTEM
		void CreateEffectInstance(DWORD dwInstanceIndex, DWORD dwID, float fParticleScale = 1.0f, const Vector3* c_pv3MeshScale = NULL, DWORD* dwSkillColor = NULL, bool bAttachedEffect = false, bool bEffectColorMask = false);
#else
		void CreateEffectInstance(DWORD dwInstanceIndex, DWORD dwID, float fParticleScale = 1.0f, const Vector3* c_pv3MeshScale = NULL, bool bAttachedEffect = false);
#endif
		BOOL SelectEffectInstance(DWORD dwInstanceIndex);
		bool DestroyEffectInstance(DWORD dwInstanceIndex);
		void DeactiveEffectInstance(DWORD dwInstanceIndex);

#ifdef ENABLE_GRAPHIC_ON_OFF
		void ActiveEffectInstance(DWORD dwInstanceIndex);
#endif

#ifdef __SCALE_DAMAGE__
		void SetEffectTextures(DWORD dwID, const std::vector<std::string> textures, float xScale = 1.0, float yScale = 1.0);
		void SetEffectParticleScale(DWORD dwID, float xScale, float yScale);
#else
		void SetEffectTextures(DWORD dwID, const std::vector<std::string> textures);
#endif
		void SetEffectInstancePosition(const Vector3 & c_rv3Position);
		void SetEffectInstanceRotation(const Vector3 & c_rv3Rotation);
		void SetEffectInstanceGlobalMatrix(const Matrix & c_rmatGlobal);

		void ShowEffect();
		void HideEffect();

#if defined(__BL_BATTLE_ROYALE__)
		void SetEffectInstanceAlwaysRender(bool bAlwaysRender);
		void SetEffectInstanceMeshScale(const Vector3& c_rv3Scale);
		void SetEffectInstanceGlobalMatrixPosition(const Vector3& c_rv3Position);
#endif

		// Temporary function
		DWORD GetRandomEffect();
		int GetEmptyIndex();
		bool GetEffectData(DWORD dwID, CEffectData ** ppEffect);
		bool GetEffectData(DWORD dwID, const CEffectData ** c_ppEffect);
		bool GetEffectInstance(DWORD dwInstanceIndex, CEffectInstance** ppEffectInstance);
		const char* GetEffectInstanceFileName(DWORD dwInstanceIndex);

		struct TGlowBlob
		{
			float x, y, z;
			float dirX, dirY;     // skill direction on ground (unit)
			float halfAlong;      // length along skill
			float halfAcross;     // thickness (thin)
			float r, g, b;
			float intensity;
		};
		// World-XY samples oriented along each skill (no camera projection).
		int CollectGlowBlobs(TGlowBlob* outBlobs, int maxCount, float centerX, float centerY, float maxDistSq);

		void CreateUnsafeEffectInstance(DWORD dwEffectDataID, CEffectInstance ** ppEffectInstance);
		bool DestroyUnsafeEffectInstance(CEffectInstance * pEffectInstance);

#ifdef ENABLE_DAMAGE_PRINT_IMPROVE
		void CreateDamageEffect(DWORD dwID, const Vector3& c_rv3Position, const Vector3& c_rv3Rotation, float fParticleScale = 1.0f, DWORD dwColor = 0);
		void SetSingleParticleTexture(DWORD dwID, const char* szTexturePath);
		bool IsDamageEffectSetEmpty();
		void UpdateDamageEffect();
		void CleanupDamageEffect();
		void RenderDamageEffect();
#endif

		int GetRenderingEffectCount();
		size_t GetEffectInstanceMapSize() const { return m_kEftInstMap.size(); }
#if defined(AMERIA_DETAIL_SCENE_LOG) && AMERIA_DETAIL_SCENE_LOG
		void VisitLiveEffects(void (*pfn)(DWORD dwInstance, CEffectInstance* pEffect, void* pUser), void* pUser);
#endif

#ifdef ENABLE_FIX_MOBS_LAG
		bool AcquireCombatEffectSpawn(const Vector3& v3Pos, bool bHighPriority, float* pfScale = nullptr);
#endif

	public:
		int CreateEffectWithScale(DWORD dwID, const Vector3& c_rv3Position, const Vector3& c_rv3Rotation, float fParticleScale = 1.0f);
		void CreateEffectInstanceWithScale(DWORD dwInstanceIndex, DWORD dwID, float fParticleScale = 1.0f, const Vector3* c_pv3MeshScale = NULL, bool bAttachedEffect = false);

	protected:
		void __Initialize();

		void __DestroyEffectInstanceMap();
		void __DestroyEffectCacheMap();
		void __DestroyEffectDataMap();

#ifdef ENABLE_DAMAGE_PRINT_IMPROVE
		void __DestroyDamageEffectDataMap();
#endif

	protected:
		bool m_isDisableSortRendering;
		TEffectDataMap					m_kEftDataMap;
		TEffectInstanceMap				m_kEftInstMap;
		TEffectInstanceMap				m_kEftCacheMap;

		CEffectInstance *				m_pSelectedEffectInstance;

#ifdef ENABLE_DAMAGE_PRINT_IMPROVE
		std::set<CEffectInstance*>		m_DamageEffectSet;
#endif

		DWORD							m_dwUpdateFrameMs;
		DWORD							m_dwUpdateFrameId;
		float							m_fFrameUpdateElapsed;
#ifdef ENABLE_ORIGINS_FPS_SYSTEM
		float							m_fAttachedEffectUpdateElapsed;
#endif
		bool							m_bEffectsUpdatedThisFrame;
#ifdef ENABLE_EFFECT_RENDER_CAP
		DWORD							m_dwWorldEffectUpdateOffset;
#endif
		static bool						ms_bAttachedFrustumCull;

};

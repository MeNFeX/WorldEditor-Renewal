#pragma once

#include "../eterLib/TextFileLoader.h"

#include "EffectElementBase.h"
#include "EmitterProperty.h"
#include "ParticleProperty.h"
//#include "ParticleInstance.h"

class CParticleInstance;

class CParticleSystemData : public CEffectElementBase
{
	public:
		virtual ~CParticleSystemData();
		CParticleSystemData();

		CEmitterProperty * GetEmitterPropertyPointer();
		CParticleProperty * GetParticlePropertyPointer();
#ifdef __SCALE_DAMAGE__
		void ChangeTexture(const char* c_szFileName, float xScale = 1.0, float yScale = 1.0);
		void SetImageScale(float xScale, float yScale);
#else
		void ChangeTexture(const char* c_szFileName);
#endif
		void BuildDecorator(CParticleInstance * pInstance);
	protected:
		BOOL OnLoadScript(CTextFileLoader & rTextFileLoader);

		void OnClear();
		bool OnIsData();


		CEmitterProperty m_EmitterProperty;
		CParticleProperty m_ParticleProperty;
	public:
		static void DestroySystem();

		static CParticleSystemData* New();
		static void Delete(CParticleSystemData* pkData);

		static CDynamicPool<CParticleSystemData>		ms_kPool;
};

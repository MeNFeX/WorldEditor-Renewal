#include "StdAfx.h"
#include "../eterlib/StateManager.h"
#include "../EterGrnLib/GrannyState.h"

#include "ActorInstance.h"

bool CActorInstance::ms_isDirLine=false;

bool CActorInstance::IsDirLine()
{
	return ms_isDirLine;
}

void CActorInstance::ShowDirectionLine(bool isVisible)
{
	ms_isDirLine=isVisible;
}

void CActorInstance::SetMaterialColor(DWORD dwColor)
{
	if (m_pkHorse)
		m_pkHorse->SetMaterialColor(dwColor);

	m_dwMtrlColor&=0xff000000;
	m_dwMtrlColor|=(dwColor&0x00ffffff);
}

void CActorInstance::SetMaterialAlpha(DWORD dwAlpha)
{
	m_dwMtrlAlpha=dwAlpha;
}


void CActorInstance::OnRender()
{

	TMaterial kMtrl;
	STATEMANAGER.GetMaterial(&kMtrl);

	kMtrl.Diffuse=Color(m_dwMtrlColor);
	// GetMaterial copies sticky Specular/Emissive from the last draw (terrain
	// yellow sun sheen, armor chrome). Only Diffuse is authored here — zero the
	// rest so SetMaterial cannot re-inject neon into the mesh CB before Granny apply.
	kMtrl.Specular = Color(0.0f, 0.0f, 0.0f, 0.0f);
	kMtrl.Emissive = Color(0.0f, 0.0f, 0.0f, 0.0f);
	kMtrl.Power = 0.0f;
	STATEMANAGER.SetMaterial(&kMtrl);

	STATEMANAGER.SavePipelineState(PSTATE_CULLMODE, CULL_NONE);

	switch(m_iRenderMode)
	{
		case RENDER_MODE_NORMAL:
			BeginDiffuseRender();
				RenderWithOneTexture();
			EndDiffuseRender();
			BeginOpacityRender();
				BlendRenderWithOneTexture();
			EndOpacityRender();
			break;
		case RENDER_MODE_BLEND:
			if (m_fAlphaValue == 1.0f)
			{
				BeginDiffuseRender();
					RenderWithOneTexture();
				EndDiffuseRender();
				BeginOpacityRender();
					BlendRenderWithOneTexture();
				EndOpacityRender();
			}
			else if (m_fAlphaValue > 0.0f)
			{
				BeginBlendRender();
					RenderWithOneTexture();
					BlendRenderWithOneTexture();
				EndBlendRender();
			}
			break;
		case RENDER_MODE_ADD:
			BeginAddRender();
				RenderWithOneTexture();
				BlendRenderWithOneTexture();
			EndAddRender();
			break;
		case RENDER_MODE_MODULATE:
			BeginModulateRender();
				RenderWithOneTexture();
				BlendRenderWithOneTexture();
			EndModulateRender();
			break;
	}

	STATEMANAGER.RestorePipelineState(PSTATE_CULLMODE);

	kMtrl.Diffuse=Color(0xffffffff);
	STATEMANAGER.SetMaterial(&kMtrl);

	if (ms_isDirLine)
	{
		Vector3 kD3DVt3Cur(m_x, m_y, m_z);

		Vector3 kD3DVt3LookDir(0.0f, -1.0f, 0.0f);
		Matrix kD3DMatLook;
		MatrixRotationZ(&kD3DMatLook, ToRadian(GetRotation()));
		Vec3TransformCoord(&kD3DVt3LookDir, &kD3DVt3LookDir, &kD3DMatLook);
		Vec3Scale(&kD3DVt3LookDir, &kD3DVt3LookDir, 200.0f);
		Vec3Add(&kD3DVt3LookDir, &kD3DVt3LookDir, &kD3DVt3Cur);

		Vector3 kD3DVt3AdvDir(0.0f, -1.0f, 0.0f);
		Matrix kD3DMatAdv;
		MatrixRotationZ(&kD3DMatAdv, ToRadian(GetAdvancingRotation()));
		Vec3TransformCoord(&kD3DVt3AdvDir, &kD3DVt3AdvDir, &kD3DMatAdv);
		Vec3Scale(&kD3DVt3AdvDir, &kD3DVt3AdvDir, 200.0f);
		Vec3Add(&kD3DVt3AdvDir, &kD3DVt3AdvDir, &kD3DVt3Cur);

		static CScreen s_kScreen;

		STATEMANAGER.SavePipelineState(PSTATE_DEPTHENABLE, FALSE);
		STATEMANAGER.SetLightingEnabled(false);

		s_kScreen.SetDiffuseColor(1.0f, 1.0f, 0.0f);
		s_kScreen.RenderLine3d(kD3DVt3Cur.x, kD3DVt3Cur.y, kD3DVt3Cur.z, kD3DVt3AdvDir.x, kD3DVt3AdvDir.y, kD3DVt3AdvDir.z);

		s_kScreen.SetDiffuseColor(0.0f, 1.0f, 1.0f);
		s_kScreen.RenderLine3d(kD3DVt3Cur.x, kD3DVt3Cur.y, kD3DVt3Cur.z, kD3DVt3LookDir.x, kD3DVt3LookDir.y, kD3DVt3LookDir.z);

		STATEMANAGER.SetLightingEnabled(true);
		STATEMANAGER.RestorePipelineState(PSTATE_DEPTHENABLE);

        STATEMANAGER.RestoreVertexShader();
	}

}

void CActorInstance::BeginDiffuseRender()
{

	STATEMANAGER.SavePipelineState(PSTATE_BLENDENABLE, FALSE);

}

void CActorInstance::EndDiffuseRender()
{

	STATEMANAGER.RestorePipelineState(PSTATE_BLENDENABLE);

}

void CActorInstance::BeginOpacityRender()
{

	STATEMANAGER.SetAlphaTestEnabled(true);
	STATEMANAGER.SetAlphaTestRefByte(0);
	
}

void CActorInstance::EndOpacityRender()
{

			
}

void CActorInstance::BeginBlendRender()
{

	STATEMANAGER.SavePipelineState(PSTATE_BLENDENABLE, TRUE);
	STATEMANAGER.SavePipelineState(PSTATE_SRCBLEND, BLEND_SRCALPHA);
	STATEMANAGER.SavePipelineState(PSTATE_DESTBLEND, BLEND_INVSRCALPHA);
	STATEMANAGER.SetParticleColor(Color(1.0f, 1.0f, 1.0f, m_fAlphaValue));
}

void CActorInstance::EndBlendRender()
{

	STATEMANAGER.RestorePipelineState(PSTATE_BLENDENABLE);
	STATEMANAGER.RestorePipelineState(PSTATE_SRCBLEND);
	STATEMANAGER.RestorePipelineState(PSTATE_DESTBLEND);

}

void CActorInstance::BeginAddRender()
{
	STATEMANAGER.SetParticleColor(m_AddColor);
	STATEMANAGER.SavePipelineState(PSTATE_BLENDENABLE, FALSE);
}

void CActorInstance::EndAddRender()
{
	STATEMANAGER.RestorePipelineState(PSTATE_BLENDENABLE);
	// Do not leave metin/monster AddColor in the particle CB for later FX draws.
	STATEMANAGER.SetParticleColor(0xFFFFFFFF);
}

void CActorInstance::RestoreRenderMode()
{
	// NOTE : This is temporary code. I wanna convert this code to that restore the mode to
	//        model's default setting which had has as like specular or normal. - [levites]
	m_iRenderMode = RENDER_MODE_NORMAL;
	if (m_kBlendAlpha.m_isBlending)
	{
		m_kBlendAlpha.m_iOldRenderMode = m_iRenderMode;
	}
}


void CActorInstance::SetAddRenderMode()
{
	m_iRenderMode = RENDER_MODE_ADD;
	if (m_kBlendAlpha.m_isBlending)
	{
		m_kBlendAlpha.m_iOldRenderMode = m_iRenderMode;
	}
}

void CActorInstance::SetRenderMode(int iRenderMode)
{
	m_iRenderMode = iRenderMode;
	if (m_kBlendAlpha.m_isBlending)
	{
		m_kBlendAlpha.m_iOldRenderMode = iRenderMode;
	}
}

void CActorInstance::SetAddColor(const Color & c_rColor)
{
	m_AddColor = c_rColor;
	m_AddColor.a = 1.0f;
}

void CActorInstance::BeginModulateRender()
{
	STATEMANAGER.SetParticleColor(m_AddColor);
	STATEMANAGER.SavePipelineState(PSTATE_BLENDENABLE, FALSE);
}

void CActorInstance::EndModulateRender()
{
	STATEMANAGER.RestorePipelineState(PSTATE_BLENDENABLE);
	// SetColorOperation/metin swap parks monster tint in ParticleColor — clear it.
	STATEMANAGER.SetParticleColor(0xFFFFFFFF);
}

void CActorInstance::SetModulateRenderMode()
{
	m_iRenderMode = RENDER_MODE_MODULATE;
	if (m_kBlendAlpha.m_isBlending)
	{
		m_kBlendAlpha.m_iOldRenderMode = m_iRenderMode;
	}
}

void CActorInstance::RenderCollisionData()
{
	static CScreen s_Screen;

	STATEMANAGER.SetLightingEnabled(false);
	STATEMANAGER.SavePipelineState(PSTATE_CULLMODE, CULL_NONE);
	if (m_pAttributeInstance)
	{
		for (DWORD col=0; col < GetCollisionInstanceCount(); ++col)
		{
			CBaseCollisionInstance * pInstance = GetCollisionInstanceData(col);
			pInstance->Render();
		}
	}

	STATEMANAGER.SetPipelineState(PSTATE_DEPTHENABLE, FALSE);
	s_Screen.SetColorOperation();
	s_Screen.SetDiffuseColor(1.0f, 0.0f, 0.0f);
	TCollisionPointInstanceList::iterator itor;
	/*itor = m_AttackingPointInstanceList.begin();
	for (; itor != m_AttackingPointInstanceList.end(); ++itor)
	{
		const TCollisionPointInstance & c_rInstance = *itor;
		for (DWORD i = 0; i < c_rInstance.SphereInstanceVector.size(); ++i)
		{
			const CDynamicSphereInstance & c_rSphereInstance = c_rInstance.SphereInstanceVector[i];
			s_Screen.RenderCircle3d(c_rSphereInstance.v3Position.x,
									c_rSphereInstance.v3Position.y,
									c_rSphereInstance.v3Position.z,
									c_rSphereInstance.fRadius);
		}
	}*/
	s_Screen.SetDiffuseColor(1.0f, (isShow())?1.0f:0.0f, 0.0f);
	Vector3 center;
	float r;
	GetBoundingSphere(center,r);
	s_Screen.RenderCircle3d(center.x,center.y,center.z,r);

	s_Screen.SetDiffuseColor(0.0f, 0.0f, 1.0f);
	itor = m_DefendingPointInstanceList.begin();
	for (; itor != m_DefendingPointInstanceList.end(); ++itor)
	{
		const TCollisionPointInstance & c_rInstance = *itor;
		for (DWORD i = 0; i < c_rInstance.SphereInstanceVector.size(); ++i)
		{
			const CDynamicSphereInstance & c_rSphereInstance = c_rInstance.SphereInstanceVector[i];
			s_Screen.RenderCircle3d(c_rSphereInstance.v3Position.x,
									c_rSphereInstance.v3Position.y,
									c_rSphereInstance.v3Position.z,
									c_rSphereInstance.fRadius);
		}
	}

	s_Screen.SetDiffuseColor(0.0f, 1.0f, 0.0f);
	itor = m_BodyPointInstanceList.begin();
	for (; itor != m_BodyPointInstanceList.end(); ++itor)
	{
		const TCollisionPointInstance & c_rInstance = *itor;
		for (DWORD i = 0; i < c_rInstance.SphereInstanceVector.size(); ++i)
		{
			const CDynamicSphereInstance & c_rSphereInstance = c_rInstance.SphereInstanceVector[i];
			s_Screen.RenderCircle3d(c_rSphereInstance.v3Position.x,
									c_rSphereInstance.v3Position.y,
									c_rSphereInstance.v3Position.z,
									c_rSphereInstance.fRadius);
		}
	}

	s_Screen.SetDiffuseColor(1.0f, 0.0f, 0.0f);
//	if (m_SplashArea.fDisappearingTime > GetLocalTime())
	{
		CDynamicSphereInstanceVector::iterator itor = m_kSplashArea.SphereInstanceVector.begin();
		for (; itor != m_kSplashArea.SphereInstanceVector.end(); ++itor)
		{
			const CDynamicSphereInstance & c_rInstance = *itor;
			s_Screen.RenderCircle3d(c_rInstance.v3Position.x,
									c_rInstance.v3Position.y,
									c_rInstance.v3Position.z,
									c_rInstance.fRadius);
		}
	}

	STATEMANAGER.SetPipelineState(PSTATE_DEPTHENABLE, TRUE);
	STATEMANAGER.RestorePipelineState(PSTATE_CULLMODE);
	STATEMANAGER.SetLightingEnabled(true);
}


void CActorInstance::RenderToShadowMap()
{
	if (RENDER_MODE_BLEND == m_iRenderMode)
	if (GetAlphaValue() < 0.5f)
		return;

	// Re-assert before every actor — grass/SpeedTree leave alpha-test ON;
	// sash ribbon SM then flames from unbound tex discard on the ground.
	STATEMANAGER.SetAlphaTestEnabled(false);
	STATEMANAGER.SetAlphaTestRef(0.0f);

	CGraphicThingInstance::RenderToShadowMap();

	if (m_pkHorse)
		m_pkHorse->RenderToShadowMap();
}

#ifdef ENABLE_ENTITY_OUTLINE
void CActorInstance::SetOutlineColor(DWORD dwColor, float fScale)
{
	m_bOutlineEnabled = true;
	m_dwOutlineColor = dwColor;
	m_fOutlineScale = fScale;
}

void CActorInstance::ClearOutline()
{
	m_bOutlineEnabled = false;
	m_dwOutlineColor = 0;
	m_fOutlineScale = 1.0f;
}
#endif

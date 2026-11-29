/*
 * ShaderInit.cpp
 * Shader helper function implementations
 *
 * Contains non-inline shader helper functions that are called via extern
 * from other libraries (EffectLib, GameLib, etc.)
 */

#include "StdAfx.h"
#include "ShaderManager.h"

//////////////////////////////////////////////////////////////////////////
// Particle Shader Functions (called from EffectLib)
//////////////////////////////////////////////////////////////////////////

void BeginParticleShaderRender()
{
	if (SHADERMANAGER.IsInitialized())
	{
		SHADERMANAGER.BeginParticle();
		SHADERMANAGER.SetDiffuseColor(1.0f, 1.0f, 1.0f, 1.0f);
		SHADERMANAGER.SetParticleColor(0xFFFFFFFF);
		SHADERMANAGER.SetTextureColorSwap(false);
		SHADERMANAGER.SetParticleColorOp(PARTICLE_COLOROP_MODULATE);

		SHADERMANAGER.SetPipelineState(PSTATE_BLENDENABLE, TRUE);
		SHADERMANAGER.SetPipelineState(PSTATE_SRCBLEND, BLEND_SRCALPHA);
		SHADERMANAGER.SetPipelineState(PSTATE_DESTBLEND, BLEND_ONE);
		SHADERMANAGER.SetParticleDestBlend(BLEND_ONE);

		// Aura: Z-test ON. FLY_EXP gathering: SetWorldParticleDepthTest(false) → OFF.
		const BOOL bDepth = SHADERMANAGER.GetWorldParticleDepthTest() ? TRUE : FALSE;
		SHADERMANAGER.SetPipelineState(PSTATE_DEPTHENABLE, bDepth);
		SHADERMANAGER.SetPipelineState(PSTATE_DEPTHFUNC, COMPARISON_LESSEQUAL);
		SHADERMANAGER.SetPipelineState(PSTATE_DEPTHWRITEMASK, FALSE);
		SHADERMANAGER.CommitRenderState();
	}
}

void EndParticleShaderRender()
{
	if (SHADERMANAGER.IsInitialized())
	{
		// Hand off safely: MSE/MSF often leave DESTBLEND_ONE / depth-write on.
		SHADERMANAGER.SetPipelineState(PSTATE_DEPTHENABLE, TRUE);
		SHADERMANAGER.SetPipelineState(PSTATE_DEPTHWRITEMASK, FALSE);
		SHADERMANAGER.SetPipelineState(PSTATE_BLENDENABLE, TRUE);
		SHADERMANAGER.SetPipelineState(PSTATE_SRCBLEND, BLEND_SRCALPHA);
		SHADERMANAGER.SetPipelineState(PSTATE_DESTBLEND, BLEND_INVSRCALPHA);
		SHADERMANAGER.SetParticleDestBlend(BLEND_INVSRCALPHA);
		SHADERMANAGER.SetParticleColorOp(PARTICLE_COLOROP_MODULATE);
		SHADERMANAGER.SetParticleColor(0xFFFFFFFF);
		SHADERMANAGER.SetDiffuseColor(1.0f, 1.0f, 1.0f, 1.0f);
		SHADERMANAGER.End();
	}
}

void SetParticleShaderColor(DWORD dwColor)
{
	if (SHADERMANAGER.IsInitialized())
	{
		SHADERMANAGER.SetParticleColor(dwColor);
		SHADERMANAGER.CommitChanges();
	}
}

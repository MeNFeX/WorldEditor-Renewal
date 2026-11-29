#include "StdAfx.h"
#include "CullingManager.h"
#include "GrpObjectInstance.h"
#include "../UserInterface/Locale_inc.h"
#if defined(ENABLE_PERFORMANCE_SYSTEM) && ENABLE_PERFORMANCE_SYSTEM
#include "../PerformanceLib/PerfSystem.h"
#include "../PerformanceLib/PerfSceneJobs.h"
#include "../PerformanceLib/PerfJobQueue.h"
#endif
#include <vector>
#include <cstdint>

//#define COUNT_SHOWING_SPHERE

#ifdef COUNT_SHOWING_SPHERE
int showingcount = 0;
#endif

void CCullingManager::RayTraceCallback(const Vector3d &/*p1*/,          // source pos of ray
							  const Vector3d &/*dir*/,          // dest pos of ray
							  float distance,
							  const Vector3d &/*sect*/,
							  SpherePack *sphere)
{
	//if (state!=VS_OUTSIDE)
	//{
	if (m_RayFarDistance<=0.0f || m_RayFarDistance>=distance)
	{
#ifdef SPHERELIB_STRICT
		if (sphere->IS_SPHERE)
			puts("CCullingManager::RayTraceCallback");
#endif
		m_list.push_back((CGraphicObjectInstance *)sphere->GetUserData());
	}
		//f((CGraphicObjectInstance *)sphere->GetUserData());
	//}
}


void CCullingManager::VisibilityCallback(const Frustum &/*f*/,SpherePack *sphere,ViewState state)
{
#ifdef SPHERELIB_STRICT
		if (sphere->IS_SPHERE)
			puts("CCullingManager::VisibilityCallback");
#endif
	if (!sphere || !sphere->IS_SPHERE)
		return;

	CGraphicObjectInstance * pInstance = (CGraphicObjectInstance*)sphere->GetUserData();
	if (!pInstance)
		return;
	if (pInstance->GetQueueElement() == 1)
	{
		pInstance->Show();
		return;
	}

	if (state == VS_OUTSIDE)
	{
		// Fresh registers: bad/stale sphere must not Hide before deform settles.
		// Actors (mobs/metins/PCs): never frustum-Hide — IsWellBehindCamera +
		// distance LOD already skip off-screen draw. Frustum Hide was the
		// "/m spawn invisible until camera rotate" bug.
		if (pInstance->HasCullShowGrace() || pInstance->GetType() == ACTOR_OBJECT)
		{
			pInstance->Show();
			return;
		}
#ifdef COUNT_SHOWING_SPHERE
		if (pInstance->isShow())
		{
			Tracef("SH : %p  ",sphere->GetUserData());
			showingcount--;
			Tracef("show size : %5d\n",showingcount);
		}

#endif
		pInstance->Hide();
	}
	else
	{
#ifdef COUNT_SHOWING_SPHERE
		if (!pInstance->isShow())
		{
			Tracef("HS : %p  ",sphere->GetUserData());
			showingcount++;
			Tracef("show size : %5d\n",showingcount);
		}
#endif
		pInstance->Show();
	}
}

void CCullingManager::RangeTestCallback(const Vector3d &/*p*/,float /*distance*/,SpherePack *sphere,ViewState state)
{
#ifdef SPHERELIB_STRICT
		if (sphere->IS_SPHERE)
			puts("CCullingManager::RangeTestCallback");
#endif
	if (state!=VS_OUTSIDE)
	{
		m_list.push_back((CGraphicObjectInstance *)sphere->GetUserData());
		//f((CGraphicObjectInstance *)sphere->GetUserData());
	}
	//assert(false && "NOT REACHED");
}

void CCullingManager::Reset()
{
	m_Factory->Reset();
}

void CCullingManager::Update()
{
	// TODO : update each object
	// �������� ���� �ϰ� �غ���

	//DWORD time = ELTimer_GetMSec();
	//Reset();

	m_Factory->Process();
	//Tracef("cull update : %3d  ",ELTimer_GetMSec()-time);
}

void CCullingManager::Process()
{
	//DWORD time = ELTimer_GetMSec();
	//Frustum f;
	UpdateViewMatrix();
	UpdateProjMatrix();
	BuildViewFrustum();

#if defined(ENABLE_MT_CULL_SPHERE_TESTS) && ENABLE_MT_CULL_SPHERE_TESTS \
	&& defined(ENABLE_PERFORMANCE_SYSTEM) && ENABLE_PERFORMANCE_SYSTEM
	{
		CPerfSceneJobs* pJobs = CPerfSystem::Instance().SceneJobs();
		static std::vector<SpherePack*> s_leaves;
		static std::vector<uint8_t> s_states;
		s_leaves.clear();
		m_Factory->GatherLeafSpheres(s_leaves);
		const uint32_t n = (uint32_t)s_leaves.size();
		if (pJobs && n >= 64)
		{
			s_states.assign(n, (uint8_t)VS_OUTSIDE);
			const Frustum& frustum = GetFrustum();
			SpherePack** ppLeaves = s_leaves.data();
			uint8_t* pStates = s_states.data();
			pJobs->Queue().ParallelFor(n, 64,
				[ppLeaves, pStates, &frustum](uint32_t begin, uint32_t end)
				{
					for (uint32_t i = begin; i < end; ++i)
					{
						SpherePack* leaf = ppLeaves[i];
						if (!leaf)
						{
							pStates[i] = (uint8_t)VS_OUTSIDE;
							continue;
						}
						pStates[i] = (uint8_t)frustum.ViewVolumeTest(leaf->GetPos(), leaf->GetRadius());
					}
				});

			// Apply SPF flags + Show/Hide on main only (VisibilityCallback side effects).
			for (uint32_t i = 0; i < n; ++i)
			{
				SpherePack* leaf = s_leaves[i];
				if (!leaf || !leaf->IS_SPHERE || !leaf->GetUserData())
					continue;
				const ViewState leafState = (ViewState)s_states[i];
				switch (leafState)
				{
				case VS_INSIDE:
					leaf->ClearSpherePackFlag(SpherePackFlag(SPF_HIDDEN | SPF_PARTIAL));
					leaf->SetSpherePackFlag(SPF_INSIDE);
					break;
				case VS_OUTSIDE:
					leaf->ClearSpherePackFlag(SpherePackFlag(SPF_INSIDE | SPF_PARTIAL));
					leaf->SetSpherePackFlag(SPF_HIDDEN);
					break;
				case VS_PARTIAL:
					leaf->ClearSpherePackFlag(SpherePackFlag(SPF_INSIDE | SPF_HIDDEN));
					leaf->SetSpherePackFlag(SPF_PARTIAL);
					break;
				}
				VisibilityCallback(frustum, leaf, leafState);
			}
			return;
		}
	}
#endif
	m_Factory->FrustumTest(GetFrustum(), this);
	//Tracef("cull process : %3d  ",ELTimer_GetMSec()-time);
}

CCullingManager::CullingHandle CCullingManager::Register(CGraphicObjectInstance * obj)
{
	assert(obj);
#ifdef COUNT_SHOWING_SPHERE
	Tracef("CR : %p  ",obj);
	showingcount++;
	Tracef("show size : %5d\n",showingcount);
#endif
	Vector3d center;
	float radius;
	obj->GetBoundingSphere(center,radius);
	// Tiny/stale spheres (spawn before first deform) flicker Hide→Show and leave
	// texttails without mesh until the player walks closer. Pad registration radius.
	if (radius < 180.0f)
		radius = 180.0f;
	SpherePack* pack = m_Factory->AddSphere_(center, radius, obj, false);
	// Same-frame tree membership — otherwise FrustumTest can't Show() until
	// the next Process(), which felt like "rotate camera to see new mobs".
	if (pack)
		m_Factory->IntegrateImmediate(pack);
	obj->ArmCullShowGrace(2500);
	return pack;
}

void CCullingManager::Unregister(CullingHandle h)
{
#ifdef COUNT_SHOWING_SPHERE
	if (((CGraphicObjectInstance*)h->GetUserData())->isShow())
	{
		Tracef("DE : %p  ",h->GetUserData());
		showingcount--;
		Tracef("show size : %5d\n",showingcount);
	}
#endif
	m_Factory->Remove(h);
}

CCullingManager::CCullingManager()
{
	m_Factory = new SpherePackFactory(
		30000,	// maximum count (was 10000; pool exhaustion crashed Integrate on parent==null)
		6400,	// root radius
		1600,	// leaf radius
		400		// extra radius
		);
}

CCullingManager::~CCullingManager()
{
	delete m_Factory;
}

void CCullingManager::FindRange(const Vector3d &p, float radius)
{
	m_list.clear();
	m_Factory->RangeTest(p, radius, this);
}

void CCullingManager::FindRay(const Vector3d &p1, const Vector3d &dir)
{
	m_RayFarDistance = -1;
	m_list.clear();
	m_Factory->RayTrace(p1,dir,this);
}

void CCullingManager::FindRayDistance(const Vector3d &p1, const Vector3d &dir, float distance)
{
	m_RayFarDistance = distance;
	m_list.clear();
	m_Factory->RayTrace(p1,dir,this);
}
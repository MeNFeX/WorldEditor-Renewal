#include "StdAfx.h"
#include "../eterBase/CRC32.h"
#include "../eterBase/HangWatchdog.h"
#include "PythonWindow.h"
#include "PythonSlotWindow.h"
#include "PythonWindowManager.h"
#include "PythonGraphic.h"
#include "../eterLib/ShaderManager.h"
#include "../eterLib/StateManager.h"
#include "../eterLib/GrpBase.h"
#include "../eterLib/GrpImageInstance.h"
#ifdef ENABLE_FIX_MOBS_LAG
#include "../eterLib/GrpTextInstance.h"
#endif
#include "../eterLib/CRenderTargetManager.h"
#include "../eterLib/GrpImage.h"
#include "../eterLib/GrpImageTexture.h"
#include "../eterPack/EterPackManager.h"
#include "WebMDecoder.h"
#include "WebMCache.h"
#include "GifCache.h"
#include <algorithm>
#include <cctype>
#include <string>
#include <wingdi.h>
#ifdef ENABLE_DEBUG_OVERLAY
#include "UiPerfDiag.h"
#include <unordered_map>
#include <vector>
#include <cstdio>
#endif

#ifdef ENABLE_WINDOW_ANIMATION
#include "../EterLib/StateManager.h"
#include "../UserInterface/PythonSystem.h"
#endif

// v108 measurement only: exclusive Python OnUpdate/OnRender time per window,
// reported every perf_bench window as one "pywin(...)" line (top 10 by cost).
#include "../eterBase/PerfBenchLog.h"
#include <unordered_map>
#include <vector>
namespace PyWinPerf
{
	struct SStat
	{
		std::string name;
		LONGLONG upd = 0;
		LONGLONG rnd = 0;
		DWORD calls = 0;
	};

	static std::unordered_map<const void*, SStat>& Map()
	{
		static std::unordered_map<const void*, SStat> s_map;
		return s_map;
	}

	// Class name of the Python handler (only on first sight of a window).
	static std::string HandlerName(PyObject* poHandler, const char* szWndName)
	{
		std::string out;
		if (poHandler)
		{
			PyObject* poCls = PyObject_GetAttrString(poHandler, "__class__");
			if (poCls)
			{
				PyObject* poName = PyObject_GetAttrString(poCls, "__name__");
				if (poName && PyString_Check(poName))
					out = PyString_AsString(poName);
				Py_XDECREF(poName);
				Py_DECREF(poCls);
			}
			PyErr_Clear();
		}
		if (szWndName && szWndName[0])
		{
			if (!out.empty())
				out += "/";
			out += szWndName;
		}
		if (out.empty())
			out = "?";
		return out;
	}

	static void Report(char* out, size_t outSize, unsigned frames)
	{
		std::unordered_map<const void*, SStat>& m = Map();
		if (!out || outSize == 0)
		{
			m.clear();
			return;
		}
		if (frames == 0)
			frames = 1;
		std::unordered_map<std::string, SStat> byName;
		for (const auto& kv : m)
		{
			SStat& d = byName[kv.second.name];
			d.name = kv.second.name;
			d.upd += kv.second.upd;
			d.rnd += kv.second.rnd;
			d.calls += kv.second.calls;
		}
		std::vector<const SStat*> v;
		v.reserve(byName.size());
		for (const auto& kv : byName)
			v.push_back(&kv.second);
		std::sort(v.begin(), v.end(), [](const SStat* a, const SStat* b) { return (a->upd + a->rnd) > (b->upd + b->rnd); });
		int n = _snprintf(out, outSize, "pywin(ms/frame, top of %u):", (unsigned)v.size());
		for (size_t i = 0; i < v.size() && i < 10 && n > 0 && (size_t)n < outSize; ++i)
		{
			const double u = GraphicsPerfLog_MsFromTicks(v[i]->upd) / (double)frames;
			const double r = GraphicsPerfLog_MsFromTicks(v[i]->rnd) / (double)frames;
			const int k = _snprintf(out + n, outSize - (size_t)n, " %s U=%.3f R=%.3f;", v[i]->name.c_str(), u, r);
			if (k < 0)
				break;
			n += k;
		}
		out[outSize - 1] = '\0';
		m.clear();
	}

	static const bool s_bRegistered = (PerfBench_ExtraProvider2() = &Report, true);

	// Wraps one Python callback: bucket scope for exclusive time + per-window delta.
	struct SCall
	{
		const void* key;
		PyObject* handler;
		const char* wndName;
		bool render;
		LONGLONG before;

		SCall(const void* k, PyObject* h, const char* nm, bool r)
			: key(k), handler(h), wndName(nm), render(r)
		{
			before = GraphicsPerfLog_AccumTicks()[GFXPERF_PY_CB];
		}

		void Finish()
		{
			if (!GraphicsPerfLog_IsCaptureEnabled())
				return;
			const LONGLONG d = GraphicsPerfLog_AccumTicks()[GFXPERF_PY_CB] - before;
			SStat& st = Map()[key];
			if (st.name.empty())
				st.name = HandlerName(handler, wndName);
			if (d > 0)
				(render ? st.rnd : st.upd) += d;
			++st.calls;
		}
	};
}

#define PYWIN_PERF_CALL(isRender, callExpr) \
	do { \
		PyWinPerf::SCall _pywinCall(this, m_poHandler, GetName(), (isRender)); \
		{ GFXPERF_SCOPE(GFXPERF_PY_CB); callExpr; } \
		_pywinCall.Finish(); \
	} while (0)

BOOL g_bOutlineBoxEnable = FALSE;

#ifdef ENABLE_DEBUG_OVERLAY
namespace
{
	inline const char* UiPerfLeafName(UI::CWindow* pWin)
	{
		if (!pWin)
			return "(null)";
		const char* n = pWin->GetName();
		if (n && n[0] && 0 != strcmp(n, "NONAME_Window") && 0 != strcmp(n, "NONAME"))
			return n;
		UI::CWindow* pPar = pWin->GetParent();
		if (pPar)
		{
			n = pPar->GetName();
			if (n && n[0] && 0 != strcmp(n, "NONAME_Window") && 0 != strcmp(n, "NONAME"))
				return n;
			UI::CWindow* pGrand = pPar->GetParent();
			if (pGrand)
			{
				n = pGrand->GetName();
				if (n && n[0])
					return n;
			}
		}
		return "(unnamed)";
	}

#ifdef AMERIA_PROBES_ON
	// ---- UI hotspot log: exclusive OnRender() time per window (Python class).
	// Writes logs/ui_hotspots.txt once per second (top windows by ms/frame).
	// Only windows costing >0.25 ms in one call are tracked (name lookup is lazy).
	struct SUiHotEntry { double ms; unsigned calls; double maxMs; };
	void UiTopFlush(unsigned frames);
	static std::unordered_map<std::string, SUiHotEntry> s_uiHot;
	static unsigned long long s_uiHotWindowStart = 0;
	static unsigned s_uiHotFrames = 0;
	static DWORD s_uiHotLastFrameMs = 0;

	inline unsigned long long UiHotNow()
	{
		LARGE_INTEGER li;
		QueryPerformanceCounter(&li);
		return (unsigned long long)li.QuadPart;
	}
	inline double UiHotFreqMs()
	{
		static double s_f = 0.0;
		if (s_f == 0.0)
		{
			LARGE_INTEGER li;
			QueryPerformanceFrequency(&li);
			s_f = (double)li.QuadPart / 1000.0;
		}
		return s_f;
	}

	void UiHotFlushIfDue()
	{
		const unsigned long long now = UiHotNow();
		if (s_uiHotWindowStart == 0)
		{
			s_uiHotWindowStart = now;
			return;
		}
		const double elapsedMs = (double)(now - s_uiHotWindowStart) / UiHotFreqMs();
		if (elapsedMs < 1000.0)
			return;

		std::vector<std::pair<std::string, SUiHotEntry> > v(s_uiHot.begin(), s_uiHot.end());
		std::sort(v.begin(), v.end(), [](const std::pair<std::string, SUiHotEntry>& a, const std::pair<std::string, SUiHotEntry>& b)
		{
			return a.second.ms > b.second.ms;
		});
		FILE* fp = fopen("logs/ui_hotspots.txt", "a");
		if (!fp)
			fp = fopen("ui_hotspots.txt", "a");
		if (fp)
		{
			SYSTEMTIME st;
			GetLocalTime(&st);
			const unsigned frames = s_uiHotFrames ? s_uiHotFrames : 1;
			fprintf(fp, "==== %02d:%02d:%02d frames=%u (ms/frame = exclusive OnRender, Python class/window)\n",
				st.wHour, st.wMinute, st.wSecond, frames);
			size_t n = 0;
			for (const auto& e : v)
			{
				if (++n > 15)
					break;
				fprintf(fp, "  %8.2f ms/frame  max %7.2f ms  calls/frame %6.1f  %s\n",
					e.second.ms / frames, e.second.maxMs, (double)e.second.calls / frames, e.first.c_str());
			}
			fclose(fp);
		}
		UiTopFlush(s_uiHotFrames);
		s_uiHot.clear();
		s_uiHotFrames = 0;
		s_uiHotWindowStart = now;
	}

	// ---- v86: per TOP-LEVEL window inclusive cost (window + all children),
	// Render and Update separately -> logs/ui_toplevel.txt once per second.
	// Top-level = direct child of a layer (GAME / UI / TOP_MOST / CURTAIN).
	// Note: HUD images are drawn in deferred batches, so a part of their draw
	// cost lands in whichever window triggers the flush (usually the next one).
	struct SUiTopEntry { double renderMs; double updateMs; unsigned renders; unsigned updates; };
	static std::unordered_map<std::string, SUiTopEntry> s_uiTop;
	static std::unordered_map<const void*, std::string> s_uiTopNameCache;

	const std::string& UiTopName(UI::CWindow* pWin, PyObject* poHandler)
	{
		auto it = s_uiTopNameCache.find(pWin);
		if (it != s_uiTopNameCache.end())
			return it->second;
		std::string strCls = "native";
		if (poHandler)
		{
			PyObject* poCls = PyObject_GetAttrString(poHandler, "__class__");
			if (poCls)
			{
				PyObject* poName = PyObject_GetAttrString(poCls, "__name__");
				if (poName && PyString_Check(poName))
					strCls = PyString_AsString(poName);
				Py_XDECREF(poName);
				Py_DECREF(poCls);
			}
			if (PyErr_Occurred())
				PyErr_Clear();
		}
		const char* szWin = pWin ? pWin->GetName() : "";
		strCls += " [";
		strCls += (szWin && szWin[0]) ? szWin : "?";
		strCls += "]";
		return s_uiTopNameCache.emplace(pWin, strCls).first->second;
	}

	void UiTopFlush(unsigned frames)
	{
		std::vector<std::pair<std::string, SUiTopEntry> > v(s_uiTop.begin(), s_uiTop.end());
		std::sort(v.begin(), v.end(), [](const std::pair<std::string, SUiTopEntry>& a, const std::pair<std::string, SUiTopEntry>& b)
		{
			return (a.second.renderMs + a.second.updateMs) > (b.second.renderMs + b.second.updateMs);
		});
		FILE* fp = fopen("logs/ui_toplevel.txt", "a");
		if (!fp)
			fp = fopen("ui_toplevel.txt", "a");
		if (fp)
		{
			SYSTEMTIME st;
			GetLocalTime(&st);
			if (!frames)
				frames = 1;
			double totR = 0.0, totU = 0.0;
			for (const auto& e : v)
			{
				totR += e.second.renderMs;
				totU += e.second.updateMs;
			}
			fprintf(fp, "==== %02d:%02d:%02d frames=%u  sum render=%.3f update=%.3f ms/frame (inclusive per top-level window)\n",
				st.wHour, st.wMinute, st.wSecond, frames, totR / frames, totU / frames);
			size_t n = 0;
			for (const auto& e : v)
			{
				if (++n > 20)
					break;
				fprintf(fp, "  render %6.3f  update %6.3f ms/frame  %s\n",
					e.second.renderMs / frames, e.second.updateMs / frames, e.first.c_str());
			}
			fclose(fp);
		}
		s_uiTop.clear();
		s_uiTopNameCache.clear(); // windows can be destroyed; pointers may be reused
	}

	void UiHotAdd(const char* szName, double ms)
	{
		SUiHotEntry& e = s_uiHot[szName ? szName : "(null)"];
		e.ms += ms;
		++e.calls;
		if (ms > e.maxMs)
			e.maxMs = ms;
	}
#endif // AMERIA_PROBES_ON
}
#endif

#ifdef ENABLE_FISH_GAME
#include "../eterBase/Random.h"
#include <math.h>
#define _PI    ((float) 3.141592654f)
#define _1BYPI ((float) 0.318309886f)
#define DegreeToRadian( degree ) ((degree) * (_PI / 180.0f))
#define RadianToDegree( radian ) ((radian) * (180.0f / _PI))
typedef struct SVector
{
	float x;
	float y;
	float z;
} VECTOR;
inline float DISTANCE_SQRT(long dx, long dy)
{
	return ::sqrt((float)dx * dx + (float)dy * dy);
}
void Normalize(VECTOR* pV1, VECTOR* pV2)
{
	float l = sqrtf(pV1->x * pV1->x + pV1->y * pV1->y + pV1->z * pV1->z + 1.0e-12);
	pV2->x = pV1->x / l;
	pV2->y = pV1->y / l;
	pV2->z = pV1->z / l;
}
float DotProduct(VECTOR* pV1, VECTOR* pV2)
{
	return pV1->x * pV2->x + pV1->y * pV2->y + pV1->z * pV2->z;
}
float GetDegreeFromPositionEx(float x, float y)
{
	VECTOR	vtDir;
	VECTOR	vtStan;
	float	ret;
	vtDir.x = x;
	vtDir.y = y;
	vtDir.z = 0.0f;
	Normalize(&vtDir, &vtDir);
	vtStan.x = 0.0f;
	vtStan.y = 1.0f;
	vtStan.z = 0.0f;
	ret = RadianToDegree(acosf(DotProduct(&vtDir, &vtStan)));
	if (vtDir.x < 0.0f)
		ret = 360.0f - ret;
	return (ret);
}
float GetDegreeFromPositionXY(long sx, long sy, long ex, long ey)
{
	return GetDegreeFromPositionEx(ex - sx, ey - sy);
}
float GetDegreeDeltaEx(float iDegree, float iDegree2)
{
	if (iDegree > 180.0f)
		iDegree = iDegree - 360.0f;

	if (iDegree2 > 180.0f)
		iDegree2 = iDegree2 - 360.0f;

	return fabs(iDegree - iDegree2);
}
float GetDegreeFromPositionNew(float x, float y)
{
	Vector3 vtDir(floor(x), floor(y), 0.0f);
	Vec3Normalize(&vtDir, &vtDir);

	Vector3 vtStan(0, -1, 0);
	float ret = ToDegree(acosf(Vec3Dot(&vtDir, &vtStan)));

	if (vtDir.x < 0.0f)
		ret = 360.0f - ret;

	return ret;
}
void GetDeltaByDegree(float fDegree, float fDistance, float* x, float* y)
{
	float fRadian = DegreeToRadian(fDegree);

	*x = fDistance * sin(fRadian);
	*y = fDistance * cos(fRadian);
}
#endif

namespace UI
{

	CWindow::CWindow(PyObject * ppyObject) :
		m_x(0),
		m_y(0),
		m_lWidth(0),
		m_lHeight(0),
		m_poHandler(ppyObject),
		m_bShow(false),
		m_pParent(NULL),
		m_dwFlag(0),
		m_isUpdatingChildren(FALSE)
#ifdef INSIDE_RENDER
		, m_isInsideRender(false)
#endif
#ifdef ENABLE_MOUSEWHEEL_EVENT
		, m_bIsScrollable(false)
#endif
#ifdef ENABLE_UI_DEBUGGER
		, m_nSourceLine(0)
#endif
#if defined(ENABLE_UI_ONUPDATE_CACHE) && ENABLE_UI_ONUPDATE_CACHE
		, m_cOnUpdateState(0)
		, m_cOnRenderState(0)
#ifdef INSIDE_RENDER
		, m_cOnAfterRenderState(0)
#endif
#endif
#if defined(ENABLE_UI_SUBTREE_IDLE) && ENABLE_UI_SUBTREE_IDLE
		, m_cSubtreeIdle(0)
#endif
	{
#ifdef _DEBUG
		static DWORD DEBUG_dwGlobalCounter=0;
		DEBUG_dwCounter=DEBUG_dwGlobalCounter++;

		m_strName = "!!debug";
#endif
		//assert(m_poHandler != NULL);
		m_HorizontalAlign = HORIZONTAL_ALIGN_LEFT;
		m_VerticalAlign = VERTICAL_ALIGN_TOP;
		m_rect.bottom = m_rect.left = m_rect.right = m_rect.top = 0;
		m_limitBiasRect.bottom = m_limitBiasRect.left = m_limitBiasRect.right = m_limitBiasRect.top = 0;
#ifdef INSIDE_RENDER
		memset(&m_renderBox, 0, sizeof(m_renderBox));
#endif

#ifdef ENABLE_WINDOW_ANIMATION
		m_bUseWindowAnimation = false;
		m_animationState = 0;
		MatrixIdentity(&m_matScaling);
#endif

#ifdef USE_CLIP_MASK
        m_bEnableMask = false;
        m_pMaskWindow = nullptr;
        memset(&m_rMaskRect, 0, sizeof(m_rMaskRect));
#endif
	}

	CWindow::~CWindow()
	{
	}

	DWORD CWindow::Type()
	{
		static DWORD s_dwType = GetCRC32("CWindow", strlen("CWindow"));
		return (s_dwType);
	}

	BOOL CWindow::IsType(DWORD dwType)
	{
		return OnIsType(dwType);
	}

	BOOL CWindow::OnIsType(DWORD dwType)
	{
		if (CWindow::Type() == dwType)
			return TRUE;

		return FALSE;
	}

	struct FClear
	{
		void operator () (CWindow * pWin)
		{
			pWin->Clear();
		}
	};

	void CWindow::Clear()
	{
#ifdef USE_CLIP_MASK
        m_pMaskWindow = nullptr;
#endif

		m_pDeferredSetTopList.clear();
		if (m_pParent)
			m_pParent->m_pDeferredSetTopList.remove(this);

		// FIXME : Children�� ��� Delete������ �ʴ´�.
		//         ������ Python�ʿ��� Destroy�� �ϳ��� �ٽ� ȣ�� �� ���̹Ƿ�..
		//         ������ ������ ���� ��ũ�� ���� ���´�.
		//         �� ���� ���´� �ִ°�? - [levites]
		std::for_each(m_pChildList.begin(), m_pChildList.end(), FClear());
		m_pChildList.clear();

		m_pParent = NULL;
		DestroyHandle();
		Hide();
	}

	void CWindow::DestroyHandle()
	{
		m_poHandler = NULL;
#if defined(ENABLE_UI_ONUPDATE_CACHE) && ENABLE_UI_ONUPDATE_CACHE
		m_cOnUpdateState = 0;
		m_cOnRenderState = 0;
#ifdef INSIDE_RENDER
		m_cOnAfterRenderState = 0;
#endif
#endif
#if defined(ENABLE_UI_SUBTREE_IDLE) && ENABLE_UI_SUBTREE_IDLE
		m_cSubtreeIdle = 0;
#endif
	}

	void CWindow::Show(bool bForceShow)
	{
#ifdef ENABLE_WINDOW_ANIMATION
		if (!m_bShow && m_bUseWindowAnimation && !bForceShow)
		{
			if (m_animationState == 1)
				return;

#ifdef ENABLE_ANIMATION_SELECT
			std::pair<std::string, float> animationtype = CPythonSystem::Instance().GetCurrentAnimation(true);
#endif
			m_sizeAnimation = tweeny::from(0.0f)
				.to(1.0f)
				.during(animationtype.second)
				.via(animationtype.first)
				.onStep([this](tweeny::tween<float>& t, float scale)
					{
						if (t.progress() == 0.0f)
						{
							SetScale(0.0f, 0.0f);
						}

						SetScale(scale, scale);

						if (t.progress() == 1.0f)
						{
							SetScale(1.0f, 1.0f);
							return true;
						}
						else
						{
							return false;
						}
					});
			m_sizeAnimation.value().step(0.0f);
			m_animationState = 1;
			this->m_bShow = true;
		}
		else
		{
			m_bShow = true;
		}
#else
		m_bShow = true;
#endif
#if defined(ENABLE_UI_SUBTREE_IDLE) && ENABLE_UI_SUBTREE_IDLE
		InvalidateSubtreeIdle();
#endif
		SyncRenderTargetsInTree();
	}

	void CWindow::Hide(bool bForceHide)
	{
#ifdef ENABLE_WINDOW_ANIMATION
		if (m_bShow && m_bUseWindowAnimation && !bForceHide)
		{
			if (m_animationState == 2)
				return;
#ifdef ENABLE_ANIMATION_SELECT
			std::pair<std::string, float> animationtype = CPythonSystem::Instance().GetCurrentAnimation(false);
#endif
			m_sizeAnimation = tweeny::from(1.0f)
				.to(0.0f)
				.during(animationtype.second)
				.via(animationtype.first)
				.onStep([this](tweeny::tween<float>& t, float scale)
					{
						if (t.progress() == 0.0f)
						{
							SetScale(1.0f, 1.0f);
						}

						SetScale(scale, scale);
						if (t.progress() == 1.0f)
						{
							SetScale(0.0f, 0.0f);
							m_bShow = false;
							SyncRenderTargetsInTree();
							return true;
						}
						else
						{
							return false;
						}
					});
			m_animationState = 2;
			m_sizeAnimation.value().step(0.0f);
		}
		else
		{
			if (UI::CWindowManager::Instance().GetActivateWindow() == this)
			{
				UI::CWindowManager::Instance().DeactivateWindow();
			}
			m_bShow = false;
			SyncRenderTargetsInTree();
		}
#else
		if (UI::CWindowManager::Instance().GetActivateWindow() == this)
		{
			UI::CWindowManager::Instance().DeactivateWindow();
		}
		m_bShow = false;
		SyncRenderTargetsInTree();
#endif
#if defined(ENABLE_UI_SUBTREE_IDLE) && ENABLE_UI_SUBTREE_IDLE
		InvalidateSubtreeIdle();
#endif
	}

	bool CWindow::IsEffectivelyShown() const
	{
		for (const CWindow* p = this; p; p = p->m_pParent)
		{
			if (!p->m_bShow)
				return false;
		}
		return true;
	}

	void CWindow::SyncRenderTargetsInTree()
	{
		if (IsType(CUiRenderTarget::Type()))
			static_cast<CUiRenderTarget*>(this)->SyncRenderTargetVisibility(IsEffectivelyShown());

		for (TWindowContainer::iterator it = m_pChildList.begin(); it != m_pChildList.end(); ++it)
		{
			if (*it)
				(*it)->SyncRenderTargetsInTree();
		}
	}

#ifdef ENABLE_WINDOW_ANIMATION
	void CWindow::SetScale(float fx, float fy)
	{
		m_v2Scale.x = fx;
		m_v2Scale.y = fy;
		UpdateRect();

		using namespace DirectX;

		XMFLOAT2 vCenter(m_x + (m_lWidth / 2), m_y + (m_lHeight / 2));
		XMStoreFloat4x4((XMFLOAT4X4*)&m_matScaling, XMMatrixTransformation2D(XMLoadFloat2((XMFLOAT2*)&vCenter), NULL, XMLoadFloat2((XMFLOAT2*)&m_v2Scale), XMLoadFloat2((XMFLOAT2*)&vCenter), NULL, XMVectorZero()));
	}

	void CWindow::SetWindowAnimation()
	{
		m_bUseWindowAnimation = CPythonSystem::Instance().GetAnimation();
	}
#endif

#ifdef INSIDE_RENDER
	void CWindow::OnHideWithChilds()
	{
		OnHide();
		std::for_each(m_pChildList.begin(), m_pChildList.end(), std::mem_fn(&CWindow::OnHideWithChilds));
	}
	void CWindow::OnHide()
	{
		PyCallClassMemberFunc(m_poHandler, "OnHide", BuildEmptyTuple());
	}
#endif

#ifdef ENABLE_WINDOW_RESIZE
	void CWindow::OnResize()
	{
		if (!m_poHandler)
			return;

		// Skip windows without OnResize — avoids GetAttr on tiny leaf widgets.
		if (!PyObject_HasAttrString(m_poHandler, "OnResize"))
		{
			PyErr_Clear();
			return;
		}

		PyCallClassMemberFunc(m_poHandler, "OnResize", BuildEmptyTuple());
		if (PyErr_Occurred())
			PyErr_Clear();
	}

	void CWindow::OnResizeWithChilds()
	{
		OnResize();
		for (TWindowContainer::iterator it = m_pChildList.begin(); it != m_pChildList.end(); ++it)
		{
			if (*it)
				(*it)->OnResizeWithChilds();
		}
	}
#endif

	// NOTE : IsShow�� "�ڽ��� ���̴°�?" ������, __IsShowing�� "�ڽ��� �׷����� �ִ°�?" �� üũ�Ѵ�
	//        �ڽ��� Show ���� Tree ������ Parent �� �ϳ��� Hide �� �� �����Ƿ�.. - [levites]
	bool CWindow::IsRendering()
	{
		if (!IsShow())
			return false;

		if (!m_pParent)
			return true;
		

		return m_pParent->IsRendering();
	}

	void CWindow::__RemoveReserveChildren()
	{
		if (m_pReserveChildList.empty())
			return;

		TWindowContainer::iterator it;
		for(it = m_pReserveChildList.begin(); it != m_pReserveChildList.end(); ++it)
		{
			m_pChildList.remove(*it);
		}
		m_pReserveChildList.clear();
	}

#if defined(ENABLE_UI_SUBTREE_IDLE) && ENABLE_UI_SUBTREE_IDLE
	void CWindow::InvalidateSubtreeIdle()
	{
		m_cSubtreeIdle = 0;
		for (CWindow* p = m_pParent; p; p = p->m_pParent)
		{
			if (p->m_cSubtreeIdle == 0)
				break;
			p->m_cSubtreeIdle = 0;
		}
	}
#endif

	void CWindow::Update()
	{
		if (!IsShow())
			return;

#if defined(ENABLE_UI_SUBTREE_IDLE) && ENABLE_UI_SUBTREE_IDLE
		if (m_cSubtreeIdle == 1)
			return;
#endif
#ifdef AMERIA_PROBES_ON
		// v86: inclusive Update cost of top-level windows (see ui_toplevel.txt).
		struct SUiTopUpdScope
		{
			CWindow* pWin; PyObject* poHandler; unsigned long long t0;
			~SUiTopUpdScope()
			{
				if (!pWin)
					return;
				SUiTopEntry& e = s_uiTop[UiTopName(pWin, poHandler)];
				e.updateMs += (double)(UiHotNow() - t0) / UiHotFreqMs();
				++e.updates;
			}
		} _uiTopUpd{ (m_pParent && m_pParent->m_pParent && !m_pParent->m_pParent->m_pParent) ? this : nullptr,
			m_poHandler, UiHotNow() };
#endif

#ifdef ENABLE_HANG_WATCHDOG
		static int s_hangUiDepth = 0;
		++s_hangUiDepth;
		HANG_NOTE_WINDOW("Update", GetName(), s_hangUiDepth);
#endif
		__RemoveReserveChildren();

		OnUpdate();

#ifdef ENABLE_WINDOW_ANIMATION
		bool bAnimHot = false;
		if (m_sizeAnimation && m_bUseWindowAnimation)
		{
			bAnimHot = true;
			const float fElapsedSec = CTimer::instance().GetElapsedSecond();
			const long lStepMs = static_cast<long>(fElapsedSec * 1000.0f + 0.5f);
			if (lStepMs > 0)
				m_sizeAnimation.value().step(lStepMs);
		}
#endif

		m_isUpdatingChildren = TRUE;
		TWindowContainer::iterator it;
#if defined(ENABLE_UI_SUBTREE_IDLE) && ENABLE_UI_SUBTREE_IDLE
		bool bAnyChildHot = false;
#endif
		for(it = m_pChildList.begin(); it != m_pChildList.end();)
		{
			TWindowContainer::iterator it_next = it;
			++it_next;
			CWindow* pChild = *it;
			// Hidden branches: skip entire subtree (was still calling Update→early-out).
			if (pChild && pChild->IsShow())
			{
#if defined(ENABLE_UI_SUBTREE_IDLE) && ENABLE_UI_SUBTREE_IDLE
				if (pChild->m_cSubtreeIdle == 1)
				{
					it = it_next;
					continue; // static ImageBox boards — no Update walk
				}
#endif
#ifdef ENABLE_DEBUG_OVERLAY
				if (UiPerfDiag::IsEnabled())
					UiPerfDiag::NoteUpdateVisit(false);
#endif
				pChild->Update();
#if defined(ENABLE_UI_SUBTREE_IDLE) && ENABLE_UI_SUBTREE_IDLE
				if (pChild->m_cSubtreeIdle != 1)
					bAnyChildHot = true;
#endif
			}
#ifdef ENABLE_DEBUG_OVERLAY
			else if (UiPerfDiag::IsEnabled())
				UiPerfDiag::NoteUpdateVisit(true);
#endif
			it = it_next;
		}
		m_isUpdatingChildren = FALSE;

#if defined(ENABLE_UI_SUBTREE_IDLE) && ENABLE_UI_SUBTREE_IDLE
		bool bLocalHot = IsCpuUpdateHot();
#if defined(ENABLE_UI_ONUPDATE_CACHE) && ENABLE_UI_ONUPDATE_CACHE
		// >0 = Python OnUpdate exists. 0 after OnUpdate means a C++ subclass
		// handled Update without probing (ImageBox) → treat as idle-capable.
		if (m_cOnUpdateState > 0)
			bLocalHot = true;
#endif
#ifdef ENABLE_WINDOW_ANIMATION
		if (bAnimHot)
			bLocalHot = true;
#endif
		if (!bLocalHot && !bAnyChildHot && m_pDeferredSetTopList.empty())
			m_cSubtreeIdle = 1;
		else
			m_cSubtreeIdle = -1;
#endif

		// Apply SetTop deferred — mutating child order during Update causes infinite loops
		// when 2+ float windows call SetTop() from OnUpdate (e.g. WarpLoadingCover + tooltip).
		if (!m_pDeferredSetTopList.empty())
		{
			TWindowContainer deferred;
			deferred.swap(m_pDeferredSetTopList);
			for (TWindowContainer::iterator dit = deferred.begin(); dit != deferred.end(); ++dit)
			{
				CWindow* pWin = *dit;
				// Window may have been destroyed mid-Update after channel warps.
				if (!pWin || !IsChild(pWin))
					continue;
				SetTop(pWin);
			}
		}
#ifdef ENABLE_HANG_WATCHDOG
		--s_hangUiDepth;
#endif
	}

#ifdef INSIDE_RENDER
	bool CWindow::IsShow()
	{
		return m_bShow;
	}
#endif

	void CWindow::Render()
	{
		if (!IsShow())
			return;
#ifdef AMERIA_PROBES_ON
		// v86: inclusive Render cost of top-level windows (see ui_toplevel.txt).
		struct SUiTopRndScope
		{
			CWindow* pWin; PyObject* poHandler; unsigned long long t0;
			~SUiTopRndScope()
			{
				if (!pWin)
					return;
				SUiTopEntry& e = s_uiTop[UiTopName(pWin, poHandler)];
				e.renderMs += (double)(UiHotNow() - t0) / UiHotFreqMs();
				++e.renders;
			}
		} _uiTopRnd{ (m_pParent && m_pParent->m_pParent && !m_pParent->m_pParent->m_pParent) ? this : nullptr,
			m_poHandler, UiHotNow() };
#endif

		const bool bGameWorldWindow = (m_strName == "game");

		Matrix currentMat;
#ifdef ENABLE_WINDOW_ANIMATION
		const bool bAnim = !bGameWorldWindow && CPythonSystem::Instance().GetAnimation() > 0 && m_bUseWindowAnimation;
		if (bAnim)
		{
#if defined(ENABLE_UI_IMAGE_DEFER_BATCH) && ENABLE_UI_IMAGE_DEFER_BATCH
			CGraphicImageInstance::FlushDeferredUIBatch();
#endif
			STATEMANAGER.GetMatrix(MATRIX_WORLD, &currentMat);
			STATEMANAGER.SetMatrix(MATRIX_WORLD, &m_matScaling);
		}
#endif
#ifdef AMERIA_PROBES_ON
		if (bGameWorldWindow)
		{
			UiHotFlushIfDue();
			++s_uiHotFrames;
		}
		const unsigned long long ullUiHot0 = UiHotNow();
#endif
		OnRender();
#ifdef AMERIA_PROBES_ON
		{
			const double dUiHotMs = (double)(UiHotNow() - ullUiHot0) / UiHotFreqMs();
			if (dUiHotMs > 0.25)
			{
				// Lazy name: Python class + window name (only for costly calls).
				char szHot[160];
				const char* szCls = "native";
				std::string strCls;
				if (m_poHandler)
				{
					PyObject* poCls = PyObject_GetAttrString(m_poHandler, "__class__");
					if (poCls)
					{
						PyObject* poName = PyObject_GetAttrString(poCls, "__name__");
						if (poName && PyString_Check(poName))
						{
							strCls = PyString_AsString(poName);
							szCls = strCls.c_str();
						}
						Py_XDECREF(poName);
						Py_DECREF(poCls);
					}
					if (PyErr_Occurred())
						PyErr_Clear();
				}
				_snprintf_s(szHot, sizeof(szHot), _TRUNCATE, "%s [%s]", szCls, UiPerfLeafName(this));
				UiHotAdd(szHot, dUiHotMs);
			}
		}
#endif

		if (g_bOutlineBoxEnable)
		{
			CPythonGraphic::Instance().SetDiffuseColor(1.0f, 1.0f, 1.0f);
			CPythonGraphic::Instance().RenderBox2d(m_rect.left, m_rect.top, m_rect.right, m_rect.bottom);
		}

#ifdef INSIDE_RENDER
		for (TWindowContainer::iterator it = m_pChildList.begin(); it != m_pChildList.end(); ++it)
		{
			if (*it && (*it)->IsShow())
			{
#ifdef ENABLE_DEBUG_OVERLAY
				if (UiPerfDiag::IsEnabled())
					UiPerfDiag::NoteRenderVisit(false);
#endif
				(*it)->Render();
			}
#ifdef ENABLE_DEBUG_OVERLAY
			else if (UiPerfDiag::IsEnabled())
				UiPerfDiag::NoteRenderVisit(true);
#endif
		}
		OnAfterRender();
#else
		for (TWindowContainer::iterator it = m_pChildList.begin(); it != m_pChildList.end(); ++it)
		{
			if (*it && (*it)->IsShow())
			{
#ifdef ENABLE_DEBUG_OVERLAY
				if (UiPerfDiag::IsEnabled())
					UiPerfDiag::NoteRenderVisit(false);
#endif
				(*it)->Render();
			}
#ifdef ENABLE_DEBUG_OVERLAY
			else if (UiPerfDiag::IsEnabled())
				UiPerfDiag::NoteRenderVisit(true);
#endif
		}
#endif

#ifdef ENABLE_WINDOW_ANIMATION
		if (bAnim)
		{
#if defined(ENABLE_UI_IMAGE_DEFER_BATCH) && ENABLE_UI_IMAGE_DEFER_BATCH
			CGraphicImageInstance::FlushDeferredUIBatch();
#endif
			STATEMANAGER.SetMatrix(MATRIX_WORLD, &currentMat);
		}
#endif
		if (bGameWorldWindow)
		{
			CPythonGraphic::Instance().SetInterfaceRenderState();
		}
#ifdef ENABLE_WINDOW_ANIMATION
		else if (bAnim)
		{
#if defined(ENABLE_UI_IMAGE_DEFER_BATCH) && ENABLE_UI_IMAGE_DEFER_BATCH
			CGraphicImageInstance::FlushDeferredUIBatch();
#endif
			STATEMANAGER.SetMatrix(MATRIX_WORLD, &CGraphicBase::GetIdentityMatrix());
			if (SHADERMANAGER.IsInitialized())
				SHADERMANAGER.SetMatrix(MATRIX_WORLD, &CGraphicBase::GetIdentityMatrix());
		}
#endif
	}

	void CWindow::OnUpdate()
	{
		if (!m_poHandler)
			return;

		if (!IsShow())
			return;

		static PyObject* poFuncName_OnUpdate = PyString_InternFromString("OnUpdate");

#if defined(ENABLE_UI_ONUPDATE_CACHE) && ENABLE_UI_ONUPDATE_CACHE
		// Most leaf widgets have no OnUpdate — skip GetAttr+Call every frame.
		if (m_cOnUpdateState == 0)
		{
			PyObject* poFunc = PyObject_GetAttr(m_poHandler, poFuncName_OnUpdate);
			if (!poFunc)
			{
				PyErr_Clear();
				m_cOnUpdateState = -1;
			}
			else
			{
				m_cOnUpdateState = PyCallable_Check(poFunc) ? 1 : -1;
				Py_DECREF(poFunc);
			}
		}
		if (m_cOnUpdateState < 0)
		{
#ifdef ENABLE_DEBUG_OVERLAY
			if (UiPerfDiag::IsEnabled())
				UiPerfDiag::NoteUpdatePython(false);
#endif
			return;
		}
#endif

		HANG_NOTE_WINDOW("OnUpdate", GetName(), 0);
		//PyCallClassMemberFunc(m_poHandler, "OnUpdate", BuildEmptyTuple());
#ifdef ENABLE_DEBUG_OVERLAY
		if (UiPerfDiag::IsEnabled())
			UiPerfDiag::NoteUpdatePython(true);
#endif
		PYWIN_PERF_CALL(false, PyCallClassMemberFunc_ByPyString(m_poHandler, poFuncName_OnUpdate, BuildEmptyTuple()));

	}

	void CWindow::OnRender()
	{
		if (!m_poHandler)
			return;

		if (!IsShow())
			return;

		static PyObject* poFuncName_OnRender = PyString_InternFromString("OnRender");

#if defined(ENABLE_UI_ONUPDATE_CACHE) && ENABLE_UI_ONUPDATE_CACHE
		// Most windows have no OnRender (after ui.Window stub removed) — skip GetAttr+Call.
		if (m_cOnRenderState == 0)
		{
			PyObject* poFunc = PyObject_GetAttr(m_poHandler, poFuncName_OnRender);
			if (!poFunc)
			{
				PyErr_Clear();
				m_cOnRenderState = -1;
			}
			else
			{
				m_cOnRenderState = PyCallable_Check(poFunc) ? 1 : -1;
				Py_DECREF(poFunc);
			}
		}
		if (m_cOnRenderState < 0)
		{
#ifdef ENABLE_DEBUG_OVERLAY
			if (UiPerfDiag::IsEnabled())
				UiPerfDiag::NoteRenderPython(false);
#endif
			return;
		}
#endif

#ifdef ENABLE_DEBUG_OVERLAY
		if (UiPerfDiag::IsEnabled())
			UiPerfDiag::NoteRenderPython(true);
#endif
		PYWIN_PERF_CALL(true, PyCallClassMemberFunc_ByPyString(m_poHandler, poFuncName_OnRender, BuildEmptyTuple()));
	}

#ifdef INSIDE_RENDER
	void CWindow::OnAfterRender()
	{
		if (!m_poHandler)
			return;
		if (!IsShow())
			return;

#if defined(ENABLE_UI_ONUPDATE_CACHE) && ENABLE_UI_ONUPDATE_CACHE
		static PyObject* poFuncName_OnAfterRender = PyString_InternFromString("OnAfterRender");
		if (m_cOnAfterRenderState == 0)
		{
			PyObject* poFunc = PyObject_GetAttr(m_poHandler, poFuncName_OnAfterRender);
			if (!poFunc)
			{
				PyErr_Clear();
				m_cOnAfterRenderState = -1;
			}
			else
			{
				m_cOnAfterRenderState = PyCallable_Check(poFunc) ? 1 : -1;
				Py_DECREF(poFunc);
			}
		}
		if (m_cOnAfterRenderState < 0)
			return;
		PyCallClassMemberFunc_ByPyString(m_poHandler, poFuncName_OnAfterRender, BuildEmptyTuple());
#else
		PyCallClassMemberFunc(m_poHandler, "OnAfterRender", BuildEmptyTuple());
#endif
	}
#endif

	void CWindow::SetName(const char * c_szName)
	{
		m_strName = c_szName;
	}

#ifdef ENABLE_UI_DEBUGGER
	void CWindow::SetSourceInfo(const char* szFile, int nLine)
	{
		m_strSourceFile = szFile ? szFile : "";
		m_nSourceLine = nLine;
	}
#endif

	void CWindow::SetSize(long width, long height)
	{
		m_lWidth = width;
		m_lHeight = height;

		m_rect.right = m_rect.left + m_lWidth;
		m_rect.bottom = m_rect.top + m_lHeight;

#ifdef INSIDE_RENDER
		if (m_isInsideRender)
			UpdateRenderBoxRecursive();
#endif
	}

	void CWindow::SetHorizontalAlign(DWORD dwAlign)
	{
		m_HorizontalAlign = (EHorizontalAlign)dwAlign;
		UpdateRect();
#ifdef INSIDE_RENDER
		if (m_isInsideRender)
			UpdateRenderBoxRecursive();
#endif
	}

	void CWindow::SetVerticalAlign(DWORD dwAlign)
	{
		m_VerticalAlign = (EVerticalAlign)dwAlign;
		UpdateRect();
	}

	void CWindow::SetPosition(long x, long y)
	{
		m_x = x;
		m_y = y;

		UpdateRect();
#ifdef INSIDE_RENDER
		if (m_isInsideRender)
			UpdateRenderBoxRecursive();
#endif
	}

#ifdef INSIDE_RENDER
	void CWindow::UpdateRenderBoxRecursive()
	{
		UpdateRenderBox();
		for (auto it = m_pChildList.begin(); it != m_pChildList.end(); ++it)
			(*it)->UpdateRenderBoxRecursive();
	}
#endif

	void CWindow::GetPosition(long * plx, long * ply)
	{
		*plx = m_x;
		*ply = m_y;
	}

	long CWindow::UpdateRect()
	{
		m_rect.top		= m_y;
		if (m_pParent)
		{
			switch (m_VerticalAlign)
			{
				case VERTICAL_ALIGN_BOTTOM:
					m_rect.top = m_pParent->GetHeight() - m_rect.top;
					break;
				case VERTICAL_ALIGN_CENTER:
					m_rect.top = (m_pParent->GetHeight() - GetHeight()) / 2 + m_rect.top;
					break;
			}
			m_rect.top += m_pParent->m_rect.top;
		}
		m_rect.bottom	= m_rect.top + m_lHeight;

#if defined( _USE_CPP_RTL_FLIP )
		if( m_pParent == NULL ) {
			m_rect.left		= m_x;
			m_rect.right	= m_rect.left + m_lWidth;
		} else {
			if( m_pParent->IsFlag(UI::CWindow::FLAG_RTL) == true ) {
				m_rect.left = m_pParent->GetWidth() - m_lWidth - m_x;
				switch (m_HorizontalAlign)
				{
					case HORIZONTAL_ALIGN_RIGHT:
						m_rect.left = - m_x;
						break;
					case HORIZONTAL_ALIGN_CENTER:
						m_rect.left = m_pParent->GetWidth() / 2 - GetWidth() - m_x;
						break;
				}
				m_rect.left += m_pParent->m_rect.left;
				m_rect.right = m_rect.left + m_lWidth;
			} else {
				m_rect.left		= m_x;
				switch (m_HorizontalAlign)
				{
					case HORIZONTAL_ALIGN_RIGHT:
						m_rect.left = m_pParent->GetWidth() - m_rect.left;
						break;
					case HORIZONTAL_ALIGN_CENTER:
						m_rect.left = (m_pParent->GetWidth() - GetWidth()) / 2 + m_rect.left;
						break;
				}
				m_rect.left += m_pParent->m_rect.left;
				m_rect.right = m_rect.left + m_lWidth;
			}
		}
#else
		m_rect.left		= m_x;
		if (m_pParent)
		{
			switch (m_HorizontalAlign)
			{
				case HORIZONTAL_ALIGN_RIGHT:
					m_rect.left = ::abs(m_pParent->GetWidth()) - m_rect.left;
					break;
				case HORIZONTAL_ALIGN_CENTER:
					m_rect.left = m_pParent->GetWidth() / 2 - GetWidth() / 2 + m_rect.left;
					break;
			}
			m_rect.left += 0L < m_pParent->GetWidth() ? m_pParent->m_rect.left : m_pParent->m_rect.right + ::abs(m_pParent->GetWidth());
		}
		m_rect.right = m_rect.left + m_lWidth;
#endif
		std::for_each(m_pChildList.begin(), m_pChildList.end(), std::mem_fn(&CWindow::UpdateRect));

		OnChangePosition();

		return 1;
	}

	void CWindow::GetLocalPosition(long & rlx, long & rly)
	{
		rlx = rlx - m_rect.left;
		rly = rly - m_rect.top;
	}

	void CWindow::GetMouseLocalPosition(long & rlx, long & rly)
	{
		CWindowManager::Instance().GetMousePosition(rlx, rly);
		rlx = rlx - m_rect.left;
		rly = rly - m_rect.top;
	}

	void CWindow::AddChild(CWindow * pWin)
	{
		m_pChildList.push_back(pWin);
		pWin->m_pParent = this;
#if defined(ENABLE_UI_SUBTREE_IDLE) && ENABLE_UI_SUBTREE_IDLE
		InvalidateSubtreeIdle();
#endif

#ifdef INSIDE_RENDER
#ifdef USE_CLIP_MASK
		if (m_isInsideRender)
			pWin->SetClippingMaskWindow(this);
		else if (m_pMaskWindow)
			pWin->SetClippingMaskWindow(m_pMaskWindow);
#endif
#else
#ifdef USE_CLIP_MASK
		if (m_pMaskWindow)
			pWin->SetClippingMaskWindow(m_pMaskWindow);
#endif
#endif
	}

#ifdef INSIDE_RENDER
	void CWindow::SetInsideRender(BOOL flag)
	{
		if (m_isInsideRender == flag)
			return;

		m_isInsideRender = flag;
		memset(&m_renderBox, 0, sizeof(m_renderBox));
		OnUpdateRenderBox();

#ifdef USE_CLIP_MASK
		if (flag)
		{
			for (auto it = m_pChildList.begin(); it != m_pChildList.end(); ++it)
			{
				CWindow* pChild = *it;
				if (pChild)
					pChild->SetClippingMaskWindow(this);
			}
		}
#endif
	}
	void CWindow::GetRenderBox(RECT* box)
	{
		memcpy(box, &m_renderBox, sizeof(RECT));
	}
	void CWindow::UpdateTextLineRenderBox()
	{
		int width, height;
		((CTextLine*)this)->GetTextSize(&width, &height);

		int pWidth = m_pParent->GetWidth();
		int pHeight = m_pParent->GetHeight();

		if (m_x - m_pParent->m_renderBox.left < 0)
			m_renderBox.left = -m_x + m_pParent->m_renderBox.left;
		else
			m_renderBox.left = 0;

		if (m_y - m_pParent->m_renderBox.top < 0)
			m_renderBox.top = -m_y + m_pParent->m_renderBox.top;
		else
			m_renderBox.top = 0;

		if (m_x + width > pWidth - m_pParent->m_renderBox.right)
			m_renderBox.right = m_x + width - pWidth + m_pParent->m_renderBox.right;
		else
			m_renderBox.right = 0;

		if (m_y + height > pHeight - m_pParent->m_renderBox.bottom)
			m_renderBox.bottom = m_y + height - pHeight + m_pParent->m_renderBox.bottom;
		else
			m_renderBox.bottom = 0;
	}
	void CWindow::UpdateRenderBox()
	{
#ifdef __DUNGEON_INFO__
		if (std::string(GetName()) == "not_render_tooltip")
			return;
#endif

		if (!m_isInsideRender || !m_pParent)
			memset(&m_renderBox, 0, sizeof(m_renderBox));
		else
		{
			const int width = m_lWidth;
			const int height = m_lHeight;
			const int pWidth = m_pParent->GetWidth();
			const int pHeight = m_pParent->GetHeight();

			if (m_x - m_pParent->m_renderBox.left < 0)
				m_renderBox.left = -m_x + m_pParent->m_renderBox.left;
			else
				m_renderBox.left = 0;

			if (m_y - m_pParent->m_renderBox.top < 0)
				m_renderBox.top = -m_y + m_pParent->m_renderBox.top;
			else
				m_renderBox.top = 0;

			if (m_x + width > pWidth - m_pParent->m_renderBox.right)
				m_renderBox.right = m_x + width - pWidth + m_pParent->m_renderBox.right;
			else
				m_renderBox.right = 0;

			if (m_y + height > pHeight - m_pParent->m_renderBox.bottom)
				m_renderBox.bottom = m_y + height - pHeight + m_pParent->m_renderBox.bottom;
			else
				m_renderBox.bottom = 0;
		}
		OnUpdateRenderBox();
	}
#endif

	CWindow * CWindow::GetRoot()
	{
		if (m_pParent)
			if (m_pParent->IsWindow())
				return m_pParent->GetRoot();

		return this;
	}

	CWindow * CWindow::GetParent()
	{
		return m_pParent;
	}

#ifdef INSIDE_RENDER
	bool CWindow::IsChild(CWindow* pWin, bool bCheckRecursive)
#else
	bool CWindow::IsChild(CWindow * pWin)
#endif
	{
		std::list<CWindow *>::iterator itor = m_pChildList.begin();

		while (itor != m_pChildList.end())
		{
			if (*itor == pWin)
				return true;

#ifdef INSIDE_RENDER
			if (bCheckRecursive)
				if ((*itor)->IsChild(pWin, true))
					return true;
#endif

			++itor;
		}

		return false;
	}

	void CWindow::DeleteChild(CWindow * pWin)
	{
		if (pWin)
			m_pDeferredSetTopList.remove(pWin);

		if (m_isUpdatingChildren)
		{
			m_pReserveChildList.push_back(pWin);
		}
		else
		{
			m_pChildList.remove(pWin);
		}
#if defined(ENABLE_UI_SUBTREE_IDLE) && ENABLE_UI_SUBTREE_IDLE
		InvalidateSubtreeIdle();
#endif
	}

	void CWindow::SetTop(CWindow * pWin)
	{
		if (!pWin)
			return;
		if (!pWin->IsFlag(CWindow::FLAG_FLOAT))
			return;

		// Never reorder the child list while Update() is iterating it.
		if (m_isUpdatingChildren)
		{
			m_pDeferredSetTopList.remove(pWin);
			m_pDeferredSetTopList.push_back(pWin);
			return;
		}

		TWindowContainer::iterator itor = std::find(m_pChildList.begin(), m_pChildList.end(), pWin);
		if (m_pChildList.end() != itor)
		{
			m_pChildList.push_back(*itor);
			m_pChildList.erase(itor);

			pWin->OnTop();
		}
		else
		{
			TraceError(" CWindow::SetTop - Failed to find child window\n");
		}
	}

	void CWindow::OnMouseDrag(long lx, long ly)
	{
		PyCallClassMemberFunc(m_poHandler, "OnMouseDrag", Py_BuildValue("(ii)", lx, ly));
	}

	void CWindow::OnMoveWindow(long lx, long ly)
	{
		PyCallClassMemberFunc(m_poHandler, "OnMoveWindow", Py_BuildValue("(ii)", lx, ly));
	}

	void CWindow::OnSetFocus()
	{
		//PyCallClassMemberFunc(m_poHandler, "OnSetFocus", BuildEmptyTuple());
		PyCallClassMemberFunc(m_poHandler, "OnSetFocus", BuildEmptyTuple());
	}

	void CWindow::OnKillFocus()
	{
		PyCallClassMemberFunc(m_poHandler, "OnKillFocus", BuildEmptyTuple());
	}

	void CWindow::OnMouseOverIn()
	{
		PyCallClassMemberFunc(m_poHandler, "OnMouseOverIn", BuildEmptyTuple());
	}

	void CWindow::OnMouseOverOut()
	{
		PyCallClassMemberFunc(m_poHandler, "OnMouseOverOut", BuildEmptyTuple());
	}

	void CWindow::OnMouseOver()
	{
	}

	void CWindow::OnDrop()
	{
		PyCallClassMemberFunc(m_poHandler, "OnDrop", BuildEmptyTuple());
	}

	void CWindow::OnTop()
	{
		if (!m_poHandler)
			return;
		PyCallClassMemberFunc(m_poHandler, "OnTop", BuildEmptyTuple());
	}

	void CWindow::OnIMEUpdate()
	{
		PyCallClassMemberFunc(m_poHandler, "OnIMEUpdate", BuildEmptyTuple());
	}

#ifdef USE_CLIP_MASK
    void CWindow::SetClippingMaskRect(const RECT& rMask)
    {
        m_bEnableMask = true;
        m_rMaskRect = rMask;

        TWindowContainer::const_reverse_iterator itor;
        for (itor = m_pChildList.rbegin(); itor != m_pChildList.rend(); ++itor)
        {
            CWindow* pWindow = *itor;
            if (pWindow)
            {
                pWindow->SetClippingMaskRect(rMask);
            }
        }
    }

    void CWindow::SetClippingMaskRectLocal(const RECT& rMask)
    {
        m_bEnableMask = true;
        m_rMaskRect = rMask;
    }

    void CWindow::SetClippingMaskWindow(CWindow* pMaskWindow)
    {
        if (!pMaskWindow)
        {
            return;
        }

        m_bEnableMask = true;
        m_pMaskWindow = pMaskWindow;

        TWindowContainer::const_reverse_iterator itor;
        for (itor = m_pChildList.rbegin(); itor != m_pChildList.rend(); ++itor)
        {
            CWindow* pWindow = *itor;
            if (pWindow)
            {
                pWindow->SetClippingMaskWindow(pMaskWindow);
            }
        }
    }
#endif

	BOOL CWindow::RunIMETabEvent()
	{
		if (!IsRendering())
			return FALSE;

		if (OnIMETabEvent())
			return TRUE;

		TWindowContainer::reverse_iterator itor;
		for (itor = m_pChildList.rbegin(); itor != m_pChildList.rend(); ++itor)
		{
			CWindow * pWindow = *itor;

			if (pWindow->RunIMETabEvent())
				return TRUE;
		}

		return FALSE;
	}

	BOOL CWindow::RunIMEReturnEvent()
	{
		if (!IsRendering())
			return FALSE;

		if (OnIMEReturnEvent())
			return TRUE;

		TWindowContainer::reverse_iterator itor;
		for (itor = m_pChildList.rbegin(); itor != m_pChildList.rend(); ++itor)
		{
			CWindow * pWindow = *itor;

			if (pWindow->RunIMEReturnEvent())
				return TRUE;
		}

		return FALSE;
	}

	BOOL CWindow::RunIMEKeyDownEvent(int ikey)
	{
		if (!IsRendering())
			return FALSE;

		if (OnIMEKeyDownEvent(ikey))
			return TRUE;

		TWindowContainer::reverse_iterator itor;
		for (itor = m_pChildList.rbegin(); itor != m_pChildList.rend(); ++itor)
		{
			CWindow * pWindow = *itor;

			if (pWindow->RunIMEKeyDownEvent(ikey))
				return TRUE;
		}

		return FALSE;
	}

	CWindow * CWindow::RunKeyDownEvent(int ikey)
	{
		if (OnKeyDown(ikey))
			return this;

		TWindowContainer::reverse_iterator itor;
		for (itor = m_pChildList.rbegin(); itor != m_pChildList.rend(); ++itor)
		{
			CWindow * pWindow = *itor;

			if (pWindow->IsShow())
			{
				CWindow * pProcessedWindow = pWindow->RunKeyDownEvent(ikey);
				if (NULL != pProcessedWindow)
				{
					return pProcessedWindow;
				}
			}
		}

		return NULL;
	}

	BOOL CWindow::RunKeyUpEvent(int ikey)
	{
		if (OnKeyUp(ikey))
			return TRUE;

		TWindowContainer::reverse_iterator itor;
		for (itor = m_pChildList.rbegin(); itor != m_pChildList.rend(); ++itor)
		{
			CWindow * pWindow = *itor;

			if (pWindow->IsShow())
			if (pWindow->RunKeyUpEvent(ikey))
				return TRUE;
		}

		return FALSE;
	}

	BOOL CWindow::RunPressEscapeKeyEvent()
	{
		TWindowContainer::reverse_iterator itor;
		for (itor = m_pChildList.rbegin(); itor != m_pChildList.rend(); ++itor)
		{
			CWindow * pWindow = *itor;

			if (pWindow->IsShow())
			if (pWindow->RunPressEscapeKeyEvent())
				return TRUE;
		}

		if (OnPressEscapeKey())
			return TRUE;

		return FALSE;
	}

	BOOL CWindow::RunPressExitKeyEvent()
	{
		TWindowContainer::reverse_iterator itor;
		for (itor = m_pChildList.rbegin(); itor != m_pChildList.rend(); ++itor)
		{
			CWindow * pWindow = *itor;

			if (pWindow->RunPressExitKeyEvent())
				return TRUE;

			if (pWindow->IsShow())
			if (pWindow->OnPressExitKey())
				return TRUE;
		}

		return FALSE;
	}

	BOOL CWindow::OnMouseLeftButtonDown()
	{
		long lValue;
		if (PyCallClassMemberFunc(m_poHandler, "OnMouseLeftButtonDown", BuildEmptyTuple(), &lValue))
		if (0 != lValue)
			return TRUE;

		return FALSE;
	}

	BOOL CWindow::OnMouseLeftButtonUp()
	{
		PyCallClassMemberFunc(m_poHandler, "OnMouseLeftButtonUp", BuildEmptyTuple());
		return TRUE; // NOTE : ButtonUp�� ���ܷ� ������ TRUE
	}

	BOOL CWindow::OnMouseLeftButtonDoubleClick()
	{
		long lValue;
		if (PyCallClassMemberFunc(m_poHandler, "OnMouseLeftButtonDoubleClick", BuildEmptyTuple(), &lValue))
		if (0 != lValue)
			return TRUE;

		return FALSE;
	}

	BOOL CWindow::OnMouseRightButtonDown()
	{
		long lValue;
		if (PyCallClassMemberFunc(m_poHandler, "OnMouseRightButtonDown", BuildEmptyTuple(), &lValue))
		if (0 != lValue)
			return TRUE;

		return FALSE;
	}

	BOOL CWindow::OnMouseRightButtonUp()
	{
		long lValue;
		if (PyCallClassMemberFunc(m_poHandler, "OnMouseRightButtonUp", BuildEmptyTuple(), &lValue))
		if (0 != lValue)
			return TRUE;

		return FALSE;
	}

	BOOL CWindow::OnMouseRightButtonDoubleClick()
	{
		long lValue;
		if (PyCallClassMemberFunc(m_poHandler, "OnMouseRightButtonDoubleClick", BuildEmptyTuple(), &lValue))
		if (0 != lValue)
			return TRUE;

		return FALSE;
	}

	BOOL CWindow::OnMouseMiddleButtonDown()
	{
		long lValue;
		if (PyCallClassMemberFunc(m_poHandler, "OnMouseMiddleButtonDown", BuildEmptyTuple(), &lValue))
		if (0 != lValue)
			return TRUE;

		return FALSE;
	}

	BOOL CWindow::OnMouseMiddleButtonUp()
	{
		long lValue;
		if (PyCallClassMemberFunc(m_poHandler, "OnMouseMiddleButtonUp", BuildEmptyTuple(), &lValue))
		if (0 != lValue)
			return TRUE;

		return FALSE;
	}

	BOOL CWindow::RunMouseWheelEvent(long nLen)
	{
	    bool bValue = false;
	    if (PyCallClassMemberFunc(m_poHandler, "OnRunMouseWheel", Py_BuildValue("(l)", nLen), &bValue))
	        return bValue;
	    return bValue;
	}

	BOOL CWindow::OnIMETabEvent()
	{
		long lValue;
		if (PyCallClassMemberFunc(m_poHandler, "OnIMETab", BuildEmptyTuple(), &lValue))
		if (0 != lValue)
			return TRUE;

		return FALSE;
	}

#ifdef ENABLE_MOUSEWHEEL_EVENT
	BOOL CWindow::OnMouseWheel(int nLen)
	{
		long lValue;
		if (PyCallClassMemberFunc(m_poHandler, "OnMouseWheel", Py_BuildValue("(i)", nLen), &lValue))
		{
			if (0 != lValue)
			{
				return TRUE;
			}
		}
		return FALSE;
	}
	BOOL CWindow::OnMouseWheelScroll(short wDelta)
	{
#ifdef _DEBUG
		Tracenf("Mouse Wheel Scroll : wDelta %d ", wDelta);
#endif
		if (m_bIsScrollable) {
			PyCallClassMemberFunc(m_poHandler, "OnMouseWheelScroll", Py_BuildValue("(s)", wDelta > 0 ? "UP" : "DOWN"));
			return true;
		}

		return GetParent() && GetParent()->OnMouseWheelScroll(wDelta);
	}


	void CWindow::SetScrollable()
	{
		m_bIsScrollable = true;
	}
#endif

	BOOL CWindow::OnIMEReturnEvent()
	{
		long lValue;
		if (PyCallClassMemberFunc(m_poHandler, "OnIMEReturn", BuildEmptyTuple(), &lValue))
		if (0 != lValue)
			return TRUE;

		return FALSE;
	}

	BOOL CWindow::OnIMEKeyDownEvent(int ikey)
	{
		long lValue;
		if (PyCallClassMemberFunc(m_poHandler, "OnIMEKeyDown", Py_BuildValue("(i)", ikey), &lValue))
		if (0 != lValue)
			return TRUE;

		return FALSE;
	}

	BOOL CWindow::OnIMEChangeCodePage()
	{
		long lValue;
		if (PyCallClassMemberFunc(m_poHandler, "OnIMEChangeCodePage", BuildEmptyTuple(), &lValue))
		if (0 != lValue)
			return TRUE;

		return FALSE;
	}

	BOOL CWindow::OnIMEOpenCandidateListEvent()
	{
		long lValue;
		if (PyCallClassMemberFunc(m_poHandler, "OnIMEOpenCandidateList", BuildEmptyTuple(), &lValue))
		if (0 != lValue)
			return TRUE;

		return FALSE;
	}

	BOOL CWindow::OnIMECloseCandidateListEvent()
	{
		long lValue;
		if (PyCallClassMemberFunc(m_poHandler, "OnIMECloseCandidateList", BuildEmptyTuple(), &lValue))
		if (0 != lValue)
			return TRUE;

		return FALSE;
	}

	BOOL CWindow::OnIMEOpenReadingWndEvent()
	{
		long lValue;
		if (PyCallClassMemberFunc(m_poHandler, "OnIMEOpenReadingWnd", BuildEmptyTuple(), &lValue))
		if (0 != lValue)
			return TRUE;

		return FALSE;
	}

	BOOL CWindow::OnIMECloseReadingWndEvent()
	{
		long lValue;
		if (PyCallClassMemberFunc(m_poHandler, "OnIMECloseReadingWnd", BuildEmptyTuple(), &lValue))
		if (0 != lValue)
			return TRUE;

		return FALSE;
	}

	BOOL CWindow::OnKeyDown(int ikey)
	{
		long lValue;
		if (PyCallClassMemberFunc(m_poHandler, "OnKeyDown", Py_BuildValue("(i)", ikey), &lValue))
		if (0 != lValue)
			return TRUE;

		return FALSE;
	}

	BOOL CWindow::OnKeyUp(int ikey)
	{
		long lValue;
		if (PyCallClassMemberFunc(m_poHandler, "OnKeyUp", Py_BuildValue("(i)", ikey), &lValue))
		if (0 != lValue)
			return TRUE;

		return FALSE;
	}

	BOOL CWindow::OnPressEscapeKey()
	{
		long lValue;
		if (PyCallClassMemberFunc(m_poHandler, "OnPressEscapeKey", BuildEmptyTuple(), &lValue))
		if (0 != lValue)
			return TRUE;

		return FALSE;
	}

	BOOL CWindow::OnPressExitKey()
	{
		long lValue;
		if (PyCallClassMemberFunc(m_poHandler, "OnPressExitKey", BuildEmptyTuple(), &lValue))
		if (0 != lValue)
			return TRUE;

		return FALSE;
	}

	/////

	bool CWindow::IsIn(long x, long y)
	{
		if (x >= m_rect.left && x <= m_rect.right)
			if (y >= m_rect.top && y <= m_rect.bottom)
				return true;

		return false;
	}

#ifdef ENABLE_UI_DEBUGGER
	bool CWindow::DebugIsIn(long x, long y)
	{
		// Default implementation just uses IsIn
		return IsIn(x, y);
	}
#endif

	bool CWindow::IsIn()
	{
		long lx, ly;
		UI::CWindowManager::Instance().GetMousePosition(lx, ly);

		return IsIn(lx, ly);
	}

	CWindow * CWindow::PickWindow(long x, long y)
	{
		std::list<CWindow *>::reverse_iterator ritor = m_pChildList.rbegin();
		for (; ritor != m_pChildList.rend(); ++ritor)
		{
			CWindow * pWin = *ritor;
			if (pWin->IsShow())
			{
				if (!pWin->IsFlag(CWindow::FLAG_IGNORE_SIZE))
				{
					if (!pWin->IsIn(x, y)) {
						if (0L <= pWin->GetWidth()) {
							continue;
						}
					}
				}

				CWindow * pResult = pWin->PickWindow(x, y);
				if (pResult)
					return pResult;
			}
		}

		if (IsFlag(CWindow::FLAG_NOT_PICK))
			return NULL;

		return (this);
	}

#ifdef ENABLE_UI_DEBUGGER
	void CWindow::DebugCollectWindowsAt(long x, long y, std::vector<CWindow*>& out)
	{
		std::list<CWindow *>::reverse_iterator ritor = m_pChildList.rbegin();
		for (; ritor != m_pChildList.rend(); ++ritor)
		{
			CWindow * pWin = *ritor;
			if (!pWin->IsShow())
				continue;

			if (!pWin->IsFlag(CWindow::FLAG_IGNORE_SIZE))
			{
				if (!pWin->DebugIsIn(x, y))
				{
					if (0L <= pWin->GetWidth())
						continue;
				}
			}

			pWin->DebugCollectWindowsAt(x, y, out);
		}

		if (DebugIsIn(x, y))
			out.push_back(this);
	}

	// Debug version of PickWindow - ignores FLAG_NOT_PICK to allow picking text, etc.
	CWindow * CWindow::DebugPickWindow(long x, long y)
	{
		std::list<CWindow *>::reverse_iterator ritor = m_pChildList.rbegin();
		for (; ritor != m_pChildList.rend(); ++ritor)
		{
			CWindow * pWin = *ritor;
			if (pWin->IsShow())
			{
				if (!pWin->IsFlag(CWindow::FLAG_IGNORE_SIZE))
				{
					if (!pWin->DebugIsIn(x, y))
					{
						if (0L <= pWin->GetWidth())
							continue;
					}
				}

				CWindow * pResult = pWin->DebugPickWindow(x, y);
				if (pResult)
					return pResult;
			}
		}

		if (DebugIsIn(x, y))
			return (this);

		return NULL;
	}
#endif

	CWindow * CWindow::PickTopWindow(long x, long y)
	{
		std::list<CWindow *>::reverse_iterator ritor = m_pChildList.rbegin();
		for (; ritor != m_pChildList.rend(); ++ritor)
		{
			CWindow * pWin = *ritor;
			if (pWin->IsShow())
				if (pWin->IsIn(x, y))
					if (!pWin->IsFlag(CWindow::FLAG_NOT_PICK))
						return pWin;
		}

		return NULL;
	}

	///////////////////////////////////////////////////////////////////////////////////////////////
	///////////////////////////////////////////////////////////////////////////////////////////////
	///////////////////////////////////////////////////////////////////////////////////////////////

	CUiRenderTarget::CUiRenderTarget(PyObject* ppyObject) : CWindow(ppyObject)
	{
		m_dwIndex = -1;
#ifdef ENABLE_WIKI
		memset(&rect_ex, 0, sizeof(rect_ex));
#endif
	}

	DWORD CUiRenderTarget::Type()
	{
		static DWORD s_dwType = GetCRC32("CUiRenderTarget", strlen("CUiRenderTarget"));
		return (s_dwType);
	}
	BOOL CUiRenderTarget::OnIsType(DWORD dwType)
	{
		if (CUiRenderTarget::Type() == dwType)
			return TRUE;

		return FALSE;
	}
	
	CUiRenderTarget::~CUiRenderTarget() {
		if (m_dwIndex != 1)
		{
			//TraceError("removing index %d", m_dwIndex);
			std::shared_ptr<CRenderTarget> t = CRenderTargetManager::Instance().GetRenderTarget(m_dwIndex);
			if (t)
			{
				t->ResetModel();
			}
		}
	};

	bool CUiRenderTarget::SetRenderTarget(int index)
	{
		// index < 0: detach widget from RT slot so RemoveRenderTarget can free GPU/RAM safely.
		if (index < 0)
		{
			m_dwIndex = static_cast<DWORD>(-1);
			return true;
		}

		if (!CRenderTargetManager::Instance().GetRenderTarget(index))
		{
			if (!CRenderTargetManager::Instance().CreateRenderTarget(index, GetWidth(), GetHeight()))
			{
				TraceError("CRenderTargetManager could not create the texture. w %d h %d", GetWidth(), GetHeight());
				return false;
			}
		}
		m_dwIndex = index;
		// Keep RT visible if the widget tree is already shown (wiki rebinds while open).
		// Avoid Sync(false) on hidden-during-load alone — Show()/Hide() own that gate.
		if (IsEffectivelyShown())
			SyncRenderTargetVisibility(true);

		UpdateRect();
		return true;
	}

	void CUiRenderTarget::SyncRenderTargetVisibility(bool bShow)
	{
		if (m_dwIndex == (DWORD)-1)
			return;
		std::shared_ptr<CRenderTarget> t = CRenderTargetManager::Instance().GetRenderTarget(m_dwIndex);
		if (!t)
			return;
		// Only gate RenderBackground/RenderModel — do not ResetModel here (char/wiki preview).
		t->SetVisibility(bShow ? true : false);
	}

	void CUiRenderTarget::Show(bool bForceShow)
	{
		CWindow::Show(bForceShow);
		SyncRenderTargetVisibility(true);
	}

	void CUiRenderTarget::Hide(bool bForceHide)
	{
		SyncRenderTargetVisibility(false);
		CWindow::Hide(bForceHide);
	}

#ifdef USE_CLIP_MASK
	void CUiRenderTarget::SetClippingMaskRect(const RECT& /*rMask*/)
	{
		// Do not accept local rect stamps. Keep an existing window mask if any.
		// (Parent SetClippingMaskRect recursion used to poison m_rMaskRect.)
	}
#endif

#ifdef ENABLE_WIKI
	void CUiRenderTarget::SetRenderingRect(float fLeft, float fTop, float fRight, float fBottom)
	{
		memset(&rect_ex, 0, sizeof(rect_ex));
		float fWidth = float(GetWidth());
		float fHeight = float(GetHeight());

		rect_ex.left = fWidth * fLeft;
		rect_ex.top = fHeight * fTop;
		rect_ex.right = fWidth * fRight;
		rect_ex.bottom = fHeight * fBottom;
	}
#endif

	void CUiRenderTarget::OnUpdate()
	{
#ifdef USE_CLIP_MASK
		if (IsShow() && m_bEnableMask && m_pMaskWindow)
			m_rMaskRect = m_pMaskWindow->GetRect();
#endif
		// Must call Python OnUpdate (drag rotate / zoom handlers live there).
		CWindow::OnUpdate();
	}

	void CUiRenderTarget::OnRender()
	{
		auto target = CRenderTargetManager::Instance().GetRenderTarget(m_dwIndex);
		if (!target)
		{
			TraceError("SetRenderingRect -> target empty!");
			return;
		}

#ifdef USE_CLIP_MASK
		// Always refresh from mask window — ListBox soft paths may have stamped a
		// stale/local rect (0,0,w,h) onto children before this OnRender.
		if (m_bEnableMask && m_pMaskWindow)
			m_rMaskRect = m_pMaskWindow->GetRect();

		if (m_bEnableMask)
		{
			if (m_rect.bottom <= m_rMaskRect.top || m_rect.top >= m_rMaskRect.bottom ||
				m_rect.right <= m_rMaskRect.left || m_rect.left >= m_rMaskRect.right)
				return;
		}
#endif

#ifdef ENABLE_WIKI
		RECT rect_real;
		rect_real.left = m_rect.left - rect_ex.left;
		rect_real.top = m_rect.top - rect_ex.top;
		rect_real.right = m_rect.right + rect_ex.right;
		rect_real.bottom = m_rect.bottom + rect_ex.bottom;
#ifdef USE_CLIP_MASK
		if (m_bEnableMask)
		{
			if (rect_real.left < m_rMaskRect.left)
				rect_real.left = m_rMaskRect.left;
			if (rect_real.top < m_rMaskRect.top)
				rect_real.top = m_rMaskRect.top;
			if (rect_real.right > m_rMaskRect.right)
				rect_real.right = m_rMaskRect.right;
			if (rect_real.bottom > m_rMaskRect.bottom)
				rect_real.bottom = m_rMaskRect.bottom;

			if (rect_real.left >= rect_real.right || rect_real.top >= rect_real.bottom)
				return;
		}
#endif
		target->SetRenderingRect(&rect_real);
#else
		target->SetRenderingRect(&m_rect);
#endif
#if defined(ENABLE_UI_IMAGE_DEFER_BATCH) && ENABLE_UI_IMAGE_DEFER_BATCH
		// Sibling buttons/images may still be queued in the deferred HUD batch.
		// Flush before the RT blit so underlays (e.g. char slot buttons) cannot
		// paint over the preview after RenderTexture returns.
		CGraphicImageInstance::FlushDeferredUIBatch();
#endif
		target->RenderTexture();
		// DX9 path restored full interface state after RT blit — without this, HUD
		// stays poisoned until the user opens/closes a render target once.
		CPythonGraphic::Instance().SetInterfaceRenderState();
	}

#ifdef INSIDE_RENDER
	void CWindow::iSetRenderingRect(int iLeft, int iTop, int iRight, int iBottom)
	{
		m_renderingRect.left = iLeft;
		m_renderingRect.top = iTop;
		m_renderingRect.right = iRight;
		m_renderingRect.bottom = iBottom;
		OnSetRenderingRect();
	}
	void CWindow::SetRenderingRect(float fLeft, float fTop, float fRight, float fBottom)
	{
		float fWidth = float(GetWidth());
		float fHeight = float(GetHeight());
		if (IsType(CTextLine::Type()))
		{
			int iWidth, iHeight;
			((CTextLine*)this)->GetTextSize(&iWidth, &iHeight);
			fWidth = float(iWidth);
			fHeight = float(iHeight);
		}
		iSetRenderingRect(fWidth * fLeft, fHeight * fTop, fWidth * fRight, fHeight * fBottom);
	}
	int CWindow::GetRenderingWidth()
	{
		return max(0, GetWidth() + m_renderingRect.right + m_renderingRect.left);
	}
	int CWindow::GetRenderingHeight()
	{
		return max(0, GetHeight() + m_renderingRect.bottom + m_renderingRect.top);
	}
	void CWindow::ResetRenderingRect(bool bCallEvent)
	{
		m_renderingRect.bottom = m_renderingRect.left = m_renderingRect.right = m_renderingRect.top = 0;
		if (bCallEvent)
			OnSetRenderingRect();
	}
	void CWindow::OnSetRenderingRect() {}
#endif

	CBox::CBox(PyObject * ppyObject) : CWindow(ppyObject), m_dwColor(0xff000000)
	{
	}
	CBox::~CBox()
	{
	}

	void CBox::SetColor(DWORD dwColor)
	{
		m_dwColor = dwColor;
	}

	void CBox::OnRender()
	{
		long left = m_rect.left;
		long top = m_rect.top;
		long right = m_rect.right;
		long bottom = m_rect.bottom;

#ifdef INSIDE_RENDER
		left += m_renderBox.left;
		top += m_renderBox.top;
		right -= m_renderBox.right;
		bottom -= m_renderBox.bottom;
#endif

#ifdef USE_CLIP_MASK
		if (m_bEnableMask)
		{
			if (m_pMaskWindow)
				m_rMaskRect = m_pMaskWindow->GetRect();

			if (left < m_rMaskRect.left)
				left = m_rMaskRect.left;
			if (top < m_rMaskRect.top)
				top = m_rMaskRect.top;
			if (right > m_rMaskRect.right)
				right = m_rMaskRect.right;
			if (bottom > m_rMaskRect.bottom)
				bottom = m_rMaskRect.bottom;
		}
#endif

		if (left >= right || top >= bottom)
			return;

		CPythonGraphic::Instance().SetDiffuseColor(m_dwColor);
#ifdef INSIDE_RENDER
		CPythonGraphic::Instance().RenderBar2d(left, top, right, bottom);
#else
		CPythonGraphic::Instance().RenderBox2d(left, top, right, bottom);
#endif
	}

	///////////////////////////////////////////////////////////////////////////////////////////////
	///////////////////////////////////////////////////////////////////////////////////////////////
	///////////////////////////////////////////////////////////////////////////////////////////////

	CBar::CBar(PyObject * ppyObject) : CWindow(ppyObject), m_dwColor(0xff000000)
	{
	}
	CBar::~CBar()
	{
		if (!Py_IsInitialized())
			return;
	}

	void CBar::SetColor(DWORD dwColor)
	{
		m_dwColor = dwColor;
	}

	void CBar::OnRender()
	{
		if (!IsShow())
			return;

		long left = m_rect.left;
		long top = m_rect.top;
		long right = m_rect.right;
		long bottom = m_rect.bottom;

#ifdef INSIDE_RENDER
		if (m_isInsideRender)
		{
			left += m_renderBox.left;
			top += m_renderBox.top;
			right -= m_renderBox.right;
			bottom -= m_renderBox.bottom;
		}
#endif

#ifdef USE_CLIP_MASK
		if (m_bEnableMask)
		{
			if (m_pMaskWindow)
				m_rMaskRect = m_pMaskWindow->GetRect();

			if (left < m_rMaskRect.left)
				left = m_rMaskRect.left;
			if (top < m_rMaskRect.top)
				top = m_rMaskRect.top;
			if (right > m_rMaskRect.right)
				right = m_rMaskRect.right;
			if (bottom > m_rMaskRect.bottom)
				bottom = m_rMaskRect.bottom;
		}
#endif

		if (left >= right || top >= bottom)
			return;

		CPythonGraphic::Instance().SetDiffuseColor(m_dwColor);
		CPythonGraphic::Instance().RenderBar2d(left, top, right, bottom);
	}

#ifdef ENABLE_GLASS_TOOLTIP
	DWORD CGlassBoard::Type()
	{
		static DWORD s_dwType = GetCRC32("CGlassBoard", strlen("CGlassBoard"));
		return s_dwType;
	}

	CGlassBoard::CGlassBoard(PyObject * ppyObject)
		: CWindow(ppyObject)
		, m_dwColor(0x7a261a14) // dark brown glass ARGB (~0.15,0.10,0.08,0.48)
		, m_fBlurRadius(28.0f)
		, m_bCountedActive(false)
		, m_bGlassDiagLogged(false)
	{
	}

	CGlassBoard::~CGlassBoard()
	{
		if (m_bCountedActive)
		{
			CGraphicBase::AddUIGlassActive(-1);
			m_bCountedActive = false;
		}
		if (!Py_IsInitialized())
			return;
	}

	void CGlassBoard::SetColor(DWORD dwColor)
	{
		m_dwColor = dwColor;
	}

	void CGlassBoard::SetBlurRadius(float fRadius)
	{
		m_fBlurRadius = fRadius > 0.0f ? fRadius : 1.0f;
	}

	void CGlassBoard::Show(bool bForceShow)
	{
		const bool bWasShow = m_bShow;
		CWindow::Show(bForceShow);
		if (!bWasShow && m_bShow)
		{
			m_bGlassDiagLogged = false;
			if (!m_bCountedActive)
			{
				CGraphicBase::AddUIGlassActive(1);
				m_bCountedActive = true;
			}
			// Do NOT TraceError per Show — dungeon/map UI spams dozens of 0x0 boards
			// and the log I/O stalls the client ("freeze between maps").
		}
	}

	void CGlassBoard::Hide(bool bForceHide)
	{
		const bool bWasShow = m_bShow;
		CWindow::Hide(bForceHide);
		if (bWasShow && !m_bShow && m_bCountedActive)
		{
			CGraphicBase::AddUIGlassActive(-1);
			m_bCountedActive = false;
		}
	}

	BOOL CGlassBoard::OnIsType(DWORD dwType)
	{
		if (CGlassBoard::Type() == dwType)
			return TRUE;
		return FALSE;
	}

	void CGlassBoard::OnRender()
	{
		if (!IsShow())
			return;

		long left = m_rect.left;
		long top = m_rect.top;
		long right = m_rect.right;
		long bottom = m_rect.bottom;

#ifdef INSIDE_RENDER
		if (m_isInsideRender)
		{
			left += m_renderBox.left;
			top += m_renderBox.top;
			right -= m_renderBox.right;
			bottom -= m_renderBox.bottom;
		}
#endif

#ifdef USE_CLIP_MASK
		if (m_bEnableMask)
		{
			if (m_pMaskWindow)
				m_rMaskRect = m_pMaskWindow->GetRect();

			if (left < m_rMaskRect.left)
				left = m_rMaskRect.left;
			if (top < m_rMaskRect.top)
				top = m_rMaskRect.top;
			if (right > m_rMaskRect.right)
				right = m_rMaskRect.right;
			if (bottom > m_rMaskRect.bottom)
				bottom = m_rMaskRect.bottom;
		}
#endif

		if (left >= right || top >= bottom)
			return;

		if (!m_bCountedActive)
		{
			CGraphicBase::AddUIGlassActive(1);
			m_bCountedActive = true;
		}

		CGraphicBase::CaptureUIGlassBackdrop();
		ID3D11ShaderResourceView* pBackdrop = CGraphicBase::GetUIGlassCopySRV();
		const bool bInit = SHADERMANAGER.IsInitialized();
		const bool bBackdrop = CGraphicBase::HasUIGlassBackdrop();
		const bool bShader = bInit && SHADERMANAGER.IsShaderGraphicsValid(SHADER_UI_GLASS);
		const bool bCanGlass = bInit && bBackdrop && pBackdrop && bShader;

		if (bCanGlass)
		{
#ifdef ENABLE_FIX_MOBS_LAG
			CGraphicTextInstance::FlushUiFontBatch();
#endif
#if defined(ENABLE_UI_IMAGE_DEFER_BATCH) && ENABLE_UI_IMAGE_DEFER_BATCH
			CGraphicImageInstance::FlushDeferredUIBatch();
#endif
			SHADERMANAGER.BeginUIGlass(m_fBlurRadius, pBackdrop);

			const float fr = float((m_dwColor >> 16) & 0xff) / 255.0f;
			const float fg = float((m_dwColor >> 8) & 0xff) / 255.0f;
			const float fb = float(m_dwColor & 0xff) / 255.0f;
			const float fa = float((m_dwColor >> 24) & 0xff) / 255.0f;
			SHADERMANAGER.SetDiffuseColor(fr, fg, fb, fa);
			SHADERMANAGER.SetShaderResourceNullable(0, pBackdrop);
			SHADERMANAGER.CommitChanges();
		}

		const bool bGlassArmed = bCanGlass && SHADERMANAGER.IsUIGlassDrawActive();
		if (!bGlassArmed)
		{
			if (!m_bGlassDiagLogged)
			{
				m_bGlassDiagLogged = true;
				//TraceError("UIGlass: DRAW FALLBACK (CLEAR BAR) board=%p init=%d backdrop=%d srv=%d shader=%d glassActive=%d blur=%.1f",
				//	this,
				//	bInit ? 1 : 0,
				//	bBackdrop ? 1 : 0,
				//	pBackdrop ? 1 : 0,
				//	bShader ? 1 : 0,
				//	SHADERMANAGER.IsUIGlassDrawActive() ? 1 : 0,
				//	m_fBlurRadius);
			}
			CPythonGraphic::Instance().SetDiffuseColor(m_dwColor);
			CPythonGraphic::Instance().RenderBar2d((float)left, (float)top, (float)right, (float)bottom);
			return;
		}

		// Set color only — do NOT call anything that BeginUI's before the frost draw.
		CPythonGraphic::Instance().SetDiffuseColor(m_dwColor);
		CPythonGraphic::Instance().RenderBar2d((float)left, (float)top, (float)right, (float)bottom);

		const bool bGlassSurvived = SHADERMANAGER.IsUIGlassDrawActive()
			&& SHADERMANAGER.GetCurrentShader() == SHADER_UI_GLASS;
		if (!m_bGlassDiagLogged)
		{
			m_bGlassDiagLogged = true;
			UINT bbW = 0, bbH = 0;
			CGraphicBase::GetBackBufferSize(&bbW, &bbH);
			if (bGlassSurvived)
			{
				//TraceError("UIGlass: DRAW FROST LIVE board=%p rect=(%ld,%ld)-(%ld,%ld) blur=%.1f bb=%ux%u sh=%d",
				//	this, left, top, right, bottom, m_fBlurRadius, bbW, bbH,
				//	(int)SHADERMANAGER.GetCurrentShader());
			}
			else
			{
				//TraceError("UIGlass: DRAW KILLED MID-BAR board=%p armed=1 survived=0 sh=%d active=%d (BindForInputLayout/BeginUI stomped glass)",
				//	this,
				//	(int)SHADERMANAGER.GetCurrentShader(),
				//	SHADERMANAGER.IsUIGlassDrawActive() ? 1 : 0);
			}
		}

		SHADERMANAGER.BeginUI();
		SHADERMANAGER.SetDefaultTexture(0);
	}
#endif

	///////////////////////////////////////////////////////////////////////////////////////////////
	///////////////////////////////////////////////////////////////////////////////////////////////
	///////////////////////////////////////////////////////////////////////////////////////////////

	CLine::CLine(PyObject * ppyObject) : CWindow(ppyObject), m_dwColor(0xff000000)
	{
	}
	CLine::~CLine()
	{
		if (!Py_IsInitialized())
			return;
	}

	void CLine::SetColor(DWORD dwColor)
	{
		m_dwColor = dwColor;
	}

	void CLine::OnRender()
	{
		if (!IsShow())
			return;

		long left = m_rect.left;
		long top = m_rect.top;
		long right = m_rect.right;
		long bottom = m_rect.bottom;

#ifdef INSIDE_RENDER
		if (m_isInsideRender)
		{
			left += m_renderBox.left;
			top += m_renderBox.top;
			right -= m_renderBox.right;
			bottom -= m_renderBox.bottom;
		}
#endif

#ifdef USE_CLIP_MASK
		if (m_bEnableMask)
		{
			if (m_pMaskWindow)
				m_rMaskRect = m_pMaskWindow->GetRect();

			if (left < m_rMaskRect.left)
				left = m_rMaskRect.left;
			if (top < m_rMaskRect.top)
				top = m_rMaskRect.top;
			if (right > m_rMaskRect.right)
				right = m_rMaskRect.right;
			if (bottom > m_rMaskRect.bottom)
				bottom = m_rMaskRect.bottom;
		}
#endif

		if (left >= right || top >= bottom)
			return;

		CPythonGraphic & rkpyGraphic = CPythonGraphic::Instance();
		rkpyGraphic.SetDiffuseColor(m_dwColor);
		rkpyGraphic.RenderLine2d(left, top, right, bottom);
	}

	///////////////////////////////////////////////////////////////////////////////////////////////
	///////////////////////////////////////////////////////////////////////////////////////////////
	///////////////////////////////////////////////////////////////////////////////////////////////

	DWORD CBar3D::Type()
	{
		static DWORD s_dwType = GetCRC32("CBar3D", strlen("CBar3D"));
		return (s_dwType);
	}

	CBar3D::CBar3D(PyObject * ppyObject) : CWindow(ppyObject)
	{
		m_dwLeftColor = Color(0.2f, 0.2f, 0.2f, 1.0f);
		m_dwRightColor = Color(0.7f, 0.7f, 0.7f, 1.0f);
		m_dwCenterColor = Color(0.0f, 0.0f, 0.0f, 1.0f);
	}
	CBar3D::~CBar3D()
	{
	}

	void CBar3D::SetColor(DWORD dwLeft, DWORD dwRight, DWORD dwCenter)
	{
		m_dwLeftColor = dwLeft;
		m_dwRightColor = dwRight;
		m_dwCenterColor = dwCenter;
	}

	void CBar3D::OnRender()
	{
		CPythonGraphic & rkpyGraphic = CPythonGraphic::Instance();

		rkpyGraphic.SetDiffuseColor(m_dwCenterColor);
		rkpyGraphic.RenderBar2d(m_rect.left, m_rect.top, m_rect.right, m_rect.bottom);

		rkpyGraphic.SetDiffuseColor(m_dwLeftColor);
		rkpyGraphic.RenderLine2d(m_rect.left, m_rect.top, m_rect.right, m_rect.top);
		rkpyGraphic.RenderLine2d(m_rect.left, m_rect.top, m_rect.left, m_rect.bottom);

		rkpyGraphic.SetDiffuseColor(m_dwRightColor);
		rkpyGraphic.RenderLine2d(m_rect.left, m_rect.bottom, m_rect.right, m_rect.bottom);
		rkpyGraphic.RenderLine2d(m_rect.right, m_rect.top, m_rect.right, m_rect.bottom);
	}

	///////////////////////////////////////////////////////////////////////////////////////////////
	///////////////////////////////////////////////////////////////////////////////////////////////
	///////////////////////////////////////////////////////////////////////////////////////////////

	CTextLine::CTextLine(PyObject * ppyObject) : CWindow(ppyObject)
	{
		m_TextInstance.SetColor(0.78f, 0.78f, 0.78f);
		m_TextInstance.SetHorizonalAlign(CGraphicTextInstance::HORIZONTAL_ALIGN_LEFT);
		m_TextInstance.SetVerticalAlign(CGraphicTextInstance::VERTICAL_ALIGN_TOP);
	}
	CTextLine::~CTextLine()
	{
		if (Py_IsInitialized())
			m_TextInstance.Destroy();
	}

#ifdef INSIDE_RENDER
	DWORD CTextLine::Type()
	{
		static DWORD s_dwType = GetCRC32("CTextLine", strlen("CTextLine"));
		return (s_dwType);
	}
#endif

	void CTextLine::SetMax(int iMax)
	{
		m_TextInstance.SetMax(iMax);
	}
	void CTextLine::SetHorizontalAlign(int iType)
	{
		m_TextInstance.SetHorizonalAlign(iType);
	}
	void CTextLine::SetVerticalAlign(int iType)
	{
		m_TextInstance.SetVerticalAlign(iType);
	}
	void CTextLine::SetSecret(BOOL bFlag)
	{
		m_TextInstance.SetSecret(bFlag ? true : false);
	}
	void CTextLine::SetOutline(BOOL bFlag)
	{
		m_TextInstance.SetOutline(bFlag ? true : false);
	}
	void CTextLine::SetFeather(BOOL bFlag)
	{
		m_TextInstance.SetFeather(bFlag ? true : false);
	}
	void CTextLine::SetMultiLine(BOOL bFlag)
	{
		m_TextInstance.SetMultiLine(bFlag ? true : false);
	}
	void CTextLine::SetFontName(const char * c_szFontName)
	{
		std::string stFontName = c_szFontName;
		stFontName += ".fnt";

		CResourceManager& rkResMgr=CResourceManager::Instance();
		CResource* pkRes = rkResMgr.GetTypeResourcePointer(stFontName.c_str());
		CGraphicText* pkResFont=static_cast<CGraphicText*>(pkRes);
		m_TextInstance.SetTextPointer(pkResFont);
	}
	void CTextLine::SetFontColor(DWORD dwColor)
	{
		m_TextInstance.SetColor(dwColor);
	}
	void CTextLine::SetOutLineColor(DWORD dwColor)
	{
		m_TextInstance.SetOutLineColor(dwColor);
	}
	void CTextLine::SetOutLineColor(float fR, float fG, float fB, float fA)
	{
		m_TextInstance.SetOutLineColor(fR, fG, fB, fA);
	}
	void CTextLine::SetLimitWidth(float fWidth)
	{
		m_TextInstance.SetLimitWidth(fWidth);
	}
	void CTextLine::SetText(const char * c_szText)
	{
		OnSetText(c_szText);
	}
	void CTextLine::GetTextSize(int* pnWidth, int* pnHeight)
	{
		m_TextInstance.GetTextSize(pnWidth, pnHeight);
	}
#ifdef ENABLE_MULTI_TEXTLINE
	int CTextLine::GetTextLineCount()
	{
		return m_TextInstance.GetTextLineCount();
	}
	void CTextLine::DisableEnterToken()
	{
		m_TextInstance.DisableEnterToken();
	}
	void CTextLine::SetLineHeight(int iHeight)
	{
		m_TextInstance.SetLineHeight(iHeight);
	}
	int CTextLine::GetLineHeight()
	{
		return m_TextInstance.GetLineHeight();
	}
#endif
#ifdef ENABLE_SUNG_MAHI_TOWER
	void CTextLine::GetCharSize(short* sWidth)
	{
		m_TextInstance.GetCharacterWidth(sWidth);
	}
#endif
	const char * CTextLine::GetText()
	{
		return m_TextInstance.GetValueStringReference().c_str();
	}
	void CTextLine::ShowCursor()
	{
		m_TextInstance.ShowCursor();
	}
	void CTextLine::HideCursor()
	{
		m_TextInstance.HideCursor();
	}
#ifdef INSIDE_RENDER
	bool CTextLine::IsShowCursor()
	{
		return m_TextInstance.IsShowCursor();
	}
#endif
	int CTextLine::GetCursorPosition()
	{
		long lx, ly;
		CWindow::GetMouseLocalPosition(lx, ly);
		return m_TextInstance.PixelPositionToCharacterPosition(lx);
	}

	void CTextLine::OnSetText(const char * c_szText)
	{
		m_TextInstance.SetValue(c_szText);
		m_TextInstance.Update();
#if defined(ENABLE_UI_SUBTREE_IDLE) && ENABLE_UI_SUBTREE_IDLE
		InvalidateSubtreeIdle();
#endif
#ifdef INSIDE_RENDER
		if (m_isInsideRender)
			UpdateRenderBoxRecursive();
#endif
	}

    void CTextLine::OnUpdate()
    {
        if (IsShow())
        {
#ifdef USE_CLIP_MASK
            if (m_bEnableMask && m_pMaskWindow)
                m_rMaskRect = m_pMaskWindow->GetRect();
#endif

            m_TextInstance.Update();
        }
    }

    void CTextLine::OnRender()
    {
        if (IsShow())
        {
#ifdef USE_CLIP_MASK
            RECT* pClip = nullptr;
            if (m_bEnableMask)
            {
                if (m_pMaskWindow)
                    m_rMaskRect = m_pMaskWindow->GetRect();
                if (m_rMaskRect.right > m_rMaskRect.left && m_rMaskRect.bottom > m_rMaskRect.top)
                    pClip = &m_rMaskRect;
            }
            m_TextInstance.Render(pClip);
#else
            m_TextInstance.Render();
#endif
#ifdef ENABLE_DEBUG_OVERLAY
			if (UiPerfDiag::IsEnabled())
				UiPerfDiag::NoteLeaf(UiPerfDiag::LEAF_TEXT, UiPerfLeafName(this));
#endif
        }
    }

#ifdef INSIDE_RENDER
	bool CTextLine::IsShow()
	{
		if (!m_bShow)
			return false;
		if (m_isInsideRender)
		{
			int cW, cH;
			GetTextSize(&cW, &cH);
			if (cW <= 0 || cH <= 0)
				return true;
			if (m_renderBox.left + m_renderBox.right >= cW || m_renderBox.top + m_renderBox.bottom >= cH)
				return false;
		}
		return true;
	}

	int CTextLine::GetRenderingWidth()
	{
		int iTextWidth, iTextHeight;
		GetTextSize(&iTextWidth, &iTextHeight);
		return iTextWidth + m_renderingRect.right + m_renderingRect.left;
	}
	int CTextLine::GetRenderingHeight()
	{
		int iTextWidth, iTextHeight;
		GetTextSize(&iTextWidth, &iTextHeight);
		return iTextHeight + m_renderingRect.bottom + m_renderingRect.top;
	}
	void CTextLine::OnSetRenderingRect()
	{
		int iTextWidth, iTextHeight;
		GetTextSize(&iTextWidth, &iTextHeight);
		m_TextInstance.iSetRenderingRect(m_renderingRect.left, -m_renderingRect.top, m_renderingRect.right, m_renderingRect.bottom);
	}
#endif

	void CTextLine::OnChangePosition()
	{
		// FOR_ARABIC_ALIGN
		//if (m_TextInstance.GetHorizontalAlign() == CGraphicTextInstance::HORIZONTAL_ALIGN_ARABIC)
		if( GetDefaultCodePage() == CP_ARABIC )
		{
			m_TextInstance.SetPosition(m_rect.right, m_rect.top);
		}
		else
		{
			m_TextInstance.SetPosition(m_rect.left, m_rect.top);
		}
	}

#ifdef ENABLE_UI_DEBUGGER
	bool CTextLine::DebugIsIn(long x, long y)
	{
		// Get text size
		int textWidth = 0, textHeight = 0;
		m_TextInstance.GetTextSize(&textWidth, &textHeight);
		
		// If text has size, use it for bounds checking
		if (textWidth > 0 && textHeight > 0)
		{
			long left = m_rect.left;
			long top = m_rect.top;
			long right = left + textWidth;
			long bottom = top + textHeight;
			
			if (x >= left && x <= right && y >= top && y <= bottom)
				return true;
		}
		
		// Fallback to normal IsIn
		return IsIn(x, y);
	}
#endif

	///////////////////////////////////////////////////////////////////////////////////////////////
	///////////////////////////////////////////////////////////////////////////////////////////////
	///////////////////////////////////////////////////////////////////////////////////////////////

	CNumberLine::CNumberLine(PyObject * ppyObject) : CWindow(ppyObject)
	{
		m_strPath = "d:/ymir work/ui/game/taskbar/";
		m_iHorizontalAlign = HORIZONTAL_ALIGN_LEFT;
		m_dwWidthSummary = 0;
	}
	CNumberLine::CNumberLine(CWindow * pParent) : CWindow(NULL)
	{
		m_strPath = "d:/ymir work/ui/game/taskbar/";
		m_iHorizontalAlign = HORIZONTAL_ALIGN_LEFT;
		m_dwWidthSummary = 0;

		m_pParent = pParent;
	}
	CNumberLine::~CNumberLine()
	{
		ClearNumber();
	}

	void CNumberLine::SetPath(const char * c_szPath)
	{
		m_strPath = c_szPath;
	}
	void CNumberLine::SetHorizontalAlign(int iType)
	{
		m_iHorizontalAlign = iType;
	}
	void CNumberLine::SetNumber(const char * c_szNumber)
	{
		if (0 == m_strNumber.compare(c_szNumber))
			return;

		ClearNumber();

		m_strNumber = c_szNumber;

		for (DWORD i = 0; i < m_strNumber.size(); ++i)
		{
			char cChar = m_strNumber[i];
			std::string strImageFileName;

			if (':' == cChar)
			{
				strImageFileName = m_strPath + "colon.sub";
			}
			else if ('?' == cChar)
			{
				strImageFileName = m_strPath + "questionmark.sub";
			}
			else if ('/' == cChar)
			{
				strImageFileName = m_strPath + "slash.sub";
			}
			else if ('%' == cChar)
			{
				strImageFileName = m_strPath + "percent.sub";
			}
			else if ('+' == cChar)
			{
				strImageFileName = m_strPath + "plus.sub";
			}
			else if ('m' == cChar)
			{
				strImageFileName = m_strPath + "m.sub";
			}
			else if ('g' == cChar)
			{
				strImageFileName = m_strPath + "g.sub";
			}
			else if ('p' == cChar)
			{
				strImageFileName = m_strPath + "p.sub";
			}
			else if (cChar >= '0' && cChar <= '9')
			{
				strImageFileName = m_strPath;
				strImageFileName += cChar;
				strImageFileName += ".sub";
			}
			else
				continue;

			if (!CResourceManager::Instance().IsFileExist(strImageFileName.c_str(), __FUNCTION__))
				continue;

			CGraphicImage * pImage = (CGraphicImage *)CResourceManager::Instance().GetResourcePointer(strImageFileName.c_str());

			CGraphicImageInstance * pInstance = CGraphicImageInstance::New();
			pInstance->SetImagePointer(pImage);
			m_ImageInstanceVector.push_back(pInstance);

			m_dwWidthSummary += pInstance->GetWidth();
		}
	}

	void CNumberLine::ClearNumber()
	{
		m_ImageInstanceVector.clear();
		m_dwWidthSummary = 0;
		m_strNumber = "";
	}

	void CNumberLine::OnRender()
	{
#ifdef USE_CLIP_MASK
		RECT* pClip = NULL;
		if (m_bEnableMask)
		{
			if (m_pMaskWindow)
				m_rMaskRect = m_pMaskWindow->GetRect();
			pClip = &m_rMaskRect;
		}
#endif
#ifdef ENABLE_UI_SCALE
		float uiScale = 1.0f;
		bool bScaled = false;
		uiScale = CWindowManager::Instance().GetUIScale();
		bScaled = (uiScale < 0.995f || uiScale > 1.005f);
		if (bScaled && SHADERMANAGER.IsInitialized())
		{
			// Bitmap digits (0.sub..) stretch at 1.25 — LINEAR avoids missing pixels vs POINT.
			SHADERMANAGER.SetSamplerState(0, SAMPLER_MINFILTER, FILTER_LINEAR);
			SHADERMANAGER.SetSamplerState(0, SAMPLER_MAGFILTER, FILTER_LINEAR);
			SHADERMANAGER.SetSamplerState(0, SAMPLER_MIPFILTER, FILTER_NONE);
		}
#endif
		for (DWORD i = 0; i < m_ImageInstanceVector.size(); ++i)
		{
#ifdef USE_CLIP_MASK
			m_ImageInstanceVector[i]->Render(pClip);
#else
			m_ImageInstanceVector[i]->Render();
#endif
		}
#ifdef ENABLE_UI_SCALE
		if (bScaled && SHADERMANAGER.IsInitialized())
		{
			SHADERMANAGER.SetSamplerState(0, SAMPLER_MINFILTER, FILTER_POINT);
			SHADERMANAGER.SetSamplerState(0, SAMPLER_MAGFILTER, FILTER_POINT);
		}
#endif
	}

	void CNumberLine::OnChangePosition()
	{
		float fx = (float)m_x;
		float fy = (float)m_y;

		if (m_pParent)
		{
			fx = (float)m_rect.left;
			fy = (float)m_rect.top;
		}

		switch (m_iHorizontalAlign)
		{
			case HORIZONTAL_ALIGN_LEFT:
				break;
			case HORIZONTAL_ALIGN_CENTER:
				fx -= float(m_dwWidthSummary) / 2.0f;
				break;
			case HORIZONTAL_ALIGN_RIGHT:
				fx -= float(m_dwWidthSummary);
				break;
		}

#ifdef ENABLE_UI_SCALE
		float uiScale = CWindowManager::Instance().GetUIScale();
		const bool bSnap = (uiScale > 0.0f && (uiScale < 0.995f || uiScale > 1.005f));
		const float inv = bSnap ? (1.0f / uiScale) : 1.0f;
		if (bSnap)
		{
			fx = floorf(fx * uiScale + 0.5f) * inv;
			fy = floorf(fy * uiScale + 0.5f) * inv;
		}
#endif

		for (DWORD i = 0; i < m_ImageInstanceVector.size(); ++i)
		{
			m_ImageInstanceVector[i]->SetPosition(fx, fy);
			fx += (float)m_ImageInstanceVector[i]->GetWidth();
#ifdef ENABLE_UI_SCALE
			if (bSnap)
				fx = floorf(fx * uiScale + 0.5f) * inv;
#endif
		}
	}

	///////////////////////////////////////////////////////////////////////////////////////////////
	///////////////////////////////////////////////////////////////////////////////////////////////
	///////////////////////////////////////////////////////////////////////////////////////////////

	CImageBox::CImageBox(PyObject * ppyObject) : CWindow(ppyObject)
#ifdef dracaryS_DUNGEON_LIB
		,m_fCoolTime(0.0f),
		m_fCoolTimeStart(0.0f)
#endif
	{
		m_pImageInstance = NULL;
#ifdef ENABLE_NEW_TARGET_UI
		m_bIsShowImage = true;
		m_fDisplayProcent = -1.0f;
#endif
	}
	CImageBox::~CImageBox()
	{
		OnDestroyInstance();
	}
#ifdef dracaryS_DUNGEON_LIB
	void CImageBox::SetCoolTime(float fCoolTime)
	{
		m_fCoolTime = fCoolTime;
	}

	void CImageBox::SetCoolTimeStart(float fCoolTimeStart)
	{
		m_fCoolTimeStart = fCoolTimeStart;
	}
#endif

	void CImageBox::LeftRightReverse()
	{
		if (!m_pImageInstance)
			return;

		m_pImageInstance->LeftRightReverse();
	}

	void CImageBox::Clear()
	{
		OnDestroyInstance();
	}

	void CImageBox::OnCreateInstance()
	{
		OnDestroyInstance();

		m_pImageInstance = CGraphicImageInstance::New();
	}
	void CImageBox::OnDestroyInstance()
	{
		if (m_pImageInstance)
		{
			CGraphicImageInstance::Delete(m_pImageInstance);
			m_pImageInstance=NULL;
		}
	}

	BOOL CImageBox::LoadImage(CGraphicImageInstance* imageInstance)
	{
		if (!imageInstance)
			return FALSE;
		OnCreateInstance();
		m_pImageInstance->SetImagePointer(static_cast<CGraphicImage*>(imageInstance->GetGraphicImagePointer()));
		if (m_pImageInstance->IsEmpty())
			return FALSE;
		SetSize(m_pImageInstance->GetWidth(), m_pImageInstance->GetHeight());
		UpdateRect();
		CGraphicImageInstance::Delete(imageInstance);
		return TRUE;
	}

	BOOL CImageBox::LoadImage(const char * c_szFileName)
	{
		if (!c_szFileName[0])
			return FALSE;

		OnCreateInstance();

		CResource * pResource = CResourceManager::Instance().GetResourcePointer(c_szFileName);
		if (!pResource)
			return FALSE;
		if (!pResource->IsType(CGraphicImage::Type()))
			return FALSE;

		m_pImageInstance->SetImagePointer(static_cast<CGraphicImage*>(pResource));
		if (m_pImageInstance->IsEmpty())
			return FALSE;

#ifdef ENABLE_RESOURCE_PRELOAD_LISTS
		CResourceManager::Instance().NoteUiResourcePath(c_szFileName);
#endif
#ifdef ENABLE_TEXTURE_STREAMING
		static_cast<CGraphicImage*>(pResource)->EnsureTextureReady(true);
#endif

		SetSize(m_pImageInstance->GetWidth(), m_pImageInstance->GetHeight());
		UpdateRect();

		return TRUE;
	}

	void CImageBox::SetDiffuseColor(float fr, float fg, float fb, float fa)
	{
		if (!m_pImageInstance)
			return;

		m_pImageInstance->SetDiffuseColor(fr, fg, fb, fa);
	}
	void CImageBox::SetScale(float sx, float sy)
	{
		if (!m_pImageInstance)
			return;

		((CGraphicImageInstance*)m_pImageInstance)->SetScale(sx, sy);
		CWindow::SetSize(long(float(GetWidth())*sx), long(float(GetHeight())*sy));
	}
	int CImageBox::GetWidth()
	{
		if (!m_pImageInstance)
			return 0;

		return m_pImageInstance->GetWidth();
	}

	int CImageBox::GetHeight()
	{
		if (!m_pImageInstance)
			return 0;

		return m_pImageInstance->GetHeight();
	}

#ifdef USE_CLIP_MASK
	static RECT* GetImageClipRect(bool bEnableMask, CWindow* pMaskWindow, RECT& rMaskRect)
	{
		if (!bEnableMask)
			return nullptr;
		if (pMaskWindow)
			rMaskRect = pMaskWindow->GetRect();
		if (rMaskRect.right > rMaskRect.left && rMaskRect.bottom > rMaskRect.top)
			return &rMaskRect;
		return nullptr;
	}
#endif

    void CImageBox::OnUpdate()
    {
#ifdef USE_CLIP_MASK
        if (!m_pImageInstance)
        {
            return;
        }

        if (!IsShow())
        {
            return;
        }

        if (!m_bEnableMask)
        {
            return;
        }

        if (!m_pMaskWindow)
        {
            return;
        }

        m_rMaskRect = m_pMaskWindow->GetRect();
#endif
    }

    void CImageBox::OnRender()
    {
        if (!m_pImageInstance)
        {
            return;
        }

#ifdef ENABLE_NEW_TARGET_UI
		if (IsShow() && m_bIsShowImage)
		{
			if (m_fDisplayProcent != -1.0f)
				m_pImageInstance->DisplayImageProcent(m_fDisplayProcent);
#ifdef dracaryS_DUNGEON_LIB
            else if (m_fCoolTime == 0.0f)
            {
#endif
#ifdef USE_CLIP_MASK
            m_pImageInstance->Render(GetImageClipRect(m_bEnableMask, m_pMaskWindow, m_rMaskRect));
#else
            m_pImageInstance->Render();
#endif
#ifdef dracaryS_DUNGEON_LIB
            }
            else
            {
#ifdef USE_CLIP_MASK
                m_pImageInstance->RenderCoolTime((CTimer::Instance().GetCurrentSecond() - m_fCoolTimeStart) / m_fCoolTime, GetImageClipRect(m_bEnableMask, m_pMaskWindow, m_rMaskRect));
#else
                m_pImageInstance->RenderCoolTime((CTimer::Instance().GetCurrentSecond() - m_fCoolTimeStart) / m_fCoolTime);
#endif
            }
#endif
		}
#else
		if (IsShow())
		{
#ifdef dracaryS_DUNGEON_LIB
            if (m_fCoolTime == 0.0f)
            {
#endif
#ifdef USE_CLIP_MASK
            m_pImageInstance->Render(GetImageClipRect(m_bEnableMask, m_pMaskWindow, m_rMaskRect));
#else
            m_pImageInstance->Render();
#endif
#ifdef dracaryS_DUNGEON_LIB
            }
            else
            {
#ifdef USE_CLIP_MASK
                m_pImageInstance->RenderCoolTime((CTimer::Instance().GetCurrentSecond() - m_fCoolTimeStart) / m_fCoolTime, GetImageClipRect(m_bEnableMask, m_pMaskWindow, m_rMaskRect));
#else
                m_pImageInstance->RenderCoolTime((CTimer::Instance().GetCurrentSecond() - m_fCoolTimeStart) / m_fCoolTime);
#endif
            }
#endif
		}
#endif
#ifdef ENABLE_DEBUG_OVERLAY
		if (UiPerfDiag::IsEnabled() && IsShow())
			UiPerfDiag::NoteLeaf(UiPerfDiag::LEAF_IMAGE, UiPerfLeafName(this));
#endif
    }

	void CImageBox::OnChangePosition()
	{
		if (!m_pImageInstance)
			return;

		m_pImageInstance->SetPosition(m_rect.left, m_rect.top);
	}

	///////////////////////////////////////////////////////////////////////////////////////////////
	// MarkBox - ��ũ ��¿� UI ������
	///////////////////////////////////////////////////////////////////////////////////////////////
	CMarkBox::CMarkBox(PyObject * ppyObject) : CWindow(ppyObject)
	{
		m_pMarkInstance = NULL;
	}

	CMarkBox::~CMarkBox()
	{
		if (Py_IsInitialized())
			OnDestroyInstance();
	}

	void CMarkBox::OnCreateInstance()
	{
		OnDestroyInstance();
		m_pMarkInstance = CGraphicMarkInstance::New();
	}

	void CMarkBox::OnDestroyInstance()
	{
		if (m_pMarkInstance)
		{
			CGraphicMarkInstance::Delete(m_pMarkInstance);
			m_pMarkInstance=NULL;
		}
	}

	void CMarkBox::LoadImage(const char * c_szFilename)
	{
		OnCreateInstance();

		m_pMarkInstance->SetImageFileName(c_szFilename);
		m_pMarkInstance->Load();
		SetSize(m_pMarkInstance->GetWidth(), m_pMarkInstance->GetHeight());

		UpdateRect();
	}

	void CMarkBox::SetScale(FLOAT fScale)
	{
		if (!m_pMarkInstance)
			return;

		m_pMarkInstance->SetScale(fScale);
	}

	void CMarkBox::SetIndex(UINT uIndex)
	{
		if (!m_pMarkInstance)
			return;

		m_pMarkInstance->SetIndex(uIndex);
	}

	void CMarkBox::SetDiffuseColor(float fr, float fg, float fb, float fa)
	{
		if (!m_pMarkInstance)
			return;

		m_pMarkInstance->SetDiffuseColor(fr, fg, fb, fa);
	}

	void CMarkBox::OnUpdate()
	{
	}

	void CMarkBox::OnRender()
	{
		if (!m_pMarkInstance)
			return;

		if (IsShow())
		{
			m_pMarkInstance->Render();
#ifdef ENABLE_DEBUG_OVERLAY
			if (UiPerfDiag::IsEnabled())
				UiPerfDiag::NoteLeaf(UiPerfDiag::LEAF_OTHER, UiPerfLeafName(this));
#endif
		}
	}

	void CMarkBox::OnChangePosition()
	{
		if (!m_pMarkInstance)
			return;

		m_pMarkInstance->SetPosition(m_rect.left, m_rect.top);
	}

	///////////////////////////////////////////////////////////////////////////////////////////////
	///////////////////////////////////////////////////////////////////////////////////////////////
	///////////////////////////////////////////////////////////////////////////////////////////////

	DWORD CExpandedImageBox::Type()
	{
		static DWORD s_dwType = GetCRC32("CExpandedImageBox", strlen("CExpandedImageBox"));
		return (s_dwType);
	}

	BOOL CExpandedImageBox::OnIsType(DWORD dwType)
	{
		if (CExpandedImageBox::Type() == dwType)
			return TRUE;

		return FALSE;
	}

	CExpandedImageBox::CExpandedImageBox(PyObject * ppyObject) : CImageBox(ppyObject)
	{
	}
	CExpandedImageBox::~CExpandedImageBox()
	{
		if (Py_IsInitialized())
			OnDestroyInstance();
	}

	void CExpandedImageBox::OnCreateInstance()
	{
		OnDestroyInstance();

		m_pImageInstance = CGraphicExpandedImageInstance::New();
	}
	void CExpandedImageBox::OnDestroyInstance()
	{
		if (m_pImageInstance)
		{
			CGraphicExpandedImageInstance::Delete((CGraphicExpandedImageInstance*)m_pImageInstance);
			m_pImageInstance=NULL;
		}
	}

	void CExpandedImageBox::SetScale(float fx, float fy)
	{
		if (!m_pImageInstance)
			return;

		((CGraphicExpandedImageInstance*)m_pImageInstance)->SetScale(fx, fy);
		CWindow::SetSize(long(float(GetWidth())*fx), long(float(GetHeight())*fy));
	}
	void CExpandedImageBox::SetOrigin(float fx, float fy)
	{
		if (!m_pImageInstance)
			return;

		((CGraphicExpandedImageInstance*)m_pImageInstance)->SetOrigin(fx, fy);
	}
	void CExpandedImageBox::SetRotation(float fRotation)
	{
		if (!m_pImageInstance)
			return;

		((CGraphicExpandedImageInstance*)m_pImageInstance)->SetRotation(fRotation);
	}
	void CExpandedImageBox::SetRenderingRect(float fLeft, float fTop, float fRight, float fBottom)
	{
		if (!m_pImageInstance)
			return;

		((CGraphicExpandedImageInstance*)m_pImageInstance)->SetRenderingRect(fLeft, fTop, fRight, fBottom);
	}

// #if defined(ENABLE_IMAGE_CLIP_RECT) || defined(ENABLE_BATTLE_PASS_SYSTEM)
	void CExpandedImageBox::SetImageClipRect(float fLeft, float fTop, float fRight, float fBottom, bool bIsVertical)
	{
		if (!m_pImageInstance)
			return;

		const RECT& c_rRect = GetRect();

		float fDifLeft = (c_rRect.left < fLeft) ? -(float(fLeft - c_rRect.left) / float(GetWidth())) : 0.0f;
		float fDifTop = (c_rRect.top < fTop) ? -(float(fTop - c_rRect.top) / float(GetHeight())) : 0.0f;
		float fDifRight = (c_rRect.right > fRight) ? -(float(c_rRect.right - fRight) / float(GetWidth())) : 0.0f;
		float fDifBottom = (c_rRect.bottom > fBottom) ? -(float(c_rRect.bottom - fBottom) / float(GetHeight())) : 0.0f;

		if (bIsVertical)
			((CGraphicExpandedImageInstance*)m_pImageInstance)->SetRenderingRect(fLeft, fDifTop, fRight, fDifBottom);
		else
			((CGraphicExpandedImageInstance*)m_pImageInstance)->SetRenderingRect(fDifLeft, fDifTop, fDifRight, fDifBottom);
	}
// #endif
	
	void CExpandedImageBox::SetRenderingMode(int iMode)
	{
		((CGraphicExpandedImageInstance*)m_pImageInstance)->SetRenderingMode(iMode);
	}

#ifdef INSIDE_RENDER
	int CExpandedImageBox::GetRenderingWidth()
	{
		return CWindow::GetWidth() + m_renderingRect.right + m_renderingRect.left;
	}
	int CExpandedImageBox::GetRenderingHeight()
	{
		return CWindow::GetHeight() + m_renderingRect.bottom + m_renderingRect.top;
	}
	void CExpandedImageBox::OnSetRenderingRect()
	{
		if (!m_pImageInstance)
			return;

		((CGraphicExpandedImageInstance*)m_pImageInstance)->iSetRenderingRect(m_renderingRect.left, m_renderingRect.top, m_renderingRect.right, m_renderingRect.bottom);
	}
	void CExpandedImageBox::SetExpandedRenderingRect(float fLeftTop, float fLeftBottom, float fTopLeft, float fTopRight, float fRightTop, float fRightBottom, float fBottomLeft, float fBottomRight)
	{
		if (!m_pImageInstance)
			return;

		((CGraphicExpandedImageInstance*)m_pImageInstance)->SetExpandedRenderingRect(fLeftTop, fLeftBottom, fTopLeft, fTopRight, fRightTop, fRightBottom, fBottomLeft, fBottomRight);
	}
	void CExpandedImageBox::SetTextureRenderingRect(float fLeft, float fTop, float fRight, float fBottom)
	{
		if (!m_pImageInstance)
			return;

		((CGraphicExpandedImageInstance*)m_pImageInstance)->SetTextureRenderingRect(fLeft, fTop, fRight, fBottom);
	}
	DWORD CExpandedImageBox::GetPixelColor(DWORD x, DWORD y)
	{
		return ((CGraphicExpandedImageInstance*)m_pImageInstance)->GetPixelColor(x, y);
	}
	void CExpandedImageBox::OnUpdateRenderBox()
	{
		if (!m_pImageInstance)
			return;

		((CGraphicExpandedImageInstance*)m_pImageInstance)->SetRenderBox(m_renderBox);
	}
#endif

	void CExpandedImageBox::OnUpdate()
	{
#ifdef USE_CLIP_MASK
		if (m_pImageInstance && IsShow() && m_bEnableMask && m_pMaskWindow)
			m_rMaskRect = m_pMaskWindow->GetRect();
#endif
#ifdef __DUNGEON_INFO__
		static PyObject* poFuncName_OnUpdate = PyString_InternFromString("OnUpdate");
		PYWIN_PERF_CALL(false, PyCallClassMemberFunc_ByPyString(m_poHandler, poFuncName_OnUpdate, BuildEmptyTuple()));
#endif
	}
	void CExpandedImageBox::OnRender()
	{
		if (!m_pImageInstance)
			return;

		if (IsShow())
#ifdef dracaryS_DUNGEON_LIB
		{
			if (m_fCoolTime == 0.0f)
#ifdef USE_CLIP_MASK
				m_pImageInstance->Render(GetImageClipRect(m_bEnableMask, m_pMaskWindow, m_rMaskRect));
#else
				m_pImageInstance->Render();
#endif
			else
				((CGraphicExpandedImageInstance*)m_pImageInstance)->RenderCoolTime((CTimer::Instance().GetCurrentSecond() - m_fCoolTimeStart) / m_fCoolTime);
		}
#else
#ifdef USE_CLIP_MASK
			m_pImageInstance->Render(GetImageClipRect(m_bEnableMask, m_pMaskWindow, m_rMaskRect));
#else
			m_pImageInstance->Render();
#endif
#endif
#ifdef ENABLE_DEBUG_OVERLAY
		if (UiPerfDiag::IsEnabled() && IsShow())
			UiPerfDiag::NoteLeaf(UiPerfDiag::LEAF_EXPANDED_IMAGE, UiPerfLeafName(this));
#endif
	}

	///////////////////////////////////////////////////////////////////////////////////////////////
	///////////////////////////////////////////////////////////////////////////////////////////////
	///////////////////////////////////////////////////////////////////////////////////////////////

	DWORD CAniImageBox::Type()
	{
		static DWORD s_dwType = GetCRC32("CAniImageBox", strlen("CAniImageBox"));
		return (s_dwType);
	}

	BOOL CAniImageBox::OnIsType(DWORD dwType)
	{
		if (CAniImageBox::Type() == dwType)
			return TRUE;

		return FALSE;
	}

	CAniImageBox::CAniImageBox(PyObject* ppyObject)
		: CWindow(ppyObject),
		m_curDelay(0),
		m_delay(4),
		m_curIndex(0),
		m_fCurrentTime(0.0f),
		m_SkipCount(0),
		m_fScaleX(1), m_fScaleY(1)
		,m_fColorR(1.0f)
		,m_fColorG(1.0f)
		,m_fColorB(1.0f)
		,m_fColorA(1.0f)
	{
		m_ImageVector.clear();
	}

	CAniImageBox::~CAniImageBox()
	{
		ClearImages();
	}

	void CAniImageBox::SetDelay(int iDelay)
	{
		m_delay = iDelay;
	}

	void CAniImageBox::SetScale(float sx, float sy)
	{
		m_fScaleX = sx;
		m_fScaleY = sy;
		m_SetScale = std::bind(&CGraphicExpandedImageInstance::SetScale, std::placeholders::_1, sx, sy);
		std::for_each(m_ImageVector.begin(), m_ImageVector.end(), m_SetScale);

		// Keep window rect in sync with visual size (native canvas * scale)
		if (!m_ImageVector.empty() && m_ImageVector[0])
		{
			const long w = long(float(m_ImageVector[0]->GetWidth()) * sx);
			const long h = long(float(m_ImageVector[0]->GetHeight()) * sy);
			if (w > 0 && h > 0)
				CWindow::SetSize(w, h);
		}
	}

	float CAniImageBox::GetColor(BYTE bIndex)
	{
		if (bIndex == 0)
			return m_fColorR;
		else if (bIndex == 1)
			return m_fColorG;
		else if (bIndex == 2)
			return m_fColorB;
		else if (bIndex == 3)
			return m_fColorA;

		return 1.0f;
	}

	#ifdef ENABLE_SASH_SYSTEM
	void CAniImageBox::AppendImage(const char * c_szFileName, float r, float g, float b, float a)
	#else
	void CAniImageBox::AppendImage(const char * c_szFileName)
	#endif
	{
		m_fColorR = r;
		m_fColorG = g;
		m_fColorB = b;
		m_fColorA = a;
		m_ImageFileNames.push(c_szFileName);

	}
	void CAniImageBox::AppendImageScale(const char * c_szFileName, float scale_x, float scale_y)
	{
		CResource * pResource = CResourceManager::Instance().GetResourcePointer(c_szFileName);
		if (!pResource->IsType(CGraphicImage::Type()))
			return;

		CGraphicExpandedImageInstance * pImageInstance = CGraphicExpandedImageInstance::New();

		pImageInstance->SetImagePointer(static_cast<CGraphicImage*>(pResource));
		pImageInstance->SetScale(scale_x, scale_y);
		if (pImageInstance->IsEmpty())
		{
			CGraphicExpandedImageInstance::Delete(pImageInstance);
			return;
		}

		m_ImageVector.push_back(pImageInstance);

		m_curIndex = rand() % m_ImageVector.size();
#ifdef ENABLE_PVP_TOURNAMENT
		SetSize(pImageInstance->GetWidth(), pImageInstance->GetHeight());
#endif
		//		SetSize(pImageInstance->GetWidth(), pImageInstance->GetHeight());
		//		UpdateRect();
	}
	struct FSetRenderingRect
	{
		float fLeft, fTop, fRight, fBottom;
		void operator () (CGraphicExpandedImageInstance * pInstance)
		{
			pInstance->SetRenderingRect(fLeft, fTop, fRight, fBottom);
		}
	};

	void CAniImageBox::SetRenderingRect(float fLeft, float fTop, float fRight, float fBottom)
	{
		FSetRenderingRect setRenderingRect;
		setRenderingRect.fLeft = fLeft;
		setRenderingRect.fTop = fTop;
		setRenderingRect.fRight = fRight;
		setRenderingRect.fBottom = fBottom;
		for_each(m_ImageVector.begin(), m_ImageVector.end(), setRenderingRect);
	}

	struct FSetRenderingMode
	{
		int iMode;
		void operator () (CGraphicExpandedImageInstance * pInstance)
		{
			pInstance->SetRenderingMode(iMode);
		}
	};
	void CAniImageBox::SetRenderingMode(int iMode)
	{
		FSetRenderingMode setRenderingMode;
		setRenderingMode.iMode = iMode;
		for_each(m_ImageVector.begin(), m_ImageVector.end(), setRenderingMode);
	}
	
	void CAniImageBox::ResetFrame()
	{
		m_curIndex = 0;
		m_fCurrentTime = 0.0f;
	}

	void CAniImageBox::ForceLoadImages()
	{
		while (!m_ImageFileNames.empty())
		{
			const std::string& stFileName = m_ImageFileNames.front();
			if (CResource* pResource = CResourceManager::Instance().GetResourcePointer(stFileName.c_str()); pResource->IsType(CGraphicImage::Type()))
			{
				CGraphicExpandedImageInstance* pImageInstance = CGraphicExpandedImageInstance::New();
				pImageInstance->SetImagePointer(dynamic_cast<CGraphicImage*>(pResource));
				if (pImageInstance->IsEmpty())
				{
					CGraphicExpandedImageInstance::Delete(pImageInstance);
				}
				else
				{
					pImageInstance->SetPosition(m_rect.left, m_rect.top);
					pImageInstance->SetDiffuseColor(GetColor(0), GetColor(1), GetColor(2), GetColor(3));
					if (m_SetRenderingRect) m_SetRenderingRect(pImageInstance);
					if (m_SetRenderingMode) m_SetRenderingMode(pImageInstance);
					if (m_SetDiffuseColor) m_SetDiffuseColor(pImageInstance);
					if (m_SetScale) m_SetScale(pImageInstance);
					m_ImageVector.push_back(pImageInstance);
				}
			}
			m_ImageFileNames.pop();
		}
	}
	
#ifdef ENABLE_PVP_TOURNAMENT
	void CAniImageBox::ClearImages()
	{
		for_each(m_ImageVector.begin(), m_ImageVector.end(), CGraphicExpandedImageInstance::DeleteExpandedImageInstance);
		m_ImageVector.clear();
	}
#endif

	void CAniImageBox::SetSkipCount(int iSkipCount)
	{
		m_SkipCount = iSkipCount;
	}

	void CAniImageBox::OnUpdate()
	{
#ifdef USE_CLIP_MASK
		if (IsShow() && m_bEnableMask && m_pMaskWindow)
			m_rMaskRect = m_pMaskWindow->GetRect();
#endif
		if (!m_ImageFileNames.empty())
		{
			const std::string& stFileName = m_ImageFileNames.front();

			if (CResource* pResource = CResourceManager::Instance().GetResourcePointer(stFileName.c_str()); pResource->IsType(CGraphicImage::Type()))
			{
				const auto now = std::chrono::high_resolution_clock::now();

				if (std::chrono::duration_cast<std::chrono::microseconds>(now - m_lastUpdate).count() < 100)
					return;

				m_lastUpdate = now;

				CGraphicExpandedImageInstance* pImageInstance = CGraphicExpandedImageInstance::New();
				pImageInstance->SetImagePointer(dynamic_cast<CGraphicImage*>(pResource));

				if (pImageInstance->IsEmpty())
				{
					CGraphicExpandedImageInstance::Delete(pImageInstance);
				}
				else
				{
					pImageInstance->SetPosition(m_rect.left, m_rect.top);
					pImageInstance->SetDiffuseColor(GetColor(0), GetColor(1), GetColor(2), GetColor(3));
					if (m_SetRenderingRect)
						m_SetRenderingRect(pImageInstance);

					if (m_SetRenderingMode)
						m_SetRenderingMode(pImageInstance);

					if (m_SetDiffuseColor)
						m_SetDiffuseColor(pImageInstance);
					
#if defined(ENABLE_FISHING_GAME)
					if (m_SetRotation)
						m_SetRotation(pImageInstance);
#endif

					if (m_SetScale)
						m_SetScale(pImageInstance);

					// if (m_SetRenderingRectWithScale)
						// m_SetRenderingRectWithScale(pImageInstance);

					m_ImageVector.push_back(pImageInstance);
				}
			}

			m_ImageFileNames.pop();
		}
		if (m_ImageVector.empty() || m_delay <= 0)
			return;

		float fElapsedSec = CTimer::Instance().GetElapsedSecond();
		if (fElapsedSec <= 0.0f)
			fElapsedSec = 1.0f / 60.0f;

		m_fCurrentTime += fElapsedSec * 60.0f;

		if (m_fCurrentTime < static_cast<float>(m_delay))
			return;

		m_fCurrentTime -= static_cast<float>(m_delay);
		if (m_fCurrentTime > static_cast<float>(m_delay))
			m_fCurrentTime = 0.0f;

		++m_curIndex;
		if (m_curIndex >= m_ImageVector.size())
		{
			m_curIndex = 0;
			OnEndFrame();
		}
	}

#if defined(ENABLE_FISHING_GAME)
	void CAniImageBox::SetRotation(float fRotation)
	{
		m_SetRotation = std::bind(&CGraphicExpandedImageInstance::SetRotation, std::placeholders::_1, fRotation);
		std::for_each(m_ImageVector.begin(), m_ImageVector.end(), m_SetRotation);
	}
#endif

	struct FSetDiffuseColor
	{
		float r, g, b, a;
		void operator () (CGraphicExpandedImageInstance * pInstance)
		{
			pInstance->SetDiffuseColor(r, g, b, a);
		}
	};

	void CAniImageBox::SetDiffuseColor(float r, float g, float b, float a) {
		FSetDiffuseColor SetDiffuseColor;
		SetDiffuseColor.r = r;
		SetDiffuseColor.g = g;
		SetDiffuseColor.b = b;
		SetDiffuseColor.a = a;

		for_each(m_ImageVector.begin(), m_ImageVector.end(), SetDiffuseColor);
	}

	void CAniImageBox::OnRender()
	{
		if (!IsShow())
			return;

		if (m_curIndex < m_ImageVector.size())
		{
			CGraphicExpandedImageInstance * pImage = m_ImageVector[m_curIndex];
#ifdef USE_CLIP_MASK
			pImage->Render(GetImageClipRect(m_bEnableMask, m_pMaskWindow, m_rMaskRect));
#else
			pImage->Render();
#endif
#ifdef ENABLE_DEBUG_OVERLAY
			if (UiPerfDiag::IsEnabled())
				UiPerfDiag::NoteLeaf(UiPerfDiag::LEAF_ANI_IMAGE, UiPerfLeafName(this));
#endif
		}
	}

	void CAniImageBox::OnChangePosition()
	{
		std::for_each(m_ImageVector.begin(), m_ImageVector.end(), [this](CGraphicExpandedImageInstance* image) { image->SetPosition(static_cast<float>(m_rect.left), static_cast<float>(m_rect.top)); });
	}
	
	void CAniImageBox::OnEndFrame()
	{
		PyCallClassMemberFunc(m_poHandler, "OnEndFrame", BuildEmptyTuple());
	}

	void CAniImageBox::OnNextFrame()
	{
		PyCallClassMemberFunc(m_poHandler, "OnNextFrame", BuildEmptyTuple());
	}

	///////////////////////////////////////////////////////////////////////////////////////////////
	// CGifImageBox
	///////////////////////////////////////////////////////////////////////////////////////////////

	DWORD CGifImageBox::Type()
	{
		static DWORD s_dwType = GetCRC32("CGifImageBox", strlen("CGifImageBox"));
		return s_dwType;
	}

	BOOL CGifImageBox::OnIsType(DWORD dwType)
	{
		if (CGifImageBox::Type() == dwType)
			return TRUE;

		return CAniImageBox::OnIsType(dwType);
	}

	CGifImageBox::CGifImageBox(PyObject* ppyObject)
		: CAniImageBox(ppyObject)
	{
		m_delay = 2;
	}

	CGifImageBox::~CGifImageBox()
	{
		UnloadGif();
	}

	bool CGifImageBox::LoadGif(const char* c_szFileName)
	{
		if (!c_szFileName || !*c_szFileName)
			return false;

		UnloadGif();

		if (!GifCache_PrepareGif(c_szFileName, true))
		{
			TraceError("Failed to prepare GIF clip: %s", c_szFileName);
			return false;
		}

		size_t cachedDelay = 2;
		int canvasWidth = 0;
		int canvasHeight = 0;
		if (!GifCache_AttachGifInstances(c_szFileName, m_ImageVector, cachedDelay, canvasWidth, canvasHeight))
		{
			if (!GifCache_ForceReloadGif(c_szFileName))
			{
				TraceError("Failed to attach cached GIF clip: %s", c_szFileName);
				return false;
			}

			if (!GifCache_AttachGifInstances(c_szFileName, m_ImageVector, cachedDelay, canvasWidth, canvasHeight))
			{
				TraceError("Failed to attach cached GIF clip: %s", c_szFileName);
				return false;
			}
		}

		for (auto pImage : m_ImageVector)
		{
			if (!pImage)
				continue;

			pImage->SetPosition(0.0f, 0.0f);
		}

		m_delay = cachedDelay;

		if (canvasWidth > 0 && canvasHeight > 0)
			SetSize(canvasWidth, canvasHeight);

		return true;
	}

	bool CGifImageBox::TryLoadGif(const char* c_szFileName)
	{
		if (!c_szFileName || !*c_szFileName)
			return false;

		GifCache_PreloadGif(c_szFileName);
		if (!GifCache_PrepareGif(c_szFileName, false))
			return false;

		UnloadGif();

		size_t cachedDelay = 2;
		int canvasWidth = 0;
		int canvasHeight = 0;
		if (!GifCache_AttachGifInstances(c_szFileName, m_ImageVector, cachedDelay, canvasWidth, canvasHeight))
			return false;

		for (auto pImage : m_ImageVector)
		{
			if (!pImage)
				continue;

			pImage->SetPosition(0.0f, 0.0f);
		}

		m_delay = cachedDelay;

		if (canvasWidth > 0 && canvasHeight > 0)
			SetSize(canvasWidth, canvasHeight);

		return true;
	}

	bool CGifImageBox::UnloadGif()
	{
		for (auto pImage : m_ImageVector)
			CGraphicExpandedImageInstance::Delete(pImage);

		m_ImageVector.clear();
		return true;
	}

	///////////////////////////////////////////////////////////////////////////////////////////////
	// CWebMBox
	///////////////////////////////////////////////////////////////////////////////////////////////

	DWORD CWebMBox::Type()
	{
		static DWORD s_dwType = GetCRC32("CWebMBox", strlen("CWebMBox"));
		return s_dwType;
	}

	BOOL CWebMBox::OnIsType(DWORD dwType)
	{
		if (CWebMBox::Type() == dwType)
			return TRUE;

		return CAniImageBox::OnIsType(dwType);
	}

	CWebMBox::CWebMBox(PyObject* ppyObject)
		: CAniImageBox(ppyObject),
		m_bLoop(true),
		m_bFinished(false),
		m_bStreamMode(false),
		m_bPendingAttach(false),
		m_fFrameDurationSec(1.0f / 60.0f),
		m_fAnimClock(0.0f),
		m_pStream(nullptr),
		m_pStreamImage(nullptr)
	{
		m_delay = 1;
	}

	CWebMBox::~CWebMBox()
	{
		UnloadWebM();
	}

	bool CWebMBox::UnloadWebM()
	{
		for (auto pImage : m_ImageVector)
			CGraphicExpandedImageInstance::Delete(pImage);

		m_ImageVector.clear();

		if (m_pStreamImage)
		{
			delete m_pStreamImage;
			m_pStreamImage = nullptr;
		}

		if (m_pStream)
		{
			delete m_pStream;
			m_pStream = nullptr;
		}

		m_bStreamMode = false;
		m_bPendingAttach = false;
		m_pendingPath.clear();
		m_curIndex = 0;
		m_fCurrentTime = 0.0f;
		m_fAnimClock = 0.0f;
		m_bFinished = false;
		return true;
	}

	bool CWebMBox::UploadStreamFrameBGRA(const std::vector<uint8_t>& bgra, int width, int height)
	{
		if (bgra.empty() || width <= 0 || height <= 0)
			return false;

		const size_t expected = static_cast<size_t>(width) * static_cast<size_t>(height) * 4;
		if (bgra.size() < expected)
			return false;

		if (!m_pStreamImage)
		{
			std::vector<uint8_t> tga(18 + expected, 0);
			tga[2] = 2;
			tga[12] = static_cast<uint8_t>(width & 0xFF);
			tga[13] = static_cast<uint8_t>((width >> 8) & 0xFF);
			tga[14] = static_cast<uint8_t>(height & 0xFF);
			tga[15] = static_cast<uint8_t>((height >> 8) & 0xFF);
			tga[16] = 32;

			uint8_t* dst = tga.data() + 18;
			for (int row = height - 1; row >= 0; --row)
			{
				memcpy(dst, bgra.data() + static_cast<size_t>(row) * width * 4, static_cast<size_t>(width) * 4);
				dst += width * 4;
			}

			m_pStreamImage = new CGraphicImage("", tga.data(), static_cast<int>(tga.size()), D3DX_FILTER_NONE);
			if (!m_pStreamImage || m_pStreamImage->IsEmpty() || !m_pStreamImage->EnsureTextureReady())
			{
				delete m_pStreamImage;
				m_pStreamImage = nullptr;
				return false;
			}

			CGraphicExpandedImageInstance* pInst = CGraphicExpandedImageInstance::New();
			pInst->SetImagePointer(m_pStreamImage);
			if (pInst->IsEmpty())
			{
				CGraphicExpandedImageInstance::Delete(pInst);
				delete m_pStreamImage;
				m_pStreamImage = nullptr;
				return false;
			}

			m_ImageVector.clear();
			m_ImageVector.push_back(pInst);
			m_curIndex = 0;
			return true;
		}

		// D3DPOOL_DEFAULT textures cannot LockRect — use D3DXLoadSurfaceFromMemory.
		CGraphicTexture* pTexBase = m_pStreamImage->GetTexturePointer();
		if (!pTexBase)
			return false;

		return true;
	}

	bool CWebMBox::AdvanceStreamFrame()
	{
		if (!m_pStream || !m_pStream->IsOpen())
			return false;

		CWebMStream::SFrame frame;
		if (!m_pStream->TryPopFrame(frame))
		{
			// Queue empty: keep last frame visible (no hitch / no 2fps decode on UI thread).
			return true;
		}

		return UploadStreamFrameBGRA(frame.bgra, frame.width, frame.height);
	}

	bool CWebMBox::LoadWebMStream(const char* c_szFileName)
	{
		std::vector<uint8_t> fileData;
		CMappedFile mappedFile;
		LPCVOID mappedPtr = nullptr;
		if (!CEterPackManager::Instance().Get(mappedFile, c_szFileName, &mappedPtr, __FUNCTION__))
			return false;
		if (!mappedPtr || mappedFile.Size() == 0)
			return false;

		fileData.resize(mappedFile.Size());
		memcpy(fileData.data(), mappedPtr, mappedFile.Size());

		CWebMStream* stream = new CWebMStream();
		if (!stream->OpenFromMemory(fileData.data(), fileData.size(), true))
		{
			delete stream;
			return false;
		}

		const bool forceStreamPath = WebMPathShouldStream(c_szFileName);
		if (!stream->PreferStream() && !forceStreamPath)
		{
			delete stream;
			return false;
		}

		// Background decode ring — UI thread only pops + uploads.
		if (!stream->Start(300))
		{
			delete stream;
			return false;
		}

		m_pStream = stream;
		m_bStreamMode = true;

		double fps = stream->GetFps();
		if (fps < 1.0)
			fps = 60.0;
		if (fps > 60.0)
			fps = 60.0;
		m_fFrameDurationSec = static_cast<float>(1.0 / fps);
		m_delay = 1;
		m_fAnimClock = 0.0f;
		m_curIndex = 0;
		m_bFinished = false;

		if (!AdvanceStreamFrame())
		{
			UnloadWebM();
			return false;
		}

		for (auto pImage : m_ImageVector)
		{
			if (!pImage)
				continue;
			pImage->SetPosition(static_cast<float>(m_rect.left), static_cast<float>(m_rect.top));
			if (m_SetScale)
				m_SetScale(pImage);
			if (m_SetRenderingRect)
				m_SetRenderingRect(pImage);
		}

		return true;
	}

	bool CWebMBox::LoadWebM(const char* c_szFileName, bool /*preserveTimestamp*/)
	{
		if (!c_szFileName || !*c_szFileName)
			return false;

		UnloadWebM();

		// Prefer async stream (cinematics / high-fps). Never sync-decode on UI thread.
		if (LoadWebMStream(c_szFileName))
			return true;

		// Short clips (dice/minigame): ONLY attach if already READY — never sync-decode.
		WebMCache_PreloadClip(c_szFileName);
		if (!WebMCache_IsClipReady(c_szFileName))
		{
			// Keep path and finish attach from OnUpdate when ready (no dropframes).
			m_pendingPath = c_szFileName;
			m_bPendingAttach = true;
			return true;
		}

		size_t cachedDelay = 1;
		float frameDurationSec = 1.0f / 30.0f;
		if (!WebMCache_AttachClipInstances(c_szFileName, m_ImageVector, cachedDelay, frameDurationSec))
		{
			TraceError("Failed to attach cached WebM clip: %s", c_szFileName);
			return false;
		}

		for (auto pImage : m_ImageVector)
		{
			if (!pImage)
				continue;

			pImage->SetPosition(static_cast<float>(m_rect.left), static_cast<float>(m_rect.top));
			if (m_SetScale)
				m_SetScale(pImage);
			if (m_SetRenderingRect)
				m_SetRenderingRect(pImage);
		}

		m_delay = cachedDelay;
		m_fFrameDurationSec = (frameDurationSec > 0.0f) ? frameDurationSec : (1.0f / 30.0f);
		m_curIndex = 0;
		m_fCurrentTime = 0.0f;
		m_fAnimClock = 0.0f;
		m_bFinished = false;
		m_bStreamMode = false;
		m_bPendingAttach = false;
		m_pendingPath.clear();
		return true;
	}

	void CWebMBox::SetLoop(bool bLoop)
	{
		m_bLoop = bLoop;
	}

	void CWebMBox::SetWebMScale(float sx, float sy)
	{
		m_fScaleX = sx;
		m_fScaleY = sy;
		m_SetScale = std::bind(&CGraphicExpandedImageInstance::SetScale, std::placeholders::_1, sx, sy);
		std::for_each(m_ImageVector.begin(), m_ImageVector.end(), m_SetScale);
	}

	void CWebMBox::SetWebMRenderingRect(float fLeft, float fTop, float fRight, float fBottom)
	{
		SetRenderingRect(fLeft, fTop, fRight, fBottom);
	}

	void CWebMBox::SyncFrameWith(CWebMBox* pOther)
	{
		if (!pOther)
			return;

		// Stream mode cannot share decoder position cheaply — just copy clock/index for cached mode.
		m_curIndex = pOther->m_curIndex;
		m_fCurrentTime = pOther->m_fCurrentTime;
		m_fAnimClock = pOther->m_fAnimClock;
		m_bFinished = pOther->m_bFinished;
	}

	void CWebMBox::OnUpdate()
	{
#ifdef USE_CLIP_MASK
		if (IsShow() && m_bEnableMask && m_pMaskWindow)
			m_rMaskRect = m_pMaskWindow->GetRect();
#endif

		// Finish deferred cache attach without hitching LoadWebM.
		if (m_bPendingAttach && !m_pendingPath.empty())
		{
			WebMCache_ProcessPendingUploads(3);
			if (WebMCache_IsClipReady(m_pendingPath.c_str()))
			{
				const std::string path = m_pendingPath;
				m_bPendingAttach = false;
				m_pendingPath.clear();

				size_t cachedDelay = 1;
				float frameDurationSec = 1.0f / 30.0f;
				std::vector<CGraphicExpandedImageInstance*> attached;
				if (WebMCache_AttachClipInstances(path.c_str(), attached, cachedDelay, frameDurationSec))
				{
					for (auto pImage : m_ImageVector)
						CGraphicExpandedImageInstance::Delete(pImage);
					m_ImageVector.swap(attached);

					for (auto pImage : m_ImageVector)
					{
						if (!pImage)
							continue;
						pImage->SetPosition(static_cast<float>(m_rect.left), static_cast<float>(m_rect.top));
						if (m_SetScale)
							m_SetScale(pImage);
						if (m_SetRenderingRect)
							m_SetRenderingRect(pImage);
					}

					m_delay = cachedDelay;
					m_fFrameDurationSec = (frameDurationSec > 0.0f) ? frameDurationSec : (1.0f / 30.0f);
					m_curIndex = 0;
					m_fAnimClock = 0.0f;
					m_bStreamMode = false;
				}
			}
		}

		if (m_bStreamMode)
		{
			if (!m_pStream || m_ImageVector.empty() || m_fFrameDurationSec <= 0.0f)
				return;

			float fElapsedSec = CTimer::Instance().GetElapsedSecond();
			if (fElapsedSec <= 0.0f)
				fElapsedSec = 1.0f / 60.0f;
			// Cap catch-up so we never drain the whole decode queue in one hitch.
			if (fElapsedSec > 0.05f)
				fElapsedSec = 0.05f;

			m_fAnimClock += fElapsedSec;

			int steps = 0;
			while (m_fAnimClock >= m_fFrameDurationSec && steps < 2)
			{
				m_fAnimClock -= m_fFrameDurationSec;
				++steps;
				AdvanceStreamFrame();
			}
			return;
		}

		if (m_ImageVector.empty() || m_fFrameDurationSec <= 0.0f)
			return;

		float fElapsedSec = CTimer::Instance().GetElapsedSecond();
		if (fElapsedSec <= 0.0f)
			fElapsedSec = 1.0f / 60.0f;
		if (fElapsedSec > 0.25f)
			fElapsedSec = m_fFrameDurationSec;

		m_fAnimClock += fElapsedSec;

		int steps = 0;
		while (m_fAnimClock >= m_fFrameDurationSec && steps < 4)
		{
			m_fAnimClock -= m_fFrameDurationSec;
			++steps;

			if (!m_bLoop && m_bFinished)
				return;

			if (m_curIndex + 1 < m_ImageVector.size())
			{
				++m_curIndex;
				continue;
			}

			if (m_bLoop)
			{
				m_curIndex = 0;
				continue;
			}

			m_bFinished = true;
			OnEndFrame();
			return;
		}
	}

	///////////////////////////////////////////////////////////////////////////////////////////////
	///////////////////////////////////////////////////////////////////////////////////////////////
	///////////////////////////////////////////////////////////////////////////////////////////////

	CButton::CButton(PyObject * ppyObject)
		:	CWindow(ppyObject),
			m_pcurVisual(NULL),
			m_bEnable(TRUE),
			m_isPressed(FALSE),
			m_isFlash(FALSE),
			m_isFlashEx(FALSE),
			m_bButtonGlow(FALSE),
			m_fGlowR(1.0f),
			m_fGlowG(1.0f),
			m_fGlowB(1.0f)
#ifdef USE_CHEQUE_CURRENCY
, m_fScaleX(1.0f), m_fScaleY(1.0f)
#endif
	{
		CWindow::AddFlag(CWindow::FLAG_NOT_CAPTURE);
	}

	void CButton::LeftRightReverse()
	{
		m_upVisual.LeftRightReverse();
		m_overVisual.LeftRightReverse();
		m_downVisual.LeftRightReverse();
		m_disableVisual.LeftRightReverse();
	}

	CButton::~CButton()
	{
	}

	BOOL CButton::SetUpVisual(const char * c_szFileName)
	{
		CResource * pResource = CResourceManager::Instance().GetResourcePointer(c_szFileName);
		if (!pResource->IsType(CGraphicImage::Type()))
			return FALSE;

		CGraphicImage* pImage = static_cast<CGraphicImage*>(pResource);
		m_upVisual.SetImagePointer(pImage);
		// Upload deferred / parent DDS now so button size + first draw have a real texture.
		pImage->EnsureTextureReady();
		if (m_upVisual.IsEmpty())
			return FALSE;

#ifdef ENABLE_RESOURCE_PRELOAD_LISTS
		CResourceManager::Instance().NoteUiResourcePath(c_szFileName);
#endif

		SetSize(m_upVisual.GetWidth(), m_upVisual.GetHeight());
		//
		SetCurrentVisual(&m_upVisual);
		//

		return TRUE;
	}
	BOOL CButton::SetOverVisual(const char * c_szFileName)
	{
		CResource * pResource = CResourceManager::Instance().GetResourcePointer(c_szFileName);
		if (!pResource->IsType(CGraphicImage::Type()))
			return FALSE;

		CGraphicImage* pImage = static_cast<CGraphicImage*>(pResource);
		m_overVisual.SetImagePointer(pImage);
		pImage->EnsureTextureReady();
		if (m_overVisual.IsEmpty())
			return FALSE;

#ifdef ENABLE_RESOURCE_PRELOAD_LISTS
		CResourceManager::Instance().NoteUiResourcePath(c_szFileName);
#endif

		SetSize(m_overVisual.GetWidth(), m_overVisual.GetHeight());

		return TRUE;
	}
	BOOL CButton::SetDownVisual(const char * c_szFileName)
	{
		CResource * pResource = CResourceManager::Instance().GetResourcePointer(c_szFileName);
		if (!pResource->IsType(CGraphicImage::Type()))
			return FALSE;

		CGraphicImage* pImage = static_cast<CGraphicImage*>(pResource);
		m_downVisual.SetImagePointer(pImage);
		pImage->EnsureTextureReady();
		if (m_downVisual.IsEmpty())
			return FALSE;

#ifdef ENABLE_RESOURCE_PRELOAD_LISTS
		CResourceManager::Instance().NoteUiResourcePath(c_szFileName);
#endif

		SetSize(m_downVisual.GetWidth(), m_downVisual.GetHeight());

		return TRUE;
	}
	BOOL CButton::SetDisableVisual(const char * c_szFileName)
	{
		CResource * pResource = CResourceManager::Instance().GetResourcePointer(c_szFileName);
		if (!pResource->IsType(CGraphicImage::Type()))
			return FALSE;

		CGraphicImage* pImage = static_cast<CGraphicImage*>(pResource);
		m_disableVisual.SetImagePointer(pImage);
		pImage->EnsureTextureReady(true);
		if (m_disableVisual.IsEmpty())
			return FALSE;

#ifdef ENABLE_RESOURCE_PRELOAD_LISTS
		CResourceManager::Instance().NoteUiResourcePath(c_szFileName);
#endif

		SetSize(m_disableVisual.GetWidth(), m_disableVisual.GetHeight());

		return TRUE;
	}

	const char * CButton::GetUpVisualFileName()
	{
		return m_upVisual.GetGraphicImagePointer()->GetFileName();
	}
	const char * CButton::GetOverVisualFileName()
	{
		return m_overVisual.GetGraphicImagePointer()->GetFileName();
	}
	const char * CButton::GetDownVisualFileName()
	{
		return m_downVisual.GetGraphicImagePointer()->GetFileName();
	}

#ifdef ENABLE_NEW_PET_SYSTEM
	void CButton::Flash(bool bFlash)
	{
		m_isFlash = bFlash;
	}
#else
	void CButton::Flash()
	{
		m_isFlash = TRUE;
	}
#endif

	void CButton::Enable()
	{
		if (!IsDisable()) {
			SetUp();
			m_bEnable = TRUE;
		}
	}
	void CButton::FlashEx()
	{
		m_isFlashEx = TRUE;
	}
	void CButton::Disable()
	{
		if (IsDisable()) {
			m_bEnable = FALSE;
			if (!m_disableVisual.IsEmpty())
				SetCurrentVisual(&m_disableVisual);
		}
	}

	void CButton::EnableFlash()
	{
		m_isFlash = true;
		if (!m_overVisual.IsEmpty())
			SetCurrentVisual(&m_overVisual);
	}

	void CButton::DisableFlash()
	{
		m_isFlash = false;
		if (!m_upVisual.IsEmpty())
			SetCurrentVisual(&m_upVisual);
	}

	BOOL CButton::IsDisable()
	{
		return m_bEnable;
	}

	void CButton::SetUp()
	{
		SetCurrentVisual(&m_upVisual);
		m_isPressed = FALSE;
	}
	void CButton::Up()
	{
		if (IsIn())
			SetCurrentVisual(&m_overVisual);
		else
			SetCurrentVisual(&m_upVisual);

		PyCallClassMemberFunc(m_poHandler, "CallEvent", BuildEmptyTuple());
	}
	void CButton::Over()
	{
		SetCurrentVisual(&m_overVisual);
	}
	void CButton::Down()
	{
		m_isPressed = TRUE;
		SetCurrentVisual(&m_downVisual);
		PyCallClassMemberFunc(m_poHandler, "DownEvent", BuildEmptyTuple());
	}

    void CButton::OnUpdate()
    {
#ifdef USE_CLIP_MASK
        if (!m_bEnableMask)
        {
            return;
        }

        if (!m_pMaskWindow)
        {
            return;
        }

        m_rMaskRect = m_pMaskWindow->GetRect();
#endif
    }

	void CButton::RenderCurrentVisual()
	{
		if (!m_pcurVisual)
			return;

#ifdef USE_CLIP_MASK
		m_pcurVisual->Render(GetImageClipRect(m_bEnableMask, m_pMaskWindow, m_rMaskRect));
#else
		m_pcurVisual->Render();
#endif
	}

	void CButton::OnRender()
	{
		if (!IsShow())
			return;

		if (m_pcurVisual)
		{
			if (m_isFlash)
			{
				if ((int(timeGetTime() / 500) % 2) && !IsIn() && !IsPressed())
				{
					if (!m_overVisual.IsEmpty())
						SetCurrentVisual(&m_overVisual);
				}
				else
				{
					if (IsIn() && !IsPressed())
					{
						if (!m_overVisual.IsEmpty())
							SetCurrentVisual(&m_overVisual);
					}
					else if (IsPressed())
					{
						if (!m_downVisual.IsEmpty())
							SetCurrentVisual(&m_downVisual);
					}
					else
					{
						if (!m_upVisual.IsEmpty())
							SetCurrentVisual(&m_upVisual);
					}
				}
			}

			RenderCurrentVisual();

			if (m_bButtonGlow && SHADERMANAGER.IsInitialized())
			{
#if defined(ENABLE_UI_IMAGE_DEFER_BATCH) && ENABLE_UI_IMAGE_DEFER_BATCH
				// Base button must flush BEFORE glow CB flips on — deferred quads
				// drawn at end-of-UI with glow already false look flat/stone.
				CGraphicImageInstance::FlushDeferredUIBatch();
#endif
				const Color diffuse = m_pcurVisual->GetDiffuseColor();
				m_pcurVisual->SetDiffuseColor(diffuse.r, diffuse.g, diffuse.b, diffuse.a * 0.50f);
				SHADERMANAGER.SetUIButtonGlow(true, m_fGlowR, m_fGlowG, m_fGlowB);
				SHADERMANAGER.CommitChanges();
				RenderCurrentVisual();
#if defined(ENABLE_UI_IMAGE_DEFER_BATCH) && ENABLE_UI_IMAGE_DEFER_BATCH
				// PushDeferred may FlushUiFontBatch→BeginUI; re-arm before draw.
				SHADERMANAGER.SetUIButtonGlow(true, m_fGlowR, m_fGlowG, m_fGlowB);
				SHADERMANAGER.CommitChanges();
				CGraphicImageInstance::FlushDeferredUIBatch();
#endif
				m_pcurVisual->SetDiffuseColor(diffuse.r, diffuse.g, diffuse.b, diffuse.a);
				SHADERMANAGER.SetUIButtonGlow(false);
				SHADERMANAGER.CommitChanges();
			}
		}

#ifdef ENABLE_DEBUG_OVERLAY
		if (UiPerfDiag::IsEnabled())
			UiPerfDiag::NoteLeaf(UiPerfDiag::LEAF_BUTTON, UiPerfLeafName(this));
#endif

#if defined(ENABLE_UI_ONUPDATE_CACHE) && ENABLE_UI_ONUPDATE_CACHE
		if (m_poHandler)
		{
			static PyObject* poFuncName_OnRender = PyString_InternFromString("OnRender");
			if (m_cOnRenderState == 0)
			{
				PyObject* poFunc = PyObject_GetAttr(m_poHandler, poFuncName_OnRender);
				if (!poFunc)
				{
					PyErr_Clear();
					m_cOnRenderState = -1;
				}
				else
				{
					m_cOnRenderState = PyCallable_Check(poFunc) ? 1 : -1;
					Py_DECREF(poFunc);
				}
			}
			if (m_cOnRenderState > 0)
			{
#ifdef ENABLE_DEBUG_OVERLAY
				if (UiPerfDiag::IsEnabled())
					UiPerfDiag::NoteRenderPython(true);
#endif
				PYWIN_PERF_CALL(true, PyCallClassMemberFunc_ByPyString(m_poHandler, poFuncName_OnRender, BuildEmptyTuple()));
			}
#ifdef ENABLE_DEBUG_OVERLAY
			else if (UiPerfDiag::IsEnabled())
				UiPerfDiag::NoteRenderPython(false);
#endif
		}
#else
		PyCallClassMemberFunc(m_poHandler, "OnRender", BuildEmptyTuple());
#endif
	}

	void CButton::OnChangePosition()
	{
		if (m_pcurVisual)
			m_pcurVisual->SetPosition(m_rect.left, m_rect.top);
	}

	BOOL CButton::OnMouseLeftButtonDown()
	{
		if (!IsEnable())
			return TRUE;

		m_isPressed = TRUE;
		Down();

		return TRUE;
	}
	BOOL CButton::OnMouseLeftButtonDoubleClick()
	{
		if (!IsEnable())
			return TRUE;

		OnMouseLeftButtonDown();

		return TRUE;
	}
	BOOL CButton::OnMouseLeftButtonUp()
	{
		if (!IsEnable())
			return TRUE;
		if (!IsPressed())
			return TRUE;

		m_isPressed = FALSE;
		Up();

		return TRUE;
	}
	void CButton::OnMouseOverIn()
	{
		if (!IsEnable())
			return;

		Over();
		PyCallClassMemberFunc(m_poHandler, "ShowToolTip", BuildEmptyTuple());
		PyCallClassMemberFunc(m_poHandler, "OnMouseOverIn", BuildEmptyTuple());
	}
	void CButton::OnMouseOverOut()
	{
		if (!IsEnable())
			return;

		SetUp();
		PyCallClassMemberFunc(m_poHandler, "HideToolTip", BuildEmptyTuple());
		PyCallClassMemberFunc(m_poHandler, "OnMouseOverOut", BuildEmptyTuple());
	}

//#ifdef ENABLE_NEW_GAMEOPTION
//	DWORD CButton::Type()
//	{
//		static DWORD s_dwType = GetCRC32("CButton", strlen("CButton"));
//		return (s_dwType);
//	}
//	BOOL CButton::OnIsType(DWORD dwType)
//	{
//		if (CButton::Type() == dwType)
//			return TRUE;
//		return FALSE;
//	}
//	void CButton::SetRenderingRect(float fLeft, float fTop, float fRight, float fBottom)
//	{
//		m_upVisual.SetRenderingRect(fLeft, fTop, fRight, fBottom);
//		m_overVisual.SetRenderingRect(fLeft, fTop, fRight, fBottom);
//		m_downVisual.SetRenderingRect(fLeft, fTop, fRight, fBottom);
//	}
//	void CButton::SetCurrentVisual(CGraphicExpandedImageInstance* pVisual)
//#else
//	void CButton::SetCurrentVisual(CGraphicImageInstance* pVisual)
//#endif
#ifdef ENABLE_ADVANCED_GAME_OPTIONS
	DWORD CButton::Type()
	{
		static DWORD s_dwType = GetCRC32("CButton", strlen("CButton"));
		return (s_dwType);
	}
	BOOL CButton::OnIsType(DWORD dwType)
	{
		if (CButton::Type() == dwType)
			return TRUE;
		return FALSE;
	}
	void CButton::SetRenderingRect(float fLeft, float fTop, float fRight, float fBottom)
	{
		m_upVisual.SetRenderingRect(fLeft, fTop, fRight, fBottom);
		m_overVisual.SetRenderingRect(fLeft, fTop, fRight, fBottom);
		m_downVisual.SetRenderingRect(fLeft, fTop, fRight, fBottom);
	}
	void CButton::SetCurrentVisual(CGraphicExpandedImageInstance* pVisual)
#else
	void CButton::SetCurrentVisual(CGraphicImageInstance* pVisual)
#endif
	{
		m_pcurVisual = pVisual;
		m_pcurVisual->SetPosition(m_rect.left, m_rect.top);
	}

	BOOL CButton::IsEnable()
	{
		return m_bEnable;
	}

	BOOL CButton::IsPressed()
	{
		return m_isPressed;
	}

#ifdef INSIDE_RENDER
	void CButton::OnUpdateRenderBox()
	{
		m_upVisual.SetRenderBox(m_renderBox);
		m_overVisual.SetRenderBox(m_renderBox);
		m_downVisual.SetRenderBox(m_renderBox);
		m_disableVisual.SetRenderBox(m_renderBox);
	}
	void CButton::OnSetRenderingRect()
	{
		m_upVisual.iSetRenderingRect(m_renderingRect.left, m_renderingRect.top, m_renderingRect.right, m_renderingRect.bottom);
		m_overVisual.iSetRenderingRect(m_renderingRect.left, m_renderingRect.top, m_renderingRect.right, m_renderingRect.bottom);
		m_downVisual.iSetRenderingRect(m_renderingRect.left, m_renderingRect.top, m_renderingRect.right, m_renderingRect.bottom);
		m_disableVisual.iSetRenderingRect(m_renderingRect.left, m_renderingRect.top, m_renderingRect.right, m_renderingRect.bottom);
	}
#endif

#ifdef USE_CHEQUE_CURRENCY
	void CButton::SetScale(const float x, const float y)
	{
		m_fScaleX = x;
		m_fScaleY = y;

		if (m_pcurVisual)
		{
			m_pcurVisual->SetScale(x, y);
		}

		if (!m_upVisual.IsEmpty())
		{
			m_upVisual.SetScale(x, y);
		}

		if (!m_overVisual.IsEmpty())
		{
			m_overVisual.SetScale(x, y);
		}

		if (!m_downVisual.IsEmpty())
		{
			m_downVisual.SetScale(x, y);
		}

		if (!m_disableVisual.IsEmpty())
		{
			m_disableVisual.SetScale(x, y);
		}

		const auto w = static_cast<float>(GetWidth()) * x;
		const auto h = static_cast<float>(GetHeight()) * y;

		SetSize(static_cast<int>(w), static_cast<int>(h));
	}
#endif

	///////////////////////////////////////////////////////////////////////////////////////////////
	///////////////////////////////////////////////////////////////////////////////////////////////
	///////////////////////////////////////////////////////////////////////////////////////////////

	CRadioButton::CRadioButton(PyObject * ppyObject) : CButton(ppyObject)
	{
	}
	CRadioButton::~CRadioButton()
	{
	}
//#ifdef ENABLE_NEW_GAMEOPTION
//	DWORD CRadioButton::Type()
//	{
//		static DWORD s_dwType = GetCRC32("CRadioButton", strlen("CRadioButton"));
//		return (s_dwType);
//	}
//	BOOL CRadioButton::OnIsType(DWORD dwType)
//	{
//		if (CRadioButton::Type() == dwType)
//			return TRUE;
//		return FALSE;
//	}
//#endif
#ifdef ENABLE_ADVANCED_GAME_OPTIONS
	DWORD CRadioButton::Type()
	{
		static DWORD s_dwType = GetCRC32("CRadioButton", strlen("CRadioButton"));
		return (s_dwType);
	}
	BOOL CRadioButton::OnIsType(DWORD dwType)
	{
		if (CRadioButton::Type() == dwType)
			return TRUE;
		return FALSE;
	}
#endif
	BOOL CRadioButton::OnMouseLeftButtonDown()
	{
		if (!IsEnable())
			return TRUE;

		if (!m_isPressed)
		{
			Down();
			PyCallClassMemberFunc(m_poHandler, "CallEvent", BuildEmptyTuple());
		}

		return TRUE;
	}
	BOOL CRadioButton::OnMouseLeftButtonUp()
	{
		return TRUE;
	}
	void CRadioButton::OnMouseOverIn()
	{
		if (!IsEnable())
			return;

		if (!m_isPressed)
		{
			SetCurrentVisual(&m_overVisual);
		}

		PyCallClassMemberFunc(m_poHandler, "ShowToolTip", BuildEmptyTuple());
	}
	void CRadioButton::OnMouseOverOut()
	{
		if (!IsEnable())
			return;

		if (!m_isPressed)
		{
			SetCurrentVisual(&m_upVisual);
		}

		PyCallClassMemberFunc(m_poHandler, "HideToolTip", BuildEmptyTuple());
	}

	///////////////////////////////////////////////////////////////////////////////////////////////
	///////////////////////////////////////////////////////////////////////////////////////////////
	///////////////////////////////////////////////////////////////////////////////////////////////

	CToggleButton::CToggleButton(PyObject * ppyObject) : CButton(ppyObject)
	{
	}
	CToggleButton::~CToggleButton()
	{
	}
//#ifdef ENABLE_NEW_GAMEOPTION
//	DWORD CToggleButton::Type()
//	{
//		static DWORD s_dwType = GetCRC32("CToggleButton", strlen("CToggleButton"));
//		return (s_dwType);
//	}
//	BOOL CToggleButton::OnIsType(DWORD dwType)
//	{
//		if (CToggleButton::Type() == dwType)
//			return TRUE;
//		return FALSE;
//	}
//#endif
#ifdef ENABLE_ADVANCED_GAME_OPTIONS
	DWORD CToggleButton::Type()
	{
		static DWORD s_dwType = GetCRC32("CToggleButton", strlen("CToggleButton"));
		return (s_dwType);
	}
	BOOL CToggleButton::OnIsType(DWORD dwType)
	{
		if (CToggleButton::Type() == dwType)
			return TRUE;
		return FALSE;
	}
#endif
	BOOL CToggleButton::OnMouseLeftButtonDown()
	{
		if (!IsEnable())
			return TRUE;

		if (m_isPressed)
		{
			SetUp();
			if (IsIn())
				SetCurrentVisual(&m_overVisual);
			else
				SetCurrentVisual(&m_upVisual);
			PyCallClassMemberFunc(m_poHandler, "OnToggleUp", BuildEmptyTuple());
		}
		else
		{
			Down();
			PyCallClassMemberFunc(m_poHandler, "OnToggleDown", BuildEmptyTuple());
		}

		return TRUE;
	}
	BOOL CToggleButton::OnMouseLeftButtonUp()
	{
		return TRUE;
	}

	void CToggleButton::OnMouseOverIn()
	{
		if (!IsEnable())
			return;

		if (!m_isPressed)
		{
			SetCurrentVisual(&m_overVisual);
		}

		PyCallClassMemberFunc(m_poHandler, "ShowToolTip", BuildEmptyTuple());
	}
	void CToggleButton::OnMouseOverOut()
	{
		if (!IsEnable())
			return;

		if (!m_isPressed)
		{
			SetCurrentVisual(&m_upVisual);
		}

		PyCallClassMemberFunc(m_poHandler, "HideToolTip", BuildEmptyTuple());
	}

	///////////////////////////////////////////////////////////////////////////////////////////////
	///////////////////////////////////////////////////////////////////////////////////////////////
	///////////////////////////////////////////////////////////////////////////////////////////////

	CDragButton::CDragButton(PyObject * ppyObject) : CButton(ppyObject)
	{
		CWindow::RemoveFlag(CWindow::FLAG_NOT_CAPTURE);
		m_restrictArea.left = 0;
		m_restrictArea.top = 0;
		m_restrictArea.right = CWindowManager::Instance().GetScreenWidth();
		m_restrictArea.bottom = CWindowManager::Instance().GetScreenHeight();
	}
	CDragButton::~CDragButton()
	{
	}

	void CDragButton::SetRestrictMovementArea(int ix, int iy, int iwidth, int iheight)
	{
		m_restrictArea.left = ix;
		m_restrictArea.top = iy;
		m_restrictArea.right = ix + iwidth;
		m_restrictArea.bottom = iy + iheight;
	}

	void CDragButton::OnChangePosition()
	{
		m_x = max(m_x, m_restrictArea.left);
		m_y = max(m_y, m_restrictArea.top);
		m_x = min(m_x, max(0, m_restrictArea.right - m_lWidth));
		m_y = min(m_y, max(0, m_restrictArea.bottom - m_lHeight));

		m_rect.left = m_x;
		m_rect.top = m_y;

		if (m_pParent)
		{
			const RECT & c_rRect = m_pParent->GetRect();
			m_rect.left += c_rRect.left;
			m_rect.top += c_rRect.top;
		}

		m_rect.right = m_rect.left + m_lWidth;
		m_rect.bottom = m_rect.top + m_lHeight;

		std::for_each(m_pChildList.begin(), m_pChildList.end(), std::mem_fn(&CWindow::UpdateRect));

		if (m_pcurVisual)
			m_pcurVisual->SetPosition(m_rect.left, m_rect.top);

		if (IsPressed())
			PyCallClassMemberFunc(m_poHandler, "OnMove", BuildEmptyTuple());
	}

	void CDragButton::OnMouseOverIn()
	{
		if (!IsEnable())

			return;

		CButton::OnMouseOverIn();
		PyCallClassMemberFunc(m_poHandler, "OnMouseOverIn", BuildEmptyTuple());
	}

	void CDragButton::OnMouseOverOut()
	{
		if (!IsEnable())
			return;

		CButton::OnMouseOverIn();
		PyCallClassMemberFunc(m_poHandler, "OnMouseOverOut", BuildEmptyTuple());
	}
};

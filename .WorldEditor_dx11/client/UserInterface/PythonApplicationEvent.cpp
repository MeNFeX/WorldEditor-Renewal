#include "StdAfx.h"
#include "PythonApplication.h"
#include "../eterBase/HangWatchdog.h"
#include "../eterlib/Camera.h"
#include "../eterlib/RenderProfiler.h"
#include "../eterlib/GrpBase.h"
#include "../eterlib/StateManager.h"
#include <dwmapi.h>
#pragma comment(lib, "dwmapi.lib")
#ifndef DWMWA_EXTENDED_FRAME_BOUNDS
#define DWMWA_EXTENDED_FRAME_BOUNDS 9
#endif
#ifdef ENABLE_ENTITY_OUTLINE
#include "../GameLib/EntityOutlineRenderer.h"
#endif
#ifdef ENABLE_DEBUG_OVERLAY
#include "DebugOverlay.h"
#include "MobTraceDebug.h"
#include "PlayerTraceDebug.h"
#include "../EterPythonLib/UiPerfDiag.h"
#include "UiTraceDebug.h"
#include "GrassDebugOverlay.h"
#include "CsmDebugOverlay.h"
#include "../GameLib/CsmDebug.h"
#if defined(AETHERUM2_SYSTEM_GRAFIC) || defined(AET2_WATER_REFLECTION)
#include "WaterDebugOverlay.h"
#endif
#endif
#if defined(AETHERUM2_SYSTEM_GRAFIC) || defined(AET2_WATER_REFLECTION)
#include "../GameLib/WaterDebug.h"
#endif
#ifdef ENABLE_UI_DEBUGGER
#include "../EterPythonLib/UIDebugger.h"
#include <dinput.h>

namespace
{
	bool IsUiDebuggerDKey(int vkey)
	{
		return vkey == DIK_D || vkey == 'D' || vkey == 0x44;
	}

	bool IsUiDebuggerCtrlKey(int vkey)
	{
		return vkey == DIK_LCONTROL || vkey == DIK_RCONTROL
			|| vkey == VK_CONTROL || vkey == VK_LCONTROL || vkey == VK_RCONTROL;
	}

	bool IsUiDebuggerPKey(int vkey)
	{
		return vkey == DIK_P || vkey == 'P' || vkey == 0x50;
	}

	bool IsUiDebuggerCtrlDown()
	{
		CPythonApplication& app = CPythonApplication::Instance();
		return app.IsPressed(DIK_LCONTROL) || app.IsPressed(DIK_RCONTROL)
			|| (GetAsyncKeyState(VK_LCONTROL) & 0x8000) != 0
			|| (GetAsyncKeyState(VK_RCONTROL) & 0x8000) != 0;
	}

	bool IsUiDebuggerDDown()
	{
		CPythonApplication& app = CPythonApplication::Instance();
		return app.IsPressed(DIK_D)
			|| (GetAsyncKeyState('D') & 0x8000) != 0;
	}

	void UiDebugger_PrepareMouseInput(UI::CWindowManager& rkWndMgr, long rawX, long rawY)
	{
		RECT rcWnd;
		CPythonApplication::Instance().GetClientRect(&rcWnd);
		rkWndMgr.SetResolution(rcWnd.right - rcWnd.left, rcWnd.bottom - rcWnd.top);
		rkWndMgr.SetMousePosition(rawX, rawY);
	}

	void UiDebugger_RunMouseMove(long rawX, long rawY)
	{
		UI::CWindowManager& rkWndMgr = UI::CWindowManager::Instance();
		UiDebugger_PrepareMouseInput(rkWndMgr, rawX, rawY);
		long lx, ly;
		rkWndMgr.GetMousePosition(lx, ly);
		CUIDebugger::Instance().OnMouseMove(lx, ly);
	}

	void UiDebugger_RunMouseLeftDown(long rawX, long rawY)
	{
		UI::CWindowManager& rkWndMgr = UI::CWindowManager::Instance();
		UiDebugger_PrepareMouseInput(rkWndMgr, rawX, rawY);
		long lx, ly;
		rkWndMgr.GetMousePosition(lx, ly);
		CUIDebugger::Instance().OnMouseLeftButtonDown(lx, ly);
	}

	void UiDebugger_RunMouseLeftUp(long rawX, long rawY)
	{
		UI::CWindowManager& rkWndMgr = UI::CWindowManager::Instance();
		UiDebugger_PrepareMouseInput(rkWndMgr, rawX, rawY);
		long lx, ly;
		rkWndMgr.GetMousePosition(lx, ly);
		CUIDebugger::Instance().OnMouseLeftButtonUp(lx, ly);
	}
}

bool UiDebugger_HandleHotkey(int vkey, const char* pszSource)
{
	const bool bCtrlDown = IsUiDebuggerCtrlDown();
	const bool bDDown = IsUiDebuggerDDown();

	if (bCtrlDown && IsUiDebuggerDKey(vkey))
	{
		CUIDebugger::Instance().ToggleDebugger();
		return true;
	}

	if (bCtrlDown && bDDown && IsUiDebuggerCtrlKey(vkey))
	{
		CUIDebugger::Instance().ToggleDebugger();
		return true;
	}

	if (bCtrlDown && IsUiDebuggerPKey(vkey) && CUIDebugger::Instance().IsDebugger())
	{
		CUIDebugger::Instance().PrintWindowPositions();
		return true;
	}

	return false;
}
#endif

#ifdef ENABLE_WINDOW_RESIZE
namespace
{
	// Win10+: GetWindowRect includes invisible resize borders; visible frame is smaller.
	// Filling rcWork with AdjustWindowRectEx alone leaves ~5-10px desktop gaps.
	static void GetDwmInvisibleBorders(HWND hWnd, int& borderL, int& borderT, int& borderR, int& borderB)
	{
		borderL = borderT = borderR = borderB = 0;
		if (!hWnd || !::IsWindow(hWnd))
			return;

		RECT rcWnd;
		if (!::GetWindowRect(hWnd, &rcWnd))
			return;

		RECT rcFrame;
		memset(&rcFrame, 0, sizeof(rcFrame));
		if (SUCCEEDED(::DwmGetWindowAttribute(hWnd, DWMWA_EXTENDED_FRAME_BOUNDS, &rcFrame, sizeof(rcFrame))))
		{
			borderL = (int)(rcFrame.left - rcWnd.left);
			borderT = (int)(rcFrame.top - rcWnd.top);
			borderR = (int)(rcWnd.right - rcFrame.right);
			borderB = (int)(rcWnd.bottom - rcFrame.bottom);
		}

		if (borderL < 0) borderL = 0;
		if (borderT < 0) borderT = 0;
		if (borderR < 0) borderR = 0;
		if (borderB < 0) borderB = 0;

		// Fallback before DWM reports borders (or classic theme)
		if (borderL == 0 && borderR == 0 && borderB == 0)
		{
			const int frame = ::GetSystemMetrics(SM_CXSIZEFRAME);
			const int pad = ::GetSystemMetrics(SM_CXPADDEDBORDER);
			const int b = frame + pad;
			if (b > 0)
			{
				borderL = b;
				borderR = b;
				borderB = b;
			}
		}
	}
}
#endif

void CPythonApplication::OnCameraUpdate()
{
	if ( m_pyBackground.IsMapReady() )
	{
		CCamera* pkCameraMgr = CCameraManager::Instance().GetCurrentCamera();
		if (pkCameraMgr)
			pkCameraMgr->Update();
	}
}

void CPythonApplication::OnUIUpdate()
{
	PROFILE_SCOPE(PROF_PYTHON_UI_UPDATE);
#ifdef ENABLE_DEBUG_OVERLAY
	UiPerfDiag::BeginUpdate();
#endif
	UI::CWindowManager& rkUIMgr=UI::CWindowManager::Instance();
	rkUIMgr.Update();
#ifdef ENABLE_DEBUG_OVERLAY
	UiPerfDiag::EndUpdate();
#endif
}

void CPythonApplication::OnUIRender()
{
	PROFILE_SET_DRAW_CATEGORY(PROF_DRAW_UI);
#ifdef ENABLE_DEBUG_OVERLAY
	UiPerfDiag::BeginRender();
#endif
	UI::CWindowManager& rkUIMgr=UI::CWindowManager::Instance();
	rkUIMgr.Render();
#ifdef ENABLE_DEBUG_OVERLAY
	UiPerfDiag::EndRender();
#endif
}

void CPythonApplication::OnSizeChange(int width, int height)
{
	static bool s_bInOnSizeChange = false;
	if (s_bInOnSizeChange)
		return;

#ifdef ENABLE_UI_SCALE_DEBUG
	TraceError("[UIScale][App] OnSizeChange enter req=%dx%d cached=%ux%u minimized=%d inSizeMove=%d windowed=%d",
		width, height, m_dwWidth, m_dwHeight, m_isMinimizedWnd ? 1 : 0, m_bInSizeMove ? 1 : 0, m_isWindowed ? 1 : 0);
#endif
	HANG_NOTE("Size", "OnSizeChange enter %dx%d minimized=%d", width, height, m_isMinimizedWnd ? 1 : 0);

	if (width <= 0 || height <= 0)
	{
#ifdef ENABLE_UI_SCALE_DEBUG
		TraceError("[UIScale][App] OnSizeChange ABORT invalid size");
#endif
		return;
	}

	if (m_isMinimizedWnd)
	{
#ifdef ENABLE_UI_SCALE_DEBUG
		TraceError("[UIScale][App] OnSizeChange ABORT minimized");
#endif
		return;
	}

	// During live border-drag Windows stretches the old backbuffer.
	// Full sync runs on WM_EXITSIZEMOVE (flag cleared before this call).
	if (m_bInSizeMove)
	{
#ifdef ENABLE_UI_SCALE_DEBUG
		TraceError("[UIScale][App] OnSizeChange DEFER (inSizeMove) — wait EXITSIZEMOVE");
#endif
		return;
	}

	// AdjustSize during Create() fires WM_SIZE before CreateDevice.
	// STATEMANAGER singleton does not exist yet — Instance() would crash.
	if (!CStateManager::InstancePtr() || !CStateManager::InstancePtr()->GetDevice())
	{
#ifdef ENABLE_UI_SCALE_DEBUG
		TraceError("[UIScale][App] OnSizeChange SKIP (no D3D/StateManager yet) req=%dx%d", width, height);
#endif
		return;
	}

	if ((DWORD)width == m_dwWidth && (DWORD)height == m_dwHeight)
	{
#ifdef ENABLE_UI_SCALE_DEBUG
		TraceError("[UIScale][App] OnSizeChange same size — still ResizeUI for chrome re-anchor");
#endif
		// Maximize/restore can keep cached size while UI chrome (chat) is still on old Y.
		m_pyNetworkStream.ResizeUI();
#ifdef ENABLE_UI_SCALE
		UI::CWindowManager::Instance().HideRogueLetterboxBars();
#endif
		return;
	}

#ifdef ENABLE_FIX_MOBS_LAG
	// After many channel warps device can be SKIP/broken; reset before resize.
	{
		HANG_SCOPE("Size.CheckDevice");
		const int deviceState = CheckDeviceState();
		if (deviceState == DEVICE_STATE_FALSE)
		{
			HANG_NOTE("Size", "ABORT device FALSE");
			TraceError("OnSizeChange: CheckDeviceState FALSE — skip resize %dx%d", width, height);
			return;
		}
	}
#endif

	s_bInOnSizeChange = true;

	const DWORD oldDwW = m_dwWidth;
	const DWORD oldDwH = m_dwHeight;

	m_dwWidth = (DWORD)width;
	m_dwHeight = (DWORD)height;

#ifdef ENABLE_WINDOW_RESIZE
	// Maximize on 2K/4K often exceeds metin2.cfg WIDTH/HEIGHT ceiling — raise it
	// so next launch does not clamp WINDOW_CLIENT back to 1080p (letterboxed loading).
	if ((DWORD)width > m_dwResizeMaxWidth)
		m_dwResizeMaxWidth = (DWORD)width;
	if ((DWORD)height > m_dwResizeMaxHeight)
		m_dwResizeMaxHeight = (DWORD)height;
#endif

	// Origins OnSizeChange:
	//   ChangeDeviceSize -> CWindowManager::Resize -> NetworkStream::ResizeUI -> WIDTH/HEIGHT settings
	if (!ChangeDeviceSize(width, height))
	{
		m_dwWidth = oldDwW;
		m_dwHeight = oldDwH;
		TraceError("OnSizeChange: ChangeDeviceSize failed; rolled back cached size to %ux%u", oldDwW, oldDwH);
		s_bInOnSizeChange = false;
		return;
	}

	UI::CWindowManager& rkWndMgr = UI::CWindowManager::Instance();
#ifdef ENABLE_UI_SCALE
	const long oldLogicalW = rkWndMgr.GetScreenWidth();
	const long oldLogicalH = rkWndMgr.GetScreenHeight();
#ifdef ENABLE_UI_SCALE_DEBUG
	{
		long hres = 0, vres = 0;
		UINT bbW = 0, bbH = 0;
		rkWndMgr.GetResolution(hres, vres);
		CGraphicBase::GetBackBufferSize(&bbW, &bbH);
		TraceError("[UIScale][App] before Resize physicalWas=%ldx%ld scale=%.3f logical=%ldx%ld hres=%ld vres=%ld bb=%ux%u bbMax=%ux%u",
			rkWndMgr.GetPhysicalWidth(), rkWndMgr.GetPhysicalHeight(), rkWndMgr.GetUIScale(),
			oldLogicalW, oldLogicalH,
			hres, vres, bbW, bbH,
			m_dwResizeMaxWidth, m_dwResizeMaxHeight);
	}
#endif
	rkWndMgr.Resize(width, height);

	// Physical client resize only (not SetUIScale): keep absolute UI on screen.
	{
		const long newLogicalW = rkWndMgr.GetScreenWidth();
		const long newLogicalH = rkWndMgr.GetScreenHeight();
		if (oldLogicalW != newLogicalW || oldLogicalH != newLogicalH)
			rkWndMgr.RemapTopLevelWindowsForUIScale(oldLogicalW, oldLogicalH, newLogicalW, newLogicalH);
	}
#ifdef ENABLE_UI_SCALE_DEBUG
	{
		long hres = 0, vres = 0;
		UINT bbW = 0, bbH = 0;
		rkWndMgr.GetResolution(hres, vres);
		CGraphicBase::GetBackBufferSize(&bbW, &bbH);
		TraceError("[UIScale][App] after Resize physical=%ldx%ld scale=%.3f logical=%ldx%ld hres=%ld vres=%ld bb=%ux%u",
			rkWndMgr.GetPhysicalWidth(), rkWndMgr.GetPhysicalHeight(), rkWndMgr.GetUIScale(),
			rkWndMgr.GetScreenWidth(), rkWndMgr.GetScreenHeight(),
			hres, vres, bbW, bbH);
	}
#endif
#else
	rkWndMgr.SetResolution(width, height);
	rkWndMgr.SetScreenSize(width, height);
#endif

	m_pyNetworkStream.ResizeUI();

#ifdef ENABLE_UI_SCALE
	// Kill anonymous full-width black slabs that Remap may have left / already had on screen.
	rkWndMgr.HideRogueLetterboxBars();
#endif

	// Force perspective / aspect to match new client size immediately
	// (UpdateGame also does this each frame, but first render after resize
	// can still use a stale FOV aspect → wrong TextTail / stretch look).
	{
		float fAspect = rkWndMgr.GetAspect();
		float fFOV = CPythonSystem::Instance().GetFOVLevel();
		float fFarClip = m_pyBackground.GetFarClip();
		if (fFarClip < 1000.0f)
			fFarClip = 50000.0f;
		m_pyGraphic.SetPerspective(fFOV, fAspect, ComputeGameNearClip(), fFarClip);
	}

#ifdef ENABLE_UI_SCALE_DEBUG
	TraceError("[UIScale][App] OnSizeChange DONE %dx%d (old %ux%u) aspect=%.3f",
		width, height, oldDwW, oldDwH, rkWndMgr.GetAspect());
#endif
	HANG_NOTE("Size", "OnSizeChange DONE %dx%d", width, height);

	// Do NOT write WIDTH/HEIGHT back to config on every resize.
	// metin2.cfg resolution is the resize MAX ceiling (see WM_GETMINMAXINFO).
#ifdef ENABLE_WINDOW_RESIZE
	// Remember last windowed client size (separate WINDOW_CLIENT_* keys).
	if (m_isWindowed)
		PersistWindowedClientSize(false);
#endif

	s_bInOnSizeChange = false;
}

#ifdef ENABLE_WINDOW_RESIZE
void CPythonApplication::PersistWindowedClientSize(bool bWriteFile)
{
	int w = 0;
	int h = 0;

	if (!m_isWindowed && m_bHasPreFullscreenRestore)
	{
		w = m_iPreFullscreenClientW;
		h = m_iPreFullscreenClientH;
	}
	else
	{
		HWND hWnd = GetWindowHandle();
		if (hWnd && ::IsWindow(hWnd))
		{
			RECT rcClient;
			::GetClientRect(hWnd, &rcClient);
			w = (int)(rcClient.right - rcClient.left);
			h = (int)(rcClient.bottom - rcClient.top);
		}
		if (w <= 0 || h <= 0)
		{
			w = (int)m_dwWidth;
			h = (int)m_dwHeight;
		}
	}

	if (w < (int)RESIZE_MIN_WIDTH)
		w = (int)RESIZE_MIN_WIDTH;
	if (h < (int)RESIZE_MIN_HEIGHT)
		h = (int)RESIZE_MIN_HEIGHT;

	CPythonSystem::Instance().SetWindowClientSize((DWORD)w, (DWORD)h);
	if (bWriteFile)
		CPythonSystem::Instance().SaveConfig();
}
#endif

#ifdef ENABLE_WINDOW_RESIZE
bool CPythonApplication::GetWindowedWorkAreaFrame(int* pX, int* pY, int* pOuterW, int* pOuterH) const
{
	if (!pX || !pY || !pOuterW || !pOuterH)
		return false;

	HWND hWnd = const_cast<CPythonApplication*>(this)->GetWindowHandle();
	if (!hWnd || !::IsWindow(hWnd))
		return false;

	HMONITOR hMon = ::MonitorFromWindow(hWnd, MONITOR_DEFAULTTONEAREST);
	MONITORINFO mi;
	memset(&mi, 0, sizeof(mi));
	mi.cbSize = sizeof(mi);
	if (!::GetMonitorInfo(hMon, &mi))
		return false;

	int borderL = 0, borderT = 0, borderR = 0, borderB = 0;
	GetDwmInvisibleBorders(hWnd, borderL, borderT, borderR, borderB);

	const RECT& wa = mi.rcWork;
	*pX = (int)wa.left - borderL;
	*pY = (int)wa.top - borderT;
	*pOuterW = (int)(wa.right - wa.left) + borderL + borderR;
	*pOuterH = (int)(wa.bottom - wa.top) + borderT + borderB;
	return true;
}

bool CPythonApplication::ApplyWindowedWorkAreaMaximize(bool bShow)
{
	HWND hWnd = GetWindowHandle();
	if (!hWnd || !::IsWindow(hWnd))
		return false;

	int x = 0, y = 0, outerW = 0, outerH = 0;
	if (!GetWindowedWorkAreaFrame(&x, &y, &outerW, &outerH))
		return false;

	const LONG style = ::GetWindowLong(hWnd, GWL_STYLE);
	::SetWindowLong(hWnd, GWL_STYLE, style | WS_MAXIMIZE);

	UINT flags = SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED;
	if (!bShow)
		flags |= SWP_NOREDRAW;

	::SetWindowPos(hWnd, NULL, x, y, outerW, outerH, flags);

	// Mark restore-to-maximized so Hide -> later Show nu pierde starea (fara flash la Create).
	WINDOWPLACEMENT wp;
	memset(&wp, 0, sizeof(wp));
	wp.length = sizeof(wp);
	if (::GetWindowPlacement(hWnd, &wp))
	{
		wp.flags |= WPF_RESTORETOMAXIMIZED;
		wp.showCmd = bShow ? SW_SHOWMAXIMIZED : SW_HIDE;
		::SetWindowPlacement(hWnd, &wp);
	}

	if (bShow)
		::ShowWindow(hWnd, SW_SHOWMAXIMIZED);
	else
		::ShowWindow(hWnd, SW_HIDE);

	m_bWindowedAtFitMax = true;
	return true;
}

bool CPythonApplication::GetWindowedFitClientSize(int* pOutW, int* pOutH) const
{
	if (!pOutW || !pOutH)
		return false;

	int fitW = (int)m_dwResizeMaxWidth;
	int fitH = (int)m_dwResizeMaxHeight;
	if (fitW < (int)RESIZE_MIN_WIDTH)
		fitW = (int)RESIZE_MIN_WIDTH;
	if (fitH < (int)RESIZE_MIN_HEIGHT)
		fitH = (int)RESIZE_MIN_HEIGHT;

	HWND hWnd = const_cast<CPythonApplication*>(this)->GetWindowHandle();
	if (hWnd && ::IsWindow(hWnd))
	{
		int frameX = 0, frameY = 0, outerW = 0, outerH = 0;
		if (GetWindowedWorkAreaFrame(&frameX, &frameY, &outerW, &outerH))
		{
			const DWORD style = (DWORD)::GetWindowLong(hWnd, GWL_STYLE);
			const DWORD exStyle = (DWORD)::GetWindowLong(hWnd, GWL_EXSTYLE);
			const BOOL hasMenu = ::GetMenu(hWnd) != NULL;

			RECT rcPad = { 0, 0, 0, 0 };
			::AdjustWindowRectEx(&rcPad, style, hasMenu, exStyle);
			const int chromeW = (int)(rcPad.right - rcPad.left);
			const int chromeH = (int)(rcPad.bottom - rcPad.top);

			int waClientW = outerW - chromeW;
			int waClientH = outerH - chromeH;
			if (waClientW < (int)RESIZE_MIN_WIDTH)
				waClientW = (int)RESIZE_MIN_WIDTH;
			if (waClientH < (int)RESIZE_MIN_HEIGHT)
				waClientH = (int)RESIZE_MIN_HEIGHT;

			if (fitW > waClientW)
				fitW = waClientW;
			if (fitH > waClientH)
				fitH = waClientH;
		}
	}

	*pOutW = fitW;
	*pOutH = fitH;
	return true;
}

void CPythonApplication::ToggleWindowedClientSize()
{
	if (!m_isWindowed)
		return;

	HWND hWnd = GetWindowHandle();
	if (!hWnd || !::IsWindow(hWnd))
		return;

	const bool wasZoomed = (::IsZoomed(hWnd) != FALSE);

	RECT rcClient;
	::GetClientRect(hWnd, &rcClient);
	const int curW = (int)(rcClient.right - rcClient.left);
	const int curH = (int)(rcClient.bottom - rcClient.top);
	if (!wasZoomed && (curW <= 0 || curH <= 0))
		return;

	int fitW = 0, fitH = 0;
	GetWindowedFitClientSize(&fitW, &fitH);

	const int minW = (int)RESIZE_MIN_WIDTH;
	const int minH = (int)RESIZE_MIN_HEIGHT;

	// Prefer explicit toggle flag; also detect "already fitted" / Win32-zoomed.
	const int kTol = 24;
	const bool sizeNearFit = (curW >= fitW - kTol && curH >= fitH - kTol);
	const bool atMax = wasZoomed || m_bWindowedAtFitMax || sizeNearFit;

	m_bWindowedAtFitMax = !atMax;

	if (!atMax)
	{
		// Origins-style: real Win32 maximize — no 1-2px thick-frame gap around client.
		// GETMINMAXINFO keeps it on work area (taskbar visible).
#ifdef ENABLE_UI_SCALE_DEBUG
		TraceError("[UIScale][Wnd] ToggleWindowedClientSize -> SW_MAXIMIZE (cur=%dx%d fit=%dx%d)",
			curW, curH, fitW, fitH);
#endif
		::ShowWindow(hWnd, SW_MAXIMIZE);

		// Do not rely only on WM_SIZE — force device + chrome re-anchor (chat/expand).
		RECT rcMax;
		::GetClientRect(hWnd, &rcMax);
		const int maxW = (int)(rcMax.right - rcMax.left);
		const int maxH = (int)(rcMax.bottom - rcMax.top);
		if (maxW > 0 && maxH > 0)
			OnSizeChange(maxW, maxH);
		return;
	}

	// Restore to 800x600
	if (wasZoomed)
		::ShowWindow(hWnd, SW_RESTORE);

	const DWORD style = (DWORD)::GetWindowLong(hWnd, GWL_STYLE);
	const DWORD exStyle = (DWORD)::GetWindowLong(hWnd, GWL_EXSTYLE);
	const BOOL hasMenu = ::GetMenu(hWnd) != NULL;

	RECT rc = { 0, 0, (LONG)minW, (LONG)minH };
	::AdjustWindowRectEx(&rc, style, hasMenu, exStyle);
	const int outerW = (int)(rc.right - rc.left);
	const int outerH = (int)(rc.bottom - rc.top);

	RECT rcWnd;
	::GetWindowRect(hWnd, &rcWnd);
	int x = (int)rcWnd.left;
	int y = (int)rcWnd.top;

	HMONITOR hMon = ::MonitorFromWindow(hWnd, MONITOR_DEFAULTTONEAREST);
	MONITORINFO mi;
	memset(&mi, 0, sizeof(mi));
	mi.cbSize = sizeof(mi);
	if (::GetMonitorInfo(hMon, &mi))
	{
		const RECT& wa = mi.rcWork;
		if (x + outerW > wa.right)
			x = (int)wa.right - outerW;
		if (y + outerH > wa.bottom)
			y = (int)wa.bottom - outerH;
		if (x < wa.left)
			x = (int)wa.left;
		if (y < wa.top)
			y = (int)wa.top;
	}

#ifdef ENABLE_UI_SCALE_DEBUG
	TraceError("[UIScale][Wnd] ToggleWindowedClientSize -> restore %dx%d outer=%dx%d@%d,%d",
		minW, minH, outerW, outerH, x, y);
#endif

	::SetWindowPos(hWnd, NULL, x, y, outerW, outerH, SWP_NOZORDER | SWP_NOACTIVATE);
}

bool CPythonApplication::SetWindowedMode(bool bWindowed)
{
	HWND hWnd = GetWindowHandle();
	if (!hWnd || !::IsWindow(hWnd))
		return false;

	CPythonSystem::TConfig* pConfig = CPythonSystem::Instance().GetConfig();
	if (pConfig)
		pConfig->bWindowed = bWindowed ? true : false;
	CPythonSystem::Instance().SaveConfig();

	if (bWindowed)
	{
		const DWORD style = WS_OVERLAPPEDWINDOW | WS_VISIBLE;
		::SetWindowLong(hWnd, GWL_STYLE, (LONG)style);
		::SetWindowPos(hWnd, NULL, 0, 0, 0, 0,
			SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED | SWP_SHOWWINDOW);

		m_isWindowed = true;

		const bool restoreMax = m_bHasPreFullscreenRestore && m_bPreFullscreenMaximized;
		int restoreW = m_bHasPreFullscreenRestore ? m_iPreFullscreenClientW : (int)m_dwWidth;
		int restoreH = m_bHasPreFullscreenRestore ? m_iPreFullscreenClientH : (int)m_dwHeight;
		int restoreX = m_bHasPreFullscreenRestore ? m_iPreFullscreenX : 0;
		int restoreY = m_bHasPreFullscreenRestore ? m_iPreFullscreenY : 0;

		if (restoreW < (int)RESIZE_MIN_WIDTH)
			restoreW = (int)RESIZE_MIN_WIDTH;
		if (restoreH < (int)RESIZE_MIN_HEIGHT)
			restoreH = (int)RESIZE_MIN_HEIGHT;

		if (restoreMax)
		{
			m_bWindowedAtFitMax = true;
			if (!ApplyWindowedWorkAreaMaximize(true))
			{
				AdjustSize(restoreW, restoreH);
				::ShowWindow(hWnd, SW_SHOW);
			}
		}
		else
		{
			m_bWindowedAtFitMax = false;
			if (::IsZoomed(hWnd))
				::ShowWindow(hWnd, SW_RESTORE);

			const DWORD curStyle = (DWORD)::GetWindowLong(hWnd, GWL_STYLE);
			const DWORD exStyle = (DWORD)::GetWindowLong(hWnd, GWL_EXSTYLE);
			const BOOL hasMenu = ::GetMenu(hWnd) != NULL;

			RECT rc = { 0, 0, (LONG)restoreW, (LONG)restoreH };
			::AdjustWindowRectEx(&rc, curStyle, hasMenu, exStyle);
			const int outerW = (int)(rc.right - rc.left);
			const int outerH = (int)(rc.bottom - rc.top);

			HMONITOR hMon = ::MonitorFromWindow(hWnd, MONITOR_DEFAULTTONEAREST);
			MONITORINFO mi;
			memset(&mi, 0, sizeof(mi));
			mi.cbSize = sizeof(mi);
			if (::GetMonitorInfo(hMon, &mi))
			{
				const RECT& wa = mi.rcWork;
				if (!m_bHasPreFullscreenRestore)
				{
					restoreX = (int)wa.left + ((int)(wa.right - wa.left) - outerW) / 2;
					restoreY = (int)wa.top + ((int)(wa.bottom - wa.top) - outerH) / 2;
				}
				if (restoreX + outerW > wa.right)
					restoreX = (int)wa.right - outerW;
				if (restoreY + outerH > wa.bottom)
					restoreY = (int)wa.bottom - outerH;
				if (restoreX < wa.left)
					restoreX = (int)wa.left;
				if (restoreY < wa.top)
					restoreY = (int)wa.top;
			}

			::SetWindowPos(hWnd, NULL, restoreX, restoreY, outerW, outerH,
				SWP_NOZORDER | SWP_SHOWWINDOW);
			AdjustSize(restoreW, restoreH);
		}

		RECT rcClient;
		::GetClientRect(hWnd, &rcClient);
		const int cw = (int)(rcClient.right - rcClient.left);
		const int ch = (int)(rcClient.bottom - rcClient.top);
		if (cw > 0 && ch > 0)
			OnSizeChange(cw, ch);

		PersistWindowedClientSize(false);
	}
	else
	{
		// Salveaza size/pos windowed INAINTE de restore/fullscreen.
		{
			const bool wasZoomed = (::IsZoomed(hWnd) != FALSE);
			RECT rcClient;
			::GetClientRect(hWnd, &rcClient);
			const int curW = (int)(rcClient.right - rcClient.left);
			const int curH = (int)(rcClient.bottom - rcClient.top);

			RECT rcWnd;
			::GetWindowRect(hWnd, &rcWnd);

			m_bPreFullscreenMaximized = wasZoomed || m_bWindowedAtFitMax;
			m_iPreFullscreenClientW = (curW > 0) ? curW : (int)m_dwWidth;
			m_iPreFullscreenClientH = (curH > 0) ? curH : (int)m_dwHeight;
			m_iPreFullscreenX = (int)rcWnd.left;
			m_iPreFullscreenY = (int)rcWnd.top;
			m_bHasPreFullscreenRestore = true;

			// Keep last windowed size in cfg even while fullscreen.
			CPythonSystem::Instance().SetWindowClientSize(
				(DWORD)m_iPreFullscreenClientW, (DWORD)m_iPreFullscreenClientH);
		}

		// Borderless fullscreen pe monitorul curent (fara ChangeDisplaySettings).
		HMONITOR hMon = ::MonitorFromWindow(hWnd, MONITOR_DEFAULTTONEAREST);
		MONITORINFO mi;
		memset(&mi, 0, sizeof(mi));
		mi.cbSize = sizeof(mi);
		if (!::GetMonitorInfo(hMon, &mi))
			return false;

		const int monW = (int)(mi.rcMonitor.right - mi.rcMonitor.left);
		const int monH = (int)(mi.rcMonitor.bottom - mi.rcMonitor.top);

		if (::IsZoomed(hWnd))
			::ShowWindow(hWnd, SW_RESTORE);

		const DWORD style = WS_POPUP | WS_VISIBLE;
		::SetWindowLong(hWnd, GWL_STYLE, (LONG)style);
		::SetWindowPos(hWnd, HWND_TOP,
			(int)mi.rcMonitor.left, (int)mi.rcMonitor.top, monW, monH,
			SWP_FRAMECHANGED | SWP_SHOWWINDOW);

		m_isWindowed = false;
		m_bWindowedAtFitMax = false;

		if (monW > 0 && monH > 0)
			OnSizeChange(monW, monH);
	}

	return true;
}
#endif

bool CPythonApplication::ChangeDeviceSize(int width, int height)
{
	if (width <= 0 || height <= 0)
		return false;

	if (!CStateManager::InstancePtr() || !CStateManager::InstancePtr()->GetDevice())
	{
#ifdef ENABLE_UI_SCALE_DEBUG
		TraceError("[UIScale][App] ChangeDeviceSize SKIP (no D3D/StateManager) %dx%d", width, height);
#endif
		return false;
	}

#ifdef ENABLE_UI_SCALE_DEBUG
	{
		UINT bbW = 0, bbH = 0;
		CGraphicBase::GetBackBufferSize(&bbW, &bbH);
		TraceError("[UIScale][App] ChangeDeviceSize %dx%d (bb before=%ux%u)", width, height, bbW, bbH);
	}
#endif

	// ResetEx invalidates D3DPOOL_DEFAULT render targets we own (shadow / water
	// reflection / inventory RT / outline / BL shaders). Release them first.
	//
	// DO NOT call CResourceManager::RestoreDeviceObjects() here — it Destroy+Create
	// every UI texture. Under D3D9Ex/DXVK that fails (pack reload) and crashes on
	// dxvk-queue. Normal UI textures survive ResizeBackBuffer without that call.

	m_pyBackground.ReleaseCharacterShadowTexture();
	m_kRenderTargetManager.ReleaseRenderTargetTextures();
#ifdef ENABLE_ENTITY_OUTLINE
	CEntityOutlineRenderer::Instance().ReleaseTextures();
#endif

	if (!m_grpDevice.ResizeBackBuffer((UINT)width, (UINT)height))
	{
		TraceError("ChangeDeviceSize: ResizeBackBuffer failed for %dx%d; recreating DEFAULT RTs on old size",
			width, height);
		m_pyBackground.CreateCharacterShadowTexture();
		m_kRenderTargetManager.CreateRenderTargetTextures();
#ifdef ENABLE_ENTITY_OUTLINE
		CEntityOutlineRenderer::Instance().CreateTextures();
#endif
		return false;
	}

	m_pyBackground.CreateCharacterShadowTexture();
	m_kRenderTargetManager.CreateRenderTargetTextures();
#ifdef ENABLE_ENTITY_OUTLINE
	CEntityOutlineRenderer::Instance().CreateTextures();
#endif

#ifdef ENABLE_UI_SCALE_DEBUG
	{
		UINT bbW = 0, bbH = 0;
		CGraphicBase::GetBackBufferSize(&bbW, &bbH);
		TraceError("[UIScale][App] ChangeDeviceSize OK bb after=%ux%u (DEFAULT RTs recreated, no RestoreDeviceObjects)", bbW, bbH);
	}
#endif

	return true;
}

void CPythonApplication::OnMouseMiddleButtonDown(int x, int y)
{
	CCameraManager& rkCmrMgr=CCameraManager::Instance();
	CCamera* pkCmrCur=rkCmrMgr.GetCurrentCamera();
	if (pkCmrCur)
		pkCmrCur->BeginDrag(x, y);

	if ( !m_pyBackground.IsMapReady() )
		return;

	SetCursorNum(CAMERA_ROTATE);
	if ( CURSOR_MODE_HARDWARE == GetCursorMode())
		SetCursorVisible(FALSE, true);
}

void CPythonApplication::OnMouseMiddleButtonUp(int x, int y)
{
	CCameraManager& rkCmrMgr=CCameraManager::Instance();
	CCamera* pkCmrCur=rkCmrMgr.GetCurrentCamera();
	if (pkCmrCur)
		pkCmrCur->EndDrag();

	if ( !m_pyBackground.IsMapReady() )
		return;

	SetCursorNum(NORMAL);
	if ( CURSOR_MODE_HARDWARE == GetCursorMode())
		SetCursorVisible(TRUE);
}

/*
void CPythonApplication::OnMouseWheel(int nLen)
{
	CCameraManager& rkCmrMgr=CCameraManager::Instance();
	CCamera* pkCmrCur=rkCmrMgr.GetCurrentCamera();
	if (pkCmrCur)
		pkCmrCur->Wheel(nLen);
}*/

void CPythonApplication::OnMouseWheel(int nLen)
{
#ifdef ENABLE_UI_DEBUGGER
	if (CUIDebugger::Instance().IsDebugger())
	{
		CUIDebugger::Instance().OnMouseWheel(nLen);
		return;
	}
#endif

    if (!(UI::CWindowManager::Instance().RunMouseWheelEvent(nLen)))
    {
        CCameraManager& rkCmrMgr = CCameraManager::Instance();
        CCamera* pkCmrCur = rkCmrMgr.GetCurrentCamera();
        if (pkCmrCur)
            pkCmrCur->Wheel(nLen);
    }
}

void CPythonApplication::OnMouseMove(int x, int y)
{
#ifdef ENABLE_UI_DEBUGGER
	if (CUIDebugger::Instance().IsDebugger())
	{
		UiDebugger_RunMouseMove(x, y);
		return;
	}
#endif

#ifdef ENABLE_DEBUG_OVERLAY
	if (CDebugOverlay::Instance().OnMouseMove(x, y))
		return;
#endif

	CCameraManager& rkCmrMgr=CCameraManager::Instance();
	CCamera* pkCmrCur=rkCmrMgr.GetCurrentCamera();

	POINT Point;
	if (pkCmrCur)
	{
		if ( CPythonBackground::Instance().IsMapReady() && pkCmrCur->Drag(x, y, &Point) )
		{
			x = Point.x;
			y = Point.y;
			ClientToScreen(m_hWnd, &Point);

			SetCursorPos(Point.x, Point.y);
		}
	}

	RECT rcWnd;
	GetClientRect(&rcWnd);

	UI::CWindowManager& rkWndMgr=UI::CWindowManager::Instance();
	rkWndMgr.SetResolution(rcWnd.right-rcWnd.left, rcWnd.bottom-rcWnd.top);

	rkWndMgr.RunMouseMove(x, y);
}

void CPythonApplication::OnMouseLeftButtonDown(int x, int y)
{
#ifdef ENABLE_UI_DEBUGGER
	if (CUIDebugger::Instance().IsDebugger())
	{
		UiDebugger_RunMouseLeftDown(x, y);
		return;
	}
#endif

#ifdef ENABLE_DEBUG_OVERLAY
	if (CDebugOverlay::Instance().OnMouseDown(x, y))
		return;
#endif

	UI::CWindowManager& rkWndMgr=UI::CWindowManager::Instance();
	rkWndMgr.RunMouseLeftButtonDown(x, y);
}

void CPythonApplication::OnMouseLeftButtonUp(int x, int y)
{
#ifdef ENABLE_UI_DEBUGGER
	if (CUIDebugger::Instance().IsDebugger())
	{
		UiDebugger_RunMouseLeftUp(x, y);
		return;
	}
#endif

#ifdef ENABLE_DEBUG_OVERLAY
	if (CDebugOverlay::Instance().OnMouseUp())
		return;
#endif

	UI::CWindowManager& rkWndMgr=UI::CWindowManager::Instance();
	rkWndMgr.RunMouseLeftButtonUp(x, y);
}

void CPythonApplication::OnMouseLeftButtonDoubleClick(int x, int y)
{
	UI::CWindowManager& rkWndMgr=UI::CWindowManager::Instance();
	rkWndMgr.RunMouseLeftButtonDown(x, y);
	rkWndMgr.RunMouseLeftButtonDoubleClick(x, y);
}

void CPythonApplication::OnMouseRightButtonDown(int x, int y)
{
	UI::CWindowManager& rkWndMgr=UI::CWindowManager::Instance();
	rkWndMgr.RunMouseRightButtonDown(x, y);
}

void CPythonApplication::OnMouseRightButtonUp(int x, int y)
{
	UI::CWindowManager& rkWndMgr=UI::CWindowManager::Instance();
	rkWndMgr.RunMouseRightButtonUp(x, y);
}

#ifdef ENABLE_MOUSEWHEEL_EVENT
bool CPythonApplication::OnMouseWheelScroll(long x, long y, short wDelta)
{
	UI::CWindowManager& rkWndMgr = UI::CWindowManager::Instance();
	return rkWndMgr.RunMouseWheelScroll(x, y, wDelta);
}
#endif 

void CPythonApplication::OnKeyDown(int iIndex)
{
#ifdef ENABLE_UI_DEBUGGER
	if (UiDebugger_HandleHotkey(iIndex, "OnKeyDown"))
		return;
#endif

#ifdef ENABLE_DEBUG_OVERLAY
	auto DebugHotkeyCtrlDown = []() -> bool
	{
		return CPythonApplication::Instance().IsPressed(DIK_LCONTROL)
			|| CPythonApplication::Instance().IsPressed(DIK_RCONTROL)
			|| (GetAsyncKeyState(VK_CONTROL) & 0x8000) != 0
			|| (GetAsyncKeyState(VK_LCONTROL) & 0x8000) != 0
			|| (GetAsyncKeyState(VK_RCONTROL) & 0x8000) != 0;
	};
	auto DebugHotkeyShiftDown = []() -> bool
	{
		return CPythonApplication::Instance().IsPressed(DIK_LSHIFT)
			|| CPythonApplication::Instance().IsPressed(DIK_RSHIFT)
			|| (GetAsyncKeyState(VK_SHIFT) & 0x8000) != 0;
	};
	auto DebugHotkeyAltDown = []() -> bool
	{
		return CPythonApplication::Instance().IsPressed(DIK_LMENU)
			|| CPythonApplication::Instance().IsPressed(DIK_RMENU)
			|| (GetAsyncKeyState(VK_MENU) & 0x8000) != 0;
	};

	if (iIndex == DIK_F6)
	{
#ifdef ENABLE_RENDER_PROFILE
		if (DebugHotkeyCtrlDown())
		{
			CRenderProfiler::Instance().Toggle();
			return;
		}
#endif
		CDebugOverlay::Instance().Toggle();
		return;
	}
	if (iIndex == DIK_F7)
	{
		// F7 = CSM overlay + csm_debug.txt | Ctrl+F7 = cycle viz
		if (DebugHotkeyCtrlDown())
			CsmDebugCycleMode();
		else
			CsmDebugToggleOverlay();
		return;
	}
	if (iIndex == DIK_F8)
	{
		const bool bCtrl = DebugHotkeyCtrlDown();
		const bool bShift = DebugHotkeyShiftDown();
		const bool bAlt = DebugHotkeyAltDown();

		// Shift+F8 = MOB | Alt+F8 = PLAYER | Ctrl+Shift+F8 = GRASS (legacy)
		if (bCtrl && bShift)
		{
			CGrassDebugOverlay::Instance().Toggle();
			return;
		}
#if defined(AETHERUM2_SYSTEM_GRAFIC) || defined(AET2_WATER_REFLECTION)
		// F8 = water overlay + water_debug.txt | Ctrl+F8 = cycle mode
		if (bCtrl)
		{
			WaterDebugCycleMode();
			return;
		}
		if (!bShift && !bAlt)
		{
			WaterDebugToggleOverlay();
			return;
		}
#endif
		if (bShift)
		{
			if (CPlayerTraceDebug::Instance().IsEnabled())
				CPlayerTraceDebug::Instance().Toggle();
			if (CGrassDebugOverlay::Instance().IsEnabled())
				CGrassDebugOverlay::Instance().Toggle();
			CMobTraceDebug::Instance().Toggle();
		}
		else if (bAlt)
		{
			if (CMobTraceDebug::Instance().IsEnabled())
				CMobTraceDebug::Instance().Toggle();
			if (CGrassDebugOverlay::Instance().IsEnabled())
				CGrassDebugOverlay::Instance().Toggle();
			CPlayerTraceDebug::Instance().Toggle();
		}
		return;
	}
	if (iIndex == DIK_F10)
	{
		// F10 = Grass + grass_debug.txt | Ctrl+F10 = UI Trace
		if (DebugHotkeyCtrlDown())
			CUiTraceDebug::Instance().Toggle();
		else
			CGrassDebugOverlay::Instance().Toggle();
		return;
	}
	if (iIndex == DIK_F9)
	{
		CDebugOverlay::Instance().ToggleGfxPerf();
		return;
	}
#endif

	UI::CWindowManager& rkWndMgr=UI::CWindowManager::Instance();

	if (DIK_ESCAPE == iIndex)
	{
		CPythonNetworkStream& rkInstance = CPythonNetworkStream::Instance();
		if (rkInstance.GetDirectEnterMode_IsWarp())
		{
			rkInstance.LogOutGame();
			return;
		}
		rkWndMgr.RunPressEscapeKey();
	}


	rkWndMgr.RunKeyDown(iIndex);
}

void CPythonApplication::OnKeyUp(int iIndex)
{
	UI::CWindowManager& rkWndMgr=UI::CWindowManager::Instance();
	rkWndMgr.RunKeyUp(iIndex);
}

void CPythonApplication::RunIMEUpdate()
{
	UI::CWindowManager& rkWndMgr=UI::CWindowManager::Instance();
	rkWndMgr.RunIMEUpdate();
}
void CPythonApplication::RunIMETabEvent()
{
	UI::CWindowManager& rkWndMgr=UI::CWindowManager::Instance();
	rkWndMgr.RunIMETabEvent();
}
void CPythonApplication::RunIMEReturnEvent()
{
	UI::CWindowManager& rkWndMgr=UI::CWindowManager::Instance();
	rkWndMgr.RunIMEReturnEvent();
}
void CPythonApplication::OnIMEKeyDown(int iIndex)
{
#ifdef ENABLE_UI_DEBUGGER
	if (UiDebugger_HandleHotkey(iIndex, "OnIMEKeyDown"))
		return;
#endif

	UI::CWindowManager& rkWndMgr=UI::CWindowManager::Instance();
	rkWndMgr.RunIMEKeyDown(iIndex);
}
/////////////////////////////

void CPythonApplication::RunIMEChangeCodePage()
{
	UI::CWindowManager& rkWndMgr=UI::CWindowManager::Instance();
	rkWndMgr.RunChangeCodePage();
}
void CPythonApplication::RunIMEOpenCandidateListEvent()
{
	UI::CWindowManager& rkWndMgr=UI::CWindowManager::Instance();
	rkWndMgr.RunOpenCandidate();
}
void CPythonApplication::RunIMECloseCandidateListEvent()
{
	UI::CWindowManager& rkWndMgr=UI::CWindowManager::Instance();
	rkWndMgr.RunCloseCandidate();
}
void CPythonApplication::RunIMEOpenReadingWndEvent()
{
	UI::CWindowManager& rkWndMgr=UI::CWindowManager::Instance();
	rkWndMgr.RunOpenReading();
}
void CPythonApplication::RunIMECloseReadingWndEvent()
{
	UI::CWindowManager& rkWndMgr=UI::CWindowManager::Instance();
	rkWndMgr.RunCloseReading();
}

/////////////////////////////
void CPythonApplication::RunPressExitKey()
{
	UI::CWindowManager& rkWndMgr=UI::CWindowManager::Instance();
	rkWndMgr.RunPressExitKey();
}

///////////////////////////////////////////////////////////////////////////////////////////////////
void CPythonApplication::OnMouseUpdate()
{
#ifdef _DEBUG
	if (!m_poMouseHandler)
	{
		//assert(!" CPythonApplication::OnMouseUpdate - Mouse handler has not set!");
		return;
	}
#endif _DEBUG

	UI::CWindowManager& rkWndMgr=UI::CWindowManager::Instance();
	long lx, ly;
	rkWndMgr.GetMousePosition(lx, ly);
	{
		PROFILE_SCOPE(PROF_PYTHON_UI_SCRIPT);
		PyCallClassMemberFunc(m_poMouseHandler, "Update", Py_BuildValue("(ii)", lx, ly));
	}
}

void CPythonApplication::OnMouseRender()
{
#ifdef _DEBUG
	if (!m_poMouseHandler)
	{
		//assert(!" CPythonApplication::OnMouseRender - Mouse handler has not set!");
		return;
	}
#endif _DEBUG

	{
		PROFILE_SCOPE(PROF_PYTHON_UI_SCRIPT);
		PyCallClassMemberFunc(m_poMouseHandler, "Render", Py_BuildValue("()"));
	}
}

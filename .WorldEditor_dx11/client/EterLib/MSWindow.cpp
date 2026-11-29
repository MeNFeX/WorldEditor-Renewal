#include "StdAfx.h"
#include "MsWindow.h"

#include <windowsx.h>

#ifdef ENABLE_WIN_DARKMODE
#include <dwmapi.h>
#pragma comment(lib, "dwmapi.lib")
#ifndef DWMWA_USE_IMMERSIVE_DARK_MODE
#define DWMWA_USE_IMMERSIVE_DARK_MODE 20
#endif
#ifndef DWMWA_USE_IMMERSIVE_DARK_MODE_OLD
#define DWMWA_USE_IMMERSIVE_DARK_MODE_OLD 19
#endif
static bool IsWindowsDarkModeEnabled()
{
	DWORD value = 1;
	DWORD size = sizeof(value);
	LONG result = RegGetValueA(
		HKEY_CURRENT_USER,
		"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
		"AppsUseLightTheme",
		RRF_RT_REG_DWORD,
		NULL,
		&value,
		&size
	);
	if (result != ERROR_SUCCESS)
		return false;
	return value == 0;
}
static void ApplyWindowTitleBarTheme(HWND hWnd)
{
	if (!hWnd)
		return;
	BOOL dark = IsWindowsDarkModeEnabled() ? TRUE : FALSE;
	HRESULT hr = DwmSetWindowAttribute(
		hWnd,
		DWMWA_USE_IMMERSIVE_DARK_MODE,
		&dark,
		sizeof(dark)
	);
	if (FAILED(hr))
	{
		DwmSetWindowAttribute(
			hWnd,
			DWMWA_USE_IMMERSIVE_DARK_MODE_OLD,
			&dark,
			sizeof(dark)
		);
	}
}
#endif

CMSWindow::TWindowClassSet CMSWindow::ms_stWCSet;
HINSTANCE CMSWindow::ms_hInstance = NULL;

LRESULT CALLBACK MSWindowProcedure(HWND hWnd, UINT uiMsg, WPARAM wParam, LPARAM lParam)
{
	CMSWindow * pWnd = (CMSWindow *) GetWindowLongPtr(hWnd, GWLP_USERDATA);

	if (pWnd)
		return pWnd->WindowProcedure(hWnd, uiMsg, wParam, lParam);

	return DefWindowProcW(hWnd, uiMsg, wParam, lParam);
}

LRESULT CMSWindow::WindowProcedure(HWND hWnd, UINT uiMsg, WPARAM wParam, LPARAM lParam)
{
	switch (uiMsg)
	{
#ifdef ENABLE_WIN_DARKMODE
		case WM_CREATE:
			ApplyWindowTitleBarTheme(hWnd);
			break;
#endif
		case WM_SIZE:
			OnSize(wParam, lParam);
#ifdef ENABLE_WIN_DARKMODE
			ApplyWindowTitleBarTheme(hWnd);
#endif
			break;

#ifdef ENABLE_WIN_DARKMODE
		case WM_SETTINGCHANGE:
			if (lParam && !lstrcmpiA((LPCSTR)lParam, "ImmersiveColorSet"))
				ApplyWindowTitleBarTheme(hWnd);
			break;
#endif

		case WM_ACTIVATEAPP:
			m_isActive = (wParam == WA_ACTIVE) || (wParam == WA_CLICKACTIVE);
			break;
	}

	return DefWindowProcW(hWnd, uiMsg, wParam, lParam);
}

void CMSWindow::OnSize(WPARAM wParam, LPARAM /*lParam*/)
{
	if (wParam == SIZE_MINIMIZED)
	{
		InvalidateRect(m_hWnd, NULL, true);
		m_isActive = false;
		m_isVisible = false;
	}
	else
	{
		// Visibility only; focus stays from WM_ACTIVATEAPP (avoid false "active" while another app is focused)
		m_isVisible = true;
	}
}

void CMSWindow::Destroy()
{
	if (!m_hWnd)
		return;

	if (IsWindow(m_hWnd))
		DestroyWindow(m_hWnd);

	m_hWnd = NULL;
	m_isVisible = false;
}

bool CMSWindow::Create(const char* c_szName, int brush, DWORD cs, DWORD ws, HICON hIcon, int iCursorResource)
{
	//assert(ms_hInstance != NULL);
	Destroy();

	const wchar_t* c_wszClassName = RegisterWindowClassW(cs, brush, MSWindowProcedure, hIcon, iCursorResource);

	// Convert window title to wide string
	wchar_t wszName[256] = {0};
	if (c_szName)
		MultiByteToWideChar(CP_ACP, 0, c_szName, -1, wszName, 256);

	m_hWnd = CreateWindowW(
						c_wszClassName,
						wszName,
						ws,
						0, 0, 0, 0,
						NULL,
						NULL,
						ms_hInstance,
						NULL);

	if (!m_hWnd)
		return false;

#ifdef ENABLE_WIN_DARKMODE
	ApplyWindowTitleBarTheme(m_hWnd);
#endif

	SetWindowLongPtr(m_hWnd, GWLP_USERDATA, (LONG_PTR) this);
	//DestroyWindow(ImmGetDefaultIMEWnd(m_hWnd));

	return true;
}

void CMSWindow::SetVisibleMode(bool isVisible)
{
	m_isVisible = isVisible;

	if (m_isVisible)
	{
#ifdef ENABLE_WINDOW_RESIZE
		// Preserve maximize across Hide/Show (startup preload stays hidden).
		WINDOWPLACEMENT wp;
		memset(&wp, 0, sizeof(wp));
		wp.length = sizeof(wp);
		const bool restoreMax = (::GetWindowPlacement(m_hWnd, &wp) && (wp.flags & WPF_RESTORETOMAXIMIZED));
		if (restoreMax || (m_hWnd && ::IsZoomed(m_hWnd)))
			ShowWindow(m_hWnd, SW_SHOWMAXIMIZED);
		else
#endif
			// Nu fura focusul de la alte ferestre (Explorer etc.) la pornire.
			ShowWindow(m_hWnd, SW_SHOWNOACTIVATE);

		// Windowed / overlapped: nu pune TOPMOST peste tot.
		// Exclusive fullscreen (WS_POPUP fara caption) pastreaza z-order setat de device.
		if (m_hWnd)
		{
			const LONG style = ::GetWindowLong(m_hWnd, GWL_STYLE);
			const bool exclusiveFs = ((style & WS_POPUP) != 0) && ((style & WS_CAPTION) == 0);
			if (!exclusiveFs)
			{
				SetWindowPos(m_hWnd, HWND_NOTOPMOST, 0, 0, 0, 0,
					SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
			}
		}
	}
	else
	{
		ShowWindow(m_hWnd, SW_HIDE);
	}
}

void CMSWindow::Show()
{
	m_isVisible = true;
#ifdef ENABLE_WINDOW_RESIZE
	WINDOWPLACEMENT wp;
	memset(&wp, 0, sizeof(wp));
	wp.length = sizeof(wp);
	const bool restoreMax = (::GetWindowPlacement(m_hWnd, &wp) && (wp.flags & WPF_RESTORETOMAXIMIZED));
	if (restoreMax || (m_hWnd && ::IsZoomed(m_hWnd)))
		ShowWindow(m_hWnd, SW_SHOWMAXIMIZED);
	else
#endif
		ShowWindow(m_hWnd, SW_SHOWNOACTIVATE);

	if (m_hWnd)
	{
		const LONG style = ::GetWindowLong(m_hWnd, GWL_STYLE);
		const bool exclusiveFs = ((style & WS_POPUP) != 0) && ((style & WS_CAPTION) == 0);
		if (!exclusiveFs)
		{
			SetWindowPos(m_hWnd, HWND_NOTOPMOST, 0, 0, 0, 0,
				SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
		}
	}
}

void CMSWindow::Hide()
{
	m_isVisible = false;
	ShowWindow(m_hWnd, SW_HIDE);
}

bool CMSWindow::IsVisible()
{
	return m_isVisible;
}

bool CMSWindow::IsActive() const
{
	return m_isActive;
}

HINSTANCE CMSWindow::GetInstance()
{
	return ms_hInstance;
}

HWND CMSWindow::GetWindowHandle()
{
	return m_hWnd;
}

int	CMSWindow::GetScreenWidth()
{
	return GetSystemMetrics(SM_CXSCREEN);
}

int	CMSWindow::GetScreenHeight()
{
	return GetSystemMetrics(SM_CYSCREEN);
}

void CMSWindow::GetWindowRect(RECT* prc)
{
	::GetWindowRect(m_hWnd, prc);
}


void CMSWindow::GetClientRect(RECT* prc)
{
	::GetClientRect(m_hWnd, prc);
}

void CMSWindow::GetMousePosition(POINT* ppt)
{
	GetCursorPos(ppt);
	ScreenToClient(m_hWnd, ppt);
}

void CMSWindow::SetPosition(int x, int y)
{
	SetWindowPos(m_hWnd, NULL, x, y, 0, 0, SWP_NOZORDER|SWP_NOSIZE);
}

void CMSWindow::SetCenterPosition()
{
	RECT rc;

	GetClientRect(&rc);

	int windowWidth = rc.right - rc.left;
	int windowHeight = rc.bottom - rc.top;

	SetPosition((GetScreenWidth()-windowWidth)/2, (GetScreenHeight()-windowHeight)/2);
}

void CMSWindow::AdjustSize(int width, int height)
{
	SetRect(&m_rect, 0, 0, width, height);

	AdjustWindowRectEx(&m_rect,
						GetWindowStyle(m_hWnd),
						GetMenu(m_hWnd ) != NULL,
						GetWindowExStyle(m_hWnd ) );

	MoveWindow
	(
		m_hWnd,
		0,
		0,
		m_rect.right - m_rect.left,
		m_rect.bottom - m_rect.top,
		FALSE
	);
}

void CMSWindow::SetText(const char* c_szText)
{
	SetWindowText(m_hWnd, c_szText);
}

void CMSWindow::SetSize(int width, int height)
{
	SetWindowPos(m_hWnd, NULL, 0, 0, width, height, SWP_NOZORDER|SWP_NOMOVE);
}

const char * CMSWindow::RegisterWindowClass(DWORD style, int brush, WNDPROC pfnWndProc, HICON hIcon, int iCursorResource)
{
	// Legacy ANSI version — kept for compatibility, delegates to Unicode version
	char szClassName[1024];
	sprintf(szClassName, "eter - s%x:b%x:p:%Ix", style, brush, (uintptr_t) pfnWndProc);

	TWindowClassSet::iterator f = ms_stWCSet.find((char*) szClassName);

	if (f != ms_stWCSet.end())
		return *f;

	const char* c_szStaticClassName = stl_static_string(szClassName).c_str();

	ms_stWCSet.insert((char * const) c_szStaticClassName);

	WNDCLASS wc;

	wc.style			= 0;
	wc.cbClsExtra		= 0;
	wc.cbWndExtra		= 0;
	wc.lpfnWndProc		= pfnWndProc;
	wc.hCursor			= LoadCursor(ms_hInstance, MAKEINTRESOURCE(iCursorResource));
	wc.hIcon			= hIcon ? hIcon : LoadIcon(ms_hInstance, IDI_APPLICATION);
	wc.hbrBackground	= (HBRUSH) GetStockObject(brush);
	wc.hInstance		= ms_hInstance;
	wc.lpszClassName	= c_szStaticClassName;
	wc.lpszMenuName		= "";

	if (!RegisterClass(&wc))
		return "";

	return c_szStaticClassName;
}

static std::wstring s_wszClassName; // persistent storage for wide class name

const wchar_t* CMSWindow::RegisterWindowClassW(DWORD style, int brush, WNDPROC pfnWndProc, HICON hIcon, int iCursorResource)
{
	wchar_t wszClassName[1024];
	swprintf(wszClassName, 1024, L"eter - s%x:b%x:p:%Ix", style, brush, (uintptr_t)pfnWndProc);

	s_wszClassName = wszClassName;

	WNDCLASSW wc = {};

	wc.style			= 0;
	wc.cbClsExtra		= 0;
	wc.cbWndExtra		= 0;
	wc.lpfnWndProc		= pfnWndProc;
	wc.hCursor			= LoadCursor(ms_hInstance, MAKEINTRESOURCE(iCursorResource));
	wc.hIcon			= hIcon ? hIcon : LoadIcon(ms_hInstance, IDI_APPLICATION);
	wc.hbrBackground	= (HBRUSH)GetStockObject(brush);
	wc.hInstance		= ms_hInstance;
	wc.lpszClassName	= s_wszClassName.c_str();
	wc.lpszMenuName		= L"";

	::RegisterClassW(&wc); // OK if already registered

	return s_wszClassName.c_str();
}

CMSWindow::CMSWindow()
{
	m_hWnd=NULL;
	m_isVisible=false;
}

CMSWindow::~CMSWindow()
{
}
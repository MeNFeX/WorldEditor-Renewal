#include "StdAfx.h"
#include "PythonApplication.h"
#include "../eterlib/Camera.h"
#include "../eterBase/Timer.h"

#include <winuser.h>
#ifdef ENABLE_BADGE_NOTIFICATION_MANAGER
#include "BadgeNotificationManager.h"
#endif

void CloseStartupLogo();

static int gs_nMouseCaptureRef = 0;

void CPythonApplication::SafeSetCapture()
{
	SetCapture(m_hWnd);
	gs_nMouseCaptureRef++;
}

void CPythonApplication::SafeReleaseCapture()
{
	gs_nMouseCaptureRef--;
	if (gs_nMouseCaptureRef==0)
		ReleaseCapture();
}

void CPythonApplication::__SetFullScreenWindow(HWND hWnd, DWORD dwWidth, DWORD dwHeight, DWORD dwBPP)
{
	DEVMODE DevMode;
	DevMode.dmSize = sizeof(DevMode);
	DevMode.dmBitsPerPel = dwBPP;
	DevMode.dmPelsWidth = dwWidth;
	DevMode.dmPelsHeight = dwHeight;
	DevMode.dmFields = DM_BITSPERPEL | DM_PELSWIDTH | DM_PELSHEIGHT;

	long Error = ChangeDisplaySettings(&DevMode, CDS_FULLSCREEN);
	if(Error == DISP_CHANGE_RESTART)
	{
		ChangeDisplaySettings(0,0);
	}
}

void CPythonApplication::__MinimizeFullScreenWindow(HWND hWnd, DWORD dwWidth, DWORD dwHeight)
{
	ChangeDisplaySettings(0, 0);
	SetWindowPos(hWnd, 0, 0, 0,
				 dwWidth,
				 dwHeight,
				 SWP_SHOWWINDOW);
	ShowWindow(hWnd, SW_MINIMIZE);
}

#ifdef ENABLE_DISCORD_STUFF
#define SWM_WEBSITE	WM_APP + 2
#define SWM_DISCORD	WM_APP + 3
#define SWM_FORUM	WM_APP + 4
#define SWM_ABOUT	WM_APP + 5
#define SWM_EXIT	WM_APP + 6

void ShowContextMenu(HWND hWnd)
{
	POINT pt;
	GetCursorPos(&pt);
	HMENU hMenu = CreatePopupMenu();
	if (hMenu)
	{
		InsertMenu(hMenu, -1, MF_BYPOSITION, SWM_WEBSITE, "Website");
		InsertMenu(hMenu, -1, MF_BYPOSITION, SWM_DISCORD, "Discord");
		InsertMenu(hMenu, -1, MF_BYPOSITION, SWM_FORUM, "Forum");
		InsertMenu(hMenu, -1, MF_BYPOSITION, SWM_ABOUT, "Minimize");
		InsertMenu(hMenu, -1, MF_BYPOSITION, SWM_EXIT, "Exit");
		SetForegroundWindow(hWnd);
		TrackPopupMenu(hMenu, TPM_BOTTOMALIGN, pt.x, pt.y, 0, hWnd, NULL);
		DestroyMenu(hMenu);
	}
}
#endif

LRESULT CPythonApplication::WindowProcedure(HWND hWnd, UINT uiMsg, WPARAM wParam, LPARAM lParam)
{
	const int c_DoubleClickTime = 300;
	const int c_DoubleClickBox = 5;
	static int s_xDownPosition = 0;
	static int s_yDownPosition = 0;

	switch (uiMsg)
	{
		case WM_SHOWWINDOW:
			if (wParam)
				CloseStartupLogo();
			break;
		case WM_ACTIVATEAPP:
			{
				m_isActivateWnd = (wParam == WA_ACTIVE) || (wParam == WA_CLICKACTIVE);

				if (m_isActivateWnd)
				{
					m_SoundManager.RestoreVolume();
#ifdef ENABLE_BADGE_NOTIFICATION_MANAGER
					static auto& badge_notification_manager = CBadgeNotificationManager::Instance();
					badge_notification_manager.ActivateApp();
#endif
#ifdef ENABLE_GLASS_TOOLTIP
					CGraphicBase::InvalidateUIGlass();
#endif
#ifdef ENABLE_FIX_MOBS_LAG
					ResetFrameSchedule();
					// Clear buffering skip so map FX don't stay "slow" for 3s after restore.
					m_dwBufSleepSkipTime = 0;
#ifdef ENABLE_ORIGINS_FPS_SYSTEM
					CTimer::Instance().ResetAdvanceClock();
#endif
					if (!m_isMinimizedWnd)
					{
						RestoreBackgroundViewDistanceFromSettings();
						CheckDeviceState();
					}
#endif
					//////////////////

					if (m_isWindowFullScreenEnable)
					{
						__SetFullScreenWindow(hWnd, m_dwWidth, m_dwHeight, m_pySystem.GetBPP());
					}
				}
				else
				{
					m_SoundManager.SaveVolume();
#ifdef ENABLE_GLASS_TOOLTIP
					CGraphicBase::InvalidateUIGlass();
#endif
					UI::CWindowManager::Instance().ClearMouseOver();

					//////////////////

				if (IsUserMovingMainWindow())
					SetUserMovingMainWindow(false);

					if (m_isWindowFullScreenEnable)
					{
						__MinimizeFullScreenWindow(hWnd, m_dwWidth, m_dwHeight);
					}
				}
			}
			break;

		case WM_INPUTLANGCHANGE:
			return CPythonIME::Instance().WMInputLanguage(hWnd, uiMsg, wParam, lParam);
			break;

		case WM_IME_STARTCOMPOSITION:
			return CPythonIME::Instance().WMStartComposition(hWnd, uiMsg, wParam, lParam);
			break;

		case WM_IME_COMPOSITION:
			return CPythonIME::Instance().WMComposition(hWnd, uiMsg, wParam, lParam);
			break;

		case WM_IME_ENDCOMPOSITION:
			return CPythonIME::Instance().WMEndComposition(hWnd, uiMsg, wParam, lParam);
			break;

		case WM_IME_NOTIFY:
			return CPythonIME::Instance().WMNotify(hWnd, uiMsg, wParam, lParam);
			break;

		case WM_IME_SETCONTEXT:
			lParam &= ~(ISC_SHOWUICOMPOSITIONWINDOW | ISC_SHOWUIALLCANDIDATEWINDOW);
			break;

		case WM_CHAR:
			return CPythonIME::Instance().WMChar(hWnd, uiMsg, wParam, lParam);
			break;

		case WM_KEYDOWN:
		{
			if (wParam == VK_ESCAPE && IsUserMovingMainWindow())
				SetUserMovingMainWindow(false);

			OnIMEKeyDown(LOWORD(wParam));
		}
		break;

		case WM_LBUTTONDOWN:
			SafeSetCapture();

			if (ELTimer_GetMSec() - m_dwLButtonDownTime < c_DoubleClickTime &&
				abs(LOWORD(lParam) - s_xDownPosition) < c_DoubleClickBox &&
				abs(HIWORD(lParam) - s_yDownPosition) < c_DoubleClickBox)
			{
				m_dwLButtonDownTime = 0;

				OnMouseLeftButtonDoubleClick(short(LOWORD(lParam)), short(HIWORD(lParam)));
			}
			else
			{
				m_dwLButtonDownTime = ELTimer_GetMSec();

				OnMouseLeftButtonDown(short(LOWORD(lParam)), short(HIWORD(lParam)));
			}

			if (IsUserMovingMainWindow())
				SetUserMovingMainWindow(false);

			s_xDownPosition = LOWORD(lParam);
			s_yDownPosition = HIWORD(lParam);
			return 0;

		case WM_LBUTTONUP:
			m_dwLButtonUpTime = ELTimer_GetMSec();

			if (hWnd == GetCapture())
			{
				SafeReleaseCapture();
				OnMouseLeftButtonUp(short(LOWORD(lParam)), short(HIWORD(lParam)));
			}
			return 0;

		case WM_MBUTTONDOWN:
			SafeSetCapture();

			UI::CWindowManager::Instance().RunMouseMiddleButtonDown(short(LOWORD(lParam)), short(HIWORD(lParam)));
//			OnMouseMiddleButtonDown(short(LOWORD(lParam)), short(HIWORD(lParam)));
			break;

		case WM_MBUTTONUP:
			if (GetCapture() == hWnd)
			{
				SafeReleaseCapture();

				UI::CWindowManager::Instance().RunMouseMiddleButtonUp(short(LOWORD(lParam)), short(HIWORD(lParam)));
//				OnMouseMiddleButtonUp(short(LOWORD(lParam)), short(HIWORD(lParam)));
			}
			break;

		case WM_RBUTTONDOWN:
			SafeSetCapture();
			OnMouseRightButtonDown(short(LOWORD(lParam)), short(HIWORD(lParam)));
			return 0;

		case WM_RBUTTONUP:
			if (hWnd == GetCapture())
			{
				SafeReleaseCapture();

				OnMouseRightButtonUp(short(LOWORD(lParam)), short(HIWORD(lParam)));
			}
			return 0;

        case WM_MOUSEWHEEL:
        {
/*
#ifdef ENABLE_MOUSEWHEEL_EVENT
            long  xPos = GET_X_LPARAM(lParam);
            long  yPos = GET_Y_LPARAM(lParam);
            short zDelta = GET_WHEEL_DELTA_WPARAM(wParam);

            if (OnMouseWheelScroll(xPos, yPos, zDelta))
            {
                break;
            }
#endif
*/

            OnMouseWheel(short(HIWORD(wParam)));
            break;
        }
		case WM_ENTERSIZEMOVE:
#ifdef ENABLE_UI_SCALE_DEBUG
			TraceError("[UIScale][Wnd] WM_ENTERSIZEMOVE");
#endif
			m_bInSizeMove = true;
			break;

#ifdef ENABLE_WINDOW_RESIZE
		case WM_GETMINMAXINFO:
			if (m_isWindowed)
			{
				MINMAXINFO* pmmi = (MINMAXINFO*)lParam;
				if (pmmi)
				{
					const DWORD style = (DWORD)GetWindowLong(hWnd, GWL_STYLE);
					const DWORD exStyle = (DWORD)GetWindowLong(hWnd, GWL_EXSTYLE);
					const BOOL hasMenu = GetMenu(hWnd) != NULL;

					int fitW = (int)m_dwResizeMaxWidth;
					int fitH = (int)m_dwResizeMaxHeight;
					GetWindowedFitClientSize(&fitW, &fitH);

					RECT rcMin = { 0, 0, (LONG)RESIZE_MIN_WIDTH, (LONG)RESIZE_MIN_HEIGHT };
					RECT rcMax = { 0, 0, (LONG)fitW, (LONG)fitH };
					AdjustWindowRectEx(&rcMin, style, hasMenu, exStyle);
					AdjustWindowRectEx(&rcMax, style, hasMenu, exStyle);

					pmmi->ptMinTrackSize.x = rcMin.right - rcMin.left;
					pmmi->ptMinTrackSize.y = rcMin.bottom - rcMin.top;
					pmmi->ptMaxTrackSize.x = rcMax.right - rcMax.left;
					pmmi->ptMaxTrackSize.y = rcMax.bottom - rcMax.top;

					// Win32 maximize size = work area + DWM invisible borders
					// (exact rcWork leaves 5-10px gaps on Win10+)
					int frameX = 0, frameY = 0, frameW = 0, frameH = 0;
					if (GetWindowedWorkAreaFrame(&frameX, &frameY, &frameW, &frameH))
					{
						pmmi->ptMaxPosition.x = frameX;
						pmmi->ptMaxPosition.y = frameY;
						pmmi->ptMaxSize.x = frameW;
						pmmi->ptMaxSize.y = frameH;
						if (pmmi->ptMaxTrackSize.x < frameW)
							pmmi->ptMaxTrackSize.x = frameW;
						if (pmmi->ptMaxTrackSize.y < frameH)
							pmmi->ptMaxTrackSize.y = frameH;
					}
					else
					{
						HMONITOR hMon = MonitorFromWindow(hWnd, MONITOR_DEFAULTTONEAREST);
						MONITORINFO mi;
						memset(&mi, 0, sizeof(mi));
						mi.cbSize = sizeof(mi);
						if (GetMonitorInfo(hMon, &mi))
						{
							pmmi->ptMaxPosition.x = mi.rcWork.left;
							pmmi->ptMaxPosition.y = mi.rcWork.top;
							pmmi->ptMaxSize.x = mi.rcWork.right - mi.rcWork.left;
							pmmi->ptMaxSize.y = mi.rcWork.bottom - mi.rcWork.top;
						}
					}
#ifdef ENABLE_UI_SCALE_DEBUG
					{
						static LONG s_lastMinX = -1, s_lastMinY = -1, s_lastMaxX = -1, s_lastMaxY = -1;
						if (s_lastMinX != pmmi->ptMinTrackSize.x || s_lastMinY != pmmi->ptMinTrackSize.y ||
							s_lastMaxX != pmmi->ptMaxTrackSize.x || s_lastMaxY != pmmi->ptMaxTrackSize.y)
						{
							s_lastMinX = pmmi->ptMinTrackSize.x;
							s_lastMinY = pmmi->ptMinTrackSize.y;
							s_lastMaxX = pmmi->ptMaxTrackSize.x;
							s_lastMaxY = pmmi->ptMaxTrackSize.y;
							TraceError("[UIScale][Wnd] GETMINMAXINFO clientMin=%dx%d fitClient=%dx%d trackMin=%ldx%ld trackMax=%ldx%ld",
								RESIZE_MIN_WIDTH, RESIZE_MIN_HEIGHT, fitW, fitH,
								pmmi->ptMinTrackSize.x, pmmi->ptMinTrackSize.y,
								pmmi->ptMaxTrackSize.x, pmmi->ptMaxTrackSize.y);
						}
					}
#endif
				}
			}
			break;
#endif

		case WM_SIZE:
			if (wParam==SIZE_MINIMIZED)
			{
				m_isMinimizedWnd=true;
#ifdef ENABLE_GLASS_TOOLTIP
				// Drop frost capture so restore doesn't sample empty/black glass tex.
				CGraphicBase::InvalidateUIGlass();
				CGraphicBase::ReleaseUIGlassCopy();
#endif
				// Hide sticky hover tooltips (OverOut won't fire while minimized).
				UI::CWindowManager::Instance().ClearMouseOver();
			}
			else
				m_isMinimizedWnd=false;

			if (wParam == SIZE_RESTORED || wParam == SIZE_MAXIMIZED)
			{
				RECT rcWnd;
				GetClientRect(&rcWnd);

				UINT uWidth = rcWnd.right - rcWnd.left;
				UINT uHeight = rcWnd.bottom - rcWnd.top;
#ifdef ENABLE_UI_SCALE_DEBUG
				TraceError("[UIScale][Wnd] WM_SIZE wParam=%u client=%ux%u inSizeMove=%d",
					(UINT)wParam, uWidth, uHeight, m_bInSizeMove ? 1 : 0);
#endif
#ifdef ENABLE_GLASS_TOOLTIP
				CGraphicBase::InvalidateUIGlass();
#endif
				OnSizeChange((int)uWidth, (int)uHeight);
			}
			break;

		case WM_EXITSIZEMOVE:
			{
				m_bInSizeMove = false;

				RECT rcWnd;
				GetClientRect(&rcWnd);

				UINT uWidth = rcWnd.right - rcWnd.left;
				UINT uHeight = rcWnd.bottom - rcWnd.top;
#ifdef ENABLE_UI_SCALE_DEBUG
				TraceError("[UIScale][Wnd] WM_EXITSIZEMOVE client=%ux%u", uWidth, uHeight);
#endif
				// WM_EXITSIZEMOVE lParam is NOT a size — use client rect
				OnSizeChange((int)uWidth, (int)uHeight);
#ifdef ENABLE_WINDOW_RESIZE
				{
					int fitW = 0, fitH = 0;
					GetWindowedFitClientSize(&fitW, &fitH);
					m_bWindowedAtFitMax =
						((int)uWidth >= fitW - 24 && (int)uHeight >= fitH - 24);
					if (m_isWindowed)
						PersistWindowedClientSize(true);
				}
#endif
			}
			break;

		case WM_NCLBUTTONDOWN:
		{
			switch (wParam)
			{
#ifdef ENABLE_WINDOW_RESIZE
			case HTMAXBUTTON:
				// Origins-like: maximize button toggles cfg-max <-> 800x600 (not Win32 maximize)
				if (m_isWindowed)
				{
					ToggleWindowedClientSize();
					return 0;
				}
				return 0;
#else
			case HTMAXBUTTON:
				return 0;
#endif
			case HTSYSMENU:
				return 0;
			case HTMINBUTTON:
				ShowWindow(hWnd, SW_MINIMIZE);
				return 0;
			case HTCLOSE:
				RunPressExitKey();
				return 0;
			case HTCAPTION:
#ifdef ENABLE_WINDOW_RESIZE
				// Let Windows restore the maximized frame before dragging it.
				if (m_isWindowed && ::IsZoomed(hWnd))
					return ::DefWindowProcW(hWnd, uiMsg, wParam, lParam);
#endif
				if (!IsUserMovingMainWindow())
					SetUserMovingMainWindow(true);

				return 0;
			}

			break;
		}

#ifdef ENABLE_WINDOW_RESIZE
		case WM_NCLBUTTONDBLCLK:
			// Double-click title bar: same toggle as maximize button (block DefWindowProc)
			if (m_isWindowed && (wParam == HTCAPTION || wParam == HTMAXBUTTON))
			{
				ToggleWindowedClientSize();
				return 0;
			}
			if (m_isWindowed)
				return 0;
			break;
#endif
		
		case WM_NCLBUTTONUP:
		{
			if (IsUserMovingMainWindow())
				SetUserMovingMainWindow(false);
			
			break;
		}

		case WM_NCRBUTTONDOWN:
		case WM_NCRBUTTONUP:
		case WM_CONTEXTMENU:
			return 0;
		case WM_SYSCOMMAND:
		{
			if (wParam == SC_KEYMENU)
				return 0;
#ifdef ENABLE_WINDOW_RESIZE
			{
				const UINT cmd = (UINT)(wParam & 0xFFF0);
				// Intercept Win32 maximize only — work-area fit <-> 800x600 toggle
				if (m_isWindowed && cmd == SC_MAXIMIZE)
				{
					ToggleWindowedClientSize();
					return 0;
				}
			}
#endif
			break;
		}

		case WM_SYSKEYDOWN:
			switch (LOWORD(wParam))
			{
				case VK_F10:
					return FALSE;
					break;
			}
			break;

		case WM_SYSKEYUP:
			switch(LOWORD(wParam))
			{
				case 18:
					return FALSE;
					break;
				case VK_F10:
					break;
			}
			break;

		case WM_SETCURSOR:
			// Pe bordură/colt (HTLEFT/HTBOTTOMRIGHT/...) lasă DefWindowProc
			// să arate cursorul de resize diagonal — altfel rămâne cursorul de joc
			// și pare că nu poți trage pe ambele axe.
			if (LOWORD(lParam) != HTCLIENT)
				break;

			if (IsActive())
			{
				if (m_bCursorVisible && CURSOR_MODE_HARDWARE == m_iCursorMode)
				{
					// SetCursor from WM_SETCURSOR posts another WM_SETCURSOR.
					// While the hardware cursor stays up (AFK leaves it visible)
					// that loop ran between frames and stretched the frame time.
					if (GetCursor() != (HCURSOR)m_hCurrentCursor)
						SetCursor((HCURSOR)m_hCurrentCursor);
					return 0;
				}
				else
				{
					if (GetCursor() != NULL)
						SetCursor(NULL);
					return 0;
				}
			}
			break;

		case WM_CLOSE:
#ifdef _DEBUG
			PostQuitMessage(0);
#else
			RunPressExitKey();
#endif
			return 0;
#ifdef ENABLE_DISCORD_STUFF
	case WM_APP + 1:
		switch (lParam)
		{
		case WM_RBUTTONDOWN:
		case WM_CONTEXTMENU:
			ShowContextMenu(hWnd);
			break;
		case 0x0405: // 1029
		{
			CPythonNetworkStream& networkMgr = CPythonNetworkStream::Instance();
			if (networkMgr.GetPhaseName() == "Game")
			{
				if (!IsVisible())
				{
					m_isMinimizedWnd = false;
					SetVisibleMode(true);
				}
				char cmd[15];
				strcpy(cmd, "message_");
				networkMgr.ServerCommand(cmd);
			}
			else
				ShellExecute(NULL, "open", "https://discord.gg/S5dknXqSv6", NULL, NULL, SW_SHOWNORMAL);
		}
		break;
		}
		break;
	case WM_COMMAND:
		switch (LOWORD(wParam))
		{
		case SWM_EXIT:
			RunPressExitKey();
			break;
		case SWM_WEBSITE:
			ShellExecute(NULL, "open", "https://www.solana2.global/", NULL, NULL, SW_SHOWNORMAL);
			break;
		case SWM_DISCORD:
			ShellExecute(NULL, "open", "https://discord.gg/S5dknXqSv6", NULL, NULL, SW_SHOWNORMAL);
			break;
		case SWM_FORUM:
			ShellExecute(NULL, "open", "https://discord.gg/S5dknXqSv6", NULL, NULL, SW_SHOWNORMAL);
			break;
		case SWM_ABOUT:
			if (IsVisible()) {
				m_isMinimizedWnd = true;
				SetVisibleMode(false);
			}
			else
			{
				m_isMinimizedWnd = false;
				SetVisibleMode(true);
			}
				
			break;
		}
		break;
#endif

		case WM_DESTROY:
			return 0;
		default:
			//Tracenf("%x msg %x", timeGetTime(), uiMsg);
			break;
	}

	return CMSApplication::WindowProcedure(hWnd, uiMsg, wParam, lParam);
}

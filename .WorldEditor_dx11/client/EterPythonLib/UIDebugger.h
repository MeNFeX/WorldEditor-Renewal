#pragma once

#ifdef ENABLE_UI_DEBUGGER
#include "PythonWindow.h"
#include <map>
#include <string>

class CUIDebugger
{
	public:
		enum EResizeAxis
		{
			RESIZE_NONE   = 0,
			RESIZE_WIDTH  = 1 << 0,
			RESIZE_HEIGHT = 1 << 1,
			RESIZE_BOTH   = RESIZE_WIDTH | RESIZE_HEIGHT
		};
		
		enum EResizePolicy
		{
			RESIZE_POLICY_NONE         = 0,
			RESIZE_POLICY_WIDTH_ONLY   = 1 << 0,
			RESIZE_POLICY_HEIGHT_ONLY  = 1 << 1,
			RESIZE_POLICY_BOTH         = RESIZE_POLICY_WIDTH_ONLY | RESIZE_POLICY_HEIGHT_ONLY
		};
		
		CUIDebugger();
		~CUIDebugger();
		
		static CUIDebugger& Instance();
		void SetAllowChildrenOutsideParent(bool bAllow);
		bool GetAllowChildrenOutsideParent() const;
		void OnMouseMove(long x, long y);
		void OnMouseLeftButtonDown(long x, long y);
		void OnMouseLeftButtonUp(long x, long y);
		
		void Render();
		
		void ToggleDebugger();
		bool IsDebugger() const { return m_bActivated; }
		void PrintWindowPositions();
		void OnMouseWheel(long delta);
		
		void AddResizeAxis(EResizeAxis axis);
		void RemoveResizeAxis(EResizeAxis axis);
		int GetResizeAxis() const;
		bool IsResizeAxisActive() const;
		void ResizeByAmount(int amount);
		
	private:
		struct DebugWindowInfo
		{
			UI::CWindow* pWindow;
			long originalX;
			long originalY;
			long dragOffsetX;
			long dragOffsetY;
			int originalHAlign;
			int originalVAlign;
			bool isDragging;
			bool positionModified;
			
			DebugWindowInfo() 
				: pWindow(nullptr)
				, originalX(0)
				, originalY(0)
				, dragOffsetX(0)
				, dragOffsetY(0)
				, originalHAlign(0)
				, originalVAlign(0)
				, isDragging(false)
				, positionModified(false)
			{}
		};
		
		struct WindowPositionData
		{
			std::string windowName;
			std::string elementName;
			std::string parentName;
			std::string sourceFile;
			std::string scriptFile;
			int sourceLine;
			int sourceLineX;
			int sourceLineY;
			long x;
			long y;
			long originalX;
			long originalY;
			bool positionModified;
			int hAlign;
			int vAlign;
			long width;
			long height;
			long originalWidth;
			long originalHeight;
			bool sizeModified;
			
			WindowPositionData()
				: sourceLine(0)
				, sourceLineX(0)
				, sourceLineY(0)
				, x(0)
				, y(0)
				, originalX(0)
				, originalY(0)
				, positionModified(false)
				, hAlign(0)
				, vAlign(0)
				, width(0)
				, height(0)
				, originalWidth(0)
				, originalHeight(0)
				, sizeModified(false)
			{}
		};
		
		UI::CWindow* FindWindowAtPosition(long x, long y);
		
		void StartDragging(UI::CWindow* pWindow, long mouseX, long mouseY);
		void UpdateDragging(long mouseX, long mouseY);
		void StopDragging();
		void ApplyBoundsRestrictions(UI::CWindow* pWindow, long& x, long& y);
		void CalculateAlignedPosition(UI::CWindow* pWindow, long mouseX, long mouseY, long& outX, long& outY);
		
		void RenderWindowOutline(UI::CWindow* pWindow, DWORD color);
		void RenderWindowInfo(UI::CWindow* pWindow);
		void RenderStatusBar();
		
		void SaveWindowPosition(UI::CWindow* pWindow);
		void GetWindowScriptCoords(UI::CWindow* pWindow, long& outX, long& outY);
		bool IsTextPickWindow(UI::CWindow* pWindow) const;
		void GetTextPickSize(UI::CWindow* pWindow, long& outW, long& outH) const;
		
		EResizePolicy GetWindowResizePolicy(UI::CWindow* pWindow);
		bool IsResizableType(UI::CWindow* pWindow);
		void AdjustWindowSize(UI::CWindow* pWindow, long delta);
		
	private:
		bool m_bActivated;
		DebugWindowInfo m_DragInfo;
		UI::CWindow* m_pHoveredWindow;
		bool m_bFreeMode;
		int m_resizeAxis;
		std::map<std::string, WindowPositionData> m_WindowPositions;
		CGraphicTextInstance m_InfoTextInstance;
		CGraphicTextInstance m_StatusTextInstance;
		long m_lLastMouseX;
		long m_lLastMouseY;
};

bool UiDebugger_HandleHotkey(int vkey, const char* pszSource);

#endif // ENABLE_UI_DEBUGGER
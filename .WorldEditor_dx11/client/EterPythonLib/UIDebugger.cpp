#include "StdAfx.h"

#ifdef ENABLE_UI_DEBUGGER
/*
	Advanced UI Debugger
	--------------------------------------
	Hotkeys:
	  • Ctrl + D   – Toggle Debugger
	  • LShift     – Free-move mode (allow children outside parent)
	  • Ctrl + P   – Export window positions without closing the client
	  
	  • Scroll     - Resize all
	  • Scroll + z - Resize the y only
	  • Scroll + x - Resize the x only

	Notes:
	  - Free-move mode can cause layout chaos (use responsibly).
	  - by CONTROL <3.
*/

#include "UIDebugger.h"
#include "PythonWindow.h"
#include "PythonWindowManager.h"
#include "PythonGraphic.h"
#include "../eterBase/ClientPath.h"
#include <sstream>
#include <fstream>
#include <filesystem>
#include <algorithm>

namespace fs = std::filesystem;

// List of generic UI widget classes that are defined in ui.py but used everywhere
static const char* GENERIC_WIDGETS[] = {
	"Button", "TextLine", "EditLine", "ImageBox", "ExpandedImageBox", 
	"AniImageBox", "Bar", "Line", "SlotBar", "SlotWindow", "GridSlotWindow",
	"ThinBoard", "ThinBoardCircle", "ThinBoardGold", "Board", "BoardWithTitleBar",
	"ScrollBar", "ListBox", "ComboBox", "RadioButton", "ToggleButton",
	"DragButton", "NumberLine", "Window", "Box", "Bar3D", "CheckBox"
};

bool IsGenericWidget(const std::string& className)
{
	for (const auto& widget : GENERIC_WIDGETS)
	{
		if (className == widget)
			return true;
	}
	return false;
}

// Search in a directory for Python files
void SearchInDirectory(const std::string& dirPath, const std::string& className, 
                        const std::string& parentLower, bool isGenericWidget,
                        std::string& outFile, int& outLine, bool& found)
{
	if (found || !fs::exists(dirPath) || !fs::is_directory(dirPath))
		return;
	
	try
	{
		for (const auto& entry : fs::directory_iterator(dirPath))
		{
			if (found)
				break;
				
			if (entry.is_directory())
			{
				// Recursively search subdirectories
				SearchInDirectory(entry.path().string(), className, parentLower, isGenericWidget, outFile, outLine, found);
				continue;
			}
			
			if (!entry.is_regular_file())
				continue;
			
			std::string filename = entry.path().filename().string();
			if (filename.size() < 3 || filename.substr(filename.size() - 3) != ".py")
				continue;
			
			// Skip ui.py for generic widgets - we want to find where they're USED, not defined
			if (isGenericWidget && filename == "ui.py")
				continue;
			
			std::string filenameLower = filename;
			std::transform(filenameLower.begin(), filenameLower.end(), filenameLower.begin(), ::tolower);
			
			// Check if this file is related to parent class
			bool isRelatedFile = false;
			if (!parentLower.empty())
			{
				std::string searchName = parentLower;
				// Remove common suffixes
				size_t pos = searchName.find("window");
				if (pos != std::string::npos)
					searchName = searchName.substr(0, pos);
				pos = searchName.find("dialog");
				if (pos != std::string::npos)
					searchName = searchName.substr(0, pos);
				
				if (searchName.length() >= 3 && filenameLower.find(searchName) != std::string::npos)
					isRelatedFile = true;
			}
			
			std::ifstream file(entry.path());
			if (!file.is_open())
				continue;
			
			std::string line;
			int lineNum = 0;
			while (std::getline(file, line))
			{
				lineNum++;
				
				// For generic widgets, look for usage patterns in related files
				if (isGenericWidget && isRelatedFile)
				{
					// Pattern: "ui.Button(" or "= Button(" or "self.xxx = ui.Button("
					std::string pattern1 = "ui." + className + "(";
					std::string pattern2 = "= " + className + "(";
					if (line.find(pattern1) != std::string::npos || line.find(pattern2) != std::string::npos)
					{
						outFile = entry.path().string();
						// Extract relative path from root/
						size_t rootPos = outFile.find("root");
						if (rootPos != std::string::npos)
							outFile = outFile.substr(rootPos);
						outLine = lineNum;
						found = true;
						file.close();
						return;
					}
				}
				// For custom classes, look for class definition
				else if (!isGenericWidget)
				{
					// Pattern: "class ClassName(" or "class ClassName:"
					if (line.find("class " + className + "(") != std::string::npos ||
					    line.find("class " + className + ":") != std::string::npos)
					{
						outFile = entry.path().string();
						size_t rootPos = outFile.find("root");
						if (rootPos != std::string::npos)
							outFile = outFile.substr(rootPos);
						outLine = lineNum;
						found = true;
						file.close();
						return;
					}
				}
			}
			file.close();
		}
	}
	catch (...)
	{
	}
}

// Search for element name in uiscript files (more accurate than class search)
bool SearchElementInUiscriptFiles(const std::string& elementName, const std::string& scriptFileHint,
                                   std::string& outFile, int& outLineX, int& outLineY)
{
	if (elementName.empty())
		return false;

	std::string rootPath = "..\\tools\\FoxFSArchiver\\source\\root";
	if (!fs::exists(rootPath) || !fs::is_directory(rootPath))
		return false;

	std::string scriptHintLower = scriptFileHint;
	std::transform(scriptHintLower.begin(), scriptHintLower.end(), scriptHintLower.begin(), ::tolower);

	try
	{
		for (const auto& entry : fs::recursive_directory_iterator(rootPath))
		{
			if (!entry.is_regular_file())
				continue;

			std::string filename = entry.path().filename().string();
			if (filename.size() < 3 || filename.substr(filename.size() - 3) != ".py")
				continue;

			std::string fullPath = entry.path().string();
			std::string relPath = fullPath;
			size_t rootPos = relPath.find("root");
			if (rootPos != std::string::npos)
				relPath = relPath.substr(rootPos + 5); // skip "root\" or "root/"

			// Normalize slashes
			std::replace(relPath.begin(), relPath.end(), '\\', '/');

			if (!scriptHintLower.empty())
			{
				std::string relLower = relPath;
				std::transform(relLower.begin(), relLower.end(), relLower.begin(), ::tolower);
				if (relLower.find(scriptHintLower) == std::string::npos &&
				    filename.find(scriptHintLower) == std::string::npos)
					continue;
			}

			std::ifstream file(entry.path());
			if (!file.is_open())
				continue;

			std::string line;
			int lineNum = 0;
			bool foundName = false;
			int linesAfterName = 0;

			while (std::getline(file, line))
			{
				lineNum++;
				if (!foundName)
				{
					if (line.find(elementName) != std::string::npos &&
					    (line.find("\"name\"") != std::string::npos || line.find("'name'") != std::string::npos))
					{
						foundName = true;
						continue;
					}
				}
				else
				{
					linesAfterName++;
					if (linesAfterName > 25)
						break;

					if (outLineX <= 0 && (line.find("\"x\"") != std::string::npos || line.find("'x'") != std::string::npos))
						outLineX = lineNum;
					if (outLineY <= 0 && (line.find("\"y\"") != std::string::npos || line.find("'y'") != std::string::npos))
						outLineY = lineNum;

					if (outLineX > 0 && outLineY > 0)
					{
						outFile = relPath;
						file.close();
						return true;
					}

					if (linesAfterName > 1 &&
					    (line.find("\"name\"") != std::string::npos || line.find("'name'") != std::string::npos) &&
					    line.find(elementName) == std::string::npos)
						break;
				}
			}
			file.close();

			if (foundName && (outLineX > 0 || outLineY > 0))
			{
				outFile = relPath;
				return true;
			}
		}
	}
	catch (...)
	{
	}

	return false;
}

// Helper function to search for class/widget in Python files
bool SearchClassInPythonFiles(const std::string& className, const std::string& parentName, std::string& outFile, int& outLine)
{
	// Use relative path from gameclient.exe (client-test/) to FoxFSArchiver source root
	// client-test/../tools/FoxFSArchiver/source/root
	std::string rootPath = "..\\tools\\FoxFSArchiver\\source\\root";
	
	if (!fs::exists(rootPath) || !fs::is_directory(rootPath))
		return false;
	
	std::string parentLower = parentName;
	std::transform(parentLower.begin(), parentLower.end(), parentLower.begin(), ::tolower);
	
	bool isGenericWidget = IsGenericWidget(className);
	bool found = false;
	
	// Search root/ and its subdirectories (including uiscript/)
	SearchInDirectory(rootPath, className, parentLower, isGenericWidget, outFile, outLine, found);
	
	return found;
}

static void UiDebugger_InitTextInstance(CGraphicTextInstance& textInstance)
{
	textInstance.SetColor(1.0f, 1.0f, 0.0f);
	textInstance.SetHorizonalAlign(CGraphicTextInstance::HORIZONTAL_ALIGN_LEFT);
	textInstance.SetVerticalAlign(CGraphicTextInstance::VERTICAL_ALIGN_TOP);
	textInstance.SetOutline(true);

	std::string fontName = "Tahoma:12.fnt";
	CResourceManager& rkResMgr = CResourceManager::Instance();
	CResource* pkRes = rkResMgr.GetResourcePointer(fontName.c_str());
	if (pkRes)
	{
		CGraphicText* pkResFont = static_cast<CGraphicText*>(pkRes);
		textInstance.SetTextPointer(pkResFont);
	}
}

CUIDebugger::CUIDebugger()
	: m_bActivated(false)
	, m_pHoveredWindow(nullptr)
	, m_bFreeMode(false)
	, m_resizeAxis(RESIZE_BOTH)
	, m_lLastMouseX(-1)
	, m_lLastMouseY(-1)
{
	UiDebugger_InitTextInstance(m_InfoTextInstance);
	UiDebugger_InitTextInstance(m_StatusTextInstance);
}

CUIDebugger::~CUIDebugger()
{
	PrintWindowPositions();
	m_InfoTextInstance.Destroy();
	m_StatusTextInstance.Destroy();
}

CUIDebugger& CUIDebugger::Instance()
{
	static CUIDebugger s_instance;
	return s_instance;
}

void CUIDebugger::ToggleDebugger()
{
	static DWORD s_dwLastToggleTime = 0;
	const DWORD dwNow = timeGetTime();
	if (dwNow - s_dwLastToggleTime < 250)
		return;
	s_dwLastToggleTime = dwNow;

	m_bActivated = !m_bActivated;
	m_pHoveredWindow = nullptr;
}

void CUIDebugger::SetAllowChildrenOutsideParent(bool bAllow)
{
	m_bFreeMode = bAllow;
}

bool CUIDebugger::GetAllowChildrenOutsideParent() const
{
	return m_bFreeMode;
}

bool CUIDebugger::IsTextPickWindow(UI::CWindow* pWindow) const
{
	if (!pWindow)
		return false;

	UI::CTextLine* pTextLine = dynamic_cast<UI::CTextLine*>(pWindow);
	if (pTextLine)
		return true;

	PyObject* handler = pWindow->GetHandler();
	if (!handler)
		return false;

	PyObject* pyClass = PyObject_GetAttrString(handler, "__class__");
	if (!pyClass)
		return false;

	PyObject* pyClassName = PyObject_GetAttrString(pyClass, "__name__");
	Py_DECREF(pyClass);

	if (!pyClassName || !PyString_Check(pyClassName))
	{
		Py_XDECREF(pyClassName);
		return false;
	}

	const char* className = PyString_AsString(pyClassName);
	bool isText = className && (
		strcmp(className, "TextLine") == 0 ||
		strcmp(className, "NumberLine") == 0 ||
		strstr(className, "Text") != NULL
	);
	Py_DECREF(pyClassName);
	PyErr_Clear();
	return isText;
}

void CUIDebugger::GetTextPickSize(UI::CWindow* pWindow, long& outW, long& outH) const
{
	outW = pWindow ? pWindow->GetWidth() : 0;
	outH = pWindow ? pWindow->GetHeight() : 0;

	UI::CTextLine* pTextLine = dynamic_cast<UI::CTextLine*>(pWindow);
	if (pTextLine)
	{
		int textW = 0, textH = 0;
		pTextLine->GetTextSize(&textW, &textH);
		if (textW > 0 && textH > 0)
		{
			outW = textW;
			outH = textH;
			return;
		}
	}

	PyObject* handler = pWindow ? pWindow->GetHandler() : NULL;
	if (handler && PyObject_HasAttrString(handler, "GetTextSize"))
	{
		PyObject* result = PyObject_CallMethod(handler, const_cast<char*>("GetTextSize"), NULL);
		if (result && PyTuple_Check(result) && PyTuple_Size(result) >= 2)
		{
			long textW = PyInt_AsLong(PyTuple_GetItem(result, 0));
			long textH = PyInt_AsLong(PyTuple_GetItem(result, 1));
			if (textW > 0 && textH > 0)
			{
				outW = textW;
				outH = textH;
			}
		}
		Py_XDECREF(result);
		PyErr_Clear();
	}
}

void CUIDebugger::GetWindowScriptCoords(UI::CWindow* pWindow, long& outX, long& outY)
{
	outX = 0;
	outY = 0;

	if (!pWindow)
		return;

	// Script coords = values passed to SetPosition (same as uiscript "x"/"y")
	outX = pWindow->GetPositionX();
	outY = pWindow->GetPositionY();
}

static bool UiDebugger_ReadPyString(PyObject* handler, const char* attr, std::string& out)
{
	if (!handler || !attr)
		return false;

	PyObject* pyValue = PyObject_GetAttrString(handler, attr);
	if (!pyValue || !PyString_Check(pyValue))
	{
		Py_XDECREF(pyValue);
		PyErr_Clear();
		return false;
	}

	out = PyString_AsString(pyValue);
	Py_DECREF(pyValue);
	return !out.empty();
}

static bool UiDebugger_ReadPyInt(PyObject* handler, const char* attr, int& out)
{
	if (!handler || !attr)
		return false;

	PyObject* pyValue = PyObject_GetAttrString(handler, attr);
	if (!pyValue || !PyInt_Check(pyValue))
	{
		Py_XDECREF(pyValue);
		PyErr_Clear();
		return false;
	}

	out = (int)PyInt_AsLong(pyValue);
	Py_DECREF(pyValue);
	return out > 0;
}

void CUIDebugger::OnMouseMove(long x, long y)
{
	UI::CWindowManager& wm = UI::CWindowManager::Instance();
	if (x > wm.GetScreenWidth())
		x = wm.GetScreenWidth();
	if (y > wm.GetScreenHeight())
		y = wm.GetScreenHeight();
	if (x < 0)
		x = 0;
	if (y < 0)
		y = 0;

	m_lLastMouseX = x;
	m_lLastMouseY = y;
	
	if (m_DragInfo.isDragging)
	{
		UpdateDragging(x, y);
	}
	else
	{
		m_pHoveredWindow = FindWindowAtPosition(x, y);
	}
}

void CUIDebugger::OnMouseLeftButtonDown(long x, long y)
{
	UI::CWindow* pWindow = FindWindowAtPosition(x, y);
	if (!pWindow)
		return;

	StartDragging(pWindow, x, y);
}

void CUIDebugger::OnMouseLeftButtonUp(long x, long y)
{
	if (m_DragInfo.isDragging)
	{
		StopDragging();
	}
}

UI::CWindow* CUIDebugger::FindWindowAtPosition(long x, long y)
{
	UI::CWindowManager& wm = UI::CWindowManager::Instance();
	wm.Update();
	return wm.__DebugPickWindow(x, y);
}

void CUIDebugger::StartDragging(UI::CWindow* pWindow, long mouseX, long mouseY)
{
	m_DragInfo.pWindow = pWindow;
	m_DragInfo.isDragging = true;
	
	pWindow->GetPosition(&m_DragInfo.originalX, &m_DragInfo.originalY);
	m_DragInfo.originalHAlign = (int)pWindow->GetHorizontalAlign();
	m_DragInfo.originalVAlign = (int)pWindow->GetVerticalAlign();
	
	RECT rect = pWindow->GetRect();
	long pickW = 0, pickH = 0;
	GetTextPickSize(pWindow, pickW, pickH);

	if (IsTextPickWindow(pWindow) && pickW > 0 && pickH > 0)
	{
		// TextLine: anchor drag on text bounds, not empty window rect
		m_DragInfo.dragOffsetX = pickW / 2;
		m_DragInfo.dragOffsetY = pickH / 2;
	}
	else
	{
		m_DragInfo.dragOffsetX = mouseX - rect.left;
		m_DragInfo.dragOffsetY = mouseY - rect.top;
	}
}

void CUIDebugger::UpdateDragging(long mouseX, long mouseY)
{
	if (!m_DragInfo.isDragging || !m_DragInfo.pWindow)
		return;

	long newX, newY;
	CalculateAlignedPosition(m_DragInfo.pWindow, mouseX, mouseY, newX, newY);
	
	if (!m_bFreeMode)
	{
		ApplyBoundsRestrictions(m_DragInfo.pWindow, newX, newY);
	}
	
	m_DragInfo.pWindow->SetPosition(newX, newY);
	m_DragInfo.positionModified = true;
}

void CUIDebugger::StopDragging()
{
	if (m_DragInfo.isDragging && m_DragInfo.pWindow && m_DragInfo.positionModified)
	//if (m_DragInfo.isDragging && m_DragInfo.pWindow)
	{
		SaveWindowPosition(m_DragInfo.pWindow);
	}
	
	m_DragInfo.isDragging = false;
	m_DragInfo.positionModified = false;
	m_DragInfo.pWindow = nullptr;
}

void CUIDebugger::SaveWindowPosition(UI::CWindow* pWindow)
{
	if (!pWindow)
		return;

	WindowPositionData data;
	data.windowName = pWindow->GetName() ? pWindow->GetName() : "unnamed";

	// Use SetPosition values (same format as uiscript "x"/"y"), NOT screen rect coords
	GetWindowScriptCoords(pWindow, data.x, data.y);
	data.hAlign = (int)pWindow->GetHorizontalAlign();
	data.vAlign = (int)pWindow->GetVerticalAlign();
	data.width = pWindow->GetWidth();
	data.height = pWindow->GetHeight();
	
	// Try to get source info from C++ first
	data.sourceFile = pWindow->GetSourceFile() ? pWindow->GetSourceFile() : "";
	data.sourceLine = pWindow->GetSourceLine();
	data.sourceLineX = 0;
	data.sourceLineY = 0;
	
	// Get info from Python handler
	PyObject* handler = pWindow->GetHandler();
	if (handler)
	{
		std::string pyValue;

		if (UiDebugger_ReadPyString(handler, "_elementName", pyValue))
			data.elementName = pyValue;
		else if (data.windowName != "unnamed" && data.windowName != "NONAME_Window")
			data.elementName = data.windowName;

		if (UiDebugger_ReadPyString(handler, "_scriptFile", pyValue))
		{
			data.scriptFile = pyValue;
			std::replace(data.scriptFile.begin(), data.scriptFile.end(), '\\', '/');
			if (!data.scriptFile.empty())
				data.sourceFile = data.scriptFile;
		}

		if (data.sourceFile.empty())
		{
			if (UiDebugger_ReadPyString(handler, "_sourceFile", pyValue))
				data.sourceFile = pyValue;
		}

		int lineValue = 0;
		if (UiDebugger_ReadPyInt(handler, "_sourceLineX", lineValue))
			data.sourceLineX = lineValue;
		if (UiDebugger_ReadPyInt(handler, "_sourceLineY", lineValue))
			data.sourceLineY = lineValue;
		if (data.sourceLine <= 0 && UiDebugger_ReadPyInt(handler, "_sourceLine", lineValue))
			data.sourceLine = lineValue;

		// Try to get source file and line from Python attributes
		if (data.sourceFile.empty())
		{
			PyObject* pySourceFile = PyObject_GetAttrString(handler, "_sourceFile");
			if (pySourceFile && PyString_Check(pySourceFile))
			{
				data.sourceFile = PyString_AsString(pySourceFile);
			}
			Py_XDECREF(pySourceFile);
			
			PyObject* pySourceLine = PyObject_GetAttrString(handler, "_sourceLine");
			if (pySourceLine && PyInt_Check(pySourceLine))
			{
				data.sourceLine = (int)PyInt_AsLong(pySourceLine);
			}
			Py_XDECREF(pySourceLine);
		}
		
		// If window name is generic, try to get Python class name
		if (data.windowName == "unnamed" || data.windowName == "NONAME_Window" || data.windowName.empty())
		{
			PyObject* pyClass = PyObject_GetAttrString(handler, "__class__");
			if (pyClass)
			{
				PyObject* pyClassName = PyObject_GetAttrString(pyClass, "__name__");
				if (pyClassName && PyString_Check(pyClassName))
				{
					data.windowName = PyString_AsString(pyClassName);
				}
				Py_XDECREF(pyClassName);
				Py_DECREF(pyClass);
			}
		}
		
		PyErr_Clear(); // Clear any attribute errors
	}

	if (pWindow->GetParent())
	{
		UI::CWindow* pParentWin = pWindow->GetParent();
		data.parentName = pParentWin->GetName() ? pParentWin->GetName() : "";
		
		// If parent name is generic, try to get Python class name
		if (data.parentName.empty() || data.parentName == "NONAME_Window" || data.parentName == "unnamed_parent")
		{
			PyObject* parentHandler = pParentWin->GetHandler();
			if (parentHandler)
			{
				PyObject* pyClass = PyObject_GetAttrString(parentHandler, "__class__");
				if (pyClass)
				{
					PyObject* pyClassName = PyObject_GetAttrString(pyClass, "__name__");
					if (pyClassName && PyString_Check(pyClassName))
					{
						data.parentName = PyString_AsString(pyClassName);
					}
					Py_XDECREF(pyClassName);
					Py_DECREF(pyClass);
				}
				PyErr_Clear();
			}
		}
		
		if (data.parentName.empty())
			data.parentName = "unnamed_parent";
	}

	// Keep Python metadata in sync after C++ drag
	if (handler)
	{
		PyObject* pyX = PyInt_FromLong(data.x);
		PyObject* pyY = PyInt_FromLong(data.y);
		if (pyX)
		{
			PyObject_SetAttrString(handler, "_scriptX", pyX);
			Py_DECREF(pyX);
		}
		if (pyY)
		{
			PyObject_SetAttrString(handler, "_scriptY", pyY);
			Py_DECREF(pyY);
		}
		PyErr_Clear();
	}

	// using pointer as a name (more unique)
	std::ostringstream keyStream;
	keyStream << std::hex << reinterpret_cast<uintptr_t>(pWindow);
	std::string key = keyStream.str();

	// Check if we already have this window saved (to preserve original size)
	auto existingIt = m_WindowPositions.find(key);
	if (existingIt != m_WindowPositions.end())
	{
		// Update position and current size, but keep original position/size
		existingIt->second.x = data.x;
		existingIt->second.y = data.y;
		existingIt->second.width = data.width;
		existingIt->second.height = data.height;
		existingIt->second.hAlign = data.hAlign;
		existingIt->second.vAlign = data.vAlign;
		existingIt->second.positionModified = true;
		if (!data.elementName.empty())
			existingIt->second.elementName = data.elementName;
		if (!data.scriptFile.empty())
			existingIt->second.scriptFile = data.scriptFile;
		if (!data.sourceFile.empty())
			existingIt->second.sourceFile = data.sourceFile;
		if (data.sourceLineX > 0)
			existingIt->second.sourceLineX = data.sourceLineX;
		if (data.sourceLineY > 0)
			existingIt->second.sourceLineY = data.sourceLineY;
	}
	else
	{
		// First time saving - set original position and size
		data.originalX = data.x;
		data.originalY = data.y;
		data.originalWidth = data.width;
		data.originalHeight = data.height;
		data.positionModified = false;
		data.sizeModified = false;
		m_WindowPositions[key] = data;
	}
}

void CUIDebugger::PrintWindowPositions()
{
	if (m_WindowPositions.empty())
		return;

	ClientPath_EnsureDir(CLIENT_LOGS_DIR);
	std::ofstream outFile(CLIENT_LOG_PATH("ui_positions.txt"));
	if (!outFile.is_open())
		return;

	outFile << "=====\n";
	outFile << "UI Window Positions Log\n";
	outFile << "=====\n\n";

	for (const auto& pair : m_WindowPositions)
	{
		const WindowPositionData& data = pair.second;
		
		if (!data.elementName.empty())
			outFile << "Element: " << data.elementName << "\n";
		outFile << "Window: " << data.windowName << "\n";
		
		std::string sourceFile = !data.scriptFile.empty() ? data.scriptFile : data.sourceFile;
		int sourceLineX = data.sourceLineX;
		int sourceLineY = data.sourceLineY;
		int sourceLine = data.sourceLine;
		
		// If source info is missing, try to find element in uiscript files
		if ((sourceFile.empty() || (sourceLineX <= 0 && sourceLineY <= 0)) && !data.elementName.empty())
		{
			std::string foundFile;
			int foundLineX = 0;
			int foundLineY = 0;
			std::string hint = sourceFile;
			if (SearchElementInUiscriptFiles(data.elementName, hint, foundFile, foundLineX, foundLineY))
			{
				if (sourceFile.empty())
					sourceFile = foundFile;
				if (sourceLineX <= 0)
					sourceLineX = foundLineX;
				if (sourceLineY <= 0)
					sourceLineY = foundLineY;
			}
		}
		else if (sourceFile.empty() || sourceLine <= 0)
		{
			std::string foundFile;
			int foundLine = 0;
			if (SearchClassInPythonFiles(data.windowName, data.parentName, foundFile, foundLine))
			{
				if (sourceFile.empty())
					sourceFile = foundFile;
				if (sourceLine <= 0)
					sourceLine = foundLine;
			}
		}
		
		// Output source info
		if (!sourceFile.empty())
		{
			outFile << "Source: " << sourceFile << "\n";
			if (sourceLineX > 0)
				outFile << "  X line " << sourceLineX << "\n";
			if (sourceLineY > 0)
				outFile << "  Y line " << sourceLineY << "\n";
			if (sourceLineX <= 0 && sourceLineY <= 0 && sourceLine > 0)
				outFile << "  line " << sourceLine << "\n";
		}
		else
		{
			outFile << "Source: [element '" << (data.elementName.empty() ? data.windowName : data.elementName) << "' not found]\n";
		}
		
		if (!data.parentName.empty())
		{
			outFile << "Parent: " << data.parentName << "\n";
		}
		outFile << "ScriptPosition: x=" << data.x << ", y=" << data.y << "\n";
		outFile << "CopyPaste: \"x\" : " << data.x << ", \"y\" : " << data.y << "\n";
		
		// Show position change info if position was modified
		if (data.positionModified && (data.originalX != data.x || data.originalY != data.y))
		{
			outFile << "Moved: from x=" << data.originalX << ", y=" << data.originalY 
			        << " to x=" << data.x << ", y=" << data.y << "\n";
		}
		
		outFile << "Size: " << data.width << "x" << data.height << "\n";
		
		// Show resize info if size was modified
		if (data.sizeModified && (data.originalWidth != data.width || data.originalHeight != data.height))
		{
			outFile << "Resize: from " << data.originalWidth << "x" << data.originalHeight 
			        << " to " << data.width << "x" << data.height << "\n";
		}
		
		outFile << "Horizontal Align: " << data.hAlign << " (0=Left, 1=Center, 2=Right)\n";
		outFile << "Vertical Align: " << data.vAlign << " (0=Top, 1=Center, 2=Bottom)\n";
		outFile << "----------------------------------------\n\n";
	}

	outFile << "=====\n";
	outFile << "Total Windows Modified: " << m_WindowPositions.size() << "\n";
	outFile << "=====\n";
	
	outFile.close();
}

void CUIDebugger::ApplyBoundsRestrictions(UI::CWindow* pWindow, long& x, long& y)
{
	if (!pWindow)
		return;

	UI::CWindowManager& wm = UI::CWindowManager::Instance();
	long screenWidth = wm.GetScreenWidth();
	long screenHeight = wm.GetScreenHeight();
	
	long windowWidth = pWindow->GetWidth();
	long windowHeight = pWindow->GetHeight();
	
	UI::CWindow* pParent = pWindow->GetParent();
	
	if (pParent)
	{
		long parentWidth = pParent->GetWidth();
		long parentHeight = pParent->GetHeight();
		
		int hAlign = m_DragInfo.originalHAlign;
		int vAlign = m_DragInfo.originalVAlign;
		
		switch (hAlign)
		{
			case UI::CWindow::HORIZONTAL_ALIGN_LEFT:
				if (x < 0)
					x = 0;
				if (x + windowWidth > parentWidth)
					x = parentWidth - windowWidth;
				break;
				
			case UI::CWindow::HORIZONTAL_ALIGN_RIGHT:
				if (x < windowWidth)
					x = windowWidth;
				if (x > parentWidth)
					x = parentWidth;
				break;
				
			case UI::CWindow::HORIZONTAL_ALIGN_CENTER:
				long halfParentWidth = parentWidth / 2;
				long halfWindowWidth = windowWidth / 2;
				long minX = -halfParentWidth + halfWindowWidth;
				long maxX = halfParentWidth - halfWindowWidth;
				if (x < minX)
					x = minX;
				if (x > maxX)
					x = maxX;
				break;
		}
		
		switch (vAlign)
		{
			case UI::CWindow::VERTICAL_ALIGN_TOP:
				if (y < 0)
					y = 0;
				if (y + windowHeight > parentHeight)
					y = parentHeight - windowHeight;
				break;
				
			case UI::CWindow::VERTICAL_ALIGN_BOTTOM:
				if (y < windowHeight)
					y = windowHeight;
				if (y > parentHeight)
					y = parentHeight;
				break;
				
			case UI::CWindow::VERTICAL_ALIGN_CENTER:
				long halfParentHeight = parentHeight / 2;
				long halfWindowHeight = windowHeight / 2;
				long minY = -halfParentHeight + halfWindowHeight;
				long maxY = halfParentHeight - halfWindowHeight;
				if (y < minY)
					y = minY;
				if (y > maxY)
					y = maxY;
				break;
		}
	}
	else
	{
		RECT rect = pWindow->GetRect();
		long screenX = rect.left - m_DragInfo.originalX + x;
		long screenY = rect.top - m_DragInfo.originalY + y;
		
		if (screenX < 0)
		{
			x = x - screenX;
		}
		if (screenY < 0)
		{
			y = y - screenY;
		}
		if (screenX + windowWidth > screenWidth)
		{
			x = x - (screenX + windowWidth - screenWidth);
		}
		if (screenY + windowHeight > screenHeight)
		{
			y = y - (screenY + windowHeight - screenHeight);
		}
	}
}

void CUIDebugger::CalculateAlignedPosition(UI::CWindow* pWindow, long mouseX, long mouseY, long& outX, long& outY)
{
	long desiredScreenX = mouseX - m_DragInfo.dragOffsetX;
	long desiredScreenY = mouseY - m_DragInfo.dragOffsetY;
	
	UI::CWindow* pParent = pWindow->GetParent();
	long parentLeft = 0;
	long parentTop = 0;
	long parentWidth = UI::CWindowManager::Instance().GetScreenWidth();
	long parentHeight = UI::CWindowManager::Instance().GetScreenHeight();
	
	if (pParent)
	{
		RECT parentRect = pParent->GetRect();
		parentLeft = parentRect.left;
		parentTop = parentRect.top;
		parentWidth = pParent->GetWidth();
		parentHeight = pParent->GetHeight();
	}
	
	long relativeX = desiredScreenX - parentLeft;
	long relativeY = desiredScreenY - parentTop;
	
	int hAlign = m_DragInfo.originalHAlign;
	switch (hAlign)
	{
		case UI::CWindow::HORIZONTAL_ALIGN_RIGHT:
			outX = parentWidth - relativeX;
			break;
			
		case UI::CWindow::HORIZONTAL_ALIGN_CENTER:
			outX = relativeX - (parentWidth / 2 - pWindow->GetWidth() / 2);
			break;
			
		default:
			outX = relativeX;
			break;
	}
	
	int vAlign = m_DragInfo.originalVAlign;
	switch (vAlign)
	{
		case UI::CWindow::VERTICAL_ALIGN_BOTTOM:
			outY = parentHeight - relativeY;
			break;
			
		case UI::CWindow::VERTICAL_ALIGN_CENTER:
			outY = relativeY - (parentHeight - pWindow->GetHeight()) / 2;
			break;
			
		default:
			outY = relativeY;
			break;
	}
}

void CUIDebugger::RenderStatusBar()
{
	UI::CWindowManager& wm = UI::CWindowManager::Instance();
	const char* hoverName = "none";
	if (m_pHoveredWindow)
		hoverName = m_pHoveredWindow->GetName() ? m_pHoveredWindow->GetName() : "?";

	std::ostringstream oss;
	oss << "[UI DEBUGGER ON]\n"
		<< "Mouse: " << m_lLastMouseX << ", " << m_lLastMouseY
		<< " | Screen: " << wm.GetScreenWidth() << "x" << wm.GetScreenHeight()
		<< "\nHover: " << hoverName
		<< "\nCtrl+D=off | Ctrl+P=save | LShift=free | Scroll=resize"
		<< "\nCoords = script x/y (uiscript .py values)";

	m_StatusTextInstance.SetValue(oss.str().c_str());
	m_StatusTextInstance.SetColor(0.0f, 1.0f, 0.0f);
	m_StatusTextInstance.SetPosition(8.0f, 8.0f);
	m_StatusTextInstance.Update();
	m_StatusTextInstance.Render();
}

void CUIDebugger::Render()
{
	if (!m_bActivated)
		return;

	RenderStatusBar();

	if (m_pHoveredWindow && !m_DragInfo.isDragging)
	{
		RenderWindowOutline(m_pHoveredWindow, 0xFF00FF00);
		RenderWindowInfo(m_pHoveredWindow);
	}
	
	if (m_DragInfo.isDragging && m_DragInfo.pWindow)
	{
		RenderWindowOutline(m_DragInfo.pWindow, 0xFFFF0000);
		RenderWindowInfo(m_DragInfo.pWindow);
	}
}

void CUIDebugger::RenderWindowOutline(UI::CWindow* pWindow, DWORD color)
{
	if (!pWindow)
		return;

	// Check if this is a TextLine by trying to get text size
	bool isTextLine = false;
	int textWidth = 0, textHeight = 0;
	
	// Try to detect TextLine via Python class name
	PyObject* handler = pWindow->GetHandler();
	if (handler)
	{
		PyObject* pyClass = PyObject_GetAttrString(handler, "__class__");
		if (pyClass)
		{
			PyObject* pyClassName = PyObject_GetAttrString(pyClass, "__name__");
			if (pyClassName && PyString_Check(pyClassName))
			{
				const char* className = PyString_AsString(pyClassName);
				if (className && (strcmp(className, "TextLine") == 0 || 
				                  strcmp(className, "NumberLine") == 0 ||
				                  strstr(className, "Text") != nullptr))
				{
					isTextLine = true;
					// Get text size via Python
					PyObject* pySizeMethod = PyObject_GetAttrString(handler, "GetTextSize");
					if (pySizeMethod && PyCallable_Check(pySizeMethod))
					{
						PyObject* result = PyObject_CallObject(pySizeMethod, NULL);
						if (result && PyTuple_Check(result) && PyTuple_Size(result) >= 2)
						{
							textWidth = PyInt_AsLong(PyTuple_GetItem(result, 0));
							textHeight = PyInt_AsLong(PyTuple_GetItem(result, 1));
						}
						Py_XDECREF(result);
					}
					Py_XDECREF(pySizeMethod);
				}
			}
			Py_XDECREF(pyClassName);
			Py_DECREF(pyClass);
		}
		PyErr_Clear();
	}

	// Color indicators for different modes:
	// TextLine = Yellow
	// SHIFT (Free Mode) = Orange
	// X (Width resize) = Pink/Magenta
	// Z (Height resize) = Cyan/Blue
	if (isTextLine)
		color = 0xFFFFFF00;  // Yellow for TextLine
	else if (m_bFreeMode)
		color = 0xFFFFA500;  // Orange
	else if (m_resizeAxis == RESIZE_WIDTH)
		color = 0xFFFF00FF;  // Pink/Magenta - X key
	else if (m_resizeAxis == RESIZE_HEIGHT)
		color = 0xFF00BFFF;  // Cyan/Blue - Z key
	
	RECT rect = pWindow->GetRect();
	
	// For TextLine with valid text size, adjust the rect
	if (isTextLine && textWidth > 0 && textHeight > 0)
	{
		rect.right = rect.left + textWidth;
		rect.bottom = rect.top + textHeight;
	}
	
	float a = ((color >> 24) & 0xFF) / 255.0f;
	float r = ((color >> 16) & 0xFF) / 255.0f;
	float g = ((color >> 8) & 0xFF) / 255.0f;
	float b = (color & 0xFF) / 255.0f;
	
	CPythonGraphic::Instance().SetDiffuseColor(r, g, b, a);
	
	int lineWidth = 2;
	
	// top
	CPythonGraphic::Instance().RenderBar2d(
		rect.left, 
		rect.top, 
		rect.right, 
		rect.top + lineWidth
	);
	
	// bottom
	CPythonGraphic::Instance().RenderBar2d(
		rect.left, 
		rect.bottom - lineWidth, 
		rect.right, 
		rect.bottom
	);
	
	// left
	CPythonGraphic::Instance().RenderBar2d(
		rect.left, 
		rect.top, 
		rect.left + lineWidth, 
		rect.bottom
	);
	
	// rught
	CPythonGraphic::Instance().RenderBar2d(
		rect.right - lineWidth, 
		rect.top, 
		rect.right, 
		rect.bottom
	);
}

void CUIDebugger::RenderWindowInfo(UI::CWindow* pWindow)
{
	if (!pWindow)
		return;

	long scriptX = 0;
	long scriptY = 0;
	GetWindowScriptCoords(pWindow, scriptX, scriptY);

	std::string elementName;
	std::string scriptFile;
	PyObject* handler = pWindow->GetHandler();
	if (handler)
	{
		std::string pyValue;
		if (UiDebugger_ReadPyString(handler, "_elementName", pyValue))
			elementName = pyValue;
		if (UiDebugger_ReadPyString(handler, "_scriptFile", pyValue))
			scriptFile = pyValue;
		PyErr_Clear();
	}

	auto Hor = [&](auto a) {
		return (a == UI::CWindow::HORIZONTAL_ALIGN_LEFT)   ? "L" :
			   (a == UI::CWindow::HORIZONTAL_ALIGN_CENTER) ? "C" :
															 "R";
	};

	auto Ver = [&](auto a) {
		return (a == UI::CWindow::VERTICAL_ALIGN_TOP)	  ? "T" :
			   (a == UI::CWindow::VERTICAL_ALIGN_CENTER)   ? "C" :
															 "B";
	};

	const char* windowName = pWindow->GetName() ? pWindow->GetName() : "unnamed";
	std::ostringstream oss;
	if (!elementName.empty())
		oss << elementName << " (" << windowName << ")\n";
	else
		oss << windowName << "\n";

	oss << "Script: x=" << scriptX << ", y=" << scriptY
		<< "\nSize: " << pWindow->GetWidth() << "x" << pWindow->GetHeight()
		<< "\nAlign: " << Hor(pWindow->GetHorizontalAlign()) 
					   << Ver(pWindow->GetVerticalAlign());

	if (!scriptFile.empty())
	{
		size_t slashPos = scriptFile.find_last_of("/\\");
		std::string shortFile = (slashPos != std::string::npos) ? scriptFile.substr(slashPos + 1) : scriptFile;
		oss << "\nFile: " << shortFile;
	}

	if (IsTextPickWindow(pWindow))
		oss << "\n[TEXT]";

	m_InfoTextInstance.SetValue(oss.str().c_str());
	m_InfoTextInstance.Update();

	int textW, textH;
	m_InfoTextInstance.GetTextSize(&textW, &textH);

	RECT rect = pWindow->GetRect();
	long pickW = 0, pickH = 0;
	GetTextPickSize(pWindow, pickW, pickH);
	if (IsTextPickWindow(pWindow) && pickW > 0 && pickH > 0)
	{
		rect.right = rect.left + pickW;
		rect.bottom = rect.top + pickH;
	}

	long textX = rect.right - 5;
	long textY = rect.top - textH - 10;

	if (textY < 0)
		textY = rect.top + 10;

	long leftEdge = textX - textW;
	if (leftEdge < 0)
		textX -= leftEdge;

	m_InfoTextInstance.SetPosition((float)textX, (float)textY);
	m_InfoTextInstance.Update();
	m_InfoTextInstance.Render();
}

void CUIDebugger::AddResizeAxis(EResizeAxis axis)
{
	if (m_resizeAxis == RESIZE_BOTH)
		m_resizeAxis = RESIZE_NONE;
	
	m_resizeAxis |= axis;
}

void CUIDebugger::RemoveResizeAxis(EResizeAxis axis)
{
	m_resizeAxis &= ~axis;

	if (m_resizeAxis == RESIZE_NONE)
		m_resizeAxis = RESIZE_BOTH;
}

int CUIDebugger::GetResizeAxis() const
{
	return m_resizeAxis;
}

CUIDebugger::EResizePolicy CUIDebugger::GetWindowResizePolicy(UI::CWindow* pWindow)
{
	if (!pWindow)
		return RESIZE_POLICY_NONE;
	
	PyObject* handler = pWindow->GetHandler();
	if (!handler)
		return RESIZE_POLICY_NONE;
	
	// All windows can be resized in debug mode
	return RESIZE_POLICY_BOTH;
}

bool CUIDebugger::IsResizableType(UI::CWindow* pWindow)
{
	return GetWindowResizePolicy(pWindow) != RESIZE_POLICY_NONE;
}

void TryCall(PyObject* handler, const char* func, long a, long b = -1)
{
	if (!handler)
		return;
	if (!PyObject_HasAttrString(handler, func))
		return;
	
	PyObject* result = nullptr;
	if (b >= 0)
	{
		result = PyObject_CallMethod(
			handler,
			const_cast<char*>(func),
			const_cast<char*>("ii"),
			a, b
		);
	}
	else
	{
		result = PyObject_CallMethod(
			handler,
			const_cast<char*>(func),
			const_cast<char*>("i"),
			a
		);
	}
	
	if (!result)
	{
		PyErr_Clear();
		return;
	}
	Py_DECREF(result);
}

void CUIDebugger::AdjustWindowSize(UI::CWindow* pWindow, long delta)
{
	if (!pWindow)
		return;
	
	PyObject* handler = pWindow->GetHandler();
	if (!handler)
		return;
	
	EResizePolicy windowPolicy = GetWindowResizePolicy(pWindow);
	if (windowPolicy == RESIZE_POLICY_NONE)
		return;
	
	int userAxis = GetResizeAxis(); // RESIZE_WIDTH | RESIZE_HEIGHT | RESIZE_BOTH
	
	long curW = pWindow->GetWidth();
	long curH = pWindow->GetHeight();
	long diff = (delta > 0) ? 5 : -5;
	
	bool resizeWidth = (windowPolicy & RESIZE_POLICY_WIDTH_ONLY) && (userAxis & RESIZE_WIDTH);
	bool resizeHeight = (windowPolicy & RESIZE_POLICY_HEIGHT_ONLY) && (userAxis & RESIZE_HEIGHT);
	
	if (!resizeWidth && !resizeHeight)
		return;
	
	long newW = resizeWidth ? (curW + diff) : curW;
	long newH = resizeHeight ? (curH + diff) : curH;
	
	if (newW < 10) newW = 10;
	if (newH < 10) newH = 10;
	
	if (resizeWidth && resizeHeight)
	{
		if (PyObject_HasAttrString(handler, "SetSize"))
		{
			TryCall(handler, "SetSize", newW, newH);
		}
	}
	else if (resizeWidth)
	{
		if (PyObject_HasAttrString(handler, "SetWidth"))
		{
			TryCall(handler, "SetWidth", newW);
		}
		else if (PyObject_HasAttrString(handler, "SetSize"))
		{
			TryCall(handler, "SetSize", newW, newH);
		}
	}
	else if (resizeHeight)
	{
		if (PyObject_HasAttrString(handler, "SetHeight"))
		{
			TryCall(handler, "SetHeight", newH);
		}
		else if (PyObject_HasAttrString(handler, "SetSize"))
		{
			TryCall(handler, "SetSize", newW, newH);
		}
	}
}

bool CUIDebugger::IsResizeAxisActive() const
{
	// Returns true if Z or X (or both) are held, meaning resize mode is active
	// RESIZE_BOTH is the default when no axis key is pressed
	return m_resizeAxis != RESIZE_BOTH;
}

void CUIDebugger::ResizeByAmount(int amount)
{
	if (!m_bActivated)
		return;
	
	UI::CWindow* pTargetWindow = nullptr;
	
	if (m_DragInfo.isDragging && m_DragInfo.pWindow)
		pTargetWindow = m_DragInfo.pWindow;
	else if (m_pHoveredWindow)
		pTargetWindow = m_pHoveredWindow;
	
	if (!pTargetWindow)
		return;
	
	PyObject* handler = pTargetWindow->GetHandler();
	if (!handler)
		return;
	
	int userAxis = GetResizeAxis();
	
	long curW = pTargetWindow->GetWidth();
	long curH = pTargetWindow->GetHeight();
	
	bool resizeWidth = (userAxis & RESIZE_WIDTH) != 0;
	bool resizeHeight = (userAxis & RESIZE_HEIGHT) != 0;
	
	long newW = resizeWidth ? (curW + amount) : curW;
	long newH = resizeHeight ? (curH + amount) : curH;
	
	if (newW < 10) newW = 10;
	if (newH < 10) newH = 10;
	
	if (resizeWidth && resizeHeight)
	{
		if (PyObject_HasAttrString(handler, "SetSize"))
			TryCall(handler, "SetSize", newW, newH);
	}
	else if (resizeWidth)
	{
		if (PyObject_HasAttrString(handler, "SetWidth"))
			TryCall(handler, "SetWidth", newW);
		else if (PyObject_HasAttrString(handler, "SetSize"))
			TryCall(handler, "SetSize", newW, newH);
	}
	else if (resizeHeight)
	{
		if (PyObject_HasAttrString(handler, "SetHeight"))
			TryCall(handler, "SetHeight", newH);
		else if (PyObject_HasAttrString(handler, "SetSize"))
			TryCall(handler, "SetSize", newW, newH);
	}
	
	// Mark this window as size-modified and save
	std::ostringstream keyStream;
	keyStream << std::hex << reinterpret_cast<uintptr_t>(pTargetWindow);
	std::string key = keyStream.str();
	
	auto it = m_WindowPositions.find(key);
	if (it != m_WindowPositions.end())
	{
		it->second.width = newW;
		it->second.height = newH;
		it->second.sizeModified = true;
	}
	else
	{
		// First resize - need to save original size first
		SaveWindowPosition(pTargetWindow);
		auto newIt = m_WindowPositions.find(key);
		if (newIt != m_WindowPositions.end())
		{
			// Now update with new size
			newIt->second.width = newW;
			newIt->second.height = newH;
			newIt->second.sizeModified = true;
		}
	}
}

void CUIDebugger::OnMouseWheel(long delta)
{
	if (!m_bActivated)
		return;
	
	UI::CWindow* pTargetWindow = nullptr;
	
	if (m_DragInfo.isDragging && m_DragInfo.pWindow)
		pTargetWindow = m_DragInfo.pWindow;
	else if (m_pHoveredWindow)
		pTargetWindow = m_pHoveredWindow;
	
	if (pTargetWindow && IsResizableType(pTargetWindow))
		AdjustWindowSize(pTargetWindow, delta);
}
#endif
#pragma once

#ifdef ENABLE_DEBUG_OVERLAY

#include "../EterBase/Singleton.h"

// UI perf counters — instrument CWindow tree. Overlay: F10 (UiTraceDebug).
namespace UiPerfDiag
{
	enum ELeaf
	{
		LEAF_IMAGE = 0,
		LEAF_EXPANDED_IMAGE,
		LEAF_TEXT,
		LEAF_BUTTON,
		LEAF_ANI_IMAGE,
		LEAF_SLOT,
		LEAF_OTHER,
		LEAF_COUNT
	};

	enum { kTopNames = 16, kNameLen = 48 };

	struct STopEntry
	{
		char szName[kNameLen];
		unsigned count;
	};

	struct SFrameStats
	{
		float msUpdate;
		float msRender;
		unsigned updateVisit;
		unsigned updateSkipHidden;
		unsigned updatePythonCall;
		unsigned updatePythonSkip;
		unsigned renderVisit;
		unsigned renderSkipHidden;
		unsigned renderPythonCall;
		unsigned renderPythonSkip;
		unsigned leaf[LEAF_COUNT];
		unsigned leafTotal;
		unsigned topCount;
		STopEntry top[kTopNames];
	};

	void SetEnabled(bool b);
	bool IsEnabled();

	void BeginUpdate();
	void EndUpdate();
	void BeginRender();
	void EndRender();

	void NoteUpdateVisit(bool bSkippedHidden);
	void NoteUpdatePython(bool bCalled);
	void NoteRenderVisit(bool bSkippedHidden);
	void NoteRenderPython(bool bCalled);
	void NoteLeaf(ELeaf leaf, const char* szName);

	// Last completed frame (stable for overlay / log).
	const SFrameStats& GetDisplayStats();
	void FlushLog(bool bForce);
}

#endif // ENABLE_DEBUG_OVERLAY

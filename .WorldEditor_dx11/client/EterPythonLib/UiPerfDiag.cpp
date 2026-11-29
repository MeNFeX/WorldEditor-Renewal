#include "StdAfx.h"

#ifdef ENABLE_DEBUG_OVERLAY

#include "UiPerfDiag.h"
#include <cstdio>
#include <cstring>

namespace UiPerfDiag
{
	namespace
	{
		bool s_bEnabled = false;
		SFrameStats s_cur;
		SFrameStats s_disp;
		LARGE_INTEGER s_freq;
		LARGE_INTEGER s_t0;
		bool s_bFreqInit = false;
		FILE* s_pLog = nullptr;

		struct SNameAcc
		{
			char szName[kNameLen];
			unsigned count;
			bool used;
		};
		SNameAcc s_names[64];

		void EnsureFreq()
		{
			if (!s_bFreqInit)
			{
				QueryPerformanceFrequency(&s_freq);
				s_bFreqInit = true;
			}
		}

		float ElapsedMs(const LARGE_INTEGER& t0)
		{
			LARGE_INTEGER t1;
			QueryPerformanceCounter(&t1);
			return (float)((double)(t1.QuadPart - t0.QuadPart) * 1000.0 / (double)s_freq.QuadPart);
		}

		void ResetCur()
		{
			memset(&s_cur, 0, sizeof(s_cur));
			for (int i = 0; i < 64; ++i)
				s_names[i].used = false;
		}

		void AddName(const char* szName)
		{
			if (!szName || !szName[0])
				szName = "(unnamed)";
			for (int i = 0; i < 64; ++i)
			{
				if (s_names[i].used && 0 == strcmp(s_names[i].szName, szName))
				{
					++s_names[i].count;
					return;
				}
			}
			for (int i = 0; i < 64; ++i)
			{
				if (!s_names[i].used)
				{
					s_names[i].used = true;
					strncpy_s(s_names[i].szName, szName, _TRUNCATE);
					s_names[i].count = 1;
					return;
				}
			}
			// Table full: fold into last bucket.
			++s_names[63].count;
		}

		void BuildTop()
		{
			s_cur.topCount = 0;
			for (int n = 0; n < kTopNames; ++n)
			{
				int best = -1;
				unsigned bestC = 0;
				for (int i = 0; i < 64; ++i)
				{
					if (!s_names[i].used || s_names[i].count == 0)
						continue;
					bool taken = false;
					for (unsigned t = 0; t < s_cur.topCount; ++t)
					{
						if (0 == strcmp(s_cur.top[t].szName, s_names[i].szName))
						{
							taken = true;
							break;
						}
					}
					if (taken)
						continue;
					if (s_names[i].count > bestC)
					{
						bestC = s_names[i].count;
						best = i;
					}
				}
				if (best < 0)
					break;
				strncpy_s(s_cur.top[s_cur.topCount].szName, s_names[best].szName, _TRUNCATE);
				s_cur.top[s_cur.topCount].count = s_names[best].count;
				++s_cur.topCount;
			}
		}

		void OpenLog()
		{
			// ui_trace.txt stays off. F10 overlay still uses in-memory stats.
		}

		void WriteLogLine()
		{
			if (!s_pLog)
				return;
			fprintf(s_pLog,
				"upd=%.2fms vis=%u skipH=%u py=%u/%u | ren=%.2fms vis=%u skipH=%u py=%u/%u | "
				"leaf img=%u exp=%u txt=%u btn=%u ani=%u slot=%u oth=%u tot=%u\n",
				s_disp.msUpdate, s_disp.updateVisit, s_disp.updateSkipHidden,
				s_disp.updatePythonCall, s_disp.updatePythonSkip,
				s_disp.msRender, s_disp.renderVisit, s_disp.renderSkipHidden,
				s_disp.renderPythonCall, s_disp.renderPythonSkip,
				s_disp.leaf[LEAF_IMAGE], s_disp.leaf[LEAF_EXPANDED_IMAGE], s_disp.leaf[LEAF_TEXT],
				s_disp.leaf[LEAF_BUTTON], s_disp.leaf[LEAF_ANI_IMAGE], s_disp.leaf[LEAF_SLOT],
				s_disp.leaf[LEAF_OTHER], s_disp.leafTotal);
			if (s_disp.topCount > 0)
			{
				fprintf(s_pLog, "  TOP:");
				for (unsigned i = 0; i < s_disp.topCount && i < 8; ++i)
					fprintf(s_pLog, " %s=%u", s_disp.top[i].szName, s_disp.top[i].count);
				fprintf(s_pLog, "\n");
			}
			fflush(s_pLog);
		}
	}

	void SetEnabled(bool b)
	{
		s_bEnabled = b;
		if (b)
		{
			OpenLog();
			ResetCur();
			memset(&s_disp, 0, sizeof(s_disp));
			if (s_pLog)
				fprintf(s_pLog, "--- F10 ON ---\n"), fflush(s_pLog);
		}
		else
		{
			if (s_pLog)
			{
				fprintf(s_pLog, "--- F10 OFF ---\n");
				fclose(s_pLog);
				s_pLog = nullptr;
			}
		}
	}

	bool IsEnabled()
	{
		return s_bEnabled;
	}

	void BeginUpdate()
	{
		if (!s_bEnabled)
			return;
		EnsureFreq();
		ResetCur();
		QueryPerformanceCounter(&s_t0);
	}

	void EndUpdate()
	{
		if (!s_bEnabled)
			return;
		s_cur.msUpdate = ElapsedMs(s_t0);
	}

	void BeginRender()
	{
		if (!s_bEnabled)
			return;
		EnsureFreq();
		QueryPerformanceCounter(&s_t0);
	}

	void EndRender()
	{
		if (!s_bEnabled)
			return;
		s_cur.msRender = ElapsedMs(s_t0);
		BuildTop();
		s_disp = s_cur;
		WriteLogLine();
	}

	void NoteUpdateVisit(bool bSkippedHidden)
	{
		if (!s_bEnabled)
			return;
		++s_cur.updateVisit;
		if (bSkippedHidden)
			++s_cur.updateSkipHidden;
	}

	void NoteUpdatePython(bool bCalled)
	{
		if (!s_bEnabled)
			return;
		if (bCalled)
			++s_cur.updatePythonCall;
		else
			++s_cur.updatePythonSkip;
	}

	void NoteRenderVisit(bool bSkippedHidden)
	{
		if (!s_bEnabled)
			return;
		++s_cur.renderVisit;
		if (bSkippedHidden)
			++s_cur.renderSkipHidden;
	}

	void NoteRenderPython(bool bCalled)
	{
		if (!s_bEnabled)
			return;
		if (bCalled)
			++s_cur.renderPythonCall;
		else
			++s_cur.renderPythonSkip;
	}

	void NoteLeaf(ELeaf leaf, const char* szName)
	{
		if (!s_bEnabled)
			return;
		if (leaf < 0 || leaf >= LEAF_COUNT)
			leaf = LEAF_OTHER;
		++s_cur.leaf[leaf];
		++s_cur.leafTotal;
		AddName(szName);
	}

	const SFrameStats& GetDisplayStats()
	{
		return s_disp;
	}

	void FlushLog(bool /*bForce*/)
	{
		if (s_pLog)
			fflush(s_pLog);
	}
}

#endif // ENABLE_DEBUG_OVERLAY

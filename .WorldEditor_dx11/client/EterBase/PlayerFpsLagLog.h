#pragma once

/*
 * Always-on player / fake-player FPS lag dump (1 Hz).
 * Output: client-test/logs/player-fpslag.txt
 *
 * Captures PC/mount/VS_INST/deform/draw/tris/CPU so we can fix without guessing.
 */

#include <windows.h>
#include <stdio.h>
#include <time.h>
#include <string.h>
#include <psapi.h>

#include "ClientPath.h"
#include "Timer.h"

#pragma comment(lib, "psapi.lib")

#ifndef PLAYER_FPSLAG_LOG_FILE
#define PLAYER_FPSLAG_LOG_FILE CLIENT_LOG_PATH("player-fpslag.txt")
#endif

struct SPlayerFpsLagSnapshot
{
	float fps;
	float avgMs;
	float worstMs;
	float frameMs;

	unsigned alive;
	unsigned dead;
	unsigned pc;
	unsigned pcMounted;
	unsigned pcOnFoot;
	unsigned stones;
	unsigned enemies;
	unsigned effects;

	unsigned modelParts;
	unsigned partsInstanced;
	unsigned partsSingle;

	unsigned vsBatches;
	unsigned vsInstances;
	unsigned vsDraws;
	unsigned pcVsBatches;
	unsigned pcVsInstances;
	unsigned pcVsDraws;
	unsigned pcVsCollectOk;
	unsigned pcVsCollectFail;
	unsigned pcVsSharedBlocked;

	unsigned deformSingle;
	unsigned deformBatch;
	unsigned deformBatchDispatches;
	unsigned deformBatchEnqueued;

	unsigned drawsTotal;
	unsigned trisTotal;
	unsigned drawsPC;
	unsigned trisPC;
	unsigned drawsMob;
	unsigned trisMob;
	unsigned drawsNpc;
	unsigned trisNpc;
	unsigned drawsEfx;
	unsigned trisEfx;
	unsigned namesActive;

	float msUpdChars;
	float msDeform;
	float msCharsRender;
	float msEffectsRender;
	float msEffectsUpdate;
	float msText;
	float msBg;
	float msUi;
	float msPresent;

	int flagPcs;
	int flagPcBodyBatch;
	int flagGearLod;
	int flagSharedPosePc;
	int overloadLevel;
	int renderPreset;
	unsigned width;
	unsigned height;
	int vsync;
	unsigned targetFps;

	double memWsMB;
	double memPrivMB;
};

inline FILE*& PlayerFpsLagLog_File()
{
	static FILE* s_fp = NULL;
	return s_fp;
}

inline DWORD& PlayerFpsLagLog_LastFlushMs()
{
	static DWORD s_ms = 0;
	return s_ms;
}

inline DWORD& PlayerFpsLagLog_FrameCount()
{
	static DWORD s_n = 0;
	return s_n;
}

inline DWORD& PlayerFpsLagLog_SumFrameMs()
{
	static DWORD s_s = 0;
	return s_s;
}

inline DWORD& PlayerFpsLagLog_WorstFrameMs()
{
	static DWORD s_w = 0;
	return s_w;
}

inline void PlayerFpsLagLog_Ensure()
{
	FILE*& fp = PlayerFpsLagLog_File();
	if (fp)
		return;

	ClientPath_EnsureDir(CLIENT_LOGS_DIR);

	const char* root = ClientPath_GetClientRoot();
	char absPath[MAX_PATH];
	if (root && root[0])
	{
		_snprintf(absPath, sizeof(absPath), "%s\\%s", root, PLAYER_FPSLAG_LOG_FILE);
		absPath[sizeof(absPath) - 1] = '\0';
		fp = fopen(absPath, "w");
	}
	if (!fp)
		fp = fopen(PLAYER_FPSLAG_LOG_FILE, "w");

	PlayerFpsLagLog_LastFlushMs() = ELTimer_GetMSec();
	if (!fp)
		return;

	const time_t ct = time(NULL);
	struct tm ctm = *localtime(&ct);
	fprintf(fp,
		"=== PLAYER FPS LAG LOG (1Hz, always-on) ===\n"
		"time=%04d-%02d-%02d %02d:%02d:%02d\n"
		"file=%s\n"
		"purpose: diagnose fake-player / PC crowd FPS (no cull guessing)\n"
		"read: fps + drawsPC/trisPC + alone vs vsInst + deform + mount split + flags\n"
		"====\n",
		ctm.tm_year + 1900, ctm.tm_mon + 1, ctm.tm_mday,
		ctm.tm_hour, ctm.tm_min, ctm.tm_sec,
		PLAYER_FPSLAG_LOG_FILE);
	fflush(fp);
}

inline void PlayerFpsLagLog_OnFrameEnd(DWORD frameMs)
{
	++PlayerFpsLagLog_FrameCount();
	PlayerFpsLagLog_SumFrameMs() += frameMs;
	if (frameMs > PlayerFpsLagLog_WorstFrameMs())
		PlayerFpsLagLog_WorstFrameMs() = frameMs;
}

inline void PlayerFpsLagLog_WriteSnapshot(const SPlayerFpsLagSnapshot& s)
{
	PlayerFpsLagLog_Ensure();
	FILE* fp = PlayerFpsLagLog_File();
	if (!fp)
		return;

	const time_t ct = time(NULL);
	struct tm ctm = *localtime(&ct);

	fprintf(fp,
		"\n[%02d:%02d:%02d] fps=%.1f avg=%.1fms worst=%.0fms frame=%.1fms | memWS=%.0fMB priv=%.0fMB\n",
		ctm.tm_hour, ctm.tm_min, ctm.tm_sec,
		s.fps, s.avgMs, s.worstMs, s.frameMs, s.memWsMB, s.memPrivMB);

	fprintf(fp,
		"  ENT  alive=%u dead=%u pc=%u mounted=%u onFoot=%u stones=%u enemies=%u efx=%u\n",
		s.alive, s.dead, s.pc, s.pcMounted, s.pcOnFoot, s.stones, s.enemies, s.effects);

	fprintf(fp,
		"  PART parts=%u instanced=%u single=%u (%.2f parts/pc)\n",
		s.modelParts, s.partsInstanced, s.partsSingle,
		s.pc > 0 ? (double)s.modelParts / (double)s.pc : 0.0);

	fprintf(fp,
		"  VS   bat=%u inst=%u draws=%u | PCvs bat=%u inst=%u draws=%u ok=%u fail=%u sharedBlk=%u\n",
		s.vsBatches, s.vsInstances, s.vsDraws,
		s.pcVsBatches, s.pcVsInstances, s.pcVsDraws,
		s.pcVsCollectOk, s.pcVsCollectFail, s.pcVsSharedBlocked);

	fprintf(fp,
		"  DEF  single=%u batchEnt=%u batchDisp=%u enqueued=%u\n",
		s.deformSingle, s.deformBatch, s.deformBatchDispatches, s.deformBatchEnqueued);

	fprintf(fp,
		"  DRAW total=%u tris=%u | PC=%u/%u | MOB=%u/%u | NPC=%u/%u | EFX=%u/%u | names=%u\n",
		s.drawsTotal, s.trisTotal,
		s.drawsPC, s.trisPC,
		s.drawsMob, s.trisMob,
		s.drawsNpc, s.trisNpc,
		s.drawsEfx, s.trisEfx,
		s.namesActive);

	fprintf(fp,
		"  MS   updC=%.2f def=%.2f chrR=%.2f efxU=%.2f efxR=%.2f text=%.2f bg=%.2f hud=%.2f pre=%.2f\n",
		s.msUpdChars, s.msDeform, s.msCharsRender,
		s.msEffectsUpdate, s.msEffectsRender, s.msText, s.msBg, s.msUi, s.msPresent);

	fprintf(fp,
		"  FLAG PCS=%d pcBodyBatch=%d gearLod=%d sharedPosePc=%d overloadL=%d preset=%d "
		"vsync=%d tgtFps=%u res=%ux%u\n",
		s.flagPcs, s.flagPcBodyBatch, s.flagGearLod, s.flagSharedPosePc,
		s.overloadLevel, s.renderPreset, s.vsync, s.targetFps, s.width, s.height);

	// Diagnosis hints for the next repair pass
	if (s.fps > 0.0f && s.fps < 30.0f)
	{
		fprintf(fp, "  !! LOW FPS\n");
		if (s.pcMounted > 0 && s.pcVsInstances == 0)
			fprintf(fp, "  tip: mounted PCs = solo MODE_HORSE CS (seat-safe); horses use model-keyed CS batch\n");
		if (s.drawsPC > 2000)
			fprintf(fp, "  tip: drawsPC=%u huge — body/hair/weapon/sash each draw; need PC VS_INST or part coalesce\n", s.drawsPC);
		if (s.trisPC > 5000000u)
			fprintf(fp, "  tip: trisPC=%u — geometric storm; LOD meshes / shared pose on foot / fewer attach parts\n", s.trisPC);
		if (s.effects > 2000)
			fprintf(fp, "  tip: efx=%u — attach FX update/render dominates (see efxU/efxR ms)\n", s.effects);
		if (s.partsSingle > s.partsInstanced && s.pcOnFoot > 50)
			fprintf(fp, "  tip: onFoot=%u but parts mostly single — Collect/eligibility failing for PC VS_INST\n", s.pcOnFoot);
		if (s.msEffectsUpdate > 50.0f || s.msEffectsRender > 40.0f)
			fprintf(fp, "  tip: effects ms high (upd=%.1f rnd=%.1f) — FX LOD path, not cull bodies\n",
				s.msEffectsUpdate, s.msEffectsRender);
		if (s.msDeform > 30.0f)
			fprintf(fp, "  tip: deform=%.1fms — MeshDeform CS / Granny pose; raise stagger or shared pose on-foot\n", s.msDeform);
		if (s.flagPcBodyBatch)
			fprintf(fp, "  warn: pcBodyBatch=1 — historically caused invisible PART_MAIN under mass\n");
	}

	fflush(fp);
}

inline void PlayerFpsLagLog_FlushIfDue(const SPlayerFpsLagSnapshot& live)
{
	const DWORD now = ELTimer_GetMSec();
	if (now - PlayerFpsLagLog_LastFlushMs() < 1000)
		return;

	const DWORD n = PlayerFpsLagLog_FrameCount();
	SPlayerFpsLagSnapshot s = live;
	if (n > 0)
	{
		s.avgMs = (float)PlayerFpsLagLog_SumFrameMs() / (float)n;
		s.worstMs = (float)PlayerFpsLagLog_WorstFrameMs();
		s.fps = (s.avgMs > 0.01f) ? (1000.0f / s.avgMs) : 0.0f;
	}

	PROCESS_MEMORY_COUNTERS_EX pmc;
	ZeroMemory(&pmc, sizeof(pmc));
	pmc.cb = sizeof(pmc);
	if (GetProcessMemoryInfo(GetCurrentProcess(), (PROCESS_MEMORY_COUNTERS*)&pmc, sizeof(pmc)))
	{
		s.memWsMB = (double)pmc.WorkingSetSize / (1024.0 * 1024.0);
		s.memPrivMB = (double)(pmc.PrivateUsage ? pmc.PrivateUsage : pmc.PagefileUsage) / (1024.0 * 1024.0);
	}

	PlayerFpsLagLog_WriteSnapshot(s);

	PlayerFpsLagLog_FrameCount() = 0;
	PlayerFpsLagLog_SumFrameMs() = 0;
	PlayerFpsLagLog_WorstFrameMs() = 0;
	PlayerFpsLagLog_LastFlushMs() = now;
}

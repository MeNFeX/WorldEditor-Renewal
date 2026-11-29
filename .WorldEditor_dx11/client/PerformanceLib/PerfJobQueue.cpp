#include "StdAfx.h"
#include "PerfJobQueue.h"

#if PERF_SYSTEM_ENABLED()

#include <algorithm>
#include <profileapi.h>
#include <stdio.h>

#if PERF_JOB_WORKERS()
#include <thread>
#include <intrin.h>
#endif

#include "../EterBase/PerfBenchLog.h"

namespace
{
#if PERF_JOB_WORKERS()
	uint32_t ClampWorkerCount()
	{
		unsigned hw = std::thread::hardware_concurrency();
		if (hw == 0)
			hw = 4;
		unsigned n = (hw > 1) ? (hw - 1) : 1;
		if (n < 2)
			n = 2;
		// Was 4: on 8C/16T CPUs pre-sample / culling / sort used <1/3 of the cores.
		// Keep 1 core for the main thread + 1 for driver/OS.
		if (hw >= 6 && n > hw - 2)
			n = hw - 2;
		if (n > 12)
			n = 12;
		return (uint32_t)n;
	}
#endif

	inline int64_t JqNow()
	{
		LARGE_INTEGER t;
		QueryPerformanceCounter(&t);
		return t.QuadPart;
	}

	// ---- v114: per-queue statistics for perf_bench ("jobs" line) ----------------
	struct SJqStat
	{
		const char* name;
		uint32_t workers;
		std::atomic<uint32_t> par;        // batches run on the pool
		std::atomic<uint32_t> ser;        // calls that ran serially (too small / nested)
		std::atomic<uint32_t> jobs;       // jobs (chunks) in pool batches
		std::atomic<uint32_t> wkJobs;     // of those, run by workers
		std::atomic<int64_t> wall;        // flusher ticks inside pool batches
		std::atomic<int64_t> help;        // flusher ticks running jobs itself
		std::atomic<int64_t> wait;        // flusher ticks waiting after its own work
		std::atomic<int64_t> wakeSum;     // publish -> worker enter
		std::atomic<int64_t> wakeMax;
		std::atomic<uint32_t> entered;    // workers that entered batches
		std::atomic<uint32_t> empty;      // entered but found nothing left
	};
	constexpr int kJqSlots = 6;
	SJqStat g_jq[kJqSlots];
	std::atomic<int> g_jqUsed(0);

	void JqAtomicMax(std::atomic<int64_t>& a, int64_t v)
	{
		int64_t cur = a.load(std::memory_order_relaxed);
		while (v > cur && !a.compare_exchange_weak(cur, v, std::memory_order_relaxed))
		{
		}
	}

	void JqReset()
	{
		const int used = (std::min)(g_jqUsed.load(), kJqSlots);
		for (int i = 0; i < used; ++i)
		{
			SJqStat& s = g_jq[i];
			s.par = 0; s.ser = 0; s.jobs = 0; s.wkJobs = 0;
			s.wall = 0; s.help = 0; s.wait = 0; s.wakeSum = 0; s.wakeMax = 0;
			s.entered = 0; s.empty = 0;
		}
	}

	void JqReport(char* out, size_t outSize, unsigned frames)
	{
		if (!out || outSize == 0)
		{
			JqReset();
			return;
		}
		if (frames == 0)
			frames = 1;
		LARGE_INTEGER f;
		QueryPerformanceFrequency(&f);
		const double msPerTick = f.QuadPart > 0 ? 1000.0 / (double)f.QuadPart : 0.0;
		const double usPerTick = msPerTick * 1000.0;
		int n = _snprintf(out, outSize, "jobs(per frame):");
		const int used = (std::min)(g_jqUsed.load(), kJqSlots);
		for (int i = 0; i < used && n > 0 && (size_t)n < outSize; ++i)
		{
			const SJqStat& s = g_jq[i];
			const uint32_t par = s.par.load();
			const uint32_t ser = s.ser.load();
			if (par == 0 && ser == 0)
				continue;
			const uint32_t jobs = s.jobs.load();
			const uint32_t entered = s.entered.load();
			const double fr = (double)frames;
			const int k = _snprintf(out + n, outSize - (size_t)n,
				" %s[w=%u] par=%.1f ser=%.1f jobs=%.0f wall=%.3f help=%.3f wait=%.3f wk%%=%.0f wake=%.0fus max=%.0fus in=%.1f empty=%.1f;",
				s.name ? s.name : "q", s.workers,
				par / fr, ser / fr, jobs / fr,
				(double)s.wall.load() * msPerTick / fr,
				(double)s.help.load() * msPerTick / fr,
				(double)s.wait.load() * msPerTick / fr,
				jobs ? 100.0 * (double)s.wkJobs.load() / (double)jobs : 0.0,
				entered ? (double)s.wakeSum.load() * usPerTick / (double)entered : 0.0,
				(double)s.wakeMax.load() * usPerTick,
				par ? (double)entered / (double)par : 0.0,
				par ? (double)s.empty.load() / (double)par : 0.0);
			if (k < 0)
				break;
			n += k;
		}
		out[outSize - 1] = '\0';
		JqReset();
	}

	const bool g_jqRegistered = (PerfBench_ExtraProvider3() = &JqReport, true);

	int JqAllocSlot()
	{
		const int i = g_jqUsed.fetch_add(1);
		return i < kJqSlots ? i : -1;
	}
}

CPerfJobQueue::CPerfJobQueue()
	: m_workerCount(0)
	, m_lastFlushWaitTicks(0)
	, m_statSlot(-1)
#if PERF_JOB_WORKERS()
	, m_nextJob(0)
	, m_jobsLeft(0)
	, m_batchTotal(0)
	, m_batchGeneration(0)
	, m_flushDepth(0)
	, m_activeWorkers(0)
	, m_batchOpen(false)
	, m_stop(false)
	, m_started(false)
	, m_pRange(nullptr)
	, m_rangeCount(0)
	, m_rangeGrain(0)
	, m_batchStartQpc(0)
	, m_statWakeSum(0)
	, m_statWakeMax(0)
	, m_statEntered(0)
	, m_statWorkerJobs(0)
	, m_statEmptyEnter(0)
#if PERF_JOBQ_FAST()
	, m_hSem(nullptr)
	, m_openGen(0)
	, m_inside(0)
	, m_sleepers(0)
	, m_stopFast(false)
	, m_genCounter(0)
#endif
#endif
{
#if PERF_JOB_WORKERS()
	m_workerCount = ClampWorkerCount();
#endif
	(void)g_jqRegistered;
	m_statSlot = JqAllocSlot();
	if (m_statSlot >= 0)
	{
		g_jq[m_statSlot].name = "q";
		g_jq[m_statSlot].workers = m_workerCount;
	}
}

CPerfJobQueue::~CPerfJobQueue()
{
	ShutdownWorkers();
}

void CPerfJobQueue::SetStatsName(const char* name)
{
	if (m_statSlot >= 0 && name)
		g_jq[m_statSlot].name = name;
}

void CPerfJobQueue::Enqueue(JobFn fn)
{
	if (fn)
		m_jobs.emplace_back(std::move(fn));
}

void CPerfJobQueue::Clear()
{
	m_jobs.clear();
}

uint32_t CPerfJobQueue::FlushSerial()
{
	m_lastFlushWaitTicks = 0;
	uint32_t n = 0;
	for (auto& job : m_jobs)
	{
		if (job)
		{
			job();
			++n;
		}
	}
	m_jobs.clear();
	if (m_statSlot >= 0 && n)
		g_jq[m_statSlot].ser.fetch_add(1, std::memory_order_relaxed);
	return n;
}

#if PERF_JOB_WORKERS()

void CPerfJobQueue::RunJob(uint32_t i)
{
	try
	{
		if (m_pRange)
		{
			const uint32_t begin = i * m_rangeGrain;
			if (begin < m_rangeCount)
			{
				const uint32_t end = (std::min)(begin + m_rangeGrain, m_rangeCount);
				(*m_pRange)(begin, end);
			}
		}
		else if (i < m_batchJobs.size() && m_batchJobs[i])
		{
			m_batchJobs[i]();
		}
	}
	catch (...)
	{
	}
}

uint32_t CPerfJobQueue::DrainBatch(uint32_t total)
{
	if (total == 0)
		return 0;

	uint32_t ran = 0;
	for (;;)
	{
		const uint32_t i = m_nextJob.fetch_add(1, std::memory_order_relaxed);
		if (i >= total)
			return ran;
		RunJob(i);
		++ran;
		m_jobsLeft.fetch_sub(1, std::memory_order_acq_rel);
	}
}

#if PERF_JOBQ_FAST()
// ============================ v115 fast path ===================================
// Protocol (all seq_cst on the three gate atomics):
//   flusher: fill batch -> m_openGen = gen -> read m_sleepers -> release K tokens
//            -> help -> wait jobsLeft==0 -> m_openGen = 0 -> wait m_inside==0.
//   worker:  m_inside++ -> read m_openGen; closed/seen -> m_inside--, back to wait.
// Dekker: a worker that saw the batch open is counted in m_inside before the
// flusher's close, so the batch storage is never freed under a worker. Workers
// that wake late never delay the flusher (they see a closed gate and go back).
// Sleep: m_sleepers++ -> re-check gate -> WaitForSingleObject. The flusher reads
// m_sleepers after opening the gate, so a worker is either woken or sees the gate.
// A stray token (worker re-checked and left) only causes one harmless extra wake.

#ifndef ATH64_JOBQ_SPIN_US
#define ATH64_JOBQ_SPIN_US 40
#endif

void CPerfJobQueue::EnsureWorkersStarted()
{
	if (m_started)
		return;
	std::lock_guard<std::mutex> lock(m_mutex);
	if (m_started)
		return;
	if (!m_hSem)
		m_hSem = (void*)CreateSemaphoreW(NULL, 0, 0x7fffffff, NULL);
	if (!m_hSem)
		return; // m_started stays false -> callers run serially
	m_stopFast.store(false);
	m_stop = false;
	m_workers.reserve(m_workerCount);
	for (uint32_t i = 0; i < m_workerCount; ++i)
		m_workers.emplace_back(&CPerfJobQueue::WorkerLoop, this);
	m_started = true;
}

void CPerfJobQueue::WorkerLoop()
{
	LARGE_INTEGER f;
	QueryPerformanceFrequency(&f);
	const int64_t spinTicks = (int64_t)f.QuadPart * ATH64_JOBQ_SPIN_US / 1000000;
	uint32_t seen = 0;

	for (;;)
	{
		// 1) Short spin: ParallelFor waves come back-to-back within a frame phase.
		bool bFound = false;
		const int64_t deadline = JqNow() + spinTicks;
		for (uint32_t it = 0;; ++it)
		{
			if (m_stopFast.load(std::memory_order_acquire))
				return;
			const uint32_t g = m_openGen.load(std::memory_order_acquire);
			if (g != 0 && g != seen)
			{
				bFound = true;
				break;
			}
			_mm_pause();
			if ((it & 63u) == 63u && JqNow() >= deadline)
				break;
		}

		// 2) Sleep on the semaphore (announce first, then re-check the gate).
		if (!bFound)
		{
			m_sleepers.fetch_add(1);
			const uint32_t g = m_openGen.load();
			if (m_stopFast.load() || (g != 0 && g != seen))
			{
				m_sleepers.fetch_sub(1);
			}
			else
			{
				WaitForSingleObject((HANDLE)m_hSem, INFINITE);
				m_sleepers.fetch_sub(1);
			}
			if (m_stopFast.load(std::memory_order_acquire))
				return;
		}

		// 3) Enter.
		m_inside.fetch_add(1);
		const uint32_t g = m_openGen.load();
		if (g == 0 || g == seen)
		{
			m_inside.fetch_sub(1);
			continue;
		}
		seen = g;
		const int64_t lat = JqNow() - m_batchStartQpc.load(std::memory_order_relaxed);
		m_statWakeSum.fetch_add(lat, std::memory_order_relaxed);
		JqAtomicMax(m_statWakeMax, lat);
		m_statEntered.fetch_add(1, std::memory_order_relaxed);

		const uint32_t ran = DrainBatch(m_batchTotal.load(std::memory_order_acquire));
		if (ran)
			m_statWorkerJobs.fetch_add(ran, std::memory_order_relaxed);
		else
			m_statEmptyEnter.fetch_add(1, std::memory_order_relaxed);

		m_inside.fetch_sub(1);
	}
}

void CPerfJobQueue::ShutdownWorkers()
{
	if (!m_started)
	{
		if (m_hSem)
		{
			CloseHandle((HANDLE)m_hSem);
			m_hSem = nullptr;
		}
		return;
	}
	m_stopFast.store(true);
	{
		std::lock_guard<std::mutex> lock(m_mutex);
		m_stop = true;
	}
	if (m_hSem)
		ReleaseSemaphore((HANDLE)m_hSem, (LONG)m_workers.size() + 1, NULL);
	for (std::thread& t : m_workers)
	{
		if (t.joinable())
			t.join();
	}
	m_workers.clear();
	m_started = false;
	m_batchJobs.clear();
	m_jobs.clear();
	if (m_hSem)
	{
		CloseHandle((HANDLE)m_hSem);
		m_hSem = nullptr;
	}
}

void CPerfJobQueue::RunBatchFast(uint32_t total)
{
	const int64_t t0 = JqNow();
	m_statWakeSum.store(0, std::memory_order_relaxed);
	m_statWakeMax.store(0, std::memory_order_relaxed);
	m_statEntered.store(0, std::memory_order_relaxed);
	m_statWorkerJobs.store(0, std::memory_order_relaxed);
	m_statEmptyEnter.store(0, std::memory_order_relaxed);

	m_nextJob.store(0, std::memory_order_relaxed);
	m_jobsLeft.store(total, std::memory_order_relaxed);
	m_batchTotal.store(total, std::memory_order_relaxed);
	m_batchStartQpc.store(t0, std::memory_order_relaxed);

	if (++m_genCounter == 0)
		m_genCounter = 1;
	m_openGen.store(m_genCounter); // seq_cst: publishes everything above

	// Wake only sleepers we can use (spinning workers pick the batch up themselves).
	uint32_t want = total > 1 ? total - 1 : 0;
	if (want > m_workerCount)
		want = m_workerCount;
	const uint32_t sleeping = m_sleepers.load();
	const uint32_t wake = (std::min)(want, sleeping);
	if (wake)
		ReleaseSemaphore((HANDLE)m_hSem, (LONG)wake, NULL);

	DrainBatch(total);
	const int64_t t1 = JqNow();

	for (uint32_t spins = 0; m_jobsLeft.load(std::memory_order_acquire) != 0; ++spins)
	{
		if (spins < 4096u)
			_mm_pause();
		else
			std::this_thread::yield();
	}
	m_openGen.store(0); // close: no new worker may enter
	for (uint32_t spins = 0; m_inside.load() != 0; ++spins)
	{
		if (spins < 4096u)
			_mm_pause();
		else
			std::this_thread::yield();
	}
	const int64_t t2 = JqNow();

	m_lastFlushWaitTicks = t2 - t0;
	if (m_statSlot >= 0)
	{
		SJqStat& s = g_jq[m_statSlot];
		s.par.fetch_add(1, std::memory_order_relaxed);
		s.jobs.fetch_add(total, std::memory_order_relaxed);
		s.wkJobs.fetch_add(m_statWorkerJobs.load(std::memory_order_relaxed), std::memory_order_relaxed);
		s.wall.fetch_add(t2 - t0, std::memory_order_relaxed);
		s.help.fetch_add(t1 - t0, std::memory_order_relaxed);
		s.wait.fetch_add(t2 - t1, std::memory_order_relaxed);
		s.wakeSum.fetch_add(m_statWakeSum.load(std::memory_order_relaxed), std::memory_order_relaxed);
		JqAtomicMax(s.wakeMax, m_statWakeMax.load(std::memory_order_relaxed));
		s.entered.fetch_add(m_statEntered.load(std::memory_order_relaxed), std::memory_order_relaxed);
		s.empty.fetch_add(m_statEmptyEnter.load(std::memory_order_relaxed), std::memory_order_relaxed);
	}
}

uint32_t CPerfJobQueue::FlushParallel()
{
	m_lastFlushWaitTicks = 0;
	if (m_jobs.empty())
		return 0;
	if (m_jobs.size() < 4 || m_workerCount == 0)
		return FlushSerial();
	if (m_flushDepth.load(std::memory_order_acquire) != 0)
		return FlushSerial();
	EnsureWorkersStarted();
	if (!m_started)
		return FlushSerial();

	m_flushDepth.store(1, std::memory_order_release);
	const uint32_t jobCount = (uint32_t)m_jobs.size();
	m_batchJobs.swap(m_jobs);
	m_jobs.clear();
	m_pRange = nullptr;
	RunBatchFast(jobCount);
	m_batchJobs.clear();
	m_flushDepth.store(0, std::memory_order_release);
	return jobCount;
}

#else // !PERF_JOBQ_FAST() ======================== v96 path ======================

void CPerfJobQueue::EnsureWorkersStarted()
{
	if (m_started)
		return;

	std::lock_guard<std::mutex> lock(m_mutex);
	if (m_started)
		return;

	m_stop = false;
	m_workers.reserve(m_workerCount);
	for (uint32_t i = 0; i < m_workerCount; ++i)
		m_workers.emplace_back(&CPerfJobQueue::WorkerLoop, this);
	m_started = true;
}

void CPerfJobQueue::WorkerLoop()
{
	uint32_t seenGeneration = 0;
	for (;;)
	{
		uint32_t total = 0;
		{
			std::unique_lock<std::mutex> lock(m_mutex);
			const uint32_t waitGen = seenGeneration;
			// Join only an OPEN batch we have not drained yet. A worker that wakes
			// after the flusher closed batch N simply waits for batch N+1.
			m_cvWork.wait(lock, [this, waitGen]()
			{
				return m_stop
					|| (m_batchOpen && m_batchGeneration.load(std::memory_order_acquire) != waitGen);
			});
			if (m_stop)
				return;
			seenGeneration = m_batchGeneration.load(std::memory_order_acquire);
			total = m_batchTotal.load(std::memory_order_relaxed);
			m_activeWorkers.fetch_add(1, std::memory_order_acq_rel);
		}

		const int64_t lat = JqNow() - m_batchStartQpc.load(std::memory_order_relaxed);
		m_statWakeSum.fetch_add(lat, std::memory_order_relaxed);
		JqAtomicMax(m_statWakeMax, lat);
		m_statEntered.fetch_add(1, std::memory_order_relaxed);
		const uint32_t ran = DrainBatch(total);
		if (ran)
			m_statWorkerJobs.fetch_add(ran, std::memory_order_relaxed);
		else
			m_statEmptyEnter.fetch_add(1, std::memory_order_relaxed);

		{
			std::lock_guard<std::mutex> lock(m_mutex);
			if (m_activeWorkers.fetch_sub(1, std::memory_order_acq_rel) == 1)
				m_cvIdle.notify_all();
		}
	}
}

void CPerfJobQueue::ShutdownWorkers()
{
	if (!m_started)
		return;

	{
		std::lock_guard<std::mutex> lock(m_mutex);
		m_stop = true;
		m_batchOpen = false;
		// Unblock any flusher spinning on jobsLeft.
		m_jobsLeft.store(0, std::memory_order_release);
		m_batchTotal.store(0, std::memory_order_release);
	}
	m_cvWork.notify_all();
	m_cvIdle.notify_all();

	for (std::thread& t : m_workers)
	{
		if (t.joinable())
			t.join();
	}
	m_workers.clear();
	m_started = false;
	m_batchJobs.clear();
	m_jobs.clear();
}

uint32_t CPerfJobQueue::FlushParallel()
{
	m_lastFlushWaitTicks = 0;

	if (m_jobs.empty())
		return 0;

	// Short queues: waking the pool costs more than the work.
	if (m_jobs.size() < 4 || m_workerCount == 0)
		return FlushSerial();

	// Re-entrant / nested flush on same queue → serial (avoids wipe of in-flight batch).
	if (m_flushDepth.load(std::memory_order_acquire) != 0)
		return FlushSerial();

	EnsureWorkersStarted();
	if (!m_started)
		return FlushSerial();

	m_flushDepth.store(1, std::memory_order_release);

	const int64_t t0 = JqNow();
	m_statWakeSum.store(0, std::memory_order_relaxed);
	m_statWakeMax.store(0, std::memory_order_relaxed);
	m_statEntered.store(0, std::memory_order_relaxed);
	m_statWorkerJobs.store(0, std::memory_order_relaxed);
	m_statEmptyEnter.store(0, std::memory_order_relaxed);

	const uint32_t jobCount = (uint32_t)m_jobs.size();
	{
		std::lock_guard<std::mutex> lock(m_mutex);
		m_pRange = nullptr;
		m_batchJobs.swap(m_jobs);
		m_jobs.clear();
		m_batchTotal.store(jobCount, std::memory_order_relaxed);
		m_nextJob.store(0, std::memory_order_relaxed);
		m_jobsLeft.store(jobCount, std::memory_order_relaxed);
		m_batchStartQpc.store(t0, std::memory_order_relaxed);
		m_batchGeneration.fetch_add(1, std::memory_order_acq_rel);
		m_batchOpen = true;
	}
	m_cvWork.notify_all();

	// Main thread helps. When DrainBatch returns every job index is CLAIMED; any job
	// not finished yet is running on a worker that is counted in m_activeWorkers.
	DrainBatch(jobCount);
	const int64_t t1 = JqNow();

	// Short spin first (workers usually finish within microseconds), no Sleep.
	for (uint32_t spins = 0; spins < 4096u; ++spins)
	{
		if (m_jobsLeft.load(std::memory_order_acquire) == 0)
			break;
		std::this_thread::yield();
	}

	{
		std::unique_lock<std::mutex> lock(m_mutex);
		// Close: no new worker may enter this batch from now on.
		m_batchOpen = false;
		// Wait until every worker that entered has left DrainBatch -> all claimed jobs
		// done and nobody touches m_batchJobs any more. Never frees an in-flight batch.
		m_cvIdle.wait(lock, [this]()
		{
			return m_stop || m_activeWorkers.load(std::memory_order_acquire) == 0;
		});
		m_batchJobs.clear();
		m_batchTotal.store(0, std::memory_order_relaxed);
		m_jobsLeft.store(0, std::memory_order_release);
	}

	m_flushDepth.store(0, std::memory_order_release);

	const int64_t t2 = JqNow();
	m_lastFlushWaitTicks = t2 - t0;
	if (m_statSlot >= 0)
	{
		SJqStat& s = g_jq[m_statSlot];
		s.par.fetch_add(1, std::memory_order_relaxed);
		s.jobs.fetch_add(jobCount, std::memory_order_relaxed);
		s.wkJobs.fetch_add(m_statWorkerJobs.load(std::memory_order_relaxed), std::memory_order_relaxed);
		s.wall.fetch_add(t2 - t0, std::memory_order_relaxed);
		s.help.fetch_add(t1 - t0, std::memory_order_relaxed);
		s.wait.fetch_add(t2 - t1, std::memory_order_relaxed);
		s.wakeSum.fetch_add(m_statWakeSum.load(std::memory_order_relaxed), std::memory_order_relaxed);
		JqAtomicMax(s.wakeMax, m_statWakeMax.load(std::memory_order_relaxed));
		s.entered.fetch_add(m_statEntered.load(std::memory_order_relaxed), std::memory_order_relaxed);
		s.empty.fetch_add(m_statEmptyEnter.load(std::memory_order_relaxed), std::memory_order_relaxed);
	}
	return jobCount;
}

#endif // PERF_JOBQ_FAST()

#else // !PERF_JOB_WORKERS()

void CPerfJobQueue::ShutdownWorkers()
{
}

uint32_t CPerfJobQueue::FlushParallel()
{
	return FlushSerial();
}

#endif // PERF_JOB_WORKERS()

void CPerfJobQueue::ParallelFor(uint32_t count, uint32_t minParallel, const RangeFn& fn)
{
	if (!fn || count == 0)
		return;

#if PERF_JOB_WORKERS()
	if (count < minParallel || m_workerCount == 0)
	{
		fn(0, count);
		if (m_statSlot >= 0)
			g_jq[m_statSlot].ser.fetch_add(1, std::memory_order_relaxed);
		return;
	}

	EnsureWorkersStarted();
	if (!m_started)
	{
		fn(0, count);
		return;
	}

	const uint32_t helpers = m_workerCount + 1;
	// ~4 chunks per helper: per-item cost varies (bone counts / skip paths), an
	// equal 1-chunk-per-helper split left most threads idle waiting on one.
	uint32_t grain = (count + helpers * 4 - 1) / (helpers * 4);
	if (grain < 16)
		grain = 16;
	const uint32_t chunks = (count + grain - 1) / grain;

#if PERF_JOBQ_FAST()
	// Same chunk boundaries as the std::function path, without allocations.
	// Nested on the same queue (job calling ParallelFor) -> serial, like FlushParallel.
	if (chunks < 4 || m_flushDepth.load(std::memory_order_acquire) != 0)
	{
		for (uint32_t begin = 0; begin < count; begin += grain)
			fn(begin, (std::min)(begin + grain, count));
		if (m_statSlot >= 0)
			g_jq[m_statSlot].ser.fetch_add(1, std::memory_order_relaxed);
		return;
	}
	m_flushDepth.store(1, std::memory_order_release);
	m_batchJobs.clear();
	m_pRange = &fn;
	m_rangeCount = count;
	m_rangeGrain = grain;
	RunBatchFast(chunks);
	m_pRange = nullptr;
	m_rangeCount = 0;
	m_rangeGrain = 0;
	m_flushDepth.store(0, std::memory_order_release);
#else
	(void)chunks;
	Clear();
	for (uint32_t begin = 0; begin < count; begin += grain)
	{
		const uint32_t end = (std::min)(begin + grain, count);
		Enqueue([fn, begin, end]() { fn(begin, end); });
	}

	if (m_jobs.size() < 4)
	{
		FlushSerial();
		return;
	}
	FlushParallel();
#endif
#else
	(void)minParallel;
	fn(0, count);
#endif
}

#endif // PERF_SYSTEM_ENABLED()

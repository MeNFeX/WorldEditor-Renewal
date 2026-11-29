#pragma once

#include "PerfConfig.h"

#if PERF_SYSTEM_ENABLED()

#include <cstdint>
#include <functional>
#include <vector>

#if PERF_JOB_WORKERS()
#include <atomic>
#include <condition_variable>
#include <mutex>
#include <thread>
#endif

// v115: low-latency job queue. Workers sleep on ONE kernel semaphore (one syscall
// wakes exactly the number of threads a batch can use), spin briefly after a batch
// so back-to-back ParallelFor waves find them awake, and the flusher never waits for
// workers that did not take part. ParallelFor runs ranges without std::function
// allocations. Rollback: ATH64_JOBQ_FAST 0 (v96 mutex/condvar queue).
#if PERF_JOB_WORKERS() && defined(ATH64_JOBQ_FAST) && ATH64_JOBQ_FAST
#define PERF_JOBQ_FAST() 1
#else
#define PERF_JOBQ_FAST() 0
#endif

// Persistent workers for Granny-free / D3D-free CPU prep.
// Completion is jobsLeft==0 with caller helping (no cvDone wait — cannot deadlock).
class CPerfJobQueue
{
public:
	using JobFn = std::function<void()>;
	using RangeFn = std::function<void(uint32_t begin, uint32_t end)>;

	CPerfJobQueue();
	~CPerfJobQueue();

	void Enqueue(JobFn fn);
	void Clear();

	uint32_t FlushSerial();
	uint32_t FlushParallel();
	void ParallelFor(uint32_t count, uint32_t minParallel, const RangeFn& fn);

	void ShutdownWorkers();

	// v114: name shown in the perf_bench "jobs" line (static string, e.g. "fx").
	void SetStatsName(const char* name);

	size_t Size() const { return m_jobs.size(); }
	uint32_t GetWorkerCount() const { return m_workerCount; }
	int64_t GetLastFlushWaitTicks() const { return m_lastFlushWaitTicks; }

private:
#if PERF_JOB_WORKERS()
	void EnsureWorkersStarted();
	void WorkerLoop();
	// Runs claimed jobs of the CURRENT batch. Returns how many it ran.
	uint32_t DrainBatch(uint32_t total);
	void RunJob(uint32_t i);
#if PERF_JOBQ_FAST()
	// Runs the batch already described by m_batchJobs / m_pRange.
	void RunBatchFast(uint32_t total);
#endif
#endif

	std::vector<JobFn> m_jobs;
	uint32_t m_workerCount;
	int64_t m_lastFlushWaitTicks;
	int m_statSlot;

#if PERF_JOB_WORKERS()
	std::vector<std::thread> m_workers;
	std::mutex m_mutex;
	std::condition_variable m_cvWork;

	std::vector<JobFn> m_batchJobs;
	std::atomic<uint32_t> m_nextJob;
	std::atomic<uint32_t> m_jobsLeft;
	std::atomic<uint32_t> m_batchTotal;
	std::atomic<uint32_t> m_batchGeneration;
	// Nested FlushParallel (e.g. FX while SceneJobs still draining) → serial.
	std::atomic<uint32_t> m_flushDepth;
	// Batch lifetime (ATH64 v96): a worker may only enter a batch while it is open,
	// and the flusher frees the batch only after every entered worker has left.
	std::condition_variable m_cvIdle;
	std::atomic<uint32_t> m_activeWorkers;
	bool m_batchOpen;
	bool m_stop;
	bool m_started;

	// Range batch (ParallelFor): no per-chunk std::function.
	const RangeFn* m_pRange;
	uint32_t m_rangeCount;
	uint32_t m_rangeGrain;

	// v114 worker-side stats (read by the flusher after the batch closed).
	std::atomic<int64_t> m_batchStartQpc;
	std::atomic<int64_t> m_statWakeSum;
	std::atomic<int64_t> m_statWakeMax;
	std::atomic<uint32_t> m_statEntered;
	std::atomic<uint32_t> m_statWorkerJobs;
	std::atomic<uint32_t> m_statEmptyEnter;

#if PERF_JOBQ_FAST()
	void* m_hSem;                       // HANDLE (no <windows.h> in this header)
	std::atomic<uint32_t> m_openGen;    // generation of the open batch, 0 = closed
	std::atomic<uint32_t> m_inside;     // workers between "enter" and "leave"
	std::atomic<uint32_t> m_sleepers;   // workers blocked (or about to block) on m_hSem
	std::atomic<bool> m_stopFast;
	uint32_t m_genCounter;
#endif
#endif
};

#endif

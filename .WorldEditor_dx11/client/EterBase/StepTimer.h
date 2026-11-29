#pragma once

#include <cmath>
#include <cstdint>
#include <exception>
#include <profileapi.h>
#include <synchapi.h>

namespace DX
{
	// QPC animation/simulation timer + frame limiter (same model as DX11 reference client).
	class StepTimer
	{
	public:
		static StepTimer& Instance()
		{
			static StepTimer s_inst;
			return s_inst;
		}

		static StepTimer& instance()
		{
			return Instance();
		}

		StepTimer() :
			m_elapsedTicks(0),
			m_totalTicks(0),
			m_leftOverTicks(0),
			m_frameCount(0),
			m_framesPerSecond(0),
			m_framesThisSecond(0),
			m_qpcSecondCounter(0),
			m_isFixedTimeStep(false),
			m_targetElapsedTicks(TicksPerSecond / 60),
			m_targetFPS(120),
			m_frameLimitEnabled(true),
			m_lastWaitTicks(0)
		{
			if (!QueryPerformanceFrequency(&m_qpcFrequency))
				throw std::exception("QueryPerformanceFrequency");

			if (!QueryPerformanceCounter(&m_qpcLastTime))
				throw std::exception("QueryPerformanceCounter");

			m_qpcMaxDelta = static_cast<uint64_t>(m_qpcFrequency.QuadPart / 10);
			m_qpcFrameStart = m_qpcLastTime;
			m_qpcTargetFrameTime = m_qpcFrequency.QuadPart / m_targetFPS;
		}

		uint64_t GetElapsedTicks() const { return m_elapsedTicks; }
		double GetElapsedSeconds() const { return TicksToSeconds(m_elapsedTicks); }
		double GetElapsedMillieSeconds() const { return TicksToMillieSeconds(m_elapsedTicks); }

		uint64_t GetTotalTicks() const { return m_totalTicks; }
		double GetTotalSeconds() const { return TicksToSeconds(m_totalTicks); }
		double GetTotalMillieSeconds() const { return TicksToMillieSeconds(m_totalTicks); }

		uint32_t GetFrameCount() const { return m_frameCount; }
		uint32_t GetFramesPerSecond() const { return m_framesPerSecond; }
		uint32_t GetFramesThisSecond() const { return m_framesThisSecond; }

		void SetFixedTimeStep(bool isFixedTimestep) { m_isFixedTimeStep = isFixedTimestep; }
		void SetTargetElapsedTicks(uint64_t targetElapsed) { m_targetElapsedTicks = targetElapsed; }
		void SetTargetElapsedSeconds(double targetElapsed) { m_targetElapsedTicks = SecondsToTicks(targetElapsed); }

		static const uint64_t TicksPerSecond = 10000000;
		static const uint64_t TicksPerMillieSecond = 10000;

		static double TicksToSeconds(uint64_t ticks) { return static_cast<double>(ticks) / TicksPerSecond; }
		static uint64_t SecondsToTicks(double seconds) { return static_cast<uint64_t>(seconds * TicksPerSecond); }
		static double TicksToMillieSeconds(uint64_t ticks) { return static_cast<double>(ticks) / TicksPerMillieSecond; }
		static uint64_t MillieSecondsToTicks(double ms) { return static_cast<uint64_t>(ms * TicksPerMillieSecond); }

		void ResetElapsedTime()
		{
			if (!QueryPerformanceCounter(&m_qpcLastTime))
				throw std::exception("QueryPerformanceCounter");

			m_leftOverTicks = 0;
			m_framesPerSecond = 0;
			m_framesThisSecond = 0;
			m_qpcSecondCounter = 0;
			m_qpcFrameStart = m_qpcLastTime;
		}

		void SetTargetFPS(uint32_t fps)
		{
			m_targetFPS = fps;
			if (fps > 0)
			{
				m_qpcTargetFrameTime = m_qpcFrequency.QuadPart / fps;
				m_frameLimitEnabled = true;
			}
			else
			{
				m_frameLimitEnabled = false;
			}
		}

		uint32_t GetTargetFPS() const { return m_targetFPS; }
		bool IsFrameLimitEnabled() const { return m_frameLimitEnabled; }
		// QPC ticks spent sleeping/spinning in the last WaitForNextFrame (0 if Unlimited).
		int64_t GetLastWaitTicks() const { return m_lastWaitTicks; }

		void WaitForNextFrame()
		{
			m_lastWaitTicks = 0;

			// Unlimited: still advance frame start so timing stays sane.
			if (!m_frameLimitEnabled || m_targetFPS == 0)
			{
				QueryPerformanceCounter(&m_qpcFrameStart);
				return;
			}

			LARGE_INTEGER waitStart;
			QueryPerformanceCounter(&waitStart);

			LARGE_INTEGER currentTime = waitStart;
			const int64_t period = static_cast<int64_t>(m_qpcTargetFrameTime);
			int64_t elapsed = currentTime.QuadPart - m_qpcFrameStart.QuadPart;
			int64_t remaining = period - elapsed;

			if (remaining > 0)
			{
				// timeBeginPeriod(1) is set at client startup — Sleep(1) is ~1ms.
				// Sleep bulk, then spin the last ~1.5ms for tighter pacing (less sacadat).
				int64_t remainingMs = (remaining * 1000) / m_qpcFrequency.QuadPart;
				while (remainingMs > 2)
				{
					Sleep(1);
					QueryPerformanceCounter(&currentTime);
					elapsed = currentTime.QuadPart - m_qpcFrameStart.QuadPart;
					remaining = period - elapsed;
					if (remaining <= 0)
						break;
					remainingMs = (remaining * 1000) / m_qpcFrequency.QuadPart;
				}

				do
				{
					QueryPerformanceCounter(&currentTime);
					elapsed = currentTime.QuadPart - m_qpcFrameStart.QuadPart;
				} while (elapsed < period);
			}

			// Accumulate schedule (not snap-to-now) — kills long-term FPS drift/jitter.
			m_qpcFrameStart.QuadPart += period;
			QueryPerformanceCounter(&currentTime);
			const int64_t behind = currentTime.QuadPart - m_qpcFrameStart.QuadPart;
			if (behind > period * 2)
				m_qpcFrameStart = currentTime;

			m_lastWaitTicks = currentTime.QuadPart - waitStart.QuadPart;
		}

		template<typename TUpdate>
		void Tick(const TUpdate& update)
		{
			LARGE_INTEGER currentTime;

			if (!QueryPerformanceCounter(&currentTime))
				throw std::exception("QueryPerformanceCounter");

			uint64_t timeDelta = static_cast<uint64_t>(currentTime.QuadPart - m_qpcLastTime.QuadPart);

			m_qpcLastTime = currentTime;
			m_qpcSecondCounter += timeDelta;

			if (timeDelta > m_qpcMaxDelta)
				timeDelta = m_qpcMaxDelta;

			timeDelta *= TicksPerSecond;
			timeDelta /= static_cast<uint64_t>(m_qpcFrequency.QuadPart);

			uint32_t lastFrameCount = m_frameCount;

			if (m_isFixedTimeStep)
			{
				if (static_cast<uint64_t>(std::abs(static_cast<int64_t>(timeDelta - m_targetElapsedTicks))) < TicksPerSecond / 4000)
					timeDelta = m_targetElapsedTicks;

				m_leftOverTicks += timeDelta;

				while (m_leftOverTicks >= m_targetElapsedTicks)
				{
					m_elapsedTicks = m_targetElapsedTicks;
					m_totalTicks += m_targetElapsedTicks;
					m_leftOverTicks -= m_targetElapsedTicks;
					m_frameCount++;
					update();
				}
			}
			else
			{
				m_elapsedTicks = timeDelta;
				m_totalTicks += timeDelta;
				m_leftOverTicks = 0;
				m_frameCount++;
				update();
			}

			if (m_frameCount != lastFrameCount)
				m_framesThisSecond++;

			if (m_qpcSecondCounter >= static_cast<uint64_t>(m_qpcFrequency.QuadPart))
			{
				m_framesPerSecond = m_framesThisSecond;
				m_framesThisSecond = 0;
				m_qpcSecondCounter %= static_cast<uint64_t>(m_qpcFrequency.QuadPart);
			}
		}

	private:
		StepTimer(const StepTimer&);
		StepTimer& operator=(const StepTimer&);

		LARGE_INTEGER m_qpcFrequency;
		LARGE_INTEGER m_qpcLastTime;
		uint64_t m_qpcMaxDelta;

		uint64_t m_elapsedTicks;
		uint64_t m_totalTicks;
		uint64_t m_leftOverTicks;

		uint32_t m_frameCount;
		uint32_t m_framesPerSecond;
		uint32_t m_framesThisSecond;
		uint64_t m_qpcSecondCounter;

		bool m_isFixedTimeStep;
		uint64_t m_targetElapsedTicks;

		uint32_t m_targetFPS;
		bool m_frameLimitEnabled;
		LARGE_INTEGER m_qpcFrameStart;
		uint64_t m_qpcTargetFrameTime;
		int64_t m_lastWaitTicks;
	};
}

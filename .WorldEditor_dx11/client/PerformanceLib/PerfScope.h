#pragma once

#include "PerfConfig.h"

#if PERF_SYSTEM_ENABLED()

#include "PerfSystem.h"

// RAII timing scope — safe no-op if system not initialized.
class CPerfScope
{
public:
	explicit CPerfScope(SPerfScopeId::Type scope)
		: m_scope(scope)
		, m_active(false)
	{
		if (CPerfSystem::Instance().IsInitialized())
		{
			CPerfSystem::Instance().Telemetry().BeginScope(scope);
			m_active = true;
		}
	}

	~CPerfScope()
	{
		if (m_active)
			CPerfSystem::Instance().Telemetry().EndScope(m_scope);
	}

	CPerfScope(const CPerfScope&) = delete;
	CPerfScope& operator=(const CPerfScope&) = delete;

private:
	SPerfScopeId::Type m_scope;
	bool m_active;
};

#define PERF_SCOPE(scopeEnum) CPerfScope _perfScope_##__LINE__(scopeEnum)

#else

#define PERF_SCOPE(scopeEnum) ((void)0)

#endif

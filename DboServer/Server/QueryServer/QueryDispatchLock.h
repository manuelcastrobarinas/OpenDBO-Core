#pragma once

#include "NtlMutex.h"

// Serializes Query packet handlers, session close and QueryTaskRun callbacks.
// Independent of NtlLib Database: combinable with the MYSQL* mutex of arreglo/bd-servidores.
// CNtlMutex is a recursive CRITICAL_SECTION (Windows and the Linux shim).

inline CNtlMutex& GetQueryDispatchMutex()
{
	static CNtlMutex s_mutex;
	return s_mutex;
}

class CQueryDispatchGuard
{
public:
	CQueryDispatchGuard()
	{
		GetQueryDispatchMutex().Lock();
	}

	~CQueryDispatchGuard()
	{
		GetQueryDispatchMutex().Unlock();
	}

private:
	CQueryDispatchGuard(const CQueryDispatchGuard&);
	CQueryDispatchGuard& operator=(const CQueryDispatchGuard&);
};

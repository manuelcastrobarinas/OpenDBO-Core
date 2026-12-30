#include "stdafx.h"
#include "NtlTickNetStats.h"

#ifdef _WIN32
#include <windows.h>
#else
#include <atomic>
#endif

namespace
{
#ifdef _WIN32
	volatile LONG g_enabled = 0;
	volatile LONGLONG g_sendPackets = 0;
	volatile LONGLONG g_sendBytes = 0;
	volatile LONGLONG g_recvPackets = 0;
#else
	std::atomic<int> g_enabled(0);
	std::atomic<unsigned long long> g_sendPackets(0);
	std::atomic<unsigned long long> g_sendBytes(0);
	std::atomic<unsigned long long> g_recvPackets(0);
#endif
}

void NtlTickNetStatsSetEnabled(int bEnabled)
{
#ifdef _WIN32
	InterlockedExchange(&g_enabled, bEnabled ? 1 : 0);
#else
	g_enabled.store(bEnabled ? 1 : 0, std::memory_order_relaxed);
#endif
}

int NtlTickNetStatsIsEnabled()
{
#ifdef _WIN32
	return g_enabled ? 1 : 0;
#else
	return g_enabled.load(std::memory_order_relaxed);
#endif
}

void NtlTickNetStatsAddSend(unsigned int nBytes)
{
	if (!NtlTickNetStatsIsEnabled())
		return;
#ifdef _WIN32
	InterlockedIncrement64(&g_sendPackets);
	InterlockedAdd64(&g_sendBytes, (LONGLONG)nBytes);
#else
	g_sendPackets.fetch_add(1, std::memory_order_relaxed);
	g_sendBytes.fetch_add(nBytes, std::memory_order_relaxed);
#endif
}

void NtlTickNetStatsAddRecvPacket()
{
	if (!NtlTickNetStatsIsEnabled())
		return;
#ifdef _WIN32
	InterlockedIncrement64(&g_recvPackets);
#else
	g_recvPackets.fetch_add(1, std::memory_order_relaxed);
#endif
}

unsigned __int64 NtlTickNetStatsGetSendPackets()
{
#ifdef _WIN32
	return (unsigned __int64)g_sendPackets;
#else
	return g_sendPackets.load(std::memory_order_relaxed);
#endif
}

unsigned __int64 NtlTickNetStatsGetSendBytes()
{
#ifdef _WIN32
	return (unsigned __int64)g_sendBytes;
#else
	return g_sendBytes.load(std::memory_order_relaxed);
#endif
}

unsigned __int64 NtlTickNetStatsGetRecvPackets()
{
#ifdef _WIN32
	return (unsigned __int64)g_recvPackets;
#else
	return g_recvPackets.load(std::memory_order_relaxed);
#endif
}

void NtlTickNetStatsResetWindow()
{
#ifdef _WIN32
	InterlockedExchange64(&g_sendPackets, 0);
	InterlockedExchange64(&g_sendBytes, 0);
	InterlockedExchange64(&g_recvPackets, 0);
#else
	g_sendPackets.store(0, std::memory_order_relaxed);
	g_sendBytes.store(0, std::memory_order_relaxed);
	g_recvPackets.store(0, std::memory_order_relaxed);
#endif
}

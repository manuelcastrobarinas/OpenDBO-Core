#include "stdafx.h"
#include "TickStats.h"
#include "NtlLog.h"
#include "NtlTickNetStats.h"

#include <string.h>

namespace
{
	const int kBuckets = 251; // 0..249 ms y cubo 250 = 250 ms o mas
	const DWORD kWindowMs = 10000;

	int g_enabled = 0;
	DWORD g_windowStart = 0;
	unsigned int g_ticks = 0;
	unsigned int g_slowPackets = 0;
	unsigned int g_objectsTick = 0;
	unsigned int g_objectsSleep = 0;
	unsigned int g_players = 0;
	unsigned int g_queueMax = 0;
	float g_maxTotal = 0.f;
	float g_sum[TICKSTAT_COUNT];
	float g_max[TICKSTAT_COUNT];
	unsigned int g_hist[TICKSTAT_COUNT][kBuckets];

	int BucketOf(float fMs)
	{
		if (fMs < 0.f)
			return 0;
		int n = (int)fMs;
		if (n >= kBuckets)
			return kBuckets - 1;
		return n;
	}

	float Percentile(int sub, float p)
	{
		if (g_ticks == 0)
			return 0.f;
		unsigned int need = (unsigned int)((p / 100.f) * (float)g_ticks + 0.5f);
		if (need < 1)
			need = 1;
		unsigned int acc = 0;
		for (int i = 0; i < kBuckets; ++i)
		{
			acc += g_hist[sub][i];
			if (acc >= need)
				return (i == kBuckets - 1) ? g_max[sub] : (float)i;
		}
		return g_max[sub];
	}

	void ResetWindow(DWORD dwNow)
	{
		g_windowStart = dwNow;
		g_ticks = 0;
		g_slowPackets = 0;
		g_objectsTick = 0;
		g_objectsSleep = 0;
		g_players = 0;
		g_queueMax = 0;
		g_maxTotal = 0.f;
		memset(g_sum, 0, sizeof(g_sum));
		memset(g_max, 0, sizeof(g_max));
		memset(g_hist, 0, sizeof(g_hist));
		NtlTickNetStatsResetWindow();
	}
}

void CTickStats::SetEnabled(int nEnabled)
{
	g_enabled = nEnabled ? 1 : 0;
	NtlTickNetStatsSetEnabled(g_enabled);
	if (g_enabled)
		ResetWindow(0);
}

bool CTickStats::IsEnabled()
{
	return g_enabled != 0;
}

void CTickStats::BeginWindowIfNeeded()
{
}

void CTickStats::AddTick(
	float fEvent, float fItem, float fShenron, float fTrade,
	float fWorld, float fObject, float fSpawn, float fDungeon,
	float fScript, float fRankBattle, float fDynamicEvent, float fDbHunt,
	float fParty, float fTotal,
	unsigned int nObjectsTick, unsigned int nObjectsSleep,
	unsigned int nPlayers, unsigned int nQueueMax, unsigned int nSlowPackets)
{
	if (!g_enabled)
		return;

	const float vals[TICKSTAT_COUNT] = {
		fEvent, fItem, fShenron, fTrade, fWorld, fObject, fSpawn,
		fDungeon, fScript, fRankBattle, fDynamicEvent, fDbHunt, fParty, fTotal
	};

	++g_ticks;
	g_slowPackets += nSlowPackets;
	g_objectsTick = nObjectsTick;
	g_objectsSleep = nObjectsSleep;
	g_players = nPlayers;
	if (nQueueMax > g_queueMax)
		g_queueMax = nQueueMax;
	if (fTotal > g_maxTotal)
		g_maxTotal = fTotal;

	for (int i = 0; i < TICKSTAT_COUNT; ++i)
	{
		g_sum[i] += vals[i];
		if (vals[i] > g_max[i])
			g_max[i] = vals[i];
		++g_hist[i][BucketOf(vals[i])];
	}
}

void CTickStats::MaybeFlush(unsigned int dwNowTick)
{
	if (!g_enabled)
		return;
	if (g_windowStart == 0)
		g_windowStart = dwNowTick;
	if (dwNowTick - g_windowStart < kWindowMs)
		return;
	if (g_ticks == 0)
	{
		ResetWindow(dwNowTick);
		return;
	}

	const float inv = 1.f / (float)g_ticks;
	ERR_LOG(LOG_SYSTEM,
		"TICKSTATS: ticks %u p50 %.1f p95 %.1f p99 %.1f max %.1f mean %.2f | "
		"Event %.2f Item %.2f Shenron %.2f Trade %.2f World %.2f Object %.2f Spawn %.2f "
		"Dungeon %.2f Script %.2f RankBattle %.2f DynamicEvent %.2f DbHunt %.2f Party %.2f | "
		"objTick %u objSleep %u pc %u | netSendPkt %llu netSendB %llu netRecvPkt %llu queueMax %u slowPkt %u",
		g_ticks,
		Percentile(TICKSTAT_TOTAL, 50.f),
		Percentile(TICKSTAT_TOTAL, 95.f),
		Percentile(TICKSTAT_TOTAL, 99.f),
		g_maxTotal,
		g_sum[TICKSTAT_TOTAL] * inv,
		g_sum[TICKSTAT_EVENT] * inv,
		g_sum[TICKSTAT_ITEM] * inv,
		g_sum[TICKSTAT_SHENRON] * inv,
		g_sum[TICKSTAT_TRADE] * inv,
		g_sum[TICKSTAT_WORLD] * inv,
		g_sum[TICKSTAT_OBJECT] * inv,
		g_sum[TICKSTAT_SPAWN] * inv,
		g_sum[TICKSTAT_DUNGEON] * inv,
		g_sum[TICKSTAT_SCRIPT] * inv,
		g_sum[TICKSTAT_RANKBATTLE] * inv,
		g_sum[TICKSTAT_DYNAMICEVENT] * inv,
		g_sum[TICKSTAT_DBHUNT] * inv,
		g_sum[TICKSTAT_PARTY] * inv,
		g_objectsTick,
		g_objectsSleep,
		g_players,
		(unsigned long long)NtlTickNetStatsGetSendPackets(),
		(unsigned long long)NtlTickNetStatsGetSendBytes(),
		(unsigned long long)NtlTickNetStatsGetRecvPackets(),
		g_queueMax,
		g_slowPackets);

	ResetWindow(dwNowTick);
}

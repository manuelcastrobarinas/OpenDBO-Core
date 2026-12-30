#ifndef __DBOG_TICK_STATS_H__
#define __DBOG_TICK_STATS_H__

// Fase 0 M2/M3: histograma del tick y de cada subsistema.
// Interruptor [FEATURES] TickStats. Por defecto 0: no acumula ni escribe.
// Con 1 escribe UNA linea cada 10 s (R33: 8640 lineas/dia).

enum eTICK_STATS_SUB
{
	TICKSTAT_EVENT = 0,
	TICKSTAT_ITEM,
	TICKSTAT_SHENRON,
	TICKSTAT_TRADE,
	TICKSTAT_WORLD,
	TICKSTAT_OBJECT,
	TICKSTAT_SPAWN,
	TICKSTAT_DUNGEON,
	TICKSTAT_SCRIPT,
	TICKSTAT_RANKBATTLE,
	TICKSTAT_DYNAMICEVENT,
	TICKSTAT_DBHUNT,
	TICKSTAT_PARTY,
	TICKSTAT_TOTAL,
	TICKSTAT_COUNT
};

class CTickStats
{
public:
	static void SetEnabled(int nEnabled);
	static bool IsEnabled();

	static void BeginWindowIfNeeded();
	static void AddTick(
		float fEvent, float fItem, float fShenron, float fTrade,
		float fWorld, float fObject, float fSpawn, float fDungeon,
		float fScript, float fRankBattle, float fDynamicEvent, float fDbHunt,
		float fParty, float fTotal,
		unsigned int nObjectsTick, unsigned int nObjectsSleep,
		unsigned int nPlayers, unsigned int nQueueMax, unsigned int nSlowPackets);

	static void MaybeFlush(unsigned int dwNowTick);
};

#endif

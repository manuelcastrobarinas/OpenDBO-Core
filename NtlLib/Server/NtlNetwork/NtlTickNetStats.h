#ifndef __NTL_TICK_NET_STATS_H__
#define __NTL_TICK_NET_STATS_H__

// Contadores atomicos de red para TickStats (fase 0, M3).
// Por defecto estan apagados: TickStats = 0 no incrementa nada.

void NtlTickNetStatsSetEnabled(int bEnabled);
int NtlTickNetStatsIsEnabled();

void NtlTickNetStatsAddSend(unsigned int nBytes);
void NtlTickNetStatsAddRecvPacket();

unsigned __int64 NtlTickNetStatsGetSendPackets();
unsigned __int64 NtlTickNetStatsGetSendBytes();
unsigned __int64 NtlTickNetStatsGetRecvPackets();

void NtlTickNetStatsResetWindow();

#endif

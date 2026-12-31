#pragma once

#include "NtlSingleton.h"
#include "NtlCharWheel.h"
#include "NtlResultCode.h"

class CPlayer;
class CNtlPacket;
class CDefaultAlly;

class CDefaultAllyGame : public CNtlSingleton<CDefaultAllyGame>
{
public:
	CDefaultAllyGame();
	virtual ~CDefaultAllyGame();

	void RecvDefaultAllyReq(CPlayer* pPrincipal, CNtlPacket* pPacket);
	void SendRes(CPlayer* pPrincipal, WORD wResultCode, BYTE bySlot, BYTE byTemplate, BYTE byAction, HOBJECT hAlly, CHARACTERID templateId, BYTE byLevel);

	WORD TryInvoke(CPlayer* pPrincipal, BYTE bySlot, BYTE byTemplate, HOBJECT& rhAlly, CHARACTERID& rTemplateId, BYTE& rbyLevel);
	WORD TryClose(CPlayer* pPrincipal, BYTE bySlot, HOBJECT& rhAlly);

	void DespawnAll(CPlayer* pPrincipal, BYTE byReason, bool bKeepWanted);
	void RespawnWanted(CPlayer* pPrincipal);
	void OnOwnerEnterWorld(CPlayer* pPrincipal);
	void OnOwnerFaint(CPlayer* pPrincipal);
	void OnOwnerLeave(CPlayer* pPrincipal);
	void OnOwnerTeleport(CPlayer* pPrincipal);

	int CountPartyUsage(CPlayer* pPrincipal) const;
};

#define GetDefaultAllyGame()	CDefaultAllyGame::GetInstance()
#define g_pDefaultAllyGame		GetDefaultAllyGame()

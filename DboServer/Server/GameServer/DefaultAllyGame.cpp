#include "stdafx.h"
#include "DefaultAllyGame.h"
#include "DefaultAlly.h"
#include "CPlayer.h"
#include "NtlPacketGU.h"
#include "NtlPacketUG.h"
#include "ObjectManager.h"
#include "Party.h"
#include "NtlParty.h"
#include "GameServer.h"
#include "GameMain.h"


CDefaultAllyGame::CDefaultAllyGame()
{
}

CDefaultAllyGame::~CDefaultAllyGame()
{
}

void CDefaultAllyGame::SendRes(CPlayer* pPrincipal, WORD wResultCode, BYTE bySlot, BYTE byTemplate, BYTE byAction, HOBJECT hAlly, CHARACTERID templateId, BYTE byLevel)
{
	if (!pPrincipal || !pPrincipal->IsInitialized())
		return;

	CNtlPacket packet(sizeof(sGU_CHAR_WHEEL_DEFAULT_ALLY_RES));
	sGU_CHAR_WHEEL_DEFAULT_ALLY_RES* res = (sGU_CHAR_WHEEL_DEFAULT_ALLY_RES*)packet.GetPacketData();
	res->wOpCode = GU_CHAR_WHEEL_DEFAULT_ALLY_RES;
	res->wResultCode = wResultCode;
	res->bySlot = bySlot;
	res->byTemplate = byTemplate;
	res->byAction = byAction;
	res->hAlly = hAlly;
	res->templateId = templateId;
	res->byLevel = byLevel;
	packet.SetPacketLen(sizeof(sGU_CHAR_WHEEL_DEFAULT_ALLY_RES));
	pPrincipal->SendPacket(&packet);
}

int CDefaultAllyGame::CountPartyUsage(CPlayer* pPrincipal) const
{
	if (!pPrincipal)
		return 0;

	int n = 1;	// el principal
	if (CParty* pParty = pPrincipal->GetParty())
		n = pParty->GetPartyMemberCount();
	else
		n += g_pObjectManager->CountSecondariesByAccount(pPrincipal->GetAccountID());

	n += pPrincipal->CountDefaultAllies();
	return n;
}

WORD CDefaultAllyGame::TryInvoke(CPlayer* pPrincipal, BYTE bySlot, BYTE byTemplate, HOBJECT& rhAlly, CHARACTERID& rTemplateId, BYTE& rbyLevel)
{
	rhAlly = INVALID_HOBJECT;
	rTemplateId = INVALID_CHARACTERID;
	rbyLevel = 0;

	if (!pPrincipal || !pPrincipal->IsInitialized())
		return GAME_CHAR_WHEEL_PRINCIPAL_OFFLINE;
	if (pPrincipal->IsCharWheelSecondary())
		return GAME_CHAR_WHEEL_NOT_SECONDARY;
	if (bySlot != 1 && bySlot != 2)
		return GAME_CHAR_WHEEL_DEFAULT_BAD_SLOT;
	if (byTemplate != NTL_CHAR_WHEEL_DEFAULT_HEALER && byTemplate != NTL_CHAR_WHEEL_DEFAULT_TANK)
		return GAME_CHAR_WHEEL_DEFAULT_BAD_TEMPLATE;
	if (pPrincipal->IsFainting())
		return GAME_CHAR_WHEEL_DEFAULT_PRINCIPAL_DEAD;
	if (!pPrincipal->GetCurWorld())
		return GAME_CHAR_WHEEL_DEFAULT_WRONG_WORLD;
	if (pPrincipal->GetDefaultAllyHandle(bySlot) != INVALID_HOBJECT)
		return GAME_CHAR_WHEEL_DEFAULT_SLOT_BUSY;
	if (pPrincipal->CountDefaultAllies() >= NTL_CHAR_WHEEL_MAX_SECONDARY)
		return GAME_CHAR_WHEEL_DEFAULT_LIMIT;
	if (CountPartyUsage(pPrincipal) >= NTL_MAX_MEMBER_IN_PARTY)
		return GAME_CHAR_WHEEL_DEFAULT_PARTY_FULL;

	CNtlVector vLoc = pPrincipal->GetCurLoc();
	CNtlVector vDir = pPrincipal->GetCurDir();
	vLoc.x += (bySlot == 1) ? -1.5f : 1.5f;

	CDefaultAlly* pAlly = (CDefaultAlly*)g_pObjectManager->CreateCharacter(OBJTYPE_DEFAULT_ALLY);
	if (!pAlly)
		return GAME_CHAR_WHEEL_DEFAULT_SPAWN_FAIL;

	if (!pAlly->CreateDataAndSpawnAlly(pPrincipal, bySlot, byTemplate, pPrincipal->GetWorldID(), vLoc, vDir))
	{
		g_pObjectManager->DestroyCharacter(pAlly);
		return GAME_CHAR_WHEEL_DEFAULT_SPAWN_FAIL;
	}

	pAlly->SpawnAlly(pPrincipal);
	pPrincipal->SetDefaultAlly(bySlot, pAlly->GetID(), byTemplate, true);

	rhAlly = pAlly->GetID();
	rTemplateId = pAlly->GetTemplateId();
	rbyLevel = pAlly->GetLevel();
	return GAME_SUCCESS;
}

WORD CDefaultAllyGame::TryClose(CPlayer* pPrincipal, BYTE bySlot, HOBJECT& rhAlly)
{
	rhAlly = INVALID_HOBJECT;
	if (!pPrincipal || !pPrincipal->IsInitialized())
		return GAME_CHAR_WHEEL_PRINCIPAL_OFFLINE;
	if (bySlot != 1 && bySlot != 2)
		return GAME_CHAR_WHEEL_DEFAULT_BAD_SLOT;

	HOBJECT hAlly = pPrincipal->GetDefaultAllyHandle(bySlot);
	if (hAlly == INVALID_HOBJECT)
		return GAME_CHAR_WHEEL_DEFAULT_NOT_SPAWNED;

	CDefaultAlly* pAlly = g_pObjectManager->GetDefaultAlly(hAlly);
	pPrincipal->SetDefaultAllyWanted(bySlot, false);
	if (pAlly)
		pAlly->DespawnAlly(true, CHAR_WHEEL_DEFAULT_REASON_CLOSED);
	else
		pPrincipal->ClearDefaultAllyHandle(bySlot, hAlly);

	rhAlly = hAlly;
	return GAME_SUCCESS;
}

void CDefaultAllyGame::RecvDefaultAllyReq(CPlayer* pPrincipal, CNtlPacket* pPacket)
{
	sUG_CHAR_WHEEL_DEFAULT_ALLY_REQ* req = (sUG_CHAR_WHEEL_DEFAULT_ALLY_REQ*)pPacket->GetPacketData();
	HOBJECT hAlly = INVALID_HOBJECT;
	CHARACTERID templateId = INVALID_CHARACTERID;
	BYTE byLevel = 0;
	WORD wResult = GAME_SUCCESS;

	if (req->byAction == NTL_CHAR_WHEEL_DEFAULT_INVOKE)
		wResult = TryInvoke(pPrincipal, req->bySlot, req->byTemplate, hAlly, templateId, byLevel);
	else if (req->byAction == NTL_CHAR_WHEEL_DEFAULT_CLOSE)
		wResult = TryClose(pPrincipal, req->bySlot, hAlly);
	else
		wResult = GAME_CHAR_WHEEL_DEFAULT_BAD_TEMPLATE;

	SendRes(pPrincipal, wResult, req->bySlot, req->byTemplate, req->byAction, hAlly, templateId, byLevel);
}

void CDefaultAllyGame::DespawnAll(CPlayer* pPrincipal, BYTE byReason, bool bKeepWanted)
{
	if (!pPrincipal)
		return;

	for (BYTE bySlot = 1; bySlot <= NTL_CHAR_WHEEL_MAX_SECONDARY; ++bySlot)
	{
		HOBJECT hAlly = pPrincipal->GetDefaultAllyHandle(bySlot);
		if (hAlly == INVALID_HOBJECT)
			continue;

		CDefaultAlly* pAlly = g_pObjectManager->GetDefaultAlly(hAlly);
		if (!bKeepWanted)
			pPrincipal->SetDefaultAllyWanted(bySlot, false);

		if (pAlly)
			pAlly->DespawnAlly(true, byReason);
		else
			pPrincipal->ClearDefaultAllyHandle(bySlot, hAlly);
	}
}

void CDefaultAllyGame::RespawnWanted(CPlayer* pPrincipal)
{
	if (!pPrincipal || !pPrincipal->IsInitialized() || pPrincipal->IsFainting())
		return;

	for (BYTE bySlot = 1; bySlot <= NTL_CHAR_WHEEL_MAX_SECONDARY; ++bySlot)
	{
		if (!pPrincipal->IsDefaultAllyWanted(bySlot))
			continue;
		if (pPrincipal->GetDefaultAllyHandle(bySlot) != INVALID_HOBJECT)
			continue;

		HOBJECT hAlly = INVALID_HOBJECT;
		CHARACTERID templateId = INVALID_CHARACTERID;
		BYTE byLevel = 0;
		BYTE byTemplate = pPrincipal->GetDefaultAllyTemplate(bySlot);
		WORD wResult = TryInvoke(pPrincipal, bySlot, byTemplate, hAlly, templateId, byLevel);
		if (wResult == GAME_SUCCESS)
		{
			SendRes(pPrincipal, GAME_SUCCESS, bySlot, byTemplate, NTL_CHAR_WHEEL_DEFAULT_INVOKE, hAlly, templateId, byLevel);
			pPrincipal->SendDefaultAllyNfy(GAME_SUCCESS, bySlot, hAlly, CHAR_WHEEL_DEFAULT_REASON_RESPAWN);
		}
	}
}

void CDefaultAllyGame::OnOwnerEnterWorld(CPlayer* pPrincipal)
{
	RespawnWanted(pPrincipal);
}

void CDefaultAllyGame::OnOwnerFaint(CPlayer* pPrincipal)
{
	DespawnAll(pPrincipal, CHAR_WHEEL_DEFAULT_REASON_OWNER_DEAD, true);
}

void CDefaultAllyGame::OnOwnerLeave(CPlayer* pPrincipal)
{
	DespawnAll(pPrincipal, CHAR_WHEEL_DEFAULT_REASON_OWNER_LEFT, false);
}

void CDefaultAllyGame::OnOwnerTeleport(CPlayer* pPrincipal)
{
	DespawnAll(pPrincipal, CHAR_WHEEL_DEFAULT_REASON_MAP, true);
}

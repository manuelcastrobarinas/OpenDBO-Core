#include "stdafx.h"
#include "CharWheelGame.h"
#include "GameServer.h"
#include "GameMain.h"
#include "World.h"
#include "ObjectManager.h"
#include "CPlayer.h"
#include "ClientSession.h"
#include "NtlPacketGU.h"
#include "NtlPacketGM.h"
#include "NtlPacketGQ.h"
#include "NtlResultCode.h"
#include "NtlCharacter.h"
#include "NtlTeleport.h"
#include <math.h>

namespace
{
	const float WHEEL_FOLLOW_TELEPORT_METERS = 35.0f;
	const float WHEEL_FOLLOW_SIDE_METERS = 2.0f;
	const DWORD WHEEL_FOLLOW_TELEPORT_PAUSE_MS = 2000;

	bool IsWheelTeleportBusy(CPlayer* pPlayer)
	{
		if (pPlayer == NULL || pPlayer->GetStateManager() == NULL)
			return true;
		const BYTE byState = pPlayer->GetCharStateID();
		return byState == CHARSTATE_SPAWNING || byState == CHARSTATE_DESPAWNING || byState == CHARSTATE_TELEPORTING;
	}

	void ComputeSecondaryBesideLoc(CPlayer* pOwner, BYTE bySlot, CNtlVector& vDirOut, CNtlVector& vSpawnOut)
	{
		if (bySlot != 1 && bySlot != 2)
			bySlot = 1;

		CNtlVector vOwner = pOwner->GetCurLoc();
		CNtlVector vDir = pOwner->GetCurDir();
		float fLen = sqrtf(vDir.x * vDir.x + vDir.z * vDir.z);
		if (fLen < 0.001f)
		{
			vDir.x = 0.0f;
			vDir.y = 0.0f;
			vDir.z = 1.0f;
			fLen = 1.0f;
		}
		vDir.x /= fLen;
		vDir.y = 0.0f;
		vDir.z /= fLen;

		const float fSideSign = (bySlot == 1) ? -1.0f : 1.0f;
		vSpawnOut.x = vOwner.x + (-vDir.z) * (WHEEL_FOLLOW_SIDE_METERS * fSideSign);
		vSpawnOut.y = vOwner.y;
		vSpawnOut.z = vOwner.z + (vDir.x) * (WHEEL_FOLLOW_SIDE_METERS * fSideSign);
		vDirOut = vDir;

		CWorld* pWorld = pOwner->GetCurWorld();
		if (pWorld && !pWorld->IsInBoundary(vSpawnOut))
			vSpawnOut = vOwner;
	}
}

CCharWheelGame::CCharWheelGame()
{
}

CCharWheelGame::~CCharWheelGame()
{
}

void CCharWheelGame::TickProcess(DWORD dwNow)
{
	std::map<ACCOUNTID, sFREEZE> expired;
	for (std::map<ACCOUNTID, sFREEZE>::iterator it = m_mapFreeze.begin(); it != m_mapFreeze.end(); ++it)
	{
		if (dwNow - it->second.dwStartTick >= NTL_CHAR_WHEEL_FREEZE_MS)
			expired[it->first] = it->second;
	}

	for (std::map<ACCOUNTID, sFREEZE>::iterator it = expired.begin(); it != expired.end(); ++it)
	{
		ACCOUNTID accountId = it->second.accountId;
		CHARACTERID principalCharId = it->second.principalCharId;
		m_mapFreeze.erase(accountId);

		KickSecondaries(accountId, principalCharId, CHAR_WHEEL_REVOKE_FREEZE_TIMEOUT);
		NotifyMasterRevoke(accountId, principalCharId, CHAR_WHEEL_REVOKE_FREEZE_TIMEOUT);

		CPlayer* pPrincipal = g_pObjectManager->FindByChar(principalCharId);
		if (pPrincipal && pPrincipal->GetAccountID() == accountId && pPrincipal->GetClientSession() == NULL)
		{
			CGameServer* app = (CGameServer*)g_pApp;
			CNtlPacket packet(sizeof(sGM_LOGOUT_REQ));
			sGM_LOGOUT_REQ* res = (sGM_LOGOUT_REQ*)packet.GetPacketData();
			res->wOpCode = GM_LOGOUT_REQ;
			res->accountId = accountId;
			res->serverChannelId = app->GetGsChannel();
			res->serverId = app->GetGsServerId();
			packet.SetPacketLen(sizeof(sGM_LOGOUT_REQ));
			app->SendTo(app->GetMasterServerSession(), &packet);
			pPrincipal->SetLoggedOut();
		}
	}

	TickFollowSecondaries(dwNow);
}

void CCharWheelGame::OnPrincipalClosed(CPlayer* pPrincipal, CClientSession* pSession, bool bCleanLeave)
{
	if (pPrincipal == NULL || pPrincipal->IsCharWheelSecondary())
		return;

	ACCOUNTID accountId = pPrincipal->GetAccountID();
	CHARACTERID principalCharId = pPrincipal->GetCharID();
	const bool bHasSecondaries = g_pObjectManager->CountSecondariesByAccount(accountId) > 0;

	bool bNetworkCut = false;
	if (!bCleanLeave && pSession)
		bNetworkCut = pSession->IsCharWheelNetworkCut();

	if (bHasSecondaries && bNetworkCut)
	{
		pPrincipal->SetCharWheelFrozen(true);
		pPrincipal->SetClientSession(NULL);
		pPrincipal->SetClientSessionID(INVALID_HSESSION);
		FreezeAccount(accountId, principalCharId);
		NotifyMasterFreeze(accountId, principalCharId);
		return;
	}

	if (bHasSecondaries)
	{
		BYTE byReason = bCleanLeave ? CHAR_WHEEL_REVOKE_PRINCIPAL_LOGOUT : CHAR_WHEEL_REVOKE_CLIENT_CLOSE;
		KickSecondaries(accountId, principalCharId, byReason);
		NotifyMasterRevoke(accountId, principalCharId, byReason);
	}

	pPrincipal->SetLoggedOut();
}

void CCharWheelGame::OnSecondaryClosed(CPlayer* pSecondary)
{
	if (pSecondary == NULL || !pSecondary->IsCharWheelSecondary())
		return;

	NotifyMasterSecondaryLeave(pSecondary->GetAccountID(), pSecondary->GetCharID());
	m_mapFollowTeleportTick.erase(pSecondary->GetCharID());
	pSecondary->SetLoggedOut();
}

void CCharWheelGame::OnPrincipalLeavingLobby(CPlayer* pPrincipal)
{
	if (pPrincipal == NULL || pPrincipal->IsCharWheelSecondary())
		return;

	ACCOUNTID accountId = pPrincipal->GetAccountID();
	if (g_pObjectManager->CountSecondariesByAccount(accountId) > 0)
	{
		KickSecondaries(accountId, pPrincipal->GetCharID(), CHAR_WHEEL_REVOKE_PRINCIPAL_LOGOUT);
		NotifyMasterRevoke(accountId, pPrincipal->GetCharID(), CHAR_WHEEL_REVOKE_PRINCIPAL_LOGOUT);
	}
}

bool CCharWheelGame::TryReattachFrozenPrincipal(CClientSession* pSession, ACCOUNTID accountId, CHARACTERID charId)
{
	if (pSession == NULL)
		return false;

	CPlayer* pPrincipal = g_pObjectManager->FindByChar(charId);
	if (pPrincipal == NULL)
		return false;
	if (pPrincipal->GetAccountID() != accountId)
		return false;
	if (pPrincipal->IsCharWheelSecondary())
		return false;
	if (!pPrincipal->IsCharWheelFrozen() && !IsAccountFrozen(accountId))
		return false;
	if (pPrincipal->GetClientSession() != NULL)
		return false;

	pPrincipal->SetClientSession(pSession);
	pPrincipal->SetClientSessionID(pSession->GetHandle());
	pPrincipal->SetCharWheelFrozen(false);
	pSession->SetPlayer(pPrincipal);

	UnfreezeAccount(accountId, charId);
	NotifyMasterUnfreeze(accountId, charId);
	return true;
}

void CCharWheelGame::KickSecondaries(ACCOUNTID accountId, CHARACTERID principalCharId, BYTE byReason)
{
	UNREFERENCED_PARAMETER(principalCharId);
	UNREFERENCED_PARAMETER(byReason);

	CPlayer* apSecondary[NTL_CHAR_WHEEL_MAX_SECONDARY] = { 0 };
	const int nCount = g_pObjectManager->CollectSecondariesByAccount(accountId, apSecondary, NTL_CHAR_WHEEL_MAX_SECONDARY);
	for (int i = 0; i < nCount; ++i)
	{
		CPlayer* pSecondary = apSecondary[i];
		if (pSecondary == NULL)
			continue;

		pSecondary->SetCharWheelFrozen(false);
		pSecondary->SetLoggedOut();
		CClientSession* pSession = pSecondary->GetClientSession();
		if (pSession)
		{
			pSession->SetCharWheelCleanLeave(true);
			pSession->Disconnect(false);
		}
		NotifyMasterSecondaryLeave(accountId, pSecondary->GetCharID());
	}
}

void CCharWheelGame::FreezeAccount(ACCOUNTID accountId, CHARACTERID principalCharId)
{
	sFREEZE freeze;
	freeze.accountId = accountId;
	freeze.principalCharId = principalCharId;
	freeze.dwStartTick = GetTickCount();
	m_mapFreeze[accountId] = freeze;

	CPlayer* apSecondary[NTL_CHAR_WHEEL_MAX_SECONDARY] = { 0 };
	const int nCount = g_pObjectManager->CollectSecondariesByAccount(accountId, apSecondary, NTL_CHAR_WHEEL_MAX_SECONDARY);
	for (int i = 0; i < nCount; ++i)
	{
		if (apSecondary[i])
			apSecondary[i]->SetCharWheelFrozen(true);
	}
}

void CCharWheelGame::UnfreezeAccount(ACCOUNTID accountId, CHARACTERID principalCharId)
{
	UNREFERENCED_PARAMETER(principalCharId);
	m_mapFreeze.erase(accountId);

	CPlayer* pPrincipal = g_pObjectManager->FindPrincipalByAccount(accountId);
	if (pPrincipal)
		pPrincipal->SetCharWheelFrozen(false);

	CPlayer* apSecondary[NTL_CHAR_WHEEL_MAX_SECONDARY] = { 0 };
	const int nCount = g_pObjectManager->CollectSecondariesByAccount(accountId, apSecondary, NTL_CHAR_WHEEL_MAX_SECONDARY);
	for (int i = 0; i < nCount; ++i)
	{
		if (apSecondary[i])
			apSecondary[i]->SetCharWheelFrozen(false);
	}
}

void CCharWheelGame::SetPendingLogin(ACCOUNTID accountId, HOBJECT hHandle)
{
	m_mapPendingLogin[accountId] = hHandle;
}

CPlayer* CCharWheelGame::FindPendingLogin(ACCOUNTID accountId)
{
	std::map<ACCOUNTID, HOBJECT>::iterator it = m_mapPendingLogin.find(accountId);
	if (it == m_mapPendingLogin.end())
		return NULL;
	return g_pObjectManager->GetPC(it->second);
}

void CCharWheelGame::ClearPendingLogin(ACCOUNTID accountId)
{
	m_mapPendingLogin.erase(accountId);
}

void CCharWheelGame::RememberSecondaryEnter(HOBJECT hHandle, ACCOUNTID accountId, CHARACTERID principalCharId, CHARACTERID secondaryCharId, const BYTE* pAuthProof)
{
	sPENDING_ENTER pending;
	pending.accountId = accountId;
	pending.principalCharId = principalCharId;
	pending.secondaryCharId = secondaryCharId;
	memset(pending.abyAuthProof, 0, sizeof(pending.abyAuthProof));
	if (pAuthProof)
		memcpy(pending.abyAuthProof, pAuthProof, NTL_MAX_SIZE_AUTH_KEY);
	m_mapPendingEnter[hHandle] = pending;
}

bool CCharWheelGame::TakeSecondaryEnter(HOBJECT hHandle, ACCOUNTID& accountId, CHARACTERID& principalCharId, CHARACTERID& secondaryCharId, BYTE* pAuthProof)
{
	std::map<HOBJECT, sPENDING_ENTER>::iterator it = m_mapPendingEnter.find(hHandle);
	if (it == m_mapPendingEnter.end())
		return false;

	accountId = it->second.accountId;
	principalCharId = it->second.principalCharId;
	secondaryCharId = it->second.secondaryCharId;
	if (pAuthProof)
		memcpy(pAuthProof, it->second.abyAuthProof, NTL_MAX_SIZE_AUTH_KEY);
	m_mapPendingEnter.erase(it);
	return true;
}

void CCharWheelGame::SendTokenRes(CPlayer* pPrincipal, WORD wResultCode, CHARACTERID secondaryCharId, const BYTE* pToken)
{
	if (pPrincipal == NULL || pPrincipal->GetClientSession() == NULL)
		return;

	CNtlPacket packet(sizeof(sGU_CHAR_WHEEL_TOKEN_RES));
	sGU_CHAR_WHEEL_TOKEN_RES* res = (sGU_CHAR_WHEEL_TOKEN_RES*)packet.GetPacketData();
	res->wOpCode = GU_CHAR_WHEEL_TOKEN_RES;
	res->wResultCode = wResultCode;
	res->principalCharId = pPrincipal->GetCharID();
	res->secondaryCharId = secondaryCharId;
	if (pToken)
		memcpy(res->abyWheelToken, pToken, NTL_CHAR_WHEEL_TOKEN_SIZE);
	else
		memset(res->abyWheelToken, 0, NTL_CHAR_WHEEL_TOKEN_SIZE);
	packet.SetPacketLen(sizeof(sGU_CHAR_WHEEL_TOKEN_RES));
	pPrincipal->SendPacket(&packet);
}

void CCharWheelGame::SendEnterSecondaryRes(CClientSession* pSession, CPlayer* pSecondary, WORD wResultCode, const BYTE* pServerProof)
{
	if (pSession == NULL)
		return;

	CGameServer* app = (CGameServer*)g_pApp;
	CNtlPacket packet(sizeof(sGU_CHAR_WHEEL_ENTER_SECONDARY_RES));
	sGU_CHAR_WHEEL_ENTER_SECONDARY_RES* res = (sGU_CHAR_WHEEL_ENTER_SECONDARY_RES*)packet.GetPacketData();
	memset(res, 0, sizeof(sGU_CHAR_WHEEL_ENTER_SECONDARY_RES));
	res->wOpCode = GU_CHAR_WHEEL_ENTER_SECONDARY_RES;
	res->wResultCode = wResultCode;
	if (wResultCode == GAME_SUCCESS && app)
	{
		strcpy_s(res->achCommunityServerIP, NTL_MAX_LENGTH_OF_IP + 1, app->GetConfigChatServerIP().c_str());
		res->wCommunityServerPort = app->GetConfigChatServerPort();
		res->timeDBOEnter = time(NULL);
	}
	if (pServerProof)
		memcpy(res->abyServerProof, pServerProof, NTL_MAX_SIZE_AUTH_KEY);
	if (pSecondary)
	{
		res->principalCharId = pSecondary->GetCharWheelPrincipalId();
		res->secondaryCharId = pSecondary->GetCharID();
	}
	packet.SetPacketLen(sizeof(sGU_CHAR_WHEEL_ENTER_SECONDARY_RES));
	app->Send(pSession->GetHandle(), &packet);
}

void CCharWheelGame::RequestOwnCheck(CPlayer* pPlayer, CHARACTERID secondaryCharId, BYTE byPurpose)
{
	if (pPlayer == NULL)
		return;

	CGameServer* app = (CGameServer*)g_pApp;
	if (app == NULL || app->GetQueryServerSession() == NULL)
	{
		if (byPurpose == 0)
			SendTokenRes(pPlayer, GAME_CHAR_WHEEL_CHAR_NOT_OWNED, secondaryCharId, NULL);
		else
		{
			SendEnterSecondaryRes(pPlayer->GetClientSession(), pPlayer, GAME_CHAR_WHEEL_CHAR_NOT_OWNED, NULL);
			if (pPlayer->GetClientSession())
				pPlayer->GetClientSession()->Disconnect(false);
		}
		return;
	}

	CNtlPacket packet(sizeof(sGQ_CHAR_WHEEL_OWN_REQ));
	sGQ_CHAR_WHEEL_OWN_REQ* req = (sGQ_CHAR_WHEEL_OWN_REQ*)packet.GetPacketData();
	req->wOpCode = GQ_CHAR_WHEEL_OWN_REQ;
	req->handle = pPlayer->GetID();
	req->accountId = pPlayer->GetAccountID();
	req->principalCharId = (byPurpose == 0) ? pPlayer->GetCharID() : pPlayer->GetCharWheelPrincipalId();
	req->secondaryCharId = secondaryCharId;
	req->byPurpose = byPurpose;
	packet.SetPacketLen(sizeof(sGQ_CHAR_WHEEL_OWN_REQ));
	app->SendTo(app->GetQueryServerSession(), &packet);
}

void CCharWheelGame::OnOwnCheckRes(HOBJECT hHandle, ACCOUNTID accountId, CHARACTERID principalCharId, CHARACTERID secondaryCharId, BYTE byPurpose, WORD wResultCode)
{
	UNREFERENCED_PARAMETER(principalCharId);

	CPlayer* pPlayer = g_pObjectManager->GetPC(hHandle);
	if (pPlayer == NULL || pPlayer->GetAccountID() != accountId)
		return;

	if (byPurpose == 0)
	{
		if (pPlayer->IsCharWheelSecondary())
			return;
		if (wResultCode != GAME_SUCCESS)
		{
			SendTokenRes(pPlayer, wResultCode, secondaryCharId, NULL);
			return;
		}
		NotifyMasterTokenReq(pPlayer, secondaryCharId);
		return;
	}

	if (!pPlayer->IsCharWheelSecondary())
		return;
	if (wResultCode != GAME_SUCCESS)
	{
		SendEnterSecondaryRes(pPlayer->GetClientSession(), pPlayer, wResultCode, NULL);
		if (pPlayer->GetClientSession())
			pPlayer->GetClientSession()->Disconnect(false);
	}
}

void CCharWheelGame::NotifyMasterTokenReq(CPlayer* pPrincipal, CHARACTERID secondaryCharId)
{
	CGameServer* app = (CGameServer*)g_pApp;
	CNtlPacket packet(sizeof(sGM_CHAR_WHEEL_TOKEN_REQ));
	sGM_CHAR_WHEEL_TOKEN_REQ* req = (sGM_CHAR_WHEEL_TOKEN_REQ*)packet.GetPacketData();
	req->wOpCode = GM_CHAR_WHEEL_TOKEN_REQ;
	req->accountId = pPrincipal->GetAccountID();
	req->principalCharId = pPrincipal->GetCharID();
	req->secondaryCharId = secondaryCharId;
	req->gameHandle = pPrincipal->GetID();
	packet.SetPacketLen(sizeof(sGM_CHAR_WHEEL_TOKEN_REQ));
	app->SendTo(app->GetMasterServerSession(), &packet);
}

void CCharWheelGame::NotifyMasterValidateReq(CPlayer* pSecondary, const BYTE* pToken)
{
	CGameServer* app = (CGameServer*)g_pApp;
	CNtlPacket packet(sizeof(sGM_CHAR_WHEEL_VALIDATE_REQ));
	sGM_CHAR_WHEEL_VALIDATE_REQ* req = (sGM_CHAR_WHEEL_VALIDATE_REQ*)packet.GetPacketData();
	req->wOpCode = GM_CHAR_WHEEL_VALIDATE_REQ;
	req->accountId = pSecondary->GetAccountID();
	req->principalCharId = pSecondary->GetCharWheelPrincipalId();
	req->secondaryCharId = pSecondary->GetCharID();
	req->gameHandle = pSecondary->GetID();
	memcpy(req->abyWheelToken, pToken, NTL_CHAR_WHEEL_TOKEN_SIZE);
	packet.SetPacketLen(sizeof(sGM_CHAR_WHEEL_VALIDATE_REQ));
	app->SendTo(app->GetMasterServerSession(), &packet);
}

void CCharWheelGame::NotifyMasterRevoke(ACCOUNTID accountId, CHARACTERID principalCharId, BYTE byReason)
{
	CGameServer* app = (CGameServer*)g_pApp;
	CNtlPacket packet(sizeof(sGM_CHAR_WHEEL_REVOKE_NFY));
	sGM_CHAR_WHEEL_REVOKE_NFY* nfy = (sGM_CHAR_WHEEL_REVOKE_NFY*)packet.GetPacketData();
	nfy->wOpCode = GM_CHAR_WHEEL_REVOKE_NFY;
	nfy->accountId = accountId;
	nfy->principalCharId = principalCharId;
	nfy->byReason = byReason;
	packet.SetPacketLen(sizeof(sGM_CHAR_WHEEL_REVOKE_NFY));
	app->SendTo(app->GetMasterServerSession(), &packet);
}

void CCharWheelGame::NotifyMasterFreeze(ACCOUNTID accountId, CHARACTERID principalCharId)
{
	CGameServer* app = (CGameServer*)g_pApp;
	CNtlPacket packet(sizeof(sGM_CHAR_WHEEL_FREEZE_NFY));
	sGM_CHAR_WHEEL_FREEZE_NFY* nfy = (sGM_CHAR_WHEEL_FREEZE_NFY*)packet.GetPacketData();
	nfy->wOpCode = GM_CHAR_WHEEL_FREEZE_NFY;
	nfy->accountId = accountId;
	nfy->principalCharId = principalCharId;
	packet.SetPacketLen(sizeof(sGM_CHAR_WHEEL_FREEZE_NFY));
	app->SendTo(app->GetMasterServerSession(), &packet);
}

void CCharWheelGame::NotifyMasterUnfreeze(ACCOUNTID accountId, CHARACTERID principalCharId)
{
	CGameServer* app = (CGameServer*)g_pApp;
	CNtlPacket packet(sizeof(sGM_CHAR_WHEEL_UNFREEZE_NFY));
	sGM_CHAR_WHEEL_UNFREEZE_NFY* nfy = (sGM_CHAR_WHEEL_UNFREEZE_NFY*)packet.GetPacketData();
	nfy->wOpCode = GM_CHAR_WHEEL_UNFREEZE_NFY;
	nfy->accountId = accountId;
	nfy->principalCharId = principalCharId;
	packet.SetPacketLen(sizeof(sGM_CHAR_WHEEL_UNFREEZE_NFY));
	app->SendTo(app->GetMasterServerSession(), &packet);
}

void CCharWheelGame::NotifyMasterSecondaryEnter(ACCOUNTID accountId, CHARACTERID principalCharId, CHARACTERID secondaryCharId)
{
	CGameServer* app = (CGameServer*)g_pApp;
	CNtlPacket packet(sizeof(sGM_CHAR_WHEEL_SECONDARY_ENTER_NFY));
	sGM_CHAR_WHEEL_SECONDARY_ENTER_NFY* nfy = (sGM_CHAR_WHEEL_SECONDARY_ENTER_NFY*)packet.GetPacketData();
	nfy->wOpCode = GM_CHAR_WHEEL_SECONDARY_ENTER_NFY;
	nfy->accountId = accountId;
	nfy->principalCharId = principalCharId;
	nfy->secondaryCharId = secondaryCharId;
	packet.SetPacketLen(sizeof(sGM_CHAR_WHEEL_SECONDARY_ENTER_NFY));
	app->SendTo(app->GetMasterServerSession(), &packet);
}

void CCharWheelGame::NotifyMasterSecondaryLeave(ACCOUNTID accountId, CHARACTERID secondaryCharId)
{
	CGameServer* app = (CGameServer*)g_pApp;
	CNtlPacket packet(sizeof(sGM_CHAR_WHEEL_SECONDARY_LEAVE_NFY));
	sGM_CHAR_WHEEL_SECONDARY_LEAVE_NFY* nfy = (sGM_CHAR_WHEEL_SECONDARY_LEAVE_NFY*)packet.GetPacketData();
	nfy->wOpCode = GM_CHAR_WHEEL_SECONDARY_LEAVE_NFY;
	nfy->accountId = accountId;
	nfy->secondaryCharId = secondaryCharId;
	packet.SetPacketLen(sizeof(sGM_CHAR_WHEEL_SECONDARY_LEAVE_NFY));
	app->SendTo(app->GetMasterServerSession(), &packet);
}

bool CCharWheelGame::IsAccountFrozen(ACCOUNTID accountId) const
{
	return m_mapFreeze.find(accountId) != m_mapFreeze.end();
}

bool CCharWheelGame::PlaceSecondaryBesideOwner(CPlayer* pSecondary, sPC_DATA* pPcData)
{
	if (pSecondary == NULL || !pSecondary->IsCharWheelSecondary())
		return false;

	CPlayer* pOwner = NULL;
	if (pSecondary->GetCharWheelPrincipalId() != INVALID_CHARACTERID)
		pOwner = g_pObjectManager->FindByChar(pSecondary->GetCharWheelPrincipalId());
	if (pOwner == NULL)
		pOwner = g_pObjectManager->FindPrincipalByAccount(pSecondary->GetAccountID());

	if (pOwner == NULL)
	{
		ERR_LOG(LOG_USER, "Wheel secondary char %u: principal %u not found on this GameServer; keeping saved position",
			pSecondary->GetCharID(), pSecondary->GetCharWheelPrincipalId());
		return false;
	}

	if (pOwner->GetAccountID() != pSecondary->GetAccountID() || pOwner->IsCharWheelSecondary())
	{
		ERR_LOG(LOG_USER, "Wheel secondary char %u: principal %u is not a valid owner (account %u vs %u, secondary=%d)",
			pSecondary->GetCharID(), pOwner->GetCharID(), pSecondary->GetAccountID(), pOwner->GetAccountID(),
			pOwner->IsCharWheelSecondary() ? 1 : 0);
		return false;
	}

	CWorld* pWorld = pOwner->GetCurWorld();
	if (pWorld == NULL)
	{
		ERR_LOG(LOG_USER, "Wheel secondary char %u: principal %u has no valid world; keeping saved position",
			pSecondary->GetCharID(), pOwner->GetCharID());
		return false;
	}

	BYTE bySlot = pSecondary->GetCharWheelSlot();
	if (bySlot != 1 && bySlot != 2)
		bySlot = 1;

	CNtlVector vOwner = pOwner->GetCurLoc();
	CNtlVector vDir;
	CNtlVector vSpawn;
	ComputeSecondaryBesideLoc(pOwner, bySlot, vDir, vSpawn);
	if (!pWorld->IsInBoundary(vSpawn))
	{
		ERR_LOG(LOG_USER, "Wheel secondary char %u: spawn offset (%.2f, %.2f, %.2f) outside world %u; using principal loc",
			pSecondary->GetCharID(), vSpawn.x, vSpawn.y, vSpawn.z, pWorld->GetID());
		vSpawn = vOwner;
	}

	if (pPcData == NULL && pSecondary->GetCurWorld() != NULL && pSecondary->GetCurWorld() != pWorld)
	{
		ERR_LOG(LOG_USER, "Wheel secondary char %u: refuse place beside principal %u; secondary world %u owner world %u",
			pSecondary->GetCharID(), pOwner->GetCharID(), pSecondary->GetWorldID(), pOwner->GetWorldID());
		return false;
	}

	pSecondary->SetWorldID(pOwner->GetWorldID());
	pSecondary->SetCurLoc(vSpawn, pWorld);
	pSecondary->SetCurDir(vDir);
	pSecondary->SetMapNameTblidx(pOwner->GetMapNameTblidx());
	const BYTE byOwnerAir = (pOwner->GetStateManager() != NULL) ? pOwner->GetAirState() : (BYTE)AIR_STATE_OFF;
	if (pSecondary->GetStateManager() != NULL)
		pSecondary->SetAirState(byOwnerAir);

	if (pPcData)
	{
		pPcData->worldId = pOwner->GetWorldID();
		pPcData->worldTblidx = pWorld->GetIdx();
		pPcData->fPositionX = vSpawn.x;
		pPcData->fPositionY = vSpawn.y;
		pPcData->fPositionZ = vSpawn.z;
		pPcData->fDirX = vDir.x;
		pPcData->fDirY = vDir.y;
		pPcData->fDirZ = vDir.z;
		pPcData->eAirState = byOwnerAir;
		pPcData->dwMapInfoIndex = pOwner->GetMapNameTblidx();
	}

	ERR_LOG(LOG_USER, "Wheel secondary char %u placed beside principal %u slot %u worldId %u worldTblidx %u loc (%.2f, %.2f, %.2f)",
		pSecondary->GetCharID(), pOwner->GetCharID(), bySlot, pOwner->GetWorldID(), pWorld->GetIdx(),
		vSpawn.x, vSpawn.y, vSpawn.z);
	return true;
}

void CCharWheelGame::TeleportSecondariesWithPrincipal(CPlayer* pPrincipal, CNtlVector& destLoc, CNtlVector& destDir, WORLDID worldid, BYTE byTeleType)
{
	if (pPrincipal == NULL || pPrincipal->IsCharWheelSecondary())
		return;

	CWorld* pWorld = NULL;
	if (CGameServer* app = (CGameServer*)g_pApp)
		pWorld = app->GetGameMain()->GetWorldManager()->FindWorld(worldid);

	CNtlVector vDir = destDir;
	float fLen = sqrtf(vDir.x * vDir.x + vDir.z * vDir.z);
	if (fLen < 0.001f)
	{
		vDir.x = 0.0f;
		vDir.y = 0.0f;
		vDir.z = 1.0f;
		fLen = 1.0f;
	}
	vDir.x /= fLen;
	vDir.y = 0.0f;
	vDir.z /= fLen;

	CPlayer* apSecondary[NTL_CHAR_WHEEL_MAX_SECONDARY] = { 0 };
	const int nCount = g_pObjectManager->CollectSecondariesByAccount(pPrincipal->GetAccountID(), apSecondary, NTL_CHAR_WHEEL_MAX_SECONDARY);
	for (int i = 0; i < nCount; ++i)
	{
		CPlayer* pSecondary = apSecondary[i];
		if (pSecondary == NULL || !pSecondary->IsInitialized())
			continue;
		if (pSecondary->GetCharWheelPrincipalId() != INVALID_CHARACTERID &&
			pSecondary->GetCharWheelPrincipalId() != pPrincipal->GetCharID())
			continue;
		if (pSecondary->IsFainting())
			continue;

		BYTE bySlot = pSecondary->GetCharWheelSlot();
		if (bySlot != 1 && bySlot != 2)
			bySlot = 1;

		const float fSideSign = (bySlot == 1) ? -1.0f : 1.0f;
		CNtlVector vSpawn;
		vSpawn.x = destLoc.x + (-vDir.z) * (WHEEL_FOLLOW_SIDE_METERS * fSideSign);
		vSpawn.y = destLoc.y;
		vSpawn.z = destLoc.z + (vDir.x) * (WHEEL_FOLLOW_SIDE_METERS * fSideSign);
		if (pWorld && !pWorld->IsInBoundary(vSpawn))
			vSpawn = destLoc;

		pSecondary->StartTeleport(vSpawn, vDir, worldid, byTeleType);
		m_mapFollowTeleportTick[pSecondary->GetCharID()] = GetTickCount();
		ERR_LOG(LOG_USER, "Wheel secondary char %u teleport with principal %u slot %u worldId %u loc (%.2f, %.2f, %.2f)",
			pSecondary->GetCharID(), pPrincipal->GetCharID(), bySlot, worldid, vSpawn.x, vSpawn.y, vSpawn.z);
	}
}

void CCharWheelGame::TickFollowSecondaries(DWORD dwNow)
{
	const std::unordered_map<CHARACTERID, CPlayer*>& rPlayers = g_pObjectManager->GetPlayerMap();
	for (std::unordered_map<CHARACTERID, CPlayer*>::const_iterator it = rPlayers.begin(); it != rPlayers.end(); ++it)
	{
		CPlayer* pSecondary = it->second;
		if (pSecondary == NULL || !pSecondary->IsCharWheelSecondary() || !pSecondary->IsInitialized())
			continue;
		if (pSecondary->IsCharWheelFrozen() || pSecondary->IsFainting())
			continue;
		if (pSecondary->GetCurWorld() == NULL || IsWheelTeleportBusy(pSecondary))
			continue;
		if (pSecondary->GetClientSession() == NULL)
			continue;

		CPlayer* pOwner = NULL;
		if (pSecondary->GetCharWheelPrincipalId() != INVALID_CHARACTERID)
			pOwner = g_pObjectManager->FindByChar(pSecondary->GetCharWheelPrincipalId());
		if (pOwner == NULL)
			pOwner = g_pObjectManager->FindPrincipalByAccount(pSecondary->GetAccountID());
		if (pOwner == NULL || !pOwner->IsInitialized() || pOwner->IsCharWheelSecondary())
			continue;
		if (pOwner->GetCurWorld() == NULL || IsWheelTeleportBusy(pOwner))
			continue;
		if (pOwner->GetClientSession() && pOwner->GetClientSession()->GetUserState() != NTL_USER_STATE_IN_GAME)
			continue;

		std::map<CHARACTERID, DWORD>::iterator itPause = m_mapFollowTeleportTick.find(pSecondary->GetCharID());
		if (itPause != m_mapFollowTeleportTick.end() && dwNow - itPause->second < WHEEL_FOLLOW_TELEPORT_PAUSE_MS)
			continue;

		const bool bSameWorld = (pSecondary->GetCurWorld() != NULL && pSecondary->GetCurWorld() == pOwner->GetCurWorld());
		if (bSameWorld)
		{
			const float dx = pOwner->GetCurLoc().x - pSecondary->GetCurLoc().x;
			const float dz = pOwner->GetCurLoc().z - pSecondary->GetCurLoc().z;
			const float fDist = sqrtf(dx * dx + dz * dz);
			if (fDist < WHEEL_FOLLOW_TELEPORT_METERS)
				continue;
		}

		BYTE bySlot = pSecondary->GetCharWheelSlot();
		CNtlVector vDir;
		CNtlVector vSpawn;
		ComputeSecondaryBesideLoc(pOwner, bySlot, vDir, vSpawn);

		pSecondary->StartTeleport(vSpawn, vDir, pOwner->GetWorldID(), TELEPORT_TYPE_DEFAULT);
		m_mapFollowTeleportTick[pSecondary->GetCharID()] = dwNow;
		ERR_LOG(LOG_USER, "Wheel secondary char %u follow-teleport to principal %u sameWorld=%d worldId %u loc (%.2f, %.2f, %.2f)",
			pSecondary->GetCharID(), pOwner->GetCharID(), bSameWorld ? 1 : 0, pOwner->GetWorldID(),
			vSpawn.x, vSpawn.y, vSpawn.z);
	}
}

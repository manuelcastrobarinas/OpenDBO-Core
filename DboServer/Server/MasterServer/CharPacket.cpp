#include "stdafx.h"
#include "MasterServer.h"
#include "PacketHead.h"


//--------------------------------------------------------------------------------------//
//		NFY THAT CHAR SERVER STARTED
//--------------------------------------------------------------------------------------//
void CCharServerPassiveSession::Cm_NfyServerBegin(CNtlPacket * pPacket, CMasterServer * app)
{
	UNREFERENCED_PARAMETER(app);

	sCM_NOTIFY_SERVER_BEGIN * req = (sCM_NOTIFY_SERVER_BEGIN*)pPacket->GetPacketData();

	serverIndex = req->sServerInfo.byServerIndex;

	g_pSrvMgr->AddCharServerSession(req->sServerInfo.byServerIndex, this);

	g_pSrvMgr->RefreshServerInfo(&req->sServerInfo);

	g_pSrvMgr->OnServerTurnedOn(&req->sServerInfo);
}

//--------------------------------------------------------------------------------------//
//		USER ENTER CHAR SERVER
//--------------------------------------------------------------------------------------//
void CCharServerPassiveSession::Cm_UserLogin(CNtlPacket * pPacket, CMasterServer * app)
{
	sCM_LOGIN_REQ * req = (sCM_LOGIN_REQ*)pPacket->GetPacketData();

	WORD resultcode = CHARACTER_SUCCESS;
	BYTE abyServerProof[NTL_MAX_SIZE_AUTH_KEY] = { 0, };
	//check auth key
	if(g_pSrvMgr->CheckAuthKey(req->abyAuthProof, req->accountId, req->abyChannel, abyServerProof) == true)
	{
		g_pSrvMgr->UpdatePlayerCount(NTL_SERVER_TYPE_CHARACTER, serverIndex, 0, 0, true, 1);
		g_pSrvMgr->AddPlayerCharServer(req->accountId, serverIndex);
	}
	else
		resultcode = CHARACTER_AUTHKEY_FAIL;

	CNtlPacket packet(sizeof(sMC_LOGIN_RES));
	sMC_LOGIN_RES * res = (sMC_LOGIN_RES *)packet.GetPacketData();
	res->wOpCode = MC_LOGIN_RES;
	res->accountId = req->accountId;
	res->wResultCode = resultcode;
	memcpy(res->abyServerProof, abyServerProof, sizeof(res->abyServerProof));
	packet.SetPacketLen( sizeof(sMC_LOGIN_RES) );
	app->Send(GetHandle(), &packet);
}
//--------------------------------------------------------------------------------------//
//		USER LEAVE CHAR SERVER
//--------------------------------------------------------------------------------------//
void CCharServerPassiveSession::Cm_UserLeave(CNtlPacket * pPacket, CMasterServer * app)
{
	UNREFERENCED_PARAMETER(app);

	sCM_LOGOUT_REQ * req = (sCM_LOGOUT_REQ*)pPacket->GetPacketData();

	// the char server reports every disconnect, also logins this server never accepted (wrong auth key):
	// only an account registered on this char server is removed, so a fake login cannot log out someone else
	if (g_pSrvMgr->RemovePlayerCharServer(req->accountId, serverIndex))
		g_pSrvMgr->UpdatePlayerCount(NTL_SERVER_TYPE_CHARACTER, serverIndex, 0, 0, false, 1);
}
//--------------------------------------------------------------------------------------//
//		CHAR EXIT
//--------------------------------------------------------------------------------------//
void CCharServerPassiveSession::Cm_CharExit(CNtlPacket * pPacket, CMasterServer * app)
{
	sCM_CHARACTER_EXIT_REQ * req = (sCM_CHARACTER_EXIT_REQ*)pPacket->GetPacketData();

	CNtlPacket packet(sizeof(sMC_CHARACTER_EXIT_RES));
	sMC_CHARACTER_EXIT_RES * res = (sMC_CHARACTER_EXIT_RES *)packet.GetPacketData();
	res->wOpCode = MC_CHARACTER_EXIT_RES;
	res->accountId = req->accountId;
	res->byMoveType = req->byMoveType;
	res->wResultCode = CHARACTER_SUCCESS;
	res->charId = req->charId;
	packet.SetPacketLen( sizeof(sMC_CHARACTER_EXIT_RES) );
	app->Send(GetHandle(), &packet);
}
//--------------------------------------------------------------------------------------//
//		USER MOVE
//--------------------------------------------------------------------------------------//
void CCharServerPassiveSession::Cm_UserMove(CNtlPacket * pPacket, CMasterServer * app)
{
	sCM_MOVE_REQ * req = (sCM_MOVE_REQ*)pPacket->GetPacketData();
	WORD resultcode = CHARACTER_SUCCESS;

	// charId 0 = principal (auth key de cuenta). Otro valor = secundaria: clave propia, sin pisar m_mapAuthKeys.
	if (req->charId != 0 && req->charId != INVALID_CHARACTERID)
	{
		if (g_pSrvMgr->GenerateSecondaryAuthKey(req->accountId, req->charId, req->abyAuthKey) == false)
		{
			resultcode = CHARACTER_AUTHKEY_CREATE_FAIL;
			ERR_LOG(LOG_USER, "Account %u secondary %u failed to generate auth key", req->accountId, req->charId);
		}
	}
	else if (g_pSrvMgr->GenerateAuthKey(req->abyAuthKey, req->accountId) == false)
	{
		resultcode = CHARACTER_AUTHKEY_CREATE_FAIL;
		ERR_LOG(LOG_USER,"Account %d failed to generate auth key", req->accountId);
	}

	CNtlPacket packet(sizeof(sMC_MOVE_RES));
	sMC_MOVE_RES * res = (sMC_MOVE_RES *)packet.GetPacketData();
	res->wOpCode = MC_MOVE_RES;
	res->accountId = req->accountId;
	memcpy(res->abyAuthKey, req->abyAuthKey, sizeof(res->abyAuthKey));
	res->wResultCode = resultcode;
	res->charId = req->charId;
	packet.SetPacketLen( sizeof(sMC_MOVE_RES) );
	app->Send(GetHandle(), &packet);
}

//--------------------------------------------------------------------------------------//
//		RUEDA: login de secundaria en Char; no cuenta en dwLoad
//--------------------------------------------------------------------------------------//
void CCharServerPassiveSession::Cm_CharWheelSecondaryLogin(CNtlPacket * pPacket, CMasterServer * app)
{
	sCM_CHAR_WHEEL_SECONDARY_LOGIN_REQ * req = (sCM_CHAR_WHEEL_SECONDARY_LOGIN_REQ*)pPacket->GetPacketData();

	WORD resultcode = CHARACTER_SUCCESS;
	BYTE abyNextAuthKey[NTL_MAX_SIZE_AUTH_KEY] = { 0, };
	BYTE abyServerProof[NTL_MAX_SIZE_AUTH_KEY] = { 0, };

	if (!g_pSrvMgr->IsPrincipalOnline(req->accountId))
		resultcode = CHARACTER_CHAR_WHEEL_TOKEN_INVALID;
	else if (CharWheelTokenIsZero(req->abyWheelToken))
		resultcode = CHARACTER_CHAR_WHEEL_TOKEN_INVALID;
	else if (g_pSrvMgr->CheckSecondaryAuthKey(req->abyAuthProof, req->accountId, req->secondaryCharId, req->abyChannel, abyServerProof) == false)
		resultcode = CHARACTER_AUTHKEY_FAIL;
	else if (!g_pSrvMgr->AddSecondaryCharServer(req->accountId, req->secondaryCharId, serverIndex))
		resultcode = CHARACTER_CHAR_WHEEL_SECONDARY_LIMIT;
	else if (!g_pSrvMgr->GenerateSecondaryAuthKey(req->accountId, req->secondaryCharId, abyNextAuthKey))
		resultcode = CHARACTER_AUTHKEY_CREATE_FAIL;

	CNtlPacket packet(sizeof(sMC_CHAR_WHEEL_SECONDARY_LOGIN_RES));
	sMC_CHAR_WHEEL_SECONDARY_LOGIN_RES * res = (sMC_CHAR_WHEEL_SECONDARY_LOGIN_RES *)packet.GetPacketData();
	memset(res, 0, sizeof(sMC_CHAR_WHEEL_SECONDARY_LOGIN_RES));
	res->wOpCode = MC_CHAR_WHEEL_SECONDARY_LOGIN_RES;
	res->wResultCode = resultcode;
	res->accountId = req->accountId;
	res->secondaryCharId = req->secondaryCharId;
	res->principalCharId = g_pSrvMgr->GetPrincipalCharId(req->accountId);
	memcpy(res->abyAuthKey, abyNextAuthKey, sizeof(res->abyAuthKey));
	memcpy(res->abyServerProof, abyServerProof, sizeof(res->abyServerProof));
	packet.SetPacketLen(sizeof(sMC_CHAR_WHEEL_SECONDARY_LOGIN_RES));
	app->Send(GetHandle(), &packet);
}

void CCharServerPassiveSession::Cm_CharWheelSecondaryLogout(CNtlPacket * pPacket, CMasterServer * app)
{
	UNREFERENCED_PARAMETER(app);

	sCM_CHAR_WHEEL_SECONDARY_LOGOUT_NFY * req = (sCM_CHAR_WHEEL_SECONDARY_LOGOUT_NFY*)pPacket->GetPacketData();
	g_pSrvMgr->RemoveSecondaryCharServer(req->accountId, req->secondaryCharId, serverIndex);
}
#include "stdafx.h"
#include "MasterServer.h"
#include "PacketHead.h"

//--------------------------------------------------------------------------------------//
//		NFY THAT AUTH SERVER STARTED
//--------------------------------------------------------------------------------------//
void CAuthServerPassiveSession::Am_NfyServerBegin(CNtlPacket * pPacket, CMasterServer * app)
{
	UNREFERENCED_PARAMETER(app);

	sAM_NOTIFY_SERVER_BEGIN * req = (sAM_NOTIFY_SERVER_BEGIN*)pPacket->GetPacketData();

	serverIndex = req->sServerInfo.byServerIndex;

	g_pSrvMgr->AddAuthServerSession(req->sServerInfo.byServerIndex, this);

	g_pSrvMgr->RefreshServerInfo(&req->sServerInfo);

	g_pSrvMgr->OnServerTurnedOn(&req->sServerInfo);
}

//--------------------------------------------------------------------------------------//
//		CHECK IF PLAYER IS ONLINE
//--------------------------------------------------------------------------------------//
void CAuthServerPassiveSession::Am_CheckPlayerOnline(CNtlPacket * pPacket, CMasterServer * app)
{
	sAM_ON_PLAYER_CHECK_REQ * req = (sAM_ON_PLAYER_CHECK_REQ*)pPacket->GetPacketData();

	bool playeronlinecheck = g_pSrvMgr->IsPlayerOnline(req->accountId);

	CNtlPacket packet(sizeof(sMA_ON_PLAYER_CHECK_RES));
	sMA_ON_PLAYER_CHECK_RES * res = (sMA_ON_PLAYER_CHECK_RES *)packet.GetPacketData();
	res->wOpCode = MA_ON_PLAYER_CHECK_RES;
	res->accountId = req->accountId;

	if(playeronlinecheck == false)
	{
		//check if auth key for account already exist
		if (g_pSrvMgr->GenerateAuthKey(res->abyAuthKey, req->accountId) == true) 
		{
			res->bIsOnline = false;
		} 
		else 
		{
			ERR_LOG(LOG_USER,"Account %d offline but failed to generate auth key", req->accountId);
			//log: player offline but auth already exist
			res->bIsOnline = true;
		}
	}
	else res->bIsOnline = true;


	NTL_SAFE_WCSCPY(res->awchUserId, req->awchUserId);
	res->bIsGM = req->bIsGM;
	res->dwAllowedFunctionForDeveloper = req->dwAllowedFunctionForDeveloper;
	res->lastServerFarmId = req->lastServerFarmId;
	packet.SetPacketLen( sizeof(sMA_ON_PLAYER_CHECK_RES) );
	app->Send( GetHandle(), &packet );
}

//--------------------------------------------------------------------------------------//
//		RUEDA: Auth emitio o rechazo el token; reenviar a Game
//--------------------------------------------------------------------------------------//
void CAuthServerPassiveSession::Am_CharWheelTokenIssueRes(CNtlPacket * pPacket, CMasterServer * app)
{
	UNREFERENCED_PARAMETER(app);

	sAM_CHAR_WHEEL_TOKEN_ISSUE_RES * req = (sAM_CHAR_WHEEL_TOKEN_ISSUE_RES*)pPacket->GetPacketData();

	sMASTER_WHEEL_PENDING pending;
	if (!g_pSrvMgr->TakePendingToken(req->accountId, req->secondaryCharId, pending))
	{
		ERR_LOG(LOG_USER, "Wheel token issue res without pending Game request. Account %u secondary %u", req->accountId, req->secondaryCharId);
		return;
	}

	if (req->wResultCode == AUTH_SUCCESS)
		g_pSrvMgr->SetPrincipalCharId(req->accountId, req->principalCharId);

	CNtlPacket packet(sizeof(sMG_CHAR_WHEEL_TOKEN_RES));
	sMG_CHAR_WHEEL_TOKEN_RES * res = (sMG_CHAR_WHEEL_TOKEN_RES *)packet.GetPacketData();
	res->wOpCode = MG_CHAR_WHEEL_TOKEN_RES;
	res->wResultCode = req->wResultCode;
	res->accountId = req->accountId;
	res->principalCharId = req->principalCharId;
	res->secondaryCharId = req->secondaryCharId;
	res->gameHandle = req->gameHandle;
	memcpy(res->abyWheelToken, req->abyWheelToken, NTL_CHAR_WHEEL_TOKEN_SIZE);
	packet.SetPacketLen(sizeof(sMG_CHAR_WHEEL_TOKEN_RES));
	g_pSrvMgr->SendToServer(NTL_SERVER_TYPE_GAME, pending.serverChannelId, pending.serverFarmId, pending.serverChannelId, &packet);
}

//--------------------------------------------------------------------------------------//
//		RUEDA: Auth pide admision de secundaria; Master exige principal vivo y hueco
//--------------------------------------------------------------------------------------//
void CAuthServerPassiveSession::Am_CharWheelSecondaryCheckReq(CNtlPacket * pPacket, CMasterServer * app)
{
	sAM_CHAR_WHEEL_SECONDARY_CHECK_REQ * req = (sAM_CHAR_WHEEL_SECONDARY_CHECK_REQ*)pPacket->GetPacketData();

	WORD wResult = g_pSrvMgr->AdmitSecondaryLogin(req->accountId, req->principalCharId, req->secondaryCharId, req->abyWheelToken);
	bool bAllowed = (wResult == AUTH_SUCCESS);

	CNtlPacket packet(sizeof(sMA_CHAR_WHEEL_SECONDARY_CHECK_RES));
	sMA_CHAR_WHEEL_SECONDARY_CHECK_RES * res = (sMA_CHAR_WHEEL_SECONDARY_CHECK_RES *)packet.GetPacketData();
	memset(res, 0, sizeof(sMA_CHAR_WHEEL_SECONDARY_CHECK_RES));
	res->wOpCode = MA_CHAR_WHEEL_SECONDARY_CHECK_RES;
	res->accountId = req->accountId;
	res->bAllowed = bAllowed;
	res->wResultCode = wResult;
	NTL_SAFE_WCSCPY(res->awchUserId, req->awchUserId);
	res->lastServerFarmId = req->lastServerFarmId;
	res->dwAllowedFunctionForDeveloper = req->dwAllowedFunctionForDeveloper;
	res->bIsGM = req->bIsGM;
	res->principalCharId = req->principalCharId;
	res->secondaryCharId = req->secondaryCharId;

	if (bAllowed)
	{
		if (!g_pSrvMgr->GenerateSecondaryAuthKey(req->accountId, req->secondaryCharId, res->abyAuthKey))
		{
			res->bAllowed = false;
			res->wResultCode = AUTH_CHAR_WHEEL_TOKEN_INVALID;
			ERR_LOG(LOG_USER, "Wheel secondary Account %u Char %u failed to generate auth key", req->accountId, req->secondaryCharId);
		}
	}

	packet.SetPacketLen(sizeof(sMA_CHAR_WHEEL_SECONDARY_CHECK_RES));
	app->Send(GetHandle(), &packet);
}

//--------------------------------------------------------------------------------------//
//		RUEDA: Auth valido el token; reenviar a Game
//--------------------------------------------------------------------------------------//
void CAuthServerPassiveSession::Am_CharWheelValidateRes(CNtlPacket * pPacket, CMasterServer * app)
{
	UNREFERENCED_PARAMETER(app);

	sAM_CHAR_WHEEL_VALIDATE_RES * req = (sAM_CHAR_WHEEL_VALIDATE_RES*)pPacket->GetPacketData();

	sMASTER_WHEEL_PENDING pending;
	if (!g_pSrvMgr->TakePendingValidate(req->accountId, req->secondaryCharId, pending))
	{
		ERR_LOG(LOG_USER, "Wheel validate res without pending request. Account %u secondary %u", req->accountId, req->secondaryCharId);
		return;
	}

	if (req->byFromGame || pending.byFromGame)
	{
		CNtlPacket packet(sizeof(sMG_CHAR_WHEEL_VALIDATE_RES));
		sMG_CHAR_WHEEL_VALIDATE_RES * res = (sMG_CHAR_WHEEL_VALIDATE_RES *)packet.GetPacketData();
		memset(res, 0, sizeof(sMG_CHAR_WHEEL_VALIDATE_RES));
		res->wOpCode = MG_CHAR_WHEEL_VALIDATE_RES;
		res->wResultCode = req->wResultCode;
		res->accountId = req->accountId;
		res->principalCharId = req->principalCharId;
		res->secondaryCharId = req->secondaryCharId;
		res->gameHandle = req->gameHandle;
		memcpy(res->abyServerProof, req->abyServerProof, sizeof(res->abyServerProof));
		packet.SetPacketLen(sizeof(sMG_CHAR_WHEEL_VALIDATE_RES));
		g_pSrvMgr->SendToServer(NTL_SERVER_TYPE_GAME, pending.serverChannelId, pending.serverFarmId, pending.serverChannelId, &packet);
	}
}

//--------------------------------------------------------------------------------------//
//		RUEDA: Auth avisa que la sesion principal termino
//--------------------------------------------------------------------------------------//
void CAuthServerPassiveSession::Am_CharWheelRevokeNfy(CNtlPacket * pPacket, CMasterServer * app)
{
	UNREFERENCED_PARAMETER(app);

	sAM_CHAR_WHEEL_REVOKE_NFY * req = (sAM_CHAR_WHEEL_REVOKE_NFY*)pPacket->GetPacketData();
	g_pSrvMgr->RevokeWheelAccount(req->accountId, req->principalCharId, req->byReason);
}
#include "stdafx.h"
#include "QueryServerSession.h"
#include "CharServer.h"
#include "NtlPacketCU.h"
#include "PlayerManager.h"
#include "Player.h"
#include "NtlResultCode.h"




//--------------------------------------------------------------------------------------//
//		
//--------------------------------------------------------------------------------------//
void CQueryServerSession::OnInvalid(CNtlPacket * pPacket)
{
	UNREFERENCED_PARAMETER(pPacket);
}

////--------------------------------------------------------------------------------------//
////		CREATE CHARACTER
////--------------------------------------------------------------------------------------//
void CQueryServerSession::RecvCreateCharRes(CNtlPacket * pPacket)
{
	sQC_CHARACTER_ADD_RES * req = (sQC_CHARACTER_ADD_RES*)pPacket->GetPacketData();

	CPlayer* pPlayer = g_PlrMgr->PopPendingAdd(req->accountId);
	if (pPlayer && pPlayer->GetSession())
	{
		if (req->wResultCode == 200) // CHARACTER_SUCCESS
			pPlayer->AddCharacter(&req->sPcDataSummary);

		CNtlPacket packet(sizeof(sCU_CHARACTER_ADD_RES));
		sCU_CHARACTER_ADD_RES * res = (sCU_CHARACTER_ADD_RES *)packet.GetPacketData();
		res->wOpCode = CU_CHARACTER_ADD_RES;
		res->wResultCode = req->wResultCode;
		memcpy(&res->sPcDataSummary, &req->sPcDataSummary, sizeof(sPC_SUMMARY));
		packet.SetPacketLen(sizeof(sCU_CHARACTER_ADD_RES));
		g_pApp->Send(pPlayer->GetSessionHandle(), &packet);
	}
}

void CQueryServerSession::RecvCharacterLoadRes(CNtlPacket * pPacket)
{
	sQC_CHARACTER_LOAD_RES * req = (sQC_CHARACTER_LOAD_RES*)pPacket->GetPacketData();

	CPlayer* pPlayer = g_PlrMgr->PopPendingLoad(req->accountId);
	if (pPlayer && pPlayer->GetSession())
	{
		if (req->wResultCode != 0 && req->wResultCode != CHARACTER_SUCCESS)
		{
			CNtlPacket packet(sizeof(sCU_CHARACTER_LOAD_RES));
			sCU_CHARACTER_LOAD_RES * res = (sCU_CHARACTER_LOAD_RES *)packet.GetPacketData();
			res->wOpCode = CU_CHARACTER_LOAD_RES;
			res->wResultCode = req->wResultCode;
			res->byPremiumSlotCount = 0;
			res->bySlotBasic = CREATE_CHAR_BASIC_SLOT;
			res->serverFarmId = pPlayer->GetServerFarmID();
			packet.SetPacketLen(sizeof(sCU_CHARACTER_LOAD_RES));
			g_pApp->Send(pPlayer->GetSessionHandle(), &packet);
			return;
		}

		pPlayer->GetSession()->LoadServerChannelInfo();

		if (pPlayer->IsCharLoadRequestPossible())
		{
			pPlayer->DisableLoadCharInfo(true);
			pPlayer->LoadCharactersFromDB();
		}
		else if(pPlayer->IsCharsLoaded())
		{
			pPlayer->LoadFromCache();
		}
	}
}

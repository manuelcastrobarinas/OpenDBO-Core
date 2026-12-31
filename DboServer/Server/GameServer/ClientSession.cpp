#include "stdafx.h"
#include "ug_opcodes.h"
#include "GameServer.h"
#include "NtlPacketGM.h"
#include "NtlResultCode.h"
#include "CPlayer.h"
#include "ObjectManager.h"
#include "NtlPacketUtil.h"
#include "GameProcessor.h"
#include "PacketEventObj.h"
#include "CharWheelGame.h"
#include "NtlConnection.h"


int CClientSession::OnAccept()
{
	CGameServer * app = (CGameServer*) NtlSfxGetApp();
	//NTL_PRINT(PRINT_APP, "CClientSession::OnAccept() \n");
	cPlayer = NULL;

	m_bSendLogMasterServer = true;
	m_eUserState = NTL_USER_STATE_NONE;
	m_bCashItemInfoLoaded = false;
	m_byChatServerAuthKey = NULL;
	m_dwLastPacketTick = GetTickCount();
	m_bCharWheelCleanLeave = false;
	m_bCharWheelNetworkCut = false;

	//start handshake (with client)
	/*unsigned char buf[] = { 0x03, 0x00, 0xac, 0x86, 0xf5, 0x74 };
	CNtlPacket packet(buf, 0x06);
	app->Send(GetHandle(), &packet);*/
	
	return CNtlSession::OnAccept();
}

void CClientSession::OnClose()
{
	CGameServer * app = (CGameServer*)g_pApp;

	m_eUserState = NTL_USER_STATE_NONE;
	//NTL_PRINT(PRINT_APP, "CClientSession::OnClose() \n");
	if(cPlayer && cPlayer->IsLoggedOut() == false)
	{
		m_bCharWheelNetworkCut = !m_bCharWheelCleanLeave && ((GetTickCount() - m_dwLastPacketTick) >= CONNECTION_KEEP_ALIVE_CHECK_TIME);

		if (cPlayer->IsCharWheelSecondary())
		{
			g_pCharWheelGame->OnSecondaryClosed(cPlayer);
		}
		else
		{
			const bool bFreeze = !m_bCharWheelCleanLeave && m_bCharWheelNetworkCut && g_pObjectManager->CountSecondariesByAccount(cPlayer->GetAccountID()) > 0;
			if (!bFreeze)
			{
				//send to master server that player logged out
				if (m_bSendLogMasterServer == true)
				{
					CNtlPacket packet(sizeof(sGM_LOGOUT_REQ));
					sGM_LOGOUT_REQ * res = (sGM_LOGOUT_REQ *)packet.GetPacketData();
					res->wOpCode = GM_LOGOUT_REQ;
					res->accountId = cPlayer->GetAccountID();
					res->serverChannelId = app->GetGsChannel();
					res->serverId = app->GetGsServerId();
					packet.SetPacketLen(sizeof(sGM_LOGOUT_REQ));
					if (app->SendTo(app->GetMasterServerSession(), &packet) != NTL_SUCCESS)
						ERR_LOG(LOG_GENERAL, "Failed sending logout packet to master server. Account ID %u", cPlayer->GetAccountID());
				}

				if(cPlayer->GetServerTeleportInfo().worldId == INVALID_WORLDID || cPlayer->IsLeaving() == false) //only send logout if we do not switch channel or teleport another one.
					cPlayer->Send_GtUserLeaveGame(CHARLEAVING_DISCONNECT, false, INVALID_SERVERCHANNELID, INVALID_SERVERINDEX);
			}

			g_pCharWheelGame->OnPrincipalClosed(cPlayer, this, m_bCharWheelCleanLeave || !m_bCharWheelNetworkCut);
		}
	}

	cPlayer = NULL;
}

int CClientSession::OnDispatch(CNtlPacket * pPacket)
{
	sNTLPACKETHEADER * pHeader = (sNTLPACKETHEADER *)pPacket->GetPacketData();
	NoteCharWheelPacket();

	// [FEATURES] GmPacketTrace (default 1 = print, as before). With 0 nothing is printed for GM accounts either.
	if (pHeader->wOpCode > 1 && ((CGameServer*)g_pApp)->IsGmPacketTraceEnabled() && cPlayer && cPlayer->IsGameMaster()) 
		NTL_PRINT(PRINT_APP, "%u | received opcode %u [%s]", GetHandle(), pHeader->wOpCode, NtlGetPacketName(pHeader->wOpCode));

	if (cPlayer == NULL)
	{
		//Finish handshake
		if (m_eUserState == NTL_USER_STATE_NONE)
		{
			m_eUserState = NTL_USER_STATE_ENTERING_GAME;
		}
	}
	else
	{
		if (cPlayer->GetClientSessionID() != GetHandle())
		{
			ERR_LOG(LOG_USER, "Clientsesion ID does not match %u != %u", cPlayer->GetClientSessionID(), GetHandle());
			return NTL_FAIL;
		}
	}
	
	OpcodeHandler<CClientSession> const* opHandle = ug_opcodeTable->LookupOpcode(pHeader->wOpCode);

	// no character until UG_GAME_ENTER_REQ / secondary enter: drop every other game packet
	if (opHandle && cPlayer == NULL && pHeader->wOpCode != UG_GAME_ENTER_REQ && pHeader->wOpCode != UG_CHAR_WHEEL_ENTER_SECONDARY_REQ)
		return NTL_SUCCESS;

	if (cPlayer && cPlayer->IsCharWheelFrozen() && pHeader->wOpCode != UG_GAME_LEAVE_REQ && pHeader->wOpCode != UG_GAME_EXIT_REQ && pHeader->wOpCode != UG_CHAR_EXIT_REQ)
		return NTL_SUCCESS;

	if (opHandle)
	{
		if (opHandle->packetProcessing == PROCESS_INPLACE)
			(this->*opHandle->handler)(pPacket);
		else
			g_pGameProcessor->PostClientPacketEvent(new TPacketEventObj<CClientSession>(this, opHandle->handler, GetHandle(), pPacket, GetUniqueHandle()));

		return NTL_SUCCESS;
	}

	return CNtlSession::OnDispatch(pPacket);
}

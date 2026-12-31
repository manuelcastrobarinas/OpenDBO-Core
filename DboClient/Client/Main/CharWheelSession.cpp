#include "precomp_dboclient.h"
#include "CharWheelSession.h"

#include "NtlClientNet.h"
#include "NtlNetSender.h"
#include "NtlPacketUA.h"
#include "NtlPacketAU.h"
#include "NtlPacketUC.h"
#include "NtlPacketCU.h"
#include "NtlPacketUG.h"
#include "NtlPacketGU.h"
#include "NtlResultCode.h"
#include "NtlLoginProof.h"
#include "NtlSecureChannel.h"
#include "NtlMovement.h"
#include "NtlSLLogic.h"
#include "NtlSLDef.h"
#include "NtlSobManager.h"
#include "NtlSobGroup.h"
#include "NtlSob.h"
#include "NtlSobAvatar.h"
#include "NtlSobPlayer.h"
#include "NtlSLGlobal.h"
#include "NtlTimer.h"
#include "NtlCharacter.h"

#include "DboGlobal.h"
#include "DboPacketGenerator.h"
#include "LobbyManager.h"
#include "sha3.h"
#include "RuedaTrace.h"

#include <math.h>

const float CCharWheelSession::FOLLOW_METERS = 4.0f;			// D59 (Manuel 2026-12-30 21:10: antes 10)
const float CCharWheelSession::FOLLOW_SIDE_METERS = 2.0f;	// D59 (Manuel 2026-12-30 21:10): hueco lateral de llegada
const float CCharWheelSession::TELEPORT_METERS = 35.0f;

namespace
{
	const DWORD WHEEL_STEP_TIMEOUT_MS = 20000;
	const DWORD WHEEL_WORLD_TIMEOUT_MS = 30000;
	const DWORD WHEEL_FOLLOW_PERIOD_MS = 400;
	const DWORD WHEEL_CLIENT_INFO_PERIOD_MS = 110000;	// igual que el cliente normal (DboApplication.cpp)

	CCharWheelSession g_CharWheelSession;

	int CountLobbyChars()
	{
		CLobbyManager* pMgr = GetLobbyManager();
		if (!pMgr)
			return 0;
		CLobby* pLobby = pMgr->GetLobby(pMgr->GetSelectedServerHandle());
		if (!pLobby)
			return 0;
		return (int)pLobby->GetCharacterCount();
	}

	bool LobbyOwnsChar(CHARACTERID charId)
	{
		CLobbyManager* pMgr = GetLobbyManager();
		if (!pMgr)
			return false;
		CLobby* pLobby = pMgr->GetLobby(pMgr->GetSelectedServerHandle());
		if (!pLobby)
			return false;
		for (RwUInt8 i = 0; i < pLobby->GetCharacterCount(); ++i)
		{
			sLOBBY_CHARACTER* pChar = pLobby->GetCharacter(i);
			if (pChar && pChar->tSummary.charId == charId)
				return true;
		}
		return false;
	}

	const WCHAR* WheelErrorText(WORD wCode)
	{
		if (wCode == AUTH_CHAR_WHEEL_NO_OTHER_CHAR || wCode == CHARACTER_CHAR_WHEEL_NO_OTHER_CHAR || wCode == GAME_CHAR_WHEEL_NO_OTHER_CHAR)
			return L"Esta cuenta no tiene otro personaje para invocar.";
		if (wCode == AUTH_CHAR_WHEEL_CHAR_NOT_OWNED || wCode == CHARACTER_CHAR_WHEEL_CHAR_NOT_OWNED || wCode == GAME_CHAR_WHEEL_CHAR_NOT_OWNED)
			return L"Ese personaje no pertenece a esta cuenta.";
		return NULL;
	}

	float Dist2D(const RwV3d& a, const RwV3d& b)
	{
		const float dx = a.x - b.x;
		const float dz = a.z - b.z;
		return sqrtf(dx * dx + dz * dz);
	}

	void CopyStatus(WCHAR* pDst, int nDst, const WCHAR* pSrc)
	{
		wcsncpy_s(pDst, nDst, pSrc, _TRUNCATE);
	}
}

CCharWheelSession* CCharWheelSession::GetInstance(void)
{
	return &g_CharWheelSession;
}

CCharWheelSession::CCharWheelSession()
	: m_wCharPort(0)
	, m_farmId(0)
	, m_principalCharId(0)
	, m_byChannel(0)
	, m_nActiveSlot(0)
	, m_nPendingTokenSlot(-1)
	, m_bFrozen(false)
	, m_dwFreezeStart(0)
	, m_bCreated(false)
{
	memset(m_abyMac, 0, sizeof(m_abyMac));
	memset(m_chCharIP, 0, sizeof(m_chCharIP));
	for (int i = 0; i < NTL_CHAR_WHEEL_MAX_SECONDARY; ++i)
	{
		ResetSlot(m_aSlot[i]);
		m_bDefaultWait[i] = false;
		m_bDefaultSpawned[i] = false;
		m_byDefaultTemplate[i] = 0;
		m_hDefaultAlly[i] = INVALID_HOBJECT;
		m_dwDefaultDeadline[i] = 0;
		m_awchDefaultStatus[i][0] = 0;
	}
}

CCharWheelSession::~CCharWheelSession()
{
	Destroy();
}

void CCharWheelSession::Create(void)
{
	if (m_bCreated)
		return;
	m_bCreated = true;
}

void CCharWheelSession::Destroy(void)
{
	CloseAllSecondaries();
	NtlLoginProof::SecureWipe(m_abyMac, sizeof(m_abyMac));
	m_bCreated = false;
}

void CCharWheelSession::ResetSlot(sCHAR_WHEEL_SLOT& slot)
{
	memset(&slot, 0, sizeof(slot));
	slot.eState = CHAR_WHEEL_SLOT_EMPTY;
	slot.hAuth = INVALID_HSERVER;
	slot.hChar = INVALID_HSERVER;
	slot.hGame = INVALID_HSERVER;
	slot.hObject = INVALID_HOBJECT;
	slot.worldId = INVALID_WORLDID;
	CopyStatus(slot.awchStatus, 128, L"Vacio");
}

void CCharWheelSession::RememberMac(const BYTE* pMac)
{
	if (pMac)
		memcpy(m_abyMac, pMac, sizeof(m_abyMac));
}

void CCharWheelSession::RememberCharServer(const RwChar* pIP, RwUInt16 wPort, SERVERFARMID farmId)
{
	if (pIP)
		strncpy_s(m_chCharIP, pIP, _TRUNCATE);
	m_wCharPort = wPort;
	m_farmId = farmId;
}

void CCharWheelSession::BindPrincipalWorld(CHARACTERID principalCharId, RwUInt8 byChannel)
{
	m_principalCharId = principalCharId;
	m_byChannel = byChannel;
	m_nActiveSlot = 0;
	m_bFrozen = false;
}

CHARACTERID CCharWheelSession::GetSlotCharId(int nSlot) const
{
	if (nSlot < 1 || nSlot > NTL_CHAR_WHEEL_MAX_SECONDARY)
		return 0;
	return m_aSlot[nSlot - 1].secondaryCharId;
}

eCHAR_WHEEL_SLOT_STATE CCharWheelSession::GetSlotState(int nSlot) const
{
	if (nSlot < 1 || nSlot > NTL_CHAR_WHEEL_MAX_SECONDARY)
		return CHAR_WHEEL_SLOT_EMPTY;
	return m_aSlot[nSlot - 1].eState;
}

const WCHAR* CCharWheelSession::GetSlotStatus(int nSlot) const
{
	if (nSlot < 1 || nSlot > NTL_CHAR_WHEEL_MAX_SECONDARY)
		return L"";
	if (m_bDefaultWait[nSlot - 1] || m_bDefaultSpawned[nSlot - 1] || m_awchDefaultStatus[nSlot - 1][0] != 0)
		return m_awchDefaultStatus[nSlot - 1];
	return m_aSlot[nSlot - 1].awchStatus;
}

void CCharWheelSession::SetActiveSlot(int nSlot)
{
	if (nSlot < 0 || nSlot > NTL_CHAR_WHEEL_MAX_SECONDARY)
		return;
	if (nSlot > 0 && m_aSlot[nSlot - 1].eState != CHAR_WHEEL_SLOT_IN_WORLD)
		return;
	m_nActiveSlot = nSlot;
}

void CCharWheelSession::CollectSockets(HSERVER* pOut, int nMax, int* pCount) const
{
	if (pCount)
		*pCount = 0;
	if (!pOut || nMax <= 0)
		return;

	int n = 0;
	for (int i = 0; i < NTL_CHAR_WHEEL_MAX_SECONDARY; ++i)
	{
		if (m_aSlot[i].hAuth != INVALID_HSERVER && n < nMax)
			pOut[n++] = m_aSlot[i].hAuth;
		if (m_aSlot[i].hChar != INVALID_HSERVER && n < nMax)
			pOut[n++] = m_aSlot[i].hChar;
		if (m_aSlot[i].hGame != INVALID_HSERVER && n < nMax)
			pOut[n++] = m_aSlot[i].hGame;
	}
	if (pCount)
		*pCount = n;
}

bool CCharWheelSession::IsWheelSocket(HSERVER hServer) const
{
	if (hServer == INVALID_HSERVER)
		return false;
	for (int i = 0; i < NTL_CHAR_WHEEL_MAX_SECONDARY; ++i)
	{
		if (m_aSlot[i].hAuth == hServer || m_aSlot[i].hChar == hServer || m_aSlot[i].hGame == hServer)
			return true;
	}
	return false;
}

sCHAR_WHEEL_SLOT* CCharWheelSession::SlotBySocket(HSERVER hServer, int* pKind)
{
	for (int i = 0; i < NTL_CHAR_WHEEL_MAX_SECONDARY; ++i)
	{
		if (m_aSlot[i].hAuth == hServer) { if (pKind) *pKind = 0; return &m_aSlot[i]; }
		if (m_aSlot[i].hChar == hServer) { if (pKind) *pKind = 1; return &m_aSlot[i]; }
		if (m_aSlot[i].hGame == hServer) { if (pKind) *pKind = 2; return &m_aSlot[i]; }
	}
	return NULL;
}

bool CCharWheelSession::IsLoginAnswer(HSERVER hServer, WORD wOpCode) const
{
	int nKind = -1;
	sCHAR_WHEEL_SLOT* pSlot = const_cast<CCharWheelSession*>(this)->SlotBySocket(hServer, &nKind);
	if (!pSlot)
		return false;
	if (nKind == 0)
		return wOpCode == AU_LOGIN_CHALLENGE_RES || wOpCode == AU_LOGIN_RES || wOpCode == AU_LOGIN_DISCONNECT_RES;
	if (nKind == 1)
		return wOpCode == CU_LOGIN_RES;
	if (nKind == 2)
		return wOpCode == GU_CHAR_WHEEL_ENTER_SECONDARY_RES;
	return false;
}

void CCharWheelSession::DisconnectSlotSockets(sCHAR_WHEEL_SLOT& slot)
{
	CNtlClientNet* pNet = GetDboGlobal()->GetNetwork();
	if (pNet)
	{
		if (slot.hAuth != INVALID_HSERVER) pNet->Disconnect(slot.hAuth);
		if (slot.hChar != INVALID_HSERVER) pNet->Disconnect(slot.hChar);
		if (slot.hGame != INVALID_HSERVER) pNet->Disconnect(slot.hGame);
	}
	slot.hAuth = slot.hChar = slot.hGame = INVALID_HSERVER;
	if (slot.pAuthSender) slot.pAuthSender->SetData(INVALID_HSERVER, NULL);
	if (slot.pCharSender) slot.pCharSender->SetData(INVALID_HSERVER, NULL);
	if (slot.pGameSender) slot.pGameSender->SetData(INVALID_HSERVER, NULL);
}

void CCharWheelSession::DisconnectSlotChar(sCHAR_WHEEL_SLOT& slot)
{
	// Cierre de sesion de la rueda: la secundaria ya esta en el Game y no necesita su Char.
	// hChar se conserva hasta el evento DISCONNECTED para que ese evento siga
	// identificandose como socket de la rueda (y no caiga en el manejador del principal).
	if (slot.hChar == INVALID_HSERVER)
		return;
	CNtlClientNet* pNet = GetDboGlobal()->GetNetwork();
	if (pNet)
		pNet->Disconnect(slot.hChar);
	if (slot.pCharSender)
		slot.pCharSender->SetData(INVALID_HSERVER, NULL);
}

void CCharWheelSession::FailSlot(sCHAR_WHEEL_SLOT& slot, WORD wCode, const WCHAR* pText)
{
	slot.wLastResult = wCode;
	slot.eState = CHAR_WHEEL_SLOT_FAILED;
	CopyStatus(slot.awchStatus, 128, pText ? pText : L"Fallo");
	DisconnectSlotSockets(slot);
	NtlLoginProof::SecureWipe(slot.abyToken, sizeof(slot.abyToken));
	NtlLoginProof::SecureWipe(slot.abyAuthKey, sizeof(slot.abyAuthKey));
}

void CCharWheelSession::CloseSlot(int nSlot)
{
	if (nSlot < 1 || nSlot > NTL_CHAR_WHEEL_MAX_SECONDARY)
		return;
	if (m_bDefaultSpawned[nSlot - 1] || m_bDefaultWait[nSlot - 1])
	{
		sUG_CHAR_WHEEL_DEFAULT_ALLY_REQ sPacket;
		memset(&sPacket, 0, sizeof(sPacket));
		sPacket.wOpCode = UG_CHAR_WHEEL_DEFAULT_ALLY_REQ;
		sPacket.bySlot = (BYTE)nSlot;
		sPacket.byTemplate = m_byDefaultTemplate[nSlot - 1];
		sPacket.byAction = NTL_CHAR_WHEEL_DEFAULT_CLOSE;
		CNtlNetSender* pGameSender = GetDboGlobal()->GetGamePacketGenerator()->GetNetSender();
		if (pGameSender)
			pGameSender->SendPacket(sizeof(sPacket), &sPacket);
		m_bDefaultWait[nSlot - 1] = true;
		m_dwDefaultDeadline[nSlot - 1] = GetTickCount() + WHEEL_STEP_TIMEOUT_MS;
		wcscpy_s(m_awchDefaultStatus[nSlot - 1], L"Cerrando aliado");
		return;
	}
	sCHAR_WHEEL_SLOT& slot = m_aSlot[nSlot - 1];
	DisconnectSlotSockets(slot);
	if (slot.pAuthSender) { NTL_DELETE(slot.pAuthSender); slot.pAuthSender = NULL; }
	if (slot.pCharSender) { NTL_DELETE(slot.pCharSender); slot.pCharSender = NULL; }
	if (slot.pGameSender) { NTL_DELETE(slot.pGameSender); slot.pGameSender = NULL; }
	ResetSlot(slot);
	if (m_nActiveSlot == nSlot)
		m_nActiveSlot = 0;
}

void CCharWheelSession::CloseAllSecondaries(void)
{
	for (int i = 1; i <= NTL_CHAR_WHEEL_MAX_SECONDARY; ++i)
		CloseSlot(i);
	for (int i = 0; i < NTL_CHAR_WHEEL_MAX_SECONDARY; ++i)
	{
		m_bDefaultWait[i] = false;
		m_bDefaultSpawned[i] = false;
		m_byDefaultTemplate[i] = 0;
		m_hDefaultAlly[i] = INVALID_HOBJECT;
		m_dwDefaultDeadline[i] = 0;
		m_awchDefaultStatus[i][0] = 0;
	}
	m_nPendingTokenSlot = -1;
	m_bFrozen = false;
}

void CCharWheelSession::OnPrincipalGameDisconnect(bool bCleanLeave)
{
	if (bCleanLeave)
	{
		CloseAllSecondaries();
		return;
	}

	// Cerrar sesion (GU_CHAR_EXIT_RES) desconecta el Game del principal y llega aqui con false.
	// Las secundarias, incluso congeladas, no deben dejar abierto su socket de Char:
	// si sigue registrado en el CharServer, el login de vuelta del principal se rechaza.
	for (int i = 0; i < NTL_CHAR_WHEEL_MAX_SECONDARY; ++i)
		DisconnectSlotChar(m_aSlot[i]);

	bool bAny = false;
	for (int i = 0; i < NTL_CHAR_WHEEL_MAX_SECONDARY; ++i)
	{
		if (m_aSlot[i].eState == CHAR_WHEEL_SLOT_IN_WORLD || m_aSlot[i].eState == CHAR_WHEEL_SLOT_FROZEN)
		{
			m_aSlot[i].eState = CHAR_WHEEL_SLOT_FROZEN;
			CopyStatus(m_aSlot[i].awchStatus, 128, L"Congelado 30 s");
			bAny = true;
		}
	}
	if (bAny)
	{
		m_bFrozen = true;
		m_dwFreezeStart = GetTickCount();
	}
}

void CCharWheelSession::OnPrincipalGameReenter(void)
{
	if (!m_bFrozen)
		return;
	m_bFrozen = false;
	for (int i = 0; i < NTL_CHAR_WHEEL_MAX_SECONDARY; ++i)
	{
		if (m_aSlot[i].eState == CHAR_WHEEL_SLOT_FROZEN)
		{
			m_aSlot[i].eState = CHAR_WHEEL_SLOT_IN_WORLD;
			CopyStatus(m_aSlot[i].awchStatus, 128, L"En el mundo");
		}
	}
}

bool CCharWheelSession::HashPassword(char* pOutHash, int nOutSize)
{
	SUserData* pUser = GetDboGlobal()->GetUserData();
	if (!pUser || pUser->wchPassword[0] == 0)
		return false;

	char* password = Ntl_WC2MB(pUser->wchPassword);
	if (!password)
		return false;

	SHA3_256 sha;
	strcpy_s(pOutHash, nOutSize, sha.digestString(password));
	NtlLoginProof::SecureWipe(password, strlen(password));
	Ntl_CleanUpHeapString(password);
	return pOutHash[0] != 0;
}

bool CCharWheelSession::ProveKeyOnSender(CNtlNetSender* pSender, const BYTE* pAuthKey, BYTE (&rClientProof)[NTL_MAX_SIZE_AUTH_KEY], BYTE (&rServerProof)[NTL_MAX_SIZE_AUTH_KEY])
{
	BYTE abyBinding[NtlSecureChannel::BINDING_SIZE];
	if (!pSender || !pSender->GetChannelBinding(abyBinding))
		return false;
	NtlSecureChannel::ProveKey(pAuthKey, abyBinding, false, rClientProof);
	NtlSecureChannel::ProveKey(pAuthKey, abyBinding, true, rServerProof);
	return true;
}

bool CCharWheelSession::RequestSecondary(int nSlot, CHARACTERID secondaryCharId)
{
	if (nSlot < 1 || nSlot > NTL_CHAR_WHEEL_MAX_SECONDARY)
		return false;
	if (m_principalCharId == 0 || secondaryCharId == 0 || secondaryCharId == m_principalCharId)
		return false;
	if (m_bFrozen)
		return false;
	if (m_bDefaultSpawned[nSlot - 1] || m_bDefaultWait[nSlot - 1])
		return false;
	if (CountLobbyChars() < 2)
	{
		sCHAR_WHEEL_SLOT& failSlot = m_aSlot[nSlot - 1];
		FailSlot(failSlot, GAME_CHAR_WHEEL_NO_OTHER_CHAR, L"Esta cuenta no tiene otro personaje para invocar.");
		return false;
	}
	if (!LobbyOwnsChar(secondaryCharId))
	{
		sCHAR_WHEEL_SLOT& failSlot = m_aSlot[nSlot - 1];
		FailSlot(failSlot, GAME_CHAR_WHEEL_CHAR_NOT_OWNED, L"Ese personaje no pertenece a esta cuenta.");
		return false;
	}

	sCHAR_WHEEL_SLOT& slot = m_aSlot[nSlot - 1];
	if (slot.eState != CHAR_WHEEL_SLOT_EMPTY && slot.eState != CHAR_WHEEL_SLOT_FAILED)
		return false;

	for (int i = 0; i < NTL_CHAR_WHEEL_MAX_SECONDARY; ++i)
	{
		if (i != nSlot - 1 && m_aSlot[i].secondaryCharId == secondaryCharId && m_aSlot[i].eState != CHAR_WHEEL_SLOT_EMPTY)
			return false;
	}

	SConnectData* pCon = GetDboGlobal()->GetConnectData();
	if (!pCon || pCon->sGameCon.hSocket == INVALID_HSERVER)
		return false;

	CloseSlot(nSlot);
	slot.secondaryCharId = secondaryCharId;
	slot.eState = CHAR_WHEEL_SLOT_WAIT_TOKEN;
	slot.dwDeadline = GetTickCount() + WHEEL_STEP_TIMEOUT_MS;
	CopyStatus(slot.awchStatus, 128, L"Pidiendo token");
	m_nPendingTokenSlot = nSlot;

	sUG_CHAR_WHEEL_TOKEN_REQ sPacket;
	memset(&sPacket, 0, sizeof(sPacket));
	sPacket.wOpCode = UG_CHAR_WHEEL_TOKEN_REQ;
	sPacket.secondaryCharId = secondaryCharId;
	CNtlNetSender* pGameSender = GetDboGlobal()->GetGamePacketGenerator()->GetNetSender();
	return pGameSender && pGameSender->SendPacket(sizeof(sPacket), &sPacket);
}

void CCharWheelSession::OnPrincipalTokenRes(void* pPacket)
{
	sGU_CHAR_WHEEL_TOKEN_RES* pRes = (sGU_CHAR_WHEEL_TOKEN_RES*)pPacket;
	int nSlot = m_nPendingTokenSlot;
	m_nPendingTokenSlot = -1;
	if (nSlot < 1 || nSlot > NTL_CHAR_WHEEL_MAX_SECONDARY)
		return;

	sCHAR_WHEEL_SLOT& slot = m_aSlot[nSlot - 1];
	slot.wLastResult = pRes->wResultCode;
	if (pRes->wResultCode != AUTH_SUCCESS && pRes->wResultCode != GAME_SUCCESS)
	{
		const WCHAR* pOwn = WheelErrorText(pRes->wResultCode);
		FailSlot(slot, pRes->wResultCode, pOwn ? pOwn : L"Token rechazado");
		return;
	}
	if (CharWheelTokenIsZero(pRes->abyWheelToken) || pRes->secondaryCharId != slot.secondaryCharId)
	{
		FailSlot(slot, GAME_CHAR_WHEEL_TOKEN_INVALID, L"Token invalido");
		return;
	}
	if (pRes->principalCharId != 0)
		m_principalCharId = pRes->principalCharId;

	memcpy(slot.abyToken, pRes->abyWheelToken, NTL_CHAR_WHEEL_TOKEN_SIZE);
	if (!ConnectSlotAuth(slot))
		FailSlot(slot, AUTH_FAIL, L"No conecta Auth");
}

bool CCharWheelSession::ConnectSlotAuth(sCHAR_WHEEL_SLOT& slot)
{
	SConfigData* pCfg = GetDboGlobal()->GetConfigData();
	CNtlClientNet* pNet = GetDboGlobal()->GetNetwork();
	if (!pCfg || !pNet)
		return false;

	if (!slot.pAuthSender) slot.pAuthSender = NTL_NEW CNtlNetSender;
	if (!slot.pCharSender) slot.pCharSender = NTL_NEW CNtlNetSender;
	if (!slot.pGameSender) slot.pGameSender = NTL_NEW CNtlNetSender;

	slot.eState = CHAR_WHEEL_SLOT_AUTH_CONNECT;
	slot.dwDeadline = GetTickCount() + WHEEL_STEP_TIMEOUT_MS;
	CopyStatus(slot.awchStatus, 128, L"Conectando Auth");
	return pNet->Connect((char*)pCfg->strAddr.c_str(), (WORD)pCfg->dwPort, &slot.hAuth, true, NETCLIENT_ENCODE_NONE);
}

bool CCharWheelSession::SendAuthChallenge(sCHAR_WHEEL_SLOT& slot)
{
	SUserData* pUser = GetDboGlobal()->GetUserData();
	if (!pUser || !slot.pAuthSender)
		return false;

	sUA_LOGIN_CHALLENGE_REQ sPacket;
	memset(&sPacket, 0, sizeof(sPacket));
	sPacket.wOpCode = UA_LOGIN_CHALLENGE_REQ;
	memcpy(sPacket.awchUserId, pUser->wchUserID, sizeof(sPacket.awchUserId));
	sPacket.wLVersion = CLIENT_LVER;
	sPacket.wRVersion = CLIENT_RVER;
	slot.eState = CHAR_WHEEL_SLOT_AUTH_CHALLENGE;
	slot.dwDeadline = GetTickCount() + WHEEL_STEP_TIMEOUT_MS;
	CopyStatus(slot.awchStatus, 128, L"Challenge Auth");
	return slot.pAuthSender->SendPacket(sizeof(sPacket), &sPacket);
}

bool CCharWheelSession::SendAuthWheelProof(sCHAR_WHEEL_SLOT& slot, const sAU_LOGIN_CHALLENGE_RES* pChallenge)
{
	char achHash[NTL_MAX_SIZE_USERPW_ENCRYPT + 1];
	memset(achHash, 0, sizeof(achHash));
	if (!HashPassword(achHash, sizeof(achHash)))
		return false;

	sUA_CHAR_WHEEL_LOGIN_PROOF_REQ sPacket;
	memset(&sPacket, 0, sizeof(sPacket));
	sPacket.wOpCode = UA_CHAR_WHEEL_LOGIN_PROOF_REQ;
	memcpy(sPacket.abyMacAddress, m_abyMac, sizeof(sPacket.abyMacAddress));
	sPacket.secondaryCharId = slot.secondaryCharId;
	memcpy(sPacket.abyWheelToken, slot.abyToken, NTL_CHAR_WHEEL_TOKEN_SIZE);

	BYTE abyBinding[NtlSecureChannel::BINDING_SIZE];
	SUserData* pUser = GetDboGlobal()->GetUserData();
	const bool bReady = slot.pAuthSender->GetChannelBinding(abyBinding)
		&& pChallenge->dwIterations >= NtlLoginProof::ITERATIONS
		&& pChallenge->dwIterations <= NtlLoginProof::MAX_ITERATIONS
		&& NtlLoginProof::RandomBytes(sPacket.abyNonce, sizeof(sPacket.abyNonce));
	if (bReady)
	{
		NtlLoginProof::sMESSAGE message = {};
		message.pUserId = pUser->wchUserID;
		message.userIdSize = sizeof(pUser->wchUserID);
		message.pServerNonce = pChallenge->abyNonce;
		message.pClientNonce = sPacket.abyNonce;
		message.pChannel = abyBinding;
		NtlLoginProof::MakeProof(achHash, pChallenge->abySalt, pChallenge->dwIterations, message, sPacket.abyProof, slot.abyExpectedAuthProof);
		slot.bWaitAuthProof = true;
	}
	NtlLoginProof::SecureWipe(achHash, sizeof(achHash));

	slot.eState = CHAR_WHEEL_SLOT_AUTH_LOGIN;
	slot.dwDeadline = GetTickCount() + WHEEL_STEP_TIMEOUT_MS;
	CopyStatus(slot.awchStatus, 128, L"Proof Auth");
	return bReady && slot.pAuthSender->SendPacket(sizeof(sPacket), &sPacket);
}

bool CCharWheelSession::SendAuthDisconnect(sCHAR_WHEEL_SLOT& slot)
{
	SUserData* pUser = GetDboGlobal()->GetUserData();
	sUA_LOGIN_DISCONNECT_REQ sPacket;
	memset(&sPacket, 0, sizeof(sPacket));
	sPacket.wOpCode = UA_LOGIN_DISCONNECT_REQ;
	if (pUser)
		memcpy(sPacket.awchUserId, pUser->wchUserID, sizeof(sPacket.awchUserId));
	sPacket.bIsEnteringCharacterServer = true;
	slot.eState = CHAR_WHEEL_SLOT_AUTH_DISCONNECT;
	slot.dwDeadline = GetTickCount() + WHEEL_STEP_TIMEOUT_MS;
	return slot.pAuthSender && slot.pAuthSender->SendPacket(sizeof(sPacket), &sPacket);
}

bool CCharWheelSession::SendCharWheelLogin(sCHAR_WHEEL_SLOT& slot)
{
	SConnectData* pCon = GetDboGlobal()->GetConnectData();
	sUC_CHAR_WHEEL_LOGIN_REQ sPacket;
	memset(&sPacket, 0, sizeof(sPacket));
	sPacket.wOpCode = UC_CHAR_WHEEL_LOGIN_REQ;
	sPacket.accountId = pCon->uiAccountId;
	sPacket.serverID = m_farmId ? m_farmId : pCon->byLastServerFarmID;
	sPacket.secondaryCharId = slot.secondaryCharId;
	memcpy(sPacket.abyWheelToken, slot.abyToken, NTL_CHAR_WHEEL_TOKEN_SIZE);
	if (!ProveKeyOnSender(slot.pCharSender, slot.abyAuthKey, sPacket.abyAuthProof, slot.abyExpectedCharProof))
		return false;
	slot.bWaitCharProof = true;
	slot.eState = CHAR_WHEEL_SLOT_CHAR_LOGIN;
	slot.dwDeadline = GetTickCount() + WHEEL_STEP_TIMEOUT_MS;
	CopyStatus(slot.awchStatus, 128, L"Login Char");
	return slot.pCharSender->SendPacket(sizeof(sPacket), &sPacket);
}

bool CCharWheelSession::SendCharLoad(sCHAR_WHEEL_SLOT& slot)
{
	SConnectData* pCon = GetDboGlobal()->GetConnectData();
	sUC_CHARACTER_LOAD_REQ sPacket;
	memset(&sPacket, 0, sizeof(sPacket));
	sPacket.wOpCode = UC_CHARACTER_LOAD_REQ;
	sPacket.accountId = pCon->uiAccountId;
	sPacket.serverFarmId = m_farmId ? m_farmId : pCon->byLastServerFarmID;
	slot.eState = CHAR_WHEEL_SLOT_CHAR_LOAD;
	slot.dwDeadline = GetTickCount() + WHEEL_STEP_TIMEOUT_MS;
	CopyStatus(slot.awchStatus, 128, L"Cargando personajes");
	return slot.pCharSender && slot.pCharSender->SendPacket(sizeof(sPacket), &sPacket);
}

bool CCharWheelSession::SendCharWaitCheck(sCHAR_WHEEL_SLOT& slot)
{
	sUC_CONNECT_WAIT_CHECK_REQ sPacket;
	memset(&sPacket, 0, sizeof(sPacket));
	sPacket.wOpCode = UC_CONNECT_WAIT_CHECK_REQ;
	sPacket.serverChannelId = m_byChannel;
	slot.eState = CHAR_WHEEL_SLOT_CHAR_WAIT;
	slot.dwDeadline = GetTickCount() + 60000;
	CopyStatus(slot.awchStatus, 128, L"Espera de canal");
	return slot.pCharSender && slot.pCharSender->SendPacket(sizeof(sPacket), &sPacket);
}

bool CCharWheelSession::SendCharSelect(sCHAR_WHEEL_SLOT& slot)
{
	sUC_CHARACTER_SELECT_REQ sPacket;
	memset(&sPacket, 0, sizeof(sPacket));
	sPacket.wOpCode = UC_CHARACTER_SELECT_REQ;
	sPacket.charId = slot.secondaryCharId;
	sPacket.serverChannelId = m_byChannel;
	slot.eState = CHAR_WHEEL_SLOT_CHAR_SELECT;
	slot.dwDeadline = GetTickCount() + WHEEL_STEP_TIMEOUT_MS;
	CopyStatus(slot.awchStatus, 128, L"Seleccionando");
	return slot.pCharSender && slot.pCharSender->SendPacket(sizeof(sPacket), &sPacket);
}

bool CCharWheelSession::SendGameEnter(sCHAR_WHEEL_SLOT& slot)
{
	SConnectData* pCon = GetDboGlobal()->GetConnectData();
	sUG_CHAR_WHEEL_ENTER_SECONDARY_REQ sPacket;
	memset(&sPacket, 0, sizeof(sPacket));
	sPacket.wOpCode = UG_CHAR_WHEEL_ENTER_SECONDARY_REQ;
	sPacket.accountId = pCon->uiAccountId;
	sPacket.charId = slot.secondaryCharId;
	sPacket.principalCharId = m_principalCharId;
	sPacket.bTutorialMode = false;
	memcpy(sPacket.abyWheelToken, slot.abyToken, NTL_CHAR_WHEEL_TOKEN_SIZE);
	if (!ProveKeyOnSender(slot.pGameSender, slot.abyAuthKey, sPacket.abyAuthProof, slot.abyExpectedGameProof))
		return false;
	slot.bWaitGameProof = true;
	slot.eState = CHAR_WHEEL_SLOT_GAME_ENTER;
	slot.dwDeadline = GetTickCount() + WHEEL_STEP_TIMEOUT_MS;
	CopyStatus(slot.awchStatus, 128, L"Entrando al mundo");
	return slot.pGameSender->SendPacket(sizeof(sPacket), &sPacket);
}

bool CCharWheelSession::SendEnterWorld(sCHAR_WHEEL_SLOT& slot)
{
	sUG_ENTER_WORLD sPacket;
	memset(&sPacket, 0, sizeof(sPacket));
	sPacket.wOpCode = UG_ENTER_WORLD;
	return slot.pGameSender && slot.pGameSender->SendPacket(sizeof(sPacket), &sPacket);
}

bool CCharWheelSession::SendCharReadyToSpawn(sCHAR_WHEEL_SLOT& slot)
{
	sUG_CHAR_READY_TO_SPAWN sPacket;
	memset(&sPacket, 0, sizeof(sPacket));
	sPacket.wOpCode = UG_CHAR_READY_TO_SPAWN;
	return slot.pGameSender && slot.pGameSender->SendPacket(sizeof(sPacket), &sPacket);
}

bool CCharWheelSession::SendCharTeleportReq(sCHAR_WHEEL_SLOT& slot)
{
	sUG_CHAR_TELEPORT_REQ sPacket;
	memset(&sPacket, 0, sizeof(sPacket));
	sPacket.wOpCode = UG_CHAR_TELEPORT_REQ;
	return slot.pGameSender && slot.pGameSender->SendPacket(sizeof(sPacket), &sPacket);
}

bool CCharWheelSession::SendSecondaryClientInfo(sCHAR_WHEEL_SLOT& slot)
{
	sUG_CLIENT_INFO_NFY sPacket;
	memset(&sPacket, 0, sizeof(sPacket));
	sPacket.wOpCode = UG_CLIENT_INFO_NFY;
	sPacket.fAppTime = CNtlTimer::GetAppTime();
	sPacket.bSpeedHack = false;
	sPacket.dwCameraMoveCount = 0;
	return slot.pGameSender && slot.pGameSender->SendPacket(sizeof(sPacket), &sPacket);
}

void CCharWheelSession::TickSecondaryClientInfo(sCHAR_WHEEL_SLOT& slot, DWORD dwNow)
{
	if (slot.eState != CHAR_WHEEL_SLOT_IN_WORLD && slot.eState != CHAR_WHEEL_SLOT_FROZEN)
		return;
	if (slot.dwLastClientInfoTick != 0 && dwNow - slot.dwLastClientInfoTick < WHEEL_CLIENT_INFO_PERIOD_MS)
		return;
	if (SendSecondaryClientInfo(slot))
		slot.dwLastClientInfoTick = dwNow;
}

bool CCharWheelSession::OnNetworkEvent(HSERVER hServer, int nEvent)
{
	int nKind = -1;
	sCHAR_WHEEL_SLOT* pSlot = SlotBySocket(hServer, &nKind);
	if (!pSlot)
		return false;

	CNtlClientNet* pNet = GetDboGlobal()->GetNetwork();
	if (nEvent == NETCLIENT_EVENT_CONNECTED)
	{
		if (nKind == 0)
		{
			pSlot->pAuthSender->SetData(hServer, pNet);
			SendAuthChallenge(*pSlot);
		}
		else if (nKind == 1)
		{
			pSlot->pCharSender->SetData(hServer, pNet);
			SendCharWheelLogin(*pSlot);
		}
		else if (nKind == 2)
		{
			pSlot->pGameSender->SetData(hServer, pNet);
			SendGameEnter(*pSlot);
		}
	}
	else if (nEvent == NETCLIENT_EVENT_CONNECT_FAIL || nEvent == NETCLIENT_EVENT_DISCONNECTED)
	{
		const bool bCharLeftBehind = (nKind == 1) &&
			(pSlot->eState == CHAR_WHEEL_SLOT_WAIT_AVATAR || pSlot->eState == CHAR_WHEEL_SLOT_ENTERING_WORLD ||
			 pSlot->eState == CHAR_WHEEL_SLOT_IN_WORLD || pSlot->eState == CHAR_WHEEL_SLOT_FROZEN);
		if (bCharLeftBehind)
		{
			// El socket de Char de una secundaria que ya paso al Game se cierra a proposito
			// (salida del Char o cierre de sesion). No es un fallo de la ranura.
		}
		else if (pSlot->eState == CHAR_WHEEL_SLOT_IN_WORLD || pSlot->eState == CHAR_WHEEL_SLOT_FROZEN)
		{
			if (nKind == 2 && m_bFrozen)
				return true;
			FailSlot(*pSlot, 0, L"Socket secundario cerrado");
		}
		else if (pSlot->eState != CHAR_WHEEL_SLOT_EMPTY && pSlot->eState != CHAR_WHEEL_SLOT_FAILED)
		{
			if (!(nKind == 0 && pSlot->eState == CHAR_WHEEL_SLOT_AUTH_DISCONNECT))
				FailSlot(*pSlot, 0, L"Fallo de conexion");
		}
		if (nKind == 0) pSlot->hAuth = INVALID_HSERVER;
		if (nKind == 1) pSlot->hChar = INVALID_HSERVER;
		if (nKind == 2) pSlot->hGame = INVALID_HSERVER;
	}
	return true;
}

bool CCharWheelSession::HandleRecv(HSERVER hServer, void* pData)
{
	int nKind = -1;
	sCHAR_WHEEL_SLOT* pSlot = SlotBySocket(hServer, &nKind);
	if (!pSlot)
		return false;

	const WORD wOpCode = static_cast<const sNTLPACKETHEADER*>(pData)->wOpCode;

	if (nKind == 0)
	{
		if (wOpCode == AU_LOGIN_CHALLENGE_RES)
		{
			if (!SendAuthWheelProof(*pSlot, (sAU_LOGIN_CHALLENGE_RES*)pData))
				FailSlot(*pSlot, AUTH_FAIL, L"No envia proof");
			return true;
		}
		if (wOpCode == AU_LOGIN_RES)
		{
			sAU_LOGIN_RES* pRes = (sAU_LOGIN_RES*)pData;
			pSlot->wLastResult = pRes->wResultCode;
			if (pRes->wResultCode != AUTH_SUCCESS)
			{
				const WCHAR* pOwn = WheelErrorText(pRes->wResultCode);
				FailSlot(*pSlot, pRes->wResultCode, pOwn ? pOwn : L"Auth secundaria fallo");
				return true;
			}
			if (!pSlot->bWaitAuthProof || !NtlLoginProof::SameBytes(pSlot->abyExpectedAuthProof, pRes->abyServerProof, sizeof(pRes->abyServerProof)))
			{
				FailSlot(*pSlot, AUTH_FAIL, L"Proof Auth invalido");
				return true;
			}
			pSlot->bWaitAuthProof = false;
			memcpy(pSlot->abyAuthKey, pRes->abyAuthKey, NTL_MAX_SIZE_AUTH_KEY);
			if (pRes->byServerInfoCount > 0)
				RememberCharServer(pRes->aServerInfo[0].szCharacterServerIP, pRes->aServerInfo[0].wCharacterServerPortForClient, pRes->lastServerFarmId);
			GetDboGlobal()->GetNetwork()->SetServerProved(hServer);
			SendAuthDisconnect(*pSlot);
			return true;
		}
		if (wOpCode == AU_LOGIN_DISCONNECT_RES)
		{
			CNtlClientNet* pNet = GetDboGlobal()->GetNetwork();
			if (pSlot->hAuth != INVALID_HSERVER)
			{
				pNet->Disconnect(pSlot->hAuth);
				pSlot->hAuth = INVALID_HSERVER;
			}
			pSlot->eState = CHAR_WHEEL_SLOT_CHAR_CONNECT;
			pSlot->dwDeadline = GetTickCount() + WHEEL_STEP_TIMEOUT_MS;
			CopyStatus(pSlot->awchStatus, 128, L"Conectando Char");
			if (m_chCharIP[0] == 0 || !pNet->Connect(m_chCharIP, m_wCharPort, &pSlot->hChar, true, NETCLIENT_ENCODE_NONE))
				FailSlot(*pSlot, CHARACTER_FAIL, L"No conecta Char");
			return true;
		}
		return true;
	}

	if (nKind == 1)
	{
		if (wOpCode == CU_LOGIN_RES)
		{
			sCU_LOGIN_RES* pRes = (sCU_LOGIN_RES*)pData;
			pSlot->wLastResult = pRes->wResultCode;
			if (pRes->wResultCode != CHARACTER_SUCCESS)
			{
				const WCHAR* pOwn = WheelErrorText(pRes->wResultCode);
				FailSlot(*pSlot, pRes->wResultCode, pOwn ? pOwn : L"Char secundaria fallo");
				return true;
			}
			const bool bProof = pSlot->bWaitCharProof && NtlLoginProof::SameBytes(pSlot->abyExpectedCharProof, pRes->abyServerProof, sizeof(pRes->abyServerProof));
			const bool bRawKey = pSlot->bWaitCharProof && NtlLoginProof::SameBytes(pSlot->abyAuthKey, pRes->abyServerProof, sizeof(pRes->abyServerProof));
			pSlot->bWaitCharProof = false;
			if (!bProof && !bRawKey)
			{
				FailSlot(*pSlot, CHARACTER_AUTHKEY_FAIL, L"Proof Char invalido");
				return true;
			}
			GetDboGlobal()->GetNetwork()->SetServerProved(hServer);
			SendCharLoad(*pSlot);
			return true;
		}
		if (wOpCode == CU_CHARACTER_LOAD_RES)
		{
			sCU_CHARACTER_LOAD_RES* pRes = (sCU_CHARACTER_LOAD_RES*)pData;
			if (pRes->wResultCode != CHARACTER_SUCCESS)
			{
				const WCHAR* pOwn = WheelErrorText(pRes->wResultCode);
				FailSlot(*pSlot, pRes->wResultCode, pOwn ? pOwn : L"Carga de lista fallo");
				return true;
			}
			SendCharWaitCheck(*pSlot);
			return true;
		}
		if (wOpCode == CU_CONNECT_WAIT_CHECK_RES)
		{
			sCU_CONNECT_WAIT_CHECK_RES* pRes = (sCU_CONNECT_WAIT_CHECK_RES*)pData;
			if (pRes->wResultCode == CHARACTER_USER_SHOULD_WAIT_FOR_CONNECT)
			{
				CopyStatus(pSlot->awchStatus, 128, L"En cola del canal");
				return true;
			}
			if (pRes->wResultCode != CHARACTER_SUCCESS)
			{
				FailSlot(*pSlot, pRes->wResultCode, L"Canal rechazado");
				return true;
			}
			SendCharSelect(*pSlot);
			return true;
		}
		if (wOpCode == CU_CONNECT_WAIT_COUNT_NFY)
		{
			sCU_CONNECT_WAIT_COUNT_NFY* pRes = (sCU_CONNECT_WAIT_COUNT_NFY*)pData;
			if (pRes->dwCountWaiting == 0)
				SendCharSelect(*pSlot);
			else
				CopyStatus(pSlot->awchStatus, 128, L"En cola del canal");
			return true;
		}
		if (wOpCode == CU_CHARACTER_EXIT_RES)
		{
			// Igual que el cliente normal (PacketHandler_CSCharExitRes): cerrar el socket de Char.
			DisconnectSlotChar(*pSlot);
			return true;
		}
		if (wOpCode == CU_CHARACTER_SELECT_RES)
		{
			sCU_CHARACTER_SELECT_RES* pRes = (sCU_CHARACTER_SELECT_RES*)pData;
			if (pRes->wResultCode != CHARACTER_SUCCESS)
			{
				const WCHAR* pOwn = WheelErrorText(pRes->wResultCode);
				FailSlot(*pSlot, pRes->wResultCode, pOwn ? pOwn : L"Seleccion rechazada");
				return true;
			}
			memcpy(pSlot->abyAuthKey, pRes->abyAuthKey, NTL_MAX_SIZE_AUTH_KEY);
			strncpy_s(pSlot->chGameIP, pRes->szGameServerIP, _TRUNCATE);
			pSlot->wGamePort = pRes->wGameServerPortForClient;
			pSlot->eState = CHAR_WHEEL_SLOT_GAME_CONNECT;
			pSlot->dwDeadline = GetTickCount() + WHEEL_STEP_TIMEOUT_MS;
			CopyStatus(pSlot->awchStatus, 128, L"Conectando Game");
			CNtlClientNet* pNet = GetDboGlobal()->GetNetwork();
			if (!pNet->Connect(pSlot->chGameIP, pSlot->wGamePort, &pSlot->hGame, false, NETCLIENT_ENCODE_NONE))
			{
				if (!pNet->Connect((char*)"127.0.0.1", pSlot->wGamePort, &pSlot->hGame, false, NETCLIENT_ENCODE_NONE))
					FailSlot(*pSlot, GAME_FAIL, L"No conecta Game");
			}
			return true;
		}
		return true;
	}

	if (nKind == 2)
	{
		if (wOpCode == GU_CHAR_WHEEL_ENTER_SECONDARY_RES)
		{
			sGU_CHAR_WHEEL_ENTER_SECONDARY_RES* pRes = (sGU_CHAR_WHEEL_ENTER_SECONDARY_RES*)pData;
			pSlot->wLastResult = pRes->wResultCode;
			if (pRes->wResultCode != GAME_SUCCESS)
			{
				const WCHAR* pOwn = WheelErrorText(pRes->wResultCode);
				FailSlot(*pSlot, pRes->wResultCode, pOwn ? pOwn : L"Enter Game fallo");
				return true;
			}
			const bool bProof = pSlot->bWaitGameProof && NtlLoginProof::SameBytes(pSlot->abyExpectedGameProof, pRes->abyServerProof, sizeof(pRes->abyServerProof));
			pSlot->bWaitGameProof = false;
			if (!bProof)
			{
				// Game copies Auth's stored proof (first 16 B of the login server proof).
				if (!NtlLoginProof::SameBytes(pSlot->abyExpectedAuthProof, pRes->abyServerProof, sizeof(pRes->abyServerProof)))
				{
					FailSlot(*pSlot, GAME_INVALID_AUTH_KEY, L"Proof Game invalido");
					return true;
				}
			}
			GetDboGlobal()->GetNetwork()->SetServerProved(hServer);
			if (pSlot->hChar != INVALID_HSERVER)
			{
				sUC_CHARACTER_EXIT_REQ sExit;
				memset(&sExit, 0, sizeof(sExit));
				sExit.wOpCode = UC_CHARACTER_EXIT_REQ;
				sExit.byMoveType = 2;
				if (pSlot->pCharSender)
					pSlot->pCharSender->SendPacket(sizeof(sExit), &sExit);
				// No dejar la sesion secundaria registrada en el CharServer.
				DisconnectSlotChar(*pSlot);
			}
			pSlot->eState = CHAR_WHEEL_SLOT_WAIT_AVATAR;
			pSlot->dwDeadline = GetTickCount() + WHEEL_WORLD_TIMEOUT_MS;
			CopyStatus(pSlot->awchStatus, 128, L"Cargando personaje...");
			NtlLoginProof::SecureWipe(pSlot->abyToken, sizeof(pSlot->abyToken));
			return true;
		}
		if (wOpCode == GU_AVATAR_INFO_END)
		{
			if (pSlot->eState != CHAR_WHEEL_SLOT_WAIT_AVATAR)
			{
				FailSlot(*pSlot, GAME_FAIL, L"GU_AVATAR_INFO_END fuera de secuencia");
				return true;
			}
			if (!SendEnterWorld(*pSlot))
			{
				FailSlot(*pSlot, GAME_FAIL, L"No envia UG_ENTER_WORLD");
				return true;
			}
			pSlot->eState = CHAR_WHEEL_SLOT_ENTERING_WORLD;
			pSlot->dwDeadline = GetTickCount() + WHEEL_WORLD_TIMEOUT_MS;
			CopyStatus(pSlot->awchStatus, 128, L"Entrando al mundo...");
			return true;
		}
		if (wOpCode == GU_ENTER_WORLD_RES)
		{
			sGU_ENTER_WORLD_RES* pRes = (sGU_ENTER_WORLD_RES*)pData;
			pSlot->wLastResult = pRes->wResultCode;
			if (pRes->wResultCode != GAME_SUCCESS)
			{
				WCHAR awchErr[128];
				swprintf_s(awchErr, L"GU_ENTER_WORLD_RES fallo codigo %u", (unsigned)pRes->wResultCode);
				FailSlot(*pSlot, pRes->wResultCode, awchErr);
				return true;
			}
			return true;
		}
		if (wOpCode == GU_ENTER_WORLD_COMPLETE)
		{
			if (pSlot->eState != CHAR_WHEEL_SLOT_ENTERING_WORLD)
			{
				FailSlot(*pSlot, GAME_FAIL, L"GU_ENTER_WORLD_COMPLETE fuera de secuencia");
				return true;
			}
			pSlot->eState = CHAR_WHEEL_SLOT_IN_WORLD;
			pSlot->dwDeadline = 0;
			CopyStatus(pSlot->awchStatus, 128, L"En el mundo");
			// El login normal manda UG_CHAR_READY_TO_SPAWN al terminar de cargar.
			// Sin ese paquete la sesion se queda en ENTERING_GAME y el tick no actualiza la celda.
			SendCharReadyToSpawn(*pSlot);
			if (SendSecondaryClientInfo(*pSlot))
				pSlot->dwLastClientInfoTick = GetTickCount();
			return true;
		}
		if (wOpCode == GU_CHAR_TELEPORT_RES)
		{
			sGU_CHAR_TELEPORT_RES* pTp = (sGU_CHAR_TELEPORT_RES*)pData;
			RuedaTrace::Log("sec_recv slot=%d GU_CHAR_TELEPORT_RES result=%u loc=(%.2f,%.2f,%.2f) otherServer=%d",
				(int)(pSlot - &m_aSlot[0]), (unsigned)pTp->wResultCode, pTp->vNewLoc.x, pTp->vNewLoc.y, pTp->vNewLoc.z, pTp->bIsToMoveAnotherServer ? 1 : 0);
			if (pTp->wResultCode != GAME_SUCCESS)
			{
				FailSlot(*pSlot, pTp->wResultCode, L"GU_CHAR_TELEPORT_RES fallo");
				return true;
			}
			if (pTp->bIsToMoveAnotherServer)
			{
				FailSlot(*pSlot, GAME_FAIL, L"Teletransporte a otro servidor no soportado en secundaria");
				return true;
			}
			if (!SendEnterWorld(*pSlot))
			{
				FailSlot(*pSlot, GAME_FAIL, L"No envia UG_ENTER_WORLD tras teletransporte");
				return true;
			}
			pSlot->eState = CHAR_WHEEL_SLOT_ENTERING_WORLD;
			pSlot->dwDeadline = GetTickCount() + WHEEL_WORLD_TIMEOUT_MS;
			CopyStatus(pSlot->awchStatus, 128, L"Teletransporte");
			return true;
		}
		if (wOpCode == GU_UPDATE_CHAR_STATE &&
			(pSlot->eState == CHAR_WHEEL_SLOT_IN_WORLD || pSlot->eState == CHAR_WHEEL_SLOT_FROZEN))
		{
			sGU_UPDATE_CHAR_STATE* pUpd = (sGU_UPDATE_CHAR_STATE*)pData;
			if (pSlot->hObject != INVALID_HOBJECT && pUpd->handle == pSlot->hObject &&
				pUpd->sCharState.sCharStateBase.byStateID == CHARSTATE_DESPAWNING)
			{
				if (!SendCharTeleportReq(*pSlot))
				{
					FailSlot(*pSlot, GAME_FAIL, L"No envia UG_CHAR_TELEPORT_REQ");
					return true;
				}
				CopyStatus(pSlot->awchStatus, 128, L"Teletransporte");
				RuedaTrace::Log("sec_teleport slot=%d charId=%u handle=%u UG_CHAR_TELEPORT_REQ",
					(int)(pSlot - &m_aSlot[0]), (unsigned)pSlot->secondaryCharId, (unsigned)pSlot->hObject);
				return true;
			}
		}
		if (wOpCode == GU_AVATAR_CHAR_INFO)
		{
			sGU_AVATAR_CHAR_INFO* pInfo = (sGU_AVATAR_CHAR_INFO*)pData;
			pSlot->hObject = pInfo->handle;
		}
		if (wOpCode == GU_AVATAR_WORLD_INFO)
		{
			sGU_AVATAR_WORLD_INFO* pWorld = (sGU_AVATAR_WORLD_INFO*)pData;
			pSlot->worldId = pWorld->worldInfo.worldID;
		}
		// Traza: paquetes que recibe la sesion secundaria y que no se procesan como los del principal.
		if (RuedaTrace::Active())
		{
			const int nTraceSlot = (int)(pSlot - &m_aSlot[0]);
			if (wOpCode == GU_AVATAR_CHAR_INFO)
			{
				sGU_AVATAR_CHAR_INFO* pInfo = (sGU_AVATAR_CHAR_INFO*)pData;
				RuedaTrace::SetWatch(nTraceSlot, pSlot->secondaryCharId, (unsigned int)pInfo->handle, 1, true);
				RuedaTrace::Log("sec_recv slot=%d charId=%u GU_AVATAR_CHAR_INFO handle=%u loc=(%.2f,%.2f,%.2f) state=%u",
					nTraceSlot, (unsigned)pSlot->secondaryCharId, (unsigned)pInfo->handle,
					pInfo->sCharState.sCharStateBase.vCurLoc.x, pInfo->sCharState.sCharStateBase.vCurLoc.y, pInfo->sCharState.sCharStateBase.vCurLoc.z,
					(unsigned)pInfo->sCharState.sCharStateBase.byStateID);
			}
			else if (wOpCode == GU_AVATAR_WORLD_INFO)
			{
				sGU_AVATAR_WORLD_INFO* pWorld = (sGU_AVATAR_WORLD_INFO*)pData;
				RuedaTrace::Log("sec_recv slot=%d charId=%u GU_AVATAR_WORLD_INFO loc=(%.2f,%.2f,%.2f) world=%u tblidx=%u",
					nTraceSlot, (unsigned)pSlot->secondaryCharId, pWorld->vCurLoc.x, pWorld->vCurLoc.y, pWorld->vCurLoc.z,
					(unsigned)pWorld->worldInfo.worldID, (unsigned)pWorld->worldInfo.tblidx);
			}
			else if (wOpCode == GU_UPDATE_CHAR_STATE)
			{
				sGU_UPDATE_CHAR_STATE* pUpd = (sGU_UPDATE_CHAR_STATE*)pData;
				RuedaTrace::LogRate(0x1000u + (unsigned)pUpd->handle, "sec_recv slot=%d GU_UPDATE_CHAR_STATE handle=%u state=%u loc=(%.2f,%.2f,%.2f)",
					nTraceSlot, (unsigned)pUpd->handle, (unsigned)pUpd->sCharState.sCharStateBase.byStateID,
					pUpd->sCharState.sCharStateBase.vCurLoc.x, pUpd->sCharState.sCharStateBase.vCurLoc.y, pUpd->sCharState.sCharStateBase.vCurLoc.z);
			}
			else if (wOpCode == GU_CHAR_DEST_MOVE)
			{
				sGU_CHAR_DEST_MOVE* pDest = (sGU_CHAR_DEST_MOVE*)pData;
				float cx, cy, cz, dx, dy, dz;
				NtlLocationDecompress(&pDest->vCurLoc, &cx, &cy, &cz);
				if (pDest->byDestLocCount > 0)
					NtlLocationDecompress(&pDest->avDestLoc[0], &dx, &dy, &dz);
				else { dx = dy = dz = 0.0f; }
				RuedaTrace::LogRate(0x2000u + (unsigned)pDest->handle, "sec_recv slot=%d GU_CHAR_DEST_MOVE handle=%u cur=(%.2f,%.2f,%.2f) dest=(%.2f,%.2f,%.2f)",
					nTraceSlot, (unsigned)pDest->handle, cx, cy, cz, dx, dy, dz);
			}
			else if (wOpCode == GU_OBJECT_CREATE)
			{
				sGU_OBJECT_CREATE* pCreate = (sGU_OBJECT_CREATE*)pData;
				RuedaTrace::LogRate(0x3000u + (unsigned)pCreate->handle, "sec_recv slot=%d GU_OBJECT_CREATE handle=%u objType=%u",
					nTraceSlot, (unsigned)pCreate->handle, (unsigned)pCreate->sObjectInfo.objType);
			}
			else if (wOpCode == GU_OBJECT_DESTROY)
			{
				sGU_OBJECT_DESTROY* pDestroy = (sGU_OBJECT_DESTROY*)pData;
				RuedaTrace::Log("sec_recv slot=%d GU_OBJECT_DESTROY handle=%u", nTraceSlot, (unsigned)pDestroy->handle);
			}
			else if (wOpCode == GU_CHAR_TELEPORT_RES)
			{
				sGU_CHAR_TELEPORT_RES* pTp = (sGU_CHAR_TELEPORT_RES*)pData;
				RuedaTrace::Log("sec_recv slot=%d GU_CHAR_TELEPORT_RES result=%u loc=(%.2f,%.2f,%.2f) otherServer=%d",
					nTraceSlot, (unsigned)pTp->wResultCode, pTp->vNewLoc.x, pTp->vNewLoc.y, pTp->vNewLoc.z, pTp->bIsToMoveAnotherServer ? 1 : 0);
			}
		}
		return true;
	}

	return true;
}

void CCharWheelSession::TickSlot(sCHAR_WHEEL_SLOT& slot, DWORD dwNow)
{
	if (slot.eState == CHAR_WHEEL_SLOT_EMPTY || slot.eState == CHAR_WHEEL_SLOT_IN_WORLD
		|| slot.eState == CHAR_WHEEL_SLOT_FAILED || slot.eState == CHAR_WHEEL_SLOT_FROZEN)
		return;
	if (slot.dwDeadline != 0 && dwNow > slot.dwDeadline)
	{
		if (slot.eState == CHAR_WHEEL_SLOT_WAIT_AVATAR)
			FailSlot(slot, 0, L"Tiempo agotado: no llego GU_AVATAR_INFO_END");
		else if (slot.eState == CHAR_WHEEL_SLOT_ENTERING_WORLD)
			FailSlot(slot, 0, L"Tiempo agotado: no llego GU_ENTER_WORLD_COMPLETE");
		else
			FailSlot(slot, 0, L"Tiempo agotado");
	}
}

CNtlSob* CCharWheelSession::FindPlayerByCharId(CHARACTERID charId)
{
	CNtlSobGroup* pGroup = GetNtlSobManager()->GetSobGroup(SLCLASS_PLAYER);
	if (!pGroup)
		return NULL;
	for (CNtlSobGroup::MapObject_Iter it = pGroup->Begin(); it != pGroup->End(); ++it)
	{
		CNtlSobPlayer* pPlayer = dynamic_cast<CNtlSobPlayer*>(it->second);
		if (pPlayer && pPlayer->GetCharID() == charId)
			return pPlayer;
	}
	return NULL;
}

bool CCharWheelSession::SendSecondaryDestMove(sCHAR_WHEEL_SLOT& slot, const RwV3d& vCur, const RwV3d& vDest)
{
	if (!slot.pGameSender)
		return false;
	sUG_CHAR_DEST_MOVE sPacket;
	memset(&sPacket, 0, sizeof(sPacket));
	sPacket.wOpCode = UG_CHAR_DEST_MOVE;
	sPacket.byAvatarType = 0;
	NtlLocationCompress(&sPacket.vCurLoc, vCur.x, vCur.y, vCur.z);
	NtlLocationCompress(&sPacket.vDestLoc, vDest.x, vDest.y, vDest.z);
	return slot.pGameSender->SendPacket(sizeof(sPacket), &sPacket);
}

void CCharWheelSession::TickFollow(sCHAR_WHEEL_SLOT& slot, DWORD dwNow)
{
	const int nTraceSlot = (int)(&slot - &m_aSlot[0]);
	if (slot.eState != CHAR_WHEEL_SLOT_IN_WORLD || m_bFrozen)
	{
		if (slot.eState != CHAR_WHEEL_SLOT_EMPTY)
			RuedaTrace::LogRate(0x4000u + (unsigned)nTraceSlot, "follow slot=%d charId=%u descartado estado=%d frozen=%d",
				nTraceSlot, (unsigned)slot.secondaryCharId, (int)slot.eState, m_bFrozen ? 1 : 0);
		return;
	}
	if (dwNow - slot.dwLastFollowTick < WHEEL_FOLLOW_PERIOD_MS)
		return;
	slot.dwLastFollowTick = dwNow;

	CNtlSobActor* pAvatar = Logic_GetAvatarActor();
	if (!pAvatar)
	{
		RuedaTrace::Log("follow slot=%d charId=%u descartado sin_avatar_principal", nTraceSlot, (unsigned)slot.secondaryCharId);
		return;
	}

	CNtlSob* pSecondary = FindPlayerByCharId(slot.secondaryCharId);
	if (!pSecondary)
	{
		const RwV3d vLeaderMissing = pAvatar->GetPosition();
		RuedaTrace::Log("follow slot=%d charId=%u encontrada=0 principal=(%.2f,%.2f,%.2f) descartado objeto_ausente no_se_envia_nada",
			nTraceSlot, (unsigned)slot.secondaryCharId, vLeaderMissing.x, vLeaderMissing.y, vLeaderMissing.z);
		return;
	}

	const RwV3d vLeader = pAvatar->GetPosition();
	const RwV3d vCur = pSecondary->GetPosition();
	const float fDist = Dist2D(vLeader, vCur);

	WORLDID principalWorld = INVALID_WORLDID;
	if (GetNtlSLGlobal() && GetNtlSLGlobal()->GetAvatarInfo())
		principalWorld = GetNtlSLGlobal()->GetAvatarInfo()->sWorldInfo.worldID;
	if (slot.worldId != INVALID_WORLDID && principalWorld != INVALID_WORLDID && slot.worldId != principalWorld)
	{
		RuedaTrace::Log("follow slot=%d charId=%u handle=%u encontrada=1 dist=%.2f principalWorld=%u secundariaWorld=%u accion=mundos_distintos no_se_envia_nada",
			nTraceSlot, (unsigned)slot.secondaryCharId, (unsigned)pSecondary->GetSerialID(), fDist,
			(unsigned)principalWorld, (unsigned)slot.worldId);
		return;
	}

	if (fDist <= FOLLOW_METERS)
	{
		RuedaTrace::Log("follow slot=%d charId=%u handle=%u encontrada=1 dist=%.2f visible=%d principal=(%.2f,%.2f,%.2f) secundaria_vista=(%.2f,%.2f,%.2f) accion=quieta_dentro_de_4m",
			nTraceSlot, (unsigned)slot.secondaryCharId, (unsigned)pSecondary->GetSerialID(), fDist, pSecondary->IsVisible() ? 1 : 0,
			vLeader.x, vLeader.y, vLeader.z, vCur.x, vCur.y, vCur.z);
		return;
	}

	// D59 (Manuel 2026-12-30 21:10): el punto de llegada es el hueco lateral de su casilla,
	// 2 m a la izquierda (casilla 1) o a la derecha (casilla 2) de la orientacion actual del principal.
	// Mismo convenio de lado que CCharWheelGame::PlaceSecondaryBesideOwner: izquierda = -(-dz, dx).
	const int nSlotIndex = (int)(&slot - &m_aSlot[0]);
	const float fSideSign = (nSlotIndex == 1) ? 1.0f : -1.0f;
	RwV3d vDir = pAvatar->GetDirection();
	float fLen = sqrtf(vDir.x * vDir.x + vDir.z * vDir.z);
	if (fLen < 0.001f)
	{
		vDir.x = 0.0f;
		vDir.z = 1.0f;
		fLen = 1.0f;
	}
	vDir.x /= fLen;
	vDir.z /= fLen;

	RwV3d vDest = vLeader;
	vDest.x = vLeader.x + (-vDir.z) * (FOLLOW_SIDE_METERS * fSideSign);
	vDest.z = vLeader.z + (vDir.x) * (FOLLOW_SIDE_METERS * fSideSign);

	if (fDist >= TELEPORT_METERS)
	{
		// No mandar UG_CHAR_DEST_MOVE: si el principal cambio de mapa, ese destino
		// pertenece a otro mundo. El teletransporte real lo inicia el servidor.
		RuedaTrace::Log("follow slot=%d charId=%u handle=%u encontrada=1 dist=%.2f visible=%d principal=(%.2f,%.2f,%.2f) secundaria_vista=(%.2f,%.2f,%.2f) rama=35m accion=esperar_teletransporte no_se_envia_nada",
			nTraceSlot, (unsigned)slot.secondaryCharId, (unsigned)pSecondary->GetSerialID(), fDist, pSecondary->IsVisible() ? 1 : 0,
			vLeader.x, vLeader.y, vLeader.z, vCur.x, vCur.y, vCur.z);
		CopyStatus(slot.awchStatus, 128, L"Teletransporte 35 m");
		return;
	}

	const bool bSentFollow = SendSecondaryDestMove(slot, vCur, vDest);
	RuedaTrace::Log("follow slot=%d charId=%u handle=%u encontrada=1 dist=%.2f visible=%d principal=(%.2f,%.2f,%.2f) secundaria_vista=(%.2f,%.2f,%.2f) rama=seguir accion=UG_CHAR_DEST_MOVE enviado=%d destino=(%.2f,%.2f,%.2f) sender=%d",
		nTraceSlot, (unsigned)slot.secondaryCharId, (unsigned)pSecondary->GetSerialID(), fDist, pSecondary->IsVisible() ? 1 : 0,
		vLeader.x, vLeader.y, vLeader.z, vCur.x, vCur.y, vCur.z, bSentFollow ? 1 : 0, vDest.x, vDest.y, vDest.z, slot.pGameSender ? 1 : 0);
}

void CCharWheelSession::Update(RwReal fElapsed)
{
	UNREFERENCED_PARAMETER(fElapsed);
	const DWORD dwNow = GetTickCount();

	if (m_bFrozen && (dwNow - m_dwFreezeStart) >= NTL_CHAR_WHEEL_FREEZE_MS)
		CloseAllSecondaries();

	{
		static int s_prevState[NTL_CHAR_WHEEL_MAX_SECONDARY] = { -1, -1 };
		static bool s_prevDefault[NTL_CHAR_WHEEL_MAX_SECONDARY] = { false, false };
		static bool s_prevFrozen = false;
		for (int w = 0; w < NTL_CHAR_WHEEL_MAX_SECONDARY; ++w)
		{
			const bool bReal = m_aSlot[w].eState != CHAR_WHEEL_SLOT_EMPTY && m_aSlot[w].eState != CHAR_WHEEL_SLOT_FAILED && m_aSlot[w].secondaryCharId != 0;
			RuedaTrace::SetWatch(w, (unsigned int)m_aSlot[w].secondaryCharId, 0, 1, bReal);
			RuedaTrace::SetWatch(w, 0, (unsigned int)m_hDefaultAlly[w], 2, m_bDefaultSpawned[w] && m_hDefaultAlly[w] != INVALID_HOBJECT);
			if (s_prevState[w] != (int)m_aSlot[w].eState)
			{
				if (RuedaTrace::Active() || s_prevState[w] > 0)
					RuedaTrace::Log("slot_state slot=%d charId=%u %d -> %d", w, (unsigned)m_aSlot[w].secondaryCharId, s_prevState[w], (int)m_aSlot[w].eState);
				s_prevState[w] = (int)m_aSlot[w].eState;
			}
			if (s_prevDefault[w] != m_bDefaultSpawned[w])
			{
				RuedaTrace::Log("default_ally slot=%d spawned=%d handle=%u", w, m_bDefaultSpawned[w] ? 1 : 0, (unsigned)m_hDefaultAlly[w]);
				s_prevDefault[w] = m_bDefaultSpawned[w];
			}
		}
		if (s_prevFrozen != m_bFrozen)
		{
			RuedaTrace::Log("principal frozen=%d", m_bFrozen ? 1 : 0);
			s_prevFrozen = m_bFrozen;
		}
	}

	for (int i = 0; i < NTL_CHAR_WHEEL_MAX_SECONDARY; ++i)
	{
		TickSlot(m_aSlot[i], dwNow);
		TickFollow(m_aSlot[i], dwNow);
		TickSecondaryClientInfo(m_aSlot[i], dwNow);
		if (m_bDefaultWait[i] && m_dwDefaultDeadline[i] != 0 && dwNow > m_dwDefaultDeadline[i])
		{
			m_bDefaultWait[i] = false;
			m_dwDefaultDeadline[i] = 0;
			wcscpy_s(m_awchDefaultStatus[i], L"Tiempo agotado");
		}
	}
}

namespace
{
	const WCHAR* DefaultAllyErrorText(WORD wCode)
	{
		switch (wCode)
		{
		case GAME_CHAR_WHEEL_DEFAULT_NOT_NEEDED: return L"No hace falta aliado por defecto";
		case GAME_CHAR_WHEEL_DEFAULT_BAD_TEMPLATE: return L"Plantilla de aliado invalida";
		case GAME_CHAR_WHEEL_DEFAULT_BAD_SLOT: return L"Hueco invalido";
		case GAME_CHAR_WHEEL_DEFAULT_SLOT_BUSY: return L"Hueco ocupado";
		case GAME_CHAR_WHEEL_DEFAULT_LIMIT: return L"Ya hay dos aliados por defecto";
		case GAME_CHAR_WHEEL_DEFAULT_SPAWN_FAIL: return L"No se pudo crear el aliado";
		case GAME_CHAR_WHEEL_DEFAULT_NOT_SPAWNED: return L"Ese hueco no tiene aliado";
		case GAME_CHAR_WHEEL_DEFAULT_PRINCIPAL_DEAD: return L"El principal esta muerto";
		case GAME_CHAR_WHEEL_DEFAULT_WRONG_WORLD: return L"Mundo no valido";
		case GAME_CHAR_WHEEL_DEFAULT_PARTY_FULL: return L"Grupo lleno";
		case GAME_CHAR_WHEEL_PRINCIPAL_OFFLINE: return L"Principal fuera de linea";
		case GAME_CHAR_WHEEL_NOT_SECONDARY: return L"Solo el principal puede invocar";
		default: return L"Error de aliado por defecto";
		}
	}
}

bool CCharWheelSession::RequestDefaultAlly(int nSlot, BYTE byTemplate)
{
	if (nSlot < 1 || nSlot > NTL_CHAR_WHEEL_MAX_SECONDARY)
		return false;
	if (byTemplate != NTL_CHAR_WHEEL_DEFAULT_HEALER && byTemplate != NTL_CHAR_WHEEL_DEFAULT_TANK)
	{
		wcscpy_s(m_awchDefaultStatus[nSlot - 1], L"Plantilla de aliado invalida");
		return false;
	}
	if (m_bFrozen)
		return false;
	if (m_bDefaultSpawned[nSlot - 1] || m_bDefaultWait[nSlot - 1])
	{
		wcscpy_s(m_awchDefaultStatus[nSlot - 1], L"Hueco ocupado");
		return false;
	}
	sCHAR_WHEEL_SLOT& slot = m_aSlot[nSlot - 1];
	if (slot.eState != CHAR_WHEEL_SLOT_EMPTY && slot.eState != CHAR_WHEEL_SLOT_FAILED)
	{
		wcscpy_s(m_awchDefaultStatus[nSlot - 1], L"Hueco ocupado");
		return false;
	}

	CNtlNetSender* pGameSender = GetDboGlobal()->GetGamePacketGenerator() ? GetDboGlobal()->GetGamePacketGenerator()->GetNetSender() : NULL;
	if (!pGameSender)
	{
		wcscpy_s(m_awchDefaultStatus[nSlot - 1], L"Sin conexion al juego");
		return false;
	}

	sUG_CHAR_WHEEL_DEFAULT_ALLY_REQ sPacket;
	memset(&sPacket, 0, sizeof(sPacket));
	sPacket.wOpCode = UG_CHAR_WHEEL_DEFAULT_ALLY_REQ;
	sPacket.bySlot = (BYTE)nSlot;
	sPacket.byTemplate = byTemplate;
	sPacket.byAction = NTL_CHAR_WHEEL_DEFAULT_INVOKE;
	if (!pGameSender->SendPacket(sizeof(sPacket), &sPacket))
	{
		wcscpy_s(m_awchDefaultStatus[nSlot - 1], L"No se pudo enviar la peticion");
		return false;
	}

	m_bDefaultWait[nSlot - 1] = true;
	m_byDefaultTemplate[nSlot - 1] = byTemplate;
	m_dwDefaultDeadline[nSlot - 1] = GetTickCount() + WHEEL_STEP_TIMEOUT_MS;
	wcscpy_s(m_awchDefaultStatus[nSlot - 1], L"Invocando aliado");
	return true;
}

void CCharWheelSession::OnDefaultAllyRes(void* pPacket)
{
	sGU_CHAR_WHEEL_DEFAULT_ALLY_RES* pRes = (sGU_CHAR_WHEEL_DEFAULT_ALLY_RES*)pPacket;
	if (!pRes || pRes->bySlot < 1 || pRes->bySlot > NTL_CHAR_WHEEL_MAX_SECONDARY)
		return;

	int i = pRes->bySlot - 1;
	m_bDefaultWait[i] = false;
	m_dwDefaultDeadline[i] = 0;
	if (pRes->wResultCode != GAME_SUCCESS)
	{
		if (pRes->byAction == NTL_CHAR_WHEEL_DEFAULT_INVOKE)
			m_bDefaultSpawned[i] = false;
		wcscpy_s(m_awchDefaultStatus[i], DefaultAllyErrorText(pRes->wResultCode));
		return;
	}

	if (pRes->byAction == NTL_CHAR_WHEEL_DEFAULT_CLOSE)
	{
		m_bDefaultSpawned[i] = false;
		m_hDefaultAlly[i] = INVALID_HOBJECT;
		m_byDefaultTemplate[i] = 0;
		wcscpy_s(m_awchDefaultStatus[i], L"Vacio");
		return;
	}

	m_bDefaultSpawned[i] = true;
	m_hDefaultAlly[i] = pRes->hAlly;
	m_byDefaultTemplate[i] = pRes->byTemplate;
	swprintf_s(m_awchDefaultStatus[i], L"Aliado %s nv %u", pRes->byTemplate == NTL_CHAR_WHEEL_DEFAULT_HEALER ? L"curandero" : L"tanque", (unsigned)pRes->byLevel);
}

void CCharWheelSession::OnDefaultAllyNfy(void* pPacket)
{
	sGU_CHAR_WHEEL_DEFAULT_ALLY_NFY* pNfy = (sGU_CHAR_WHEEL_DEFAULT_ALLY_NFY*)pPacket;
	if (!pNfy || pNfy->bySlot < 1 || pNfy->bySlot > NTL_CHAR_WHEEL_MAX_SECONDARY)
		return;

	int i = pNfy->bySlot - 1;
	if (pNfy->byReason == CHAR_WHEEL_DEFAULT_REASON_RESPAWN)
	{
		m_bDefaultSpawned[i] = true;
		m_hDefaultAlly[i] = pNfy->hAlly;
		wcscpy_s(m_awchDefaultStatus[i], L"Aliado reaparecido");
		return;
	}

	m_bDefaultWait[i] = false;
	m_bDefaultSpawned[i] = false;
	m_hDefaultAlly[i] = INVALID_HOBJECT;
	m_dwDefaultDeadline[i] = 0;
	if (pNfy->byReason == CHAR_WHEEL_DEFAULT_REASON_MAP)
		wcscpy_s(m_awchDefaultStatus[i], L"Aliado retirado por cambio de mapa");
	else if (pNfy->byReason == CHAR_WHEEL_DEFAULT_REASON_OWNER_DEAD)
		wcscpy_s(m_awchDefaultStatus[i], L"Aliado retirado: principal muerto");
	else
		wcscpy_s(m_awchDefaultStatus[i], L"Vacio");
}

bool CCharWheelSession::IsDefaultAllyCharId(CHARACTERID charId) const
{
	return charId == NTL_CHAR_WHEEL_DEFAULT_HEALER_ID || charId == NTL_CHAR_WHEEL_DEFAULT_TANK_ID;
}

bool CCharWheelSession::SlotHasDefaultAlly(int nSlot) const
{
	if (nSlot < 1 || nSlot > NTL_CHAR_WHEEL_MAX_SECONDARY)
		return false;
	return m_bDefaultSpawned[nSlot - 1];
}

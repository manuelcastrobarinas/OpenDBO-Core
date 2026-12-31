#pragma once

#include "NtlSession.h"
#include "NtlSharedType.h"
#include "NtlSharedDef.h"
#include "NtlLoginProof.h"
#include "NtlCharWheel.h"

//#include "NtlPacketEncoder_RandKeyNew.h"

class CNtlPacket;
class CAuthServer;
class Field;
struct sDBO_SERVER_INFO;

class CClientSession : public CNtlSession
{
public:

	CClientSession(bool bAliveCheck = true, bool bOpcodeCheck = false)
		:CNtlSession( SESSION_CLIENT )
	{

		if( bAliveCheck )
			SetControlFlag( CONTROL_FLAG_CHECK_ALIVE );
		if( bOpcodeCheck )
			SetControlFlag( CONTROL_FLAG_CHECK_OPCODE );

//		SetControlFlag(CONTROL_FLAG_LIMITED_RECV_SIZE);

//		SetPacketEncoder( &m_packetEncoder );
	}


	~CClientSession();

public:

	virtual DWORD						GetMaxRecvPacketCount() { return 10; }

	virtual DWORD						GetMaxSendPacketCount() { return 10; }

	virtual DWORD						GetAliveCheckTime() { return 60000 * 3; } // 3 Minutes

	virtual int							OnAccept();
	virtual void						OnClose();
	virtual int							OnDispatch(CNtlPacket * pPacket);

	bool							PadsReceivedPackets() const override { return true; } // packets from the game client

public:

	void						SendLoginDcReq(CNtlPacket * pPacket, CAuthServer * app);
	void						RecvLoginChallengeReq(CNtlPacket * pPacket, CAuthServer * app);
	void						RecvLoginProofReq(CNtlPacket * pPacket, CAuthServer * app);
	void						RecvCharWheelLoginProofReq(CNtlPacket * pPacket, CAuthServer * app);

	const BYTE*					GetServerProof() const { return m_challenge.abyServerProof; }
	bool						IsWheelSecondary() const { return m_bWheelSecondary; }
	CHARACTERID					GetWheelSecondaryCharId() const { return m_wheelSecondaryCharId; }
	CHARACTERID					GetWheelPrincipalCharId() const { return m_wheelPrincipalCharId; }
	const BYTE*					GetWheelToken() const { return m_abyWheelToken; }
	ACCOUNTID					GetAccountID() const { return AccountID; }

private:

	WORD						CheckLogin(const char* username, WORD wLVersion, WORD wRVersion, CAuthServer * app, sDBO_SERVER_INFO*& rpCharServer);
	WORD						EnterAccount(Field* fields, const WCHAR* awchUserId, const char* username, sDBO_SERVER_INFO* pCharServer, CAuthServer * app);
	WORD						EnterWheelAccount(Field* fields, const WCHAR* awchUserId, const char* username, sDBO_SERVER_INFO* pCharServer, CAuthServer * app, CHARACTERID secondaryCharId, const BYTE* pToken);
	void						SendLoginFail(const char* username, WORD resultcode, CAuthServer * app);

private:
//	CNtlPacketEncoder_RandKeyNew	m_packetEncoder;

	ACCOUNTID		AccountID;
	bool						m_bWheelSecondary;
	CHARACTERID					m_wheelSecondaryCharId;
	CHARACTERID					m_wheelPrincipalCharId;
	BYTE						m_abyWheelToken[NTL_CHAR_WHEEL_TOKEN_SIZE];

	BYTE						m_byLoginTrys;

	// between UA_LOGIN_CHALLENGE_REQ and UA_LOGIN_PROOF_REQ
	struct sCHALLENGE
	{
		bool					bOpen;		// one proof per challenge
		WCHAR					awchUserId[NTL_MAX_SIZE_USERID + 1];
		WORD					wLVersion;
		WORD					wRVersion;
		BYTE					abyNonce[NtlLoginProof::NONCE_SIZE];
		NtlLoginProof::sRECORD	record;
		BYTE					abyServerProof[NtlLoginProof::KEY_SIZE];	// for AU_LOGIN_RES
	};
	sCHALLENGE					m_challenge;
	BYTE						m_byChallenges;

};
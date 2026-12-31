#ifndef __PLAYER___
#define __PLAYER___


#include "NtlCharacter.h"
#include "CallBack.h"


class CClientSession;

class CPlayer
{

public:

	CPlayer(ACCOUNTID accountId, CClientSession* pSession);
	virtual ~CPlayer();

public:

	void						SetSession(CClientSession* pSession) { m_pSession = pSession; }
	CClientSession*				GetSession() { return m_pSession; }

	void						SetSessionHandle(HSESSION handle) { m_hSession = handle; }
	HSESSION					GetSessionHandle() { return m_hSession; }

	ACCOUNTID					GetAccountID() { return m_accountId; }

	void						SetServerFarmID(SERVERFARMID id) { m_serverFarmID = id; }
	SERVERFARMID				GetServerFarmID() { return m_serverFarmID; }

	void						SetServerChannelID(SERVERCHANNELID id) { m_serverChannelID = id; }
	SERVERCHANNELID				GetServerChannelID() { return m_serverChannelID; }

	bool						IsServerChanged() { return m_bIsServerChanged; }
	void						SetServerChanged(bool bFlag) { m_bIsServerChanged = bFlag; }

	// true once the master server accepted the auth key of UC_LOGIN_REQ; every other client packet needs it
	bool						IsLoggedIn() { return m_bIsLoggedIn; }
	void						SetLoggedIn() { m_bIsLoggedIn = true; }

	bool						CheckQueue() { return m_bIsQueue; }
	void						SetQueue(bool b) { m_bIsQueue = b; }

	void						SetCharSelect(CHARACTERID id) { m_characterSelectId = id; }
	CHARACTERID					GetCharSelect() { return m_characterSelectId; }

	bool						IsGM() { return m_bIsGM; }
	void						SetGM(bool bFlag) { m_bIsGM = bFlag; }

	BYTE						GetCharCount() { return m_byCharCount; }

	bool						IsSecondary() { return m_bIsSecondary; }
	void						SetSecondary(bool bFlag) { m_bIsSecondary = bFlag; }

	CHARACTERID					GetSecondaryCharId() { return m_secondaryCharId; }
	void						SetSecondaryCharId(CHARACTERID id) { m_secondaryCharId = id; }

	// Contrato: 0 = principal; si no, secondaryCharId. Sirve para CM_MOVE_REQ / CM_CHARACTER_EXIT_REQ.
	CHARACTERID					GetWheelCharId() { return m_bIsSecondary ? m_secondaryCharId : 0; }

	CHARACTERID					GetPrincipalCharId() { return m_principalCharId; }
	void						SetPrincipalCharId(CHARACTERID id) { m_principalCharId = id; }

	bool						IsFrozen() { return m_bFrozen; }
	void						SetFrozen(bool bFlag) { m_bFrozen = bFlag; }

	bool						IsMovingToGame() { return m_bMovingToGame; }
	void						SetMovingToGame(bool bFlag) { m_bMovingToGame = bFlag; }


public:

	void						LoadCharactersFromDB();

	void						LoadFromDBProc(QueryResultVector & results, ACCOUNTID accountID);
	void						LoadFromDBProcSecond(QueryResultVector & results, ACCOUNTID accountID);
	void						LoadFromDBProcEnd(QueryResultVector & results, ACCOUNTID accountID);

	void						SetCharDeleted(CHARACTERID charId, time_t DelTime);
	void						UnsetCharDeleted(CHARACTERID charId);

	void						SetNewCharName(CHARACTERID charId, WCHAR * wchCharName);

	bool						IsCharsLoaded() { return m_bIsCharLoaded; }

	void						DisableLoadCharInfo(bool bFlag) { m_bIsStartCharLoading = bFlag; }
	bool						IsCharLoadRequestPossible() { return m_bIsStartCharLoading; }

	void						LoadFromCache();

	bool						HasCharacter(CHARACTERID charId);
	bool						HasDelPendingCharacter(CHARACTERID charId);

	void						AddCharacter(sPC_SUMMARY* pSummary);

private:

	ACCOUNTID					m_accountId;

	CClientSession*				m_pSession;
	HSESSION					m_hSession;

	SERVERFARMID				m_serverFarmID;
	SERVERCHANNELID				m_serverChannelID;
	bool						m_bIsServerChanged;

	bool						m_bIsQueue;
	bool						m_bIsLoggedIn;

	CHARACTERID					m_characterSelectId;

	bool						m_bIsSecondary;
	CHARACTERID					m_secondaryCharId;
	CHARACTERID					m_principalCharId;
	bool						m_bFrozen;
	bool						m_bMovingToGame;

	BYTE						m_byPremiumSlotCount;

	bool						m_bIsGM;

	bool						m_bIsStartCharLoading;
	bool						m_bIsCharLoaded;

	BYTE						m_byCharCount;
	sDELETE_WAIT_CHARACTER_INFO	m_asDelData[NTL_MAX_COUNT_USER_CHAR_SLOT];
	sPC_SUMMARY					m_sPcData[NTL_MAX_COUNT_USER_CHAR_SLOT];



//async delete
public:

	bool						DecreaseDeleteTime(DWORD dwTickCount);

private:

	DWORD						m_dwDeleteTime;

};

#endif
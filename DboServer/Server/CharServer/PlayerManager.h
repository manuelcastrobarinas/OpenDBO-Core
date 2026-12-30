#pragma once

#include "NtlSharedType.h"
#include "NtlSingleton.h"
#include "NtlCharWheel.h"
#include <mutex>
#include <deque>
#include <vector>
#include <map>


class CPlayer;
class CNtlPacket;


class CPlayerManager : public CNtlSingleton<CPlayerManager>
{

public:

	CPlayerManager();
	virtual ~CPlayerManager();

	void Release();


private:

	struct sACCOUNT_SESSIONS
	{
		CPlayer*	pPrincipal;
		CPlayer*	pSecondary[NTL_CHAR_WHEEL_MAX_SECONDARY];
		bool		bFrozen;
		DWORD		dwFreezeRemainMs;

		sACCOUNT_SESSIONS()
		{
			pPrincipal = NULL;
			for (int i = 0; i < NTL_CHAR_WHEEL_MAX_SECONDARY; ++i)
				pSecondary[i] = NULL;
			bFrozen = false;
			dwFreezeRemainMs = 0;
		}

		int Count() const
		{
			int n = (pPrincipal != NULL) ? 1 : 0;
			for (int i = 0; i < NTL_CHAR_WHEEL_MAX_SECONDARY; ++i)
			{
				if (pSecondary[i] != NULL)
					++n;
			}
			return n;
		}
	};

	std::vector<CPlayer*>							m_vecDeleteAccount;
	std::map<ACCOUNTID, sACCOUNT_SESSIONS>			m_map_Player;
	std::map<ACCOUNTID, std::deque<CPlayer*> >		m_pendingLoad;
	std::map<ACCOUNTID, std::deque<CPlayer*> >		m_pendingAdd;
	std::map<ACCOUNTID, std::deque<CPlayer*> >		m_pendingMove;
	std::map<ACCOUNTID, std::deque<CPlayer*> >		m_pendingExit;

	sACCOUNT_SESSIONS*			FindAccountLocked(ACCOUNTID AccountID);
	CPlayer*					FindAnyLocked(ACCOUNTID AccountID);
	void						CollectPlayersLocked(sACCOUNT_SESSIONS& sessions, std::vector<CPlayer*>& out);
	void						QueueDeleteLocked(CPlayer* pPlayer);
	void						DropPendingLocked(CPlayer* pPlayer);
	CPlayer*					PopPendingLocked(std::map<ACCOUNTID, std::deque<CPlayer*> >& pending, ACCOUNTID AccountID);
	void						PushPendingLocked(std::map<ACCOUNTID, std::deque<CPlayer*> >& pending, CPlayer* pPlayer);

public:

	size_t						GetPlayerCount();

public:

	void						TickProcess(DWORD dwTickDiff);
		
	void						DisconnectAll();

	void						RemovePlayer(CPlayer* pPlayer);

	CPlayer*					GetPlayer(ACCOUNTID accid);
	CPlayer*					GetPrincipal(ACCOUNTID accid);
	CPlayer*					GetSecondaryByCharId(ACCOUNTID accid, CHARACTERID secondaryCharId);
	CPlayer*					FindSessionByWheelCharId(ACCOUNTID accid, CHARACTERID charId);
	bool						IsRegistered(CPlayer* pPlayer);
	int							GetSessionCount(ACCOUNTID accid);
	bool						IsAccountFrozen(ACCOUNTID accid);

	CPlayer*					CreatePlayer(ACCOUNTID AccountID, CClientSession* pSession);
	CPlayer*					CreateSecondaryPlayer(ACCOUNTID AccountID, CClientSession* pSession, CHARACTERID secondaryCharId);

	void						PushPendingLoad(CPlayer* pPlayer);
	CPlayer*					PopPendingLoad(ACCOUNTID AccountID);
	void						PushPendingAdd(CPlayer* pPlayer);
	CPlayer*					PopPendingAdd(ACCOUNTID AccountID);
	void						PushPendingMove(CPlayer* pPlayer);
	CPlayer*					PopPendingMove(ACCOUNTID AccountID);
	void						PushPendingExit(CPlayer* pPlayer);
	CPlayer*					PopPendingExit(ACCOUNTID AccountID);

	void						KickSecondaries(ACCOUNTID AccountID, BYTE byReason);
	void						FreezeSecondaries(ACCOUNTID AccountID);
	void						UnfreezeSecondaries(ACCOUNTID AccountID);
	void						OnPrincipalLeftChar(CPlayer* pPrincipal);

	bool						CanSecondarySelect(CPlayer* pPlayer, CHARACTERID charId);

	void						SendToAccount(CNtlPacket * pPacket, ACCOUNTID AccountID);
	void						SendToAll(CNtlPacket * pPacket);
	void						SendToAll(CNtlPacket * pPacket, SERVERFARMID serverid);


private:

	std::mutex					m_mutex;

};
#define GetPlayerManager()		CPlayerManager::GetInstance()
#define g_PlrMgr				GetPlayerManager()

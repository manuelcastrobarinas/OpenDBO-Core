#include "stdafx.h"
#include "CharServer.h"
#include "QueueManager.h"
#include "Player.h"
#include "ClientSession.h"


CPlayerManager::CPlayerManager()
{
	m_map_Player.clear();
	m_vecDeleteAccount.clear();
}

CPlayerManager::~CPlayerManager()
{
	Release();
}

void CPlayerManager::Release()
{
}


CPlayerManager::sACCOUNT_SESSIONS* CPlayerManager::FindAccountLocked(ACCOUNTID AccountID)
{
	std::map<ACCOUNTID, sACCOUNT_SESSIONS>::iterator it = m_map_Player.find(AccountID);
	if (it == m_map_Player.end())
		return NULL;
	return &it->second;
}


CPlayer* CPlayerManager::FindAnyLocked(ACCOUNTID AccountID)
{
	sACCOUNT_SESSIONS* pSessions = FindAccountLocked(AccountID);
	if (pSessions == NULL)
		return NULL;
	if (pSessions->pPrincipal)
		return pSessions->pPrincipal;
	for (int i = 0; i < NTL_CHAR_WHEEL_MAX_SECONDARY; ++i)
	{
		if (pSessions->pSecondary[i])
			return pSessions->pSecondary[i];
	}
	return NULL;
}


void CPlayerManager::CollectPlayersLocked(sACCOUNT_SESSIONS& sessions, std::vector<CPlayer*>& out)
{
	if (sessions.pPrincipal)
		out.push_back(sessions.pPrincipal);
	for (int i = 0; i < NTL_CHAR_WHEEL_MAX_SECONDARY; ++i)
	{
		if (sessions.pSecondary[i])
			out.push_back(sessions.pSecondary[i]);
	}
}


void CPlayerManager::QueueDeleteLocked(CPlayer* pPlayer)
{
	if (pPlayer)
		m_vecDeleteAccount.push_back(pPlayer);
}


void CPlayerManager::DropPendingLocked(CPlayer* pPlayer)
{
	if (pPlayer == NULL)
		return;

	ACCOUNTID accountId = pPlayer->GetAccountID();
	std::map<ACCOUNTID, std::deque<CPlayer*> >* tables[4] = {
		&m_pendingLoad, &m_pendingAdd, &m_pendingMove, &m_pendingExit
	};

	for (int t = 0; t < 4; ++t)
	{
		std::map<ACCOUNTID, std::deque<CPlayer*> >::iterator it = tables[t]->find(accountId);
		if (it == tables[t]->end())
			continue;

		std::deque<CPlayer*>& q = it->second;
		for (std::deque<CPlayer*>::iterator qit = q.begin(); qit != q.end(); )
		{
			if (*qit == pPlayer)
				qit = q.erase(qit);
			else
				++qit;
		}
		if (q.empty())
			tables[t]->erase(it);
	}
}


void CPlayerManager::PushPendingLocked(std::map<ACCOUNTID, std::deque<CPlayer*> >& pending, CPlayer* pPlayer)
{
	if (pPlayer == NULL)
		return;
	pending[pPlayer->GetAccountID()].push_back(pPlayer);
}


CPlayer* CPlayerManager::PopPendingLocked(std::map<ACCOUNTID, std::deque<CPlayer*> >& pending, ACCOUNTID AccountID)
{
	std::map<ACCOUNTID, std::deque<CPlayer*> >::iterator it = pending.find(AccountID);
	if (it == pending.end() || it->second.empty())
		return FindAnyLocked(AccountID);

	CPlayer* pPlayer = it->second.front();
	it->second.pop_front();
	if (it->second.empty())
		pending.erase(it);
	return pPlayer;
}


size_t CPlayerManager::GetPlayerCount()
{
	m_mutex.lock();
	size_t n = 0;
	for (std::map<ACCOUNTID, sACCOUNT_SESSIONS>::iterator it = m_map_Player.begin(); it != m_map_Player.end(); ++it)
		n += (size_t)it->second.Count();
	m_mutex.unlock();
	return n;
}


void CPlayerManager::TickProcess(DWORD dwTickDiff)
{
	std::vector<CPlayer*> freezeKick;

	m_mutex.lock();

	for (std::vector<CPlayer*>::iterator it = m_vecDeleteAccount.begin(); it != m_vecDeleteAccount.end(); )
	{
		CPlayer* pPlayer = *it;
		if (pPlayer)
		{
			if (pPlayer->DecreaseDeleteTime(dwTickDiff))
			{
				delete pPlayer;

				it = m_vecDeleteAccount.erase(it);
			}
			else ++it;
		}
		else
		{
			it = m_vecDeleteAccount.erase(it);
		}
	}

	for (std::map<ACCOUNTID, sACCOUNT_SESSIONS>::iterator it = m_map_Player.begin(); it != m_map_Player.end(); ++it)
	{
		sACCOUNT_SESSIONS& sessions = it->second;
		if (sessions.bFrozen == false)
			continue;

		if (sessions.dwFreezeRemainMs <= dwTickDiff)
		{
			sessions.dwFreezeRemainMs = 0;
			sessions.bFrozen = false;
			for (int i = 0; i < NTL_CHAR_WHEEL_MAX_SECONDARY; ++i)
			{
				if (sessions.pSecondary[i])
					freezeKick.push_back(sessions.pSecondary[i]);
			}
		}
		else
		{
			sessions.dwFreezeRemainMs -= dwTickDiff;
		}
	}

	m_mutex.unlock();

	for (size_t i = 0; i < freezeKick.size(); ++i)
	{
		CPlayer* pPlayer = freezeKick[i];
		if (pPlayer && pPlayer->GetSession())
			pPlayer->GetSession()->Disconnect(false);
	}
}

void CPlayerManager::DisconnectAll()
{
	m_mutex.lock();

	for (std::map<ACCOUNTID, sACCOUNT_SESSIONS>::iterator it = m_map_Player.begin(); it != m_map_Player.end(); it++)
	{
		std::vector<CPlayer*> players;
		CollectPlayersLocked(it->second, players);
		for (size_t i = 0; i < players.size(); ++i)
		{
			CPlayer* pPlayer = players[i];
			if (pPlayer && pPlayer->GetSession())
				pPlayer->GetSession()->Disconnect(false);
			QueueDeleteLocked(pPlayer);
		}
	}

	m_map_Player.clear();
	m_pendingLoad.clear();
	m_pendingAdd.clear();
	m_pendingMove.clear();
	m_pendingExit.clear();

	m_mutex.unlock();
}

void CPlayerManager::RemovePlayer(CPlayer* pPlayer)
{
	if (pPlayer == NULL)
		return;

	m_mutex.lock();

	DropPendingLocked(pPlayer);

	std::map<ACCOUNTID, sACCOUNT_SESSIONS>::iterator it2 = m_map_Player.find(pPlayer->GetAccountID());
	if (it2 != m_map_Player.end())
	{
		sACCOUNT_SESSIONS& sessions = it2->second;
		if (sessions.pPrincipal == pPlayer)
			sessions.pPrincipal = NULL;
		for (int i = 0; i < NTL_CHAR_WHEEL_MAX_SECONDARY; ++i)
		{
			if (sessions.pSecondary[i] == pPlayer)
				sessions.pSecondary[i] = NULL;
		}

		QueueDeleteLocked(pPlayer);

		if (sessions.Count() == 0)
			m_map_Player.erase(it2);
	}

	m_mutex.unlock();
}


CPlayer* CPlayerManager::GetPlayer(ACCOUNTID AccountID)
{
	m_mutex.lock();
	CPlayer* pPlayer = FindAnyLocked(AccountID);
	m_mutex.unlock();
	return pPlayer;
}


CPlayer* CPlayerManager::GetPrincipal(ACCOUNTID AccountID)
{
	m_mutex.lock();
	sACCOUNT_SESSIONS* pSessions = FindAccountLocked(AccountID);
	CPlayer* pPlayer = (pSessions != NULL) ? pSessions->pPrincipal : NULL;
	m_mutex.unlock();
	return pPlayer;
}


CPlayer* CPlayerManager::GetSecondaryByCharId(ACCOUNTID AccountID, CHARACTERID secondaryCharId)
{
	m_mutex.lock();
	CPlayer* pFound = NULL;
	sACCOUNT_SESSIONS* pSessions = FindAccountLocked(AccountID);
	if (pSessions)
	{
		for (int i = 0; i < NTL_CHAR_WHEEL_MAX_SECONDARY; ++i)
		{
			CPlayer* pPlayer = pSessions->pSecondary[i];
			if (pPlayer && pPlayer->GetSecondaryCharId() == secondaryCharId)
			{
				pFound = pPlayer;
				break;
			}
		}
	}
	m_mutex.unlock();
	return pFound;
}


CPlayer* CPlayerManager::FindSessionByWheelCharId(ACCOUNTID AccountID, CHARACTERID charId)
{
	if (charId == 0 || charId == INVALID_CHARACTERID)
		return GetPrincipal(AccountID);
	return GetSecondaryByCharId(AccountID, charId);
}


bool CPlayerManager::IsRegistered(CPlayer* pPlayer)
{
	if (pPlayer == NULL)
		return false;

	m_mutex.lock();
	sACCOUNT_SESSIONS* pSessions = FindAccountLocked(pPlayer->GetAccountID());
	bool bFound = false;
	if (pSessions)
	{
		if (pSessions->pPrincipal == pPlayer)
			bFound = true;
		for (int i = 0; i < NTL_CHAR_WHEEL_MAX_SECONDARY; ++i)
		{
			if (pSessions->pSecondary[i] == pPlayer)
				bFound = true;
		}
	}
	m_mutex.unlock();
	return bFound;
}


int CPlayerManager::GetSessionCount(ACCOUNTID AccountID)
{
	m_mutex.lock();
	sACCOUNT_SESSIONS* pSessions = FindAccountLocked(AccountID);
	int n = (pSessions != NULL) ? pSessions->Count() : 0;
	m_mutex.unlock();
	return n;
}


bool CPlayerManager::IsAccountFrozen(ACCOUNTID AccountID)
{
	m_mutex.lock();
	sACCOUNT_SESSIONS* pSessions = FindAccountLocked(AccountID);
	bool bFrozen = (pSessions != NULL) ? pSessions->bFrozen : false;
	m_mutex.unlock();
	return bFrozen;
}


CPlayer* CPlayerManager::CreatePlayer(ACCOUNTID AccountID, CClientSession* pSession)
{
	m_mutex.lock();

	sACCOUNT_SESSIONS* pSessions = FindAccountLocked(AccountID);
	if (pSessions != NULL && pSessions->Count() > 0)
	{
		// one normal login per account on Char: a second UC_LOGIN_REQ is rejected as today
		// wheel: a secondary session that already left Char towards the Game (UC_CHARACTER_EXIT_REQ, byMoveType 2)
		// and whose socket was not closed yet must not block the principal returning to the lobby
		bool bBlocked = (pSessions->pPrincipal != NULL);
		int nSecondary = 0;
		int nSecondaryLeftToGame = 0;
		for (int i = 0; i < NTL_CHAR_WHEEL_MAX_SECONDARY; ++i)
		{
			CPlayer* pSecondary = pSessions->pSecondary[i];
			if (pSecondary == NULL)
				continue;
			++nSecondary;
			if (pSecondary->IsMovingToGame())
				++nSecondaryLeftToGame;
			else
				bBlocked = true;
		}

		if (bBlocked)
		{
			// one line per rejected login (no loop, bounded by login attempts)
			ERR_LOG(LOG_USER, "Char login rejected: account %u already has a session on Char (principal %d, secondaries %d, secondaries left to game %d)",
				AccountID, (pSessions->pPrincipal != NULL) ? 1 : 0, nSecondary, nSecondaryLeftToGame);
			m_mutex.unlock();
			return NULL;
		}
	}

	CPlayer* pPlayer = new CPlayer(AccountID, pSession);
	pPlayer->SetSecondary(false);

	sACCOUNT_SESSIONS& sessions = m_map_Player[AccountID];
	sessions.pPrincipal = pPlayer;

	m_mutex.unlock();

	return pPlayer;
}


CPlayer* CPlayerManager::CreateSecondaryPlayer(ACCOUNTID AccountID, CClientSession* pSession, CHARACTERID secondaryCharId)
{
	if (secondaryCharId == 0 || secondaryCharId == INVALID_CHARACTERID)
		return NULL;

	m_mutex.lock();

	sACCOUNT_SESSIONS& sessions = m_map_Player[AccountID];
	if (sessions.Count() >= NTL_CHAR_WHEEL_MAX_SESSIONS)
	{
		m_mutex.unlock();
		return NULL;
	}

	for (int i = 0; i < NTL_CHAR_WHEEL_MAX_SECONDARY; ++i)
	{
		CPlayer* pExisting = sessions.pSecondary[i];
		if (pExisting && pExisting->GetSecondaryCharId() == secondaryCharId)
		{
			m_mutex.unlock();
			return NULL;
		}
	}

	int nSlot = -1;
	for (int i = 0; i < NTL_CHAR_WHEEL_MAX_SECONDARY; ++i)
	{
		if (sessions.pSecondary[i] == NULL)
		{
			nSlot = i;
			break;
		}
	}

	if (nSlot < 0)
	{
		m_mutex.unlock();
		return NULL;
	}

	CPlayer* pPlayer = new CPlayer(AccountID, pSession);
	pPlayer->SetSecondary(true);
	pPlayer->SetSecondaryCharId(secondaryCharId);
	sessions.pSecondary[nSlot] = pPlayer;
	if (sessions.bFrozen)
		pPlayer->SetFrozen(true);

	m_mutex.unlock();

	return pPlayer;
}


void CPlayerManager::PushPendingLoad(CPlayer* pPlayer)
{
	m_mutex.lock();
	PushPendingLocked(m_pendingLoad, pPlayer);
	m_mutex.unlock();
}

CPlayer* CPlayerManager::PopPendingLoad(ACCOUNTID AccountID)
{
	m_mutex.lock();
	CPlayer* pPlayer = PopPendingLocked(m_pendingLoad, AccountID);
	m_mutex.unlock();
	return pPlayer;
}

void CPlayerManager::PushPendingAdd(CPlayer* pPlayer)
{
	m_mutex.lock();
	PushPendingLocked(m_pendingAdd, pPlayer);
	m_mutex.unlock();
}

CPlayer* CPlayerManager::PopPendingAdd(ACCOUNTID AccountID)
{
	m_mutex.lock();
	CPlayer* pPlayer = PopPendingLocked(m_pendingAdd, AccountID);
	m_mutex.unlock();
	return pPlayer;
}

void CPlayerManager::PushPendingMove(CPlayer* pPlayer)
{
	m_mutex.lock();
	PushPendingLocked(m_pendingMove, pPlayer);
	m_mutex.unlock();
}

CPlayer* CPlayerManager::PopPendingMove(ACCOUNTID AccountID)
{
	m_mutex.lock();
	CPlayer* pPlayer = PopPendingLocked(m_pendingMove, AccountID);
	m_mutex.unlock();
	return pPlayer;
}

void CPlayerManager::PushPendingExit(CPlayer* pPlayer)
{
	m_mutex.lock();
	PushPendingLocked(m_pendingExit, pPlayer);
	m_mutex.unlock();
}

CPlayer* CPlayerManager::PopPendingExit(ACCOUNTID AccountID)
{
	m_mutex.lock();
	CPlayer* pPlayer = PopPendingLocked(m_pendingExit, AccountID);
	m_mutex.unlock();
	return pPlayer;
}


void CPlayerManager::KickSecondaries(ACCOUNTID AccountID, BYTE byReason)
{
	UNREFERENCED_PARAMETER(byReason);

	std::vector<CPlayer*> kick;

	m_mutex.lock();
	sACCOUNT_SESSIONS* pSessions = FindAccountLocked(AccountID);
	if (pSessions)
	{
		pSessions->bFrozen = false;
		pSessions->dwFreezeRemainMs = 0;
		for (int i = 0; i < NTL_CHAR_WHEEL_MAX_SECONDARY; ++i)
		{
			if (pSessions->pSecondary[i])
				kick.push_back(pSessions->pSecondary[i]);
		}
	}
	m_mutex.unlock();

	for (size_t i = 0; i < kick.size(); ++i)
	{
		CPlayer* pPlayer = kick[i];
		if (pPlayer && pPlayer->GetSession())
			pPlayer->GetSession()->Disconnect(false);
	}
}


void CPlayerManager::FreezeSecondaries(ACCOUNTID AccountID)
{
	m_mutex.lock();
	sACCOUNT_SESSIONS* pSessions = FindAccountLocked(AccountID);
	if (pSessions)
	{
		pSessions->bFrozen = true;
		pSessions->dwFreezeRemainMs = NTL_CHAR_WHEEL_FREEZE_MS;
		for (int i = 0; i < NTL_CHAR_WHEEL_MAX_SECONDARY; ++i)
		{
			if (pSessions->pSecondary[i])
				pSessions->pSecondary[i]->SetFrozen(true);
		}
	}
	m_mutex.unlock();
}


void CPlayerManager::UnfreezeSecondaries(ACCOUNTID AccountID)
{
	m_mutex.lock();
	sACCOUNT_SESSIONS* pSessions = FindAccountLocked(AccountID);
	if (pSessions)
	{
		pSessions->bFrozen = false;
		pSessions->dwFreezeRemainMs = 0;
		for (int i = 0; i < NTL_CHAR_WHEEL_MAX_SECONDARY; ++i)
		{
			if (pSessions->pSecondary[i])
				pSessions->pSecondary[i]->SetFrozen(false);
		}
	}
	m_mutex.unlock();
}


void CPlayerManager::OnPrincipalLeftChar(CPlayer* pPrincipal)
{
	if (pPrincipal == NULL || pPrincipal->IsSecondary())
		return;

	// Principal leaving Char to enter Game must not kick secondaries.
	// Principal closing the lobby client: secondaries still on Char drop immediately.
	if (pPrincipal->IsMovingToGame())
		return;

	KickSecondaries(pPrincipal->GetAccountID(), CHAR_WHEEL_REVOKE_CLIENT_CLOSE);
}


bool CPlayerManager::CanSecondarySelect(CPlayer* pPlayer, CHARACTERID charId)
{
	if (pPlayer == NULL || pPlayer->IsSecondary() == false)
		return false;
	if (charId == 0 || charId == INVALID_CHARACTERID)
		return false;
	if (pPlayer->IsFrozen())
		return false;
	if (pPlayer->HasCharacter(charId) == false)
		return false;
	if (pPlayer->GetSecondaryCharId() != 0 && charId != pPlayer->GetSecondaryCharId())
		return false;
	if (pPlayer->GetPrincipalCharId() != 0 && charId == pPlayer->GetPrincipalCharId())
		return false;

	m_mutex.lock();
	bool bOk = true;
	sACCOUNT_SESSIONS* pSessions = FindAccountLocked(pPlayer->GetAccountID());
	if (pSessions)
	{
		if (pSessions->pPrincipal && pSessions->pPrincipal->GetCharSelect() == charId)
			bOk = false;
		for (int i = 0; i < NTL_CHAR_WHEEL_MAX_SECONDARY; ++i)
		{
			CPlayer* pOther = pSessions->pSecondary[i];
			if (pOther && pOther != pPlayer)
			{
				if (pOther->GetSecondaryCharId() == charId || pOther->GetCharSelect() == charId)
					bOk = false;
			}
		}
	}
	m_mutex.unlock();
	return bOk;
}


void CPlayerManager::SendToAccount(CNtlPacket * pPacket, ACCOUNTID AccountID)
{
	m_mutex.lock();
	sACCOUNT_SESSIONS* pSessions = FindAccountLocked(AccountID);
	if (pSessions == NULL)
	{
		NTL_PRINT(PRINT_APP, "PLAYER AccountID %d NOT FOUND m_map_Player.size() %u", AccountID, (unsigned)m_map_Player.size());
		m_mutex.unlock();
		return;
	}

	std::vector<CPlayer*> players;
	CollectPlayersLocked(*pSessions, players);
	m_mutex.unlock();

	for (size_t i = 0; i < players.size(); ++i)
	{
		CPlayer* pPlayer = players[i];
		if (pPlayer && pPlayer->GetSessionHandle() != INVALID_HSESSION)
			g_pApp->Send(pPlayer->GetSessionHandle(), pPacket);
	}
}

void CPlayerManager::SendToAll(CNtlPacket * pPacket)
{
	m_mutex.lock();
	std::vector<CPlayer*> players;
	for (std::map<ACCOUNTID, sACCOUNT_SESSIONS>::iterator it = m_map_Player.begin(); it != m_map_Player.end(); it++)
		CollectPlayersLocked(it->second, players);
	m_mutex.unlock();

	for (size_t i = 0; i < players.size(); ++i)
	{
		CPlayer* pPlayer = players[i];
		if (pPlayer && pPlayer->GetSessionHandle() != INVALID_HSESSION)
			g_pApp->Send(pPlayer->GetSessionHandle(), pPacket);
	}
}

void CPlayerManager::SendToAll(CNtlPacket * pPacket, SERVERFARMID serverid)
{
	m_mutex.lock();
	std::vector<CPlayer*> players;
	for (std::map<ACCOUNTID, sACCOUNT_SESSIONS>::iterator it = m_map_Player.begin(); it != m_map_Player.end(); it++)
		CollectPlayersLocked(it->second, players);
	m_mutex.unlock();

	for (size_t i = 0; i < players.size(); ++i)
	{
		CPlayer* pPlayer = players[i];
		if (pPlayer && pPlayer->GetSessionHandle() != INVALID_HSESSION)
		{
			if (pPlayer->GetServerFarmID() == serverid)
				g_pApp->Send(pPlayer->GetSessionHandle(), pPacket);
		}
	}
}

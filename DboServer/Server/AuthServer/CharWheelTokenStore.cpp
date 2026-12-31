#include "stdafx.h"
#include "CharWheelTokenStore.h"
#include "NtlLoginProof.h"
#include "DatabaseEnv.h"

#include <cstring>

CCharWheelTokenStore::CCharWheelTokenStore()
{
}

CCharWheelTokenStore::sSESSION* CCharWheelTokenStore::FindSession(ACCOUNTID accountId)
{
	auto it = m_map_Sessions.find(accountId);
	if (it == m_map_Sessions.end())
		return NULL;
	return &it->second;
}

CCharWheelTokenStore::sSLOT* CCharWheelTokenStore::FindSlotByChar(sSESSION& rSession, CHARACTERID secondaryCharId)
{
	for (int i = 0; i < NTL_CHAR_WHEEL_MAX_SECONDARY; ++i)
	{
		if (rSession.aSlot[i].bIssued && rSession.aSlot[i].secondaryCharId == secondaryCharId)
			return &rSession.aSlot[i];
	}
	return NULL;
}

CCharWheelTokenStore::sSLOT* CCharWheelTokenStore::FindSlotByToken(sSESSION& rSession, const BYTE* pToken)
{
	for (int i = 0; i < NTL_CHAR_WHEEL_MAX_SECONDARY; ++i)
	{
		if (rSession.aSlot[i].bIssued && CharWheelTokenEquals(rSession.aSlot[i].abyToken, pToken))
			return &rSession.aSlot[i];
	}
	return NULL;
}

CCharWheelTokenStore::sSLOT* CCharWheelTokenStore::FindFreeSlot(sSESSION& rSession)
{
	for (int i = 0; i < NTL_CHAR_WHEEL_MAX_SECONDARY; ++i)
	{
		if (!rSession.aSlot[i].bIssued)
			return &rSession.aSlot[i];
	}
	return NULL;
}

WORD CCharWheelTokenStore::CheckAccountOwnsSecondary(ACCOUNTID accountId, CHARACTERID principalCharId, CHARACTERID secondaryCharId)
{
	if (db_char == NULL)
		return AUTH_CHAR_WHEEL_CHAR_NOT_OWNED;

	smart_ptr<QueryResult> countRes = GetCharDB.Query("SELECT COUNT(*) FROM characters WHERE account_id=%u", accountId);
	if (!countRes)
		return AUTH_CHAR_WHEEL_CHAR_NOT_OWNED;

	Field* pCount = countRes->Fetch();
	if (pCount == NULL)
		return AUTH_CHAR_WHEEL_CHAR_NOT_OWNED;
	if (pCount[0].GetUInt32() < 2)
		return AUTH_CHAR_WHEEL_NO_OTHER_CHAR;

	smart_ptr<QueryResult> principalRes = GetCharDB.Query("SELECT id FROM characters WHERE id=%u AND account_id=%u LIMIT 1", principalCharId, accountId);
	if (!principalRes || principalRes->Fetch() == NULL)
		return AUTH_CHAR_WHEEL_PRINCIPAL_OFFLINE;

	smart_ptr<QueryResult> ownRes = GetCharDB.Query("SELECT id FROM characters WHERE id=%u AND account_id=%u LIMIT 1", secondaryCharId, accountId);
	if (!ownRes || ownRes->Fetch() == NULL)
		return AUTH_CHAR_WHEEL_CHAR_NOT_OWNED;

	return AUTH_SUCCESS;
}

void CCharWheelTokenStore::ExpireFrozen(ULONGLONG qwNow)
{
	for (auto it = m_map_Sessions.begin(); it != m_map_Sessions.end(); )
	{
		if (it->second.bFrozen && (qwNow - it->second.qwFreezeTick) >= NTL_CHAR_WHEEL_FREEZE_MS)
			it = m_map_Sessions.erase(it);
		else
			++it;
	}
}

WORD CCharWheelTokenStore::Issue(ACCOUNTID accountId, CHARACTERID principalCharId, CHARACTERID secondaryCharId, BYTE (&rabyToken)[NTL_CHAR_WHEEL_TOKEN_SIZE])
{
	memset(rabyToken, 0, NTL_CHAR_WHEEL_TOKEN_SIZE);

	if (accountId == 0 || accountId == INVALID_ACCOUNTID)
		return AUTH_CHAR_WHEEL_PRINCIPAL_OFFLINE;
	if (principalCharId == 0 || principalCharId == INVALID_CHARACTERID)
		return AUTH_CHAR_WHEEL_PRINCIPAL_OFFLINE;
	if (secondaryCharId == 0 || secondaryCharId == INVALID_CHARACTERID || secondaryCharId == principalCharId)
		return AUTH_CHAR_WHEEL_CHARID_INVALID;

	WORD ownCode = CheckAccountOwnsSecondary(accountId, principalCharId, secondaryCharId);
	if (ownCode != AUTH_SUCCESS)
		return ownCode;

	std::lock_guard<std::mutex> lock(m_mutex);
	ExpireFrozen(GetTickCount64());

	sSESSION* pSession = FindSession(accountId);
	if (pSession == NULL)
	{
		sSESSION session;
		memset(&session, 0, sizeof(session));
		session.accountId = accountId;
		session.principalCharId = principalCharId;
		m_map_Sessions[accountId] = session;
		pSession = FindSession(accountId);
	}
	else
	{
		if (pSession->bFrozen)
			return AUTH_CHAR_WHEEL_PRINCIPAL_OFFLINE;
		if (pSession->principalCharId != principalCharId)
			return AUTH_CHAR_WHEEL_PRINCIPAL_OFFLINE;
	}

	sSLOT* pSlot = FindSlotByChar(*pSession, secondaryCharId);
	if (pSlot == NULL)
	{
		pSlot = FindFreeSlot(*pSession);
		if (pSlot == NULL)
			return AUTH_CHAR_WHEEL_SECONDARY_LIMIT;
	}

	if (!NtlLoginProof::RandomBytes(rabyToken, NTL_CHAR_WHEEL_TOKEN_SIZE) || CharWheelTokenIsZero(rabyToken))
	{
		memset(rabyToken, 0, NTL_CHAR_WHEEL_TOKEN_SIZE);
		return AUTH_FAIL;
	}

	pSlot->secondaryCharId = secondaryCharId;
	memcpy(pSlot->abyToken, rabyToken, NTL_CHAR_WHEEL_TOKEN_SIZE);
	memset(pSlot->abyServerProof, 0, sizeof(pSlot->abyServerProof));
	pSlot->bIssued = true;
	pSlot->bConsumed = false;
	return AUTH_SUCCESS;
}

WORD CCharWheelTokenStore::ConsumeForLogin(ACCOUNTID accountId, CHARACTERID secondaryCharId, const BYTE* pToken, CHARACTERID& rPrincipalCharId)
{
	rPrincipalCharId = INVALID_CHARACTERID;

	if (CharWheelTokenIsZero(pToken))
		return AUTH_CHAR_WHEEL_TOKEN_INVALID;
	if (secondaryCharId == 0 || secondaryCharId == INVALID_CHARACTERID)
		return AUTH_CHAR_WHEEL_CHARID_INVALID;

	std::lock_guard<std::mutex> lock(m_mutex);
	ExpireFrozen(GetTickCount64());

	sSESSION* pSession = FindSession(accountId);
	if (pSession == NULL)
		return AUTH_USER_EXIST_IN_CHARACTER_SERVER;
	if (pSession->bFrozen)
		return AUTH_CHAR_WHEEL_PRINCIPAL_OFFLINE;

	sSLOT* pSlot = FindSlotByToken(*pSession, pToken);
	if (pSlot == NULL)
		return AUTH_CHAR_WHEEL_TOKEN_INVALID;
	if (pSlot->bConsumed)
		return AUTH_CHAR_WHEEL_TOKEN_INVALID;
	if (pSlot->secondaryCharId != secondaryCharId)
		return AUTH_CHAR_WHEEL_CHARID_INVALID;
	if (pSlot->secondaryCharId == pSession->principalCharId)
		return AUTH_CHAR_WHEEL_CHARID_INVALID;

	WORD ownCode = CheckAccountOwnsSecondary(accountId, pSession->principalCharId, secondaryCharId);
	if (ownCode != AUTH_SUCCESS)
		return ownCode;

	pSlot->bConsumed = true;
	rPrincipalCharId = pSession->principalCharId;
	return AUTH_SUCCESS;
}

void CCharWheelTokenStore::StoreSecondaryServerProof(ACCOUNTID accountId, CHARACTERID secondaryCharId, const BYTE* pProof, size_t proofSize)
{
	if (pProof == NULL || proofSize == 0)
		return;

	std::lock_guard<std::mutex> lock(m_mutex);
	sSESSION* pSession = FindSession(accountId);
	if (pSession == NULL)
		return;

	sSLOT* pSlot = FindSlotByChar(*pSession, secondaryCharId);
	if (pSlot == NULL)
		return;

	const size_t nCopy = (proofSize < sizeof(pSlot->abyServerProof)) ? proofSize : sizeof(pSlot->abyServerProof);
	memset(pSlot->abyServerProof, 0, sizeof(pSlot->abyServerProof));
	memcpy(pSlot->abyServerProof, pProof, nCopy);
}

bool CCharWheelTokenStore::CopySecondaryServerProof(ACCOUNTID accountId, CHARACTERID secondaryCharId, BYTE* pOut, size_t proofSize)
{
	if (pOut == NULL || proofSize == 0)
		return false;

	memset(pOut, 0, proofSize);

	std::lock_guard<std::mutex> lock(m_mutex);
	sSESSION* pSession = FindSession(accountId);
	if (pSession == NULL)
		return false;

	sSLOT* pSlot = FindSlotByChar(*pSession, secondaryCharId);
	if (pSlot == NULL)
		return false;

	const size_t nCopy = (proofSize < sizeof(pSlot->abyServerProof)) ? proofSize : sizeof(pSlot->abyServerProof);
	memcpy(pOut, pSlot->abyServerProof, nCopy);
	return true;
}

WORD CCharWheelTokenStore::Validate(ACCOUNTID accountId, CHARACTERID principalCharId, CHARACTERID secondaryCharId, const BYTE* pToken)
{
	if (CharWheelTokenIsZero(pToken))
		return AUTH_CHAR_WHEEL_TOKEN_INVALID;

	std::lock_guard<std::mutex> lock(m_mutex);
	ExpireFrozen(GetTickCount64());

	sSESSION* pSession = FindSession(accountId);
	if (pSession == NULL)
		return AUTH_CHAR_WHEEL_PRINCIPAL_OFFLINE;
	if (pSession->principalCharId != principalCharId)
		return AUTH_CHAR_WHEEL_PRINCIPAL_OFFLINE;

	sSLOT* pSlot = FindSlotByChar(*pSession, secondaryCharId);
	if (pSlot == NULL)
		return AUTH_CHAR_WHEEL_CHARID_INVALID;
	if (!CharWheelTokenEquals(pSlot->abyToken, pToken))
		return AUTH_CHAR_WHEEL_TOKEN_INVALID;

	WORD ownCode = CheckAccountOwnsSecondary(accountId, principalCharId, secondaryCharId);
	if (ownCode != AUTH_SUCCESS)
		return ownCode;

	return AUTH_SUCCESS;
}

void CCharWheelTokenStore::Freeze(ACCOUNTID accountId, CHARACTERID principalCharId)
{
	std::lock_guard<std::mutex> lock(m_mutex);
	sSESSION* pSession = FindSession(accountId);
	if (pSession == NULL)
		return;
	if (principalCharId != 0 && pSession->principalCharId != principalCharId)
		return;

	pSession->bFrozen = true;
	pSession->qwFreezeTick = GetTickCount64();
}

void CCharWheelTokenStore::Unfreeze(ACCOUNTID accountId, CHARACTERID principalCharId)
{
	std::lock_guard<std::mutex> lock(m_mutex);
	sSESSION* pSession = FindSession(accountId);
	if (pSession == NULL)
		return;
	if (principalCharId != 0 && pSession->principalCharId != principalCharId)
		return;

	pSession->bFrozen = false;
	pSession->qwFreezeTick = 0;
}

void CCharWheelTokenStore::Revoke(ACCOUNTID accountId)
{
	std::lock_guard<std::mutex> lock(m_mutex);
	m_map_Sessions.erase(accountId);
}

void CCharWheelTokenStore::Tick()
{
	std::lock_guard<std::mutex> lock(m_mutex);
	ExpireFrozen(GetTickCount64());
}

bool CCharWheelTokenStore::HasSession(ACCOUNTID accountId)
{
	std::lock_guard<std::mutex> lock(m_mutex);
	ExpireFrozen(GetTickCount64());
	return FindSession(accountId) != NULL;
}

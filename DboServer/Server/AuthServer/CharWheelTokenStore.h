#pragma once

#include "NtlSharedType.h"
#include "NtlCharWheel.h"
#include "NtlResultCode.h"

#include <unordered_map>
#include <mutex>
#include <stddef.h>

// In-memory wheel tokens. Bound to accountId + principal charId + principal session.
// Issued and validated only by AuthServer. Revoked when the principal session ends.

class CCharWheelTokenStore
{
public:

	CCharWheelTokenStore();

	WORD	CheckAccountOwnsSecondary(ACCOUNTID accountId, CHARACTERID principalCharId, CHARACTERID secondaryCharId);
	WORD	Issue(ACCOUNTID accountId, CHARACTERID principalCharId, CHARACTERID secondaryCharId, BYTE (&rabyToken)[NTL_CHAR_WHEEL_TOKEN_SIZE]);
	WORD	ConsumeForLogin(ACCOUNTID accountId, CHARACTERID secondaryCharId, const BYTE* pToken, CHARACTERID& rPrincipalCharId);
	void	StoreSecondaryServerProof(ACCOUNTID accountId, CHARACTERID secondaryCharId, const BYTE* pProof, size_t proofSize);
	bool	CopySecondaryServerProof(ACCOUNTID accountId, CHARACTERID secondaryCharId, BYTE* pOut, size_t proofSize);
	WORD	Validate(ACCOUNTID accountId, CHARACTERID principalCharId, CHARACTERID secondaryCharId, const BYTE* pToken);
	void	Freeze(ACCOUNTID accountId, CHARACTERID principalCharId);
	void	Unfreeze(ACCOUNTID accountId, CHARACTERID principalCharId);
	void	Revoke(ACCOUNTID accountId);
	void	Tick();

	bool	HasSession(ACCOUNTID accountId);

private:

	struct sSLOT
	{
		CHARACTERID		secondaryCharId;
		BYTE			abyToken[NTL_CHAR_WHEEL_TOKEN_SIZE];
		BYTE			abyServerProof[16];
		bool			bIssued;
		bool			bConsumed;
	};

	struct sSESSION
	{
		ACCOUNTID		accountId;
		CHARACTERID		principalCharId;
		bool			bFrozen;
		ULONGLONG		qwFreezeTick;
		sSLOT			aSlot[NTL_CHAR_WHEEL_MAX_SECONDARY];
	};

	sSESSION*	FindSession(ACCOUNTID accountId);
	sSLOT*		FindSlotByChar(sSESSION& rSession, CHARACTERID secondaryCharId);
	sSLOT*		FindSlotByToken(sSESSION& rSession, const BYTE* pToken);
	sSLOT*		FindFreeSlot(sSESSION& rSession);
	void		ExpireFrozen(ULONGLONG qwNow);

	std::unordered_map<ACCOUNTID, sSESSION>	m_map_Sessions;
	std::mutex								m_mutex;
};

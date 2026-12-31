#pragma once

#include "NtlSharedType.h"

// Character wheel (rueda) phase 1: secondary sessions and token.
// Shared by Auth, Master, Char, Game and the client. See runs\sdk2042\rueda-f1\contrato.md

enum
{
	NTL_CHAR_WHEEL_TOKEN_SIZE			= 64,	// CSPRNG bytes
	NTL_CHAR_WHEEL_MAX_SECONDARY		= 2,	// two secondary sessions
	NTL_CHAR_WHEEL_MAX_SESSIONS			= 3,	// 1 principal + 2 secondary
	NTL_CHAR_WHEEL_FREEZE_MS			= 30000	// network cut: freeze secondaries, then revoke
};

enum eCHAR_WHEEL_REVOKE_REASON
{
	CHAR_WHEEL_REVOKE_CLIENT_CLOSE		= 0,	// principal client closed or process died: close secondaries now
	CHAR_WHEEL_REVOKE_FREEZE_TIMEOUT	= 1,	// principal did not return within 30 s
	CHAR_WHEEL_REVOKE_PRINCIPAL_LOGOUT	= 2		// principal left the game server (lobby / exit)
};

#pragma pack(push, 1)
struct sCHAR_WHEEL_TOKEN
{
	BYTE	abyToken[NTL_CHAR_WHEEL_TOKEN_SIZE];
};
#pragma pack(pop)

inline bool CharWheelTokenEquals(const BYTE* pLeft, const BYTE* pRight)
{
	if (pLeft == NULL || pRight == NULL)
		return false;

	BYTE diff = 0;
	for (int i = 0; i < NTL_CHAR_WHEEL_TOKEN_SIZE; ++i)
		diff = (BYTE)(diff | (pLeft[i] ^ pRight[i]));
	return diff == 0;
}

inline bool CharWheelTokenIsZero(const BYTE* pToken)
{
	if (pToken == NULL)
		return true;

	BYTE acc = 0;
	for (int i = 0; i < NTL_CHAR_WHEEL_TOKEN_SIZE; ++i)
		acc = (BYTE)(acc | pToken[i]);
	return acc == 0;
}

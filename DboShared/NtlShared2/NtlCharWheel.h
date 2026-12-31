#pragma once

#include "NtlSharedType.h"

// Character wheel (rueda) phase 1: secondary sessions and token.
// Shared by Auth, Master, Char, Game and the client. See runs\sdk2042\rueda-f1\contrato.md

enum
{
	NTL_CHAR_WHEEL_TOKEN_SIZE			= 64,	// CSPRNG bytes
	NTL_CHAR_WHEEL_MAX_SECONDARY		= 2,	// two secondary sessions
	NTL_CHAR_WHEEL_MAX_SESSIONS			= 3,	// 1 principal + 2 secondary
	NTL_CHAR_WHEEL_FREEZE_MS			= 30000,	// network cut: freeze secondaries, then revoke
	NTL_CHAR_WHEEL_DEFAULT_HEALER		= 1,
	NTL_CHAR_WHEEL_DEFAULT_TANK			= 2,
	NTL_CHAR_WHEEL_DEFAULT_INVOKE		= 1,
	NTL_CHAR_WHEEL_DEFAULT_CLOSE		= 0
};

const CHARACTERID NTL_CHAR_WHEEL_DEFAULT_HEALER_ID = 0xFFFFFF01;
const CHARACTERID NTL_CHAR_WHEEL_DEFAULT_TANK_ID   = 0xFFFFFF02;

enum eCHAR_WHEEL_DEFAULT_ALLY_REASON
{
	CHAR_WHEEL_DEFAULT_REASON_CLOSED		= 0,
	CHAR_WHEEL_DEFAULT_REASON_OWNER_LEFT	= 1,
	CHAR_WHEEL_DEFAULT_REASON_MAP			= 2,
	CHAR_WHEEL_DEFAULT_REASON_OWNER_DEAD	= 3,
	CHAR_WHEEL_DEFAULT_REASON_ALLY_DEAD		= 4,	// bloque B
	CHAR_WHEEL_DEFAULT_REASON_RESPAWN		= 5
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

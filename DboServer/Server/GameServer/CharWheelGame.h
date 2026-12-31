#pragma once

#include "NtlSingleton.h"
#include "NtlSharedType.h"
#include "NtlSharedDef.h"
#include "NtlCharWheel.h"
#include <map>

class CPlayer;
class CClientSession;
class CNtlPacket;
struct sPC_DATA;

// GameServer side of the character wheel (phase 1).
// Secondaries do not count toward MaxConnection 330, Master 95% = 313, or MAX_PC 3000.
class CCharWheelGame : public CNtlSingleton<CCharWheelGame>
{
public:
	CCharWheelGame();
	virtual ~CCharWheelGame();

	void			TickProcess(DWORD dwNow);

	void			OnPrincipalClosed(CPlayer* pPrincipal, CClientSession* pSession, bool bCleanLeave);
	void			OnSecondaryClosed(CPlayer* pSecondary);
	void			OnPrincipalLeavingLobby(CPlayer* pPrincipal);

	bool			TryReattachFrozenPrincipal(CClientSession* pSession, ACCOUNTID accountId, CHARACTERID charId);

	void			KickSecondaries(ACCOUNTID accountId, CHARACTERID principalCharId, BYTE byReason);
	void			FreezeAccount(ACCOUNTID accountId, CHARACTERID principalCharId);
	void			UnfreezeAccount(ACCOUNTID accountId, CHARACTERID principalCharId);

	void			SetPendingLogin(ACCOUNTID accountId, HOBJECT hHandle);
	CPlayer*		FindPendingLogin(ACCOUNTID accountId);
	void			ClearPendingLogin(ACCOUNTID accountId);

	void			RememberSecondaryEnter(HOBJECT hHandle, ACCOUNTID accountId, CHARACTERID principalCharId, CHARACTERID secondaryCharId, const BYTE* pAuthProof);
	bool			TakeSecondaryEnter(HOBJECT hHandle, ACCOUNTID& accountId, CHARACTERID& principalCharId, CHARACTERID& secondaryCharId, BYTE* pAuthProof);

	void			SendTokenRes(CPlayer* pPrincipal, WORD wResultCode, CHARACTERID secondaryCharId, const BYTE* pToken);
	void			SendEnterSecondaryRes(CClientSession* pSession, CPlayer* pSecondary, WORD wResultCode, const BYTE* pServerProof);

	void			NotifyMasterTokenReq(CPlayer* pPrincipal, CHARACTERID secondaryCharId);
	void			RequestOwnCheck(CPlayer* pPlayer, CHARACTERID secondaryCharId, BYTE byPurpose);
	void			OnOwnCheckRes(HOBJECT hHandle, ACCOUNTID accountId, CHARACTERID principalCharId, CHARACTERID secondaryCharId, BYTE byPurpose, WORD wResultCode);
	void			NotifyMasterValidateReq(CPlayer* pSecondary, const BYTE* pToken);
	void			NotifyMasterRevoke(ACCOUNTID accountId, CHARACTERID principalCharId, BYTE byReason);
	void			NotifyMasterFreeze(ACCOUNTID accountId, CHARACTERID principalCharId);
	void			NotifyMasterUnfreeze(ACCOUNTID accountId, CHARACTERID principalCharId);
	void			NotifyMasterSecondaryEnter(ACCOUNTID accountId, CHARACTERID principalCharId, CHARACTERID secondaryCharId);
	void			NotifyMasterSecondaryLeave(ACCOUNTID accountId, CHARACTERID secondaryCharId);

	bool			IsAccountFrozen(ACCOUNTID accountId) const;

	// D53: place a wheel secondary beside its principal (same world/instance).
	// pPcData is optional: when loading, overwrite saved BD position/world before GU_AVATAR_CHAR_INFO.
	bool			PlaceSecondaryBesideOwner(CPlayer* pSecondary, sPC_DATA* pPcData);

	// El principal cambia de mapa: cada secundaria real inicia el mismo teletransporte.
	void			TeleportSecondariesWithPrincipal(CPlayer* pPrincipal, CNtlVector& destLoc, CNtlVector& destDir, WORLDID worldid, BYTE byTeleType);

	// Seguimiento en el mismo mundo: a >= 35 m, teletransporte real al hueco de 2 m.
	void			TickFollowSecondaries(DWORD dwNow);

private:
	struct sFREEZE
	{
		ACCOUNTID		accountId;
		CHARACTERID		principalCharId;
		DWORD			dwStartTick;
	};

	struct sPENDING_ENTER
	{
		ACCOUNTID		accountId;
		CHARACTERID		principalCharId;
		CHARACTERID		secondaryCharId;
		BYTE			abyAuthProof[NTL_MAX_SIZE_AUTH_KEY];
	};

	std::map<ACCOUNTID, sFREEZE>			m_mapFreeze;
	std::map<ACCOUNTID, HOBJECT>			m_mapPendingLogin;
	std::map<HOBJECT, sPENDING_ENTER>		m_mapPendingEnter;
	std::map<CHARACTERID, DWORD>			m_mapFollowTeleportTick;
};

#define GetCharWheelGame()		CCharWheelGame::GetInstance()
#define g_pCharWheelGame		GetCharWheelGame()

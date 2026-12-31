/******************************************************************************
* File			: CharWheelSession.h
* Abstract		: Character wheel phase 1 on the old C++ client.
*				  One principal session (the login character) plus up to two
*				  secondary sockets in the same process (D67).
*****************************************************************************/

#ifndef __CHAR_WHEEL_SESSION_H__
#define __CHAR_WHEEL_SESSION_H__

#include "NtlClientNet.h"
#include "NtlCharWheel.h"
#include "NtlSharedDef.h"
#include "NtlCSArchitecture.h"
#include "NtlPacketAU.h"

class CNtlNetSender;
class CNtlSob;

enum eCHAR_WHEEL_SLOT_STATE
{
	CHAR_WHEEL_SLOT_EMPTY = 0,
	CHAR_WHEEL_SLOT_WAIT_TOKEN,
	CHAR_WHEEL_SLOT_AUTH_CONNECT,
	CHAR_WHEEL_SLOT_AUTH_CHALLENGE,
	CHAR_WHEEL_SLOT_AUTH_LOGIN,
	CHAR_WHEEL_SLOT_AUTH_DISCONNECT,
	CHAR_WHEEL_SLOT_CHAR_CONNECT,
	CHAR_WHEEL_SLOT_CHAR_LOGIN,
	CHAR_WHEEL_SLOT_CHAR_LOAD,
	CHAR_WHEEL_SLOT_CHAR_WAIT,
	CHAR_WHEEL_SLOT_CHAR_SELECT,
	CHAR_WHEEL_SLOT_GAME_CONNECT,
	CHAR_WHEEL_SLOT_GAME_ENTER,
	CHAR_WHEEL_SLOT_WAIT_AVATAR,
	CHAR_WHEEL_SLOT_ENTERING_WORLD,
	CHAR_WHEEL_SLOT_IN_WORLD,
	CHAR_WHEEL_SLOT_FROZEN,
	CHAR_WHEEL_SLOT_FAILED
};

struct sCHAR_WHEEL_SLOT
{
	eCHAR_WHEEL_SLOT_STATE	eState;
	CHARACTERID				secondaryCharId;
	BYTE					abyToken[NTL_CHAR_WHEEL_TOKEN_SIZE];
	BYTE					abyAuthKey[NTL_MAX_SIZE_AUTH_KEY];
	BYTE					abyExpectedAuthProof[NTL_SIZE_LOGIN_PROOF];
	BYTE					abyExpectedCharProof[NTL_MAX_SIZE_AUTH_KEY];
	BYTE					abyExpectedGameProof[NTL_MAX_SIZE_AUTH_KEY];
	bool					bWaitAuthProof;
	bool					bWaitCharProof;
	bool					bWaitGameProof;
	HSERVER					hAuth;
	HSERVER					hChar;
	HSERVER					hGame;
	CNtlNetSender*			pAuthSender;
	CNtlNetSender*			pCharSender;
	CNtlNetSender*			pGameSender;
	RwChar					chGameIP[NTL_MAX_LENGTH_OF_IP + 1];
	RwUInt16				wGamePort;
	WORD					wLastResult;
	DWORD					dwDeadline;
	DWORD					dwLastFollowTick;
	DWORD					dwLastClientInfoTick;
	HOBJECT					hObject;
	WORLDID					worldId;
	WCHAR					awchStatus[128];
};

class CCharWheelSession
{
public:
	static CCharWheelSession* GetInstance(void);

	CCharWheelSession();
	~CCharWheelSession();

	void	Create(void);
	void	Destroy(void);

	void	RememberMac(const BYTE* pMac);
	void	RememberCharServer(const RwChar* pIP, RwUInt16 wPort, SERVERFARMID farmId);
	void	BindPrincipalWorld(CHARACTERID principalCharId, RwUInt8 byChannel);

	bool	RequestSecondary(int nSlot, CHARACTERID secondaryCharId);
	bool	RequestDefaultAlly(int nSlot, BYTE byTemplate);
	void	CloseSlot(int nSlot);
	void	OnDefaultAllyRes(void* pPacket);
	void	OnDefaultAllyNfy(void* pPacket);
	bool	IsDefaultAllyCharId(CHARACTERID charId) const;
	bool	SlotHasDefaultAlly(int nSlot) const;
	void	CloseAllSecondaries(void);
	void	OnPrincipalGameDisconnect(bool bCleanLeave);
	void	OnPrincipalGameReenter(void);

	void	Update(RwReal fElapsed);
	bool	OnNetworkEvent(HSERVER hServer, int nEvent);
	bool	IsWheelSocket(HSERVER hServer) const;
	bool	HandleRecv(HSERVER hServer, void* pData);
	bool	IsLoginAnswer(HSERVER hServer, WORD wOpCode) const;
	void	CollectSockets(HSERVER* pOut, int nMax, int* pCount) const;

	void	OnPrincipalTokenRes(void* pPacket);

	int		GetActiveSlot(void) const { return m_nActiveSlot; }
	void	SetActiveSlot(int nSlot);
	CHARACTERID GetPrincipalCharId(void) const { return m_principalCharId; }
	CHARACTERID GetSlotCharId(int nSlot) const;
	eCHAR_WHEEL_SLOT_STATE GetSlotState(int nSlot) const;
	const WCHAR* GetSlotStatus(int nSlot) const;
	bool	IsFrozen(void) const { return m_bFrozen; }

	static const float FOLLOW_METERS;		// distancia a partir de la cual empieza a seguir (4 m)
	static const float FOLLOW_SIDE_METERS;	// distancia lateral del hueco de llegada (2 m)
	static const float TELEPORT_METERS;

private:
	sCHAR_WHEEL_SLOT* SlotBySocket(HSERVER hServer, int* pKind);
	void	ResetSlot(sCHAR_WHEEL_SLOT& slot);
	void	FailSlot(sCHAR_WHEEL_SLOT& slot, WORD wCode, const WCHAR* pText);
	void	DisconnectSlotSockets(sCHAR_WHEEL_SLOT& slot);
	void	DisconnectSlotChar(sCHAR_WHEEL_SLOT& slot);
	bool	ConnectSlotAuth(sCHAR_WHEEL_SLOT& slot);
	bool	SendAuthChallenge(sCHAR_WHEEL_SLOT& slot);
	bool	SendAuthWheelProof(sCHAR_WHEEL_SLOT& slot, const sAU_LOGIN_CHALLENGE_RES* pChallenge);
	bool	SendAuthDisconnect(sCHAR_WHEEL_SLOT& slot);
	bool	SendCharWheelLogin(sCHAR_WHEEL_SLOT& slot);
	bool	SendCharLoad(sCHAR_WHEEL_SLOT& slot);
	bool	SendCharWaitCheck(sCHAR_WHEEL_SLOT& slot);
	bool	SendCharSelect(sCHAR_WHEEL_SLOT& slot);
	bool	SendGameEnter(sCHAR_WHEEL_SLOT& slot);
	bool	SendEnterWorld(sCHAR_WHEEL_SLOT& slot);
	bool	SendCharReadyToSpawn(sCHAR_WHEEL_SLOT& slot);
	bool	SendCharTeleportReq(sCHAR_WHEEL_SLOT& slot);
	bool	SendSecondaryClientInfo(sCHAR_WHEEL_SLOT& slot);
	void	TickSecondaryClientInfo(sCHAR_WHEEL_SLOT& slot, DWORD dwNow);
	bool	ProveKeyOnSender(CNtlNetSender* pSender, const BYTE* pAuthKey, BYTE (&rClientProof)[NTL_MAX_SIZE_AUTH_KEY], BYTE (&rServerProof)[NTL_MAX_SIZE_AUTH_KEY]);
	bool	HashPassword(char* pOutHash, int nOutSize);
	void	TickSlot(sCHAR_WHEEL_SLOT& slot, DWORD dwNow);
	void	TickFollow(sCHAR_WHEEL_SLOT& slot, DWORD dwNow);
	CNtlSob* FindPlayerByCharId(CHARACTERID charId);
	bool	SendSecondaryDestMove(sCHAR_WHEEL_SLOT& slot, const RwV3d& vCur, const RwV3d& vDest);

	sCHAR_WHEEL_SLOT	m_aSlot[NTL_CHAR_WHEEL_MAX_SECONDARY];
	BYTE				m_abyMac[DBO_MAX_ADAPTER_ADDRESS_LENGTH];
	RwChar				m_chCharIP[NTL_MAX_LENGTH_OF_IP + 1];
	RwUInt16			m_wCharPort;
	SERVERFARMID		m_farmId;
	CHARACTERID			m_principalCharId;
	RwUInt8				m_byChannel;
	int					m_nActiveSlot;
	int					m_nPendingTokenSlot;
	bool				m_bFrozen;
	DWORD				m_dwFreezeStart;
	bool				m_bCreated;
	bool				m_bDefaultWait[NTL_CHAR_WHEEL_MAX_SECONDARY];
	bool				m_bDefaultSpawned[NTL_CHAR_WHEEL_MAX_SECONDARY];
	BYTE				m_byDefaultTemplate[NTL_CHAR_WHEEL_MAX_SECONDARY];
	HOBJECT				m_hDefaultAlly[NTL_CHAR_WHEEL_MAX_SECONDARY];
	DWORD				m_dwDefaultDeadline[NTL_CHAR_WHEEL_MAX_SECONDARY];
	WCHAR				m_awchDefaultStatus[NTL_CHAR_WHEEL_MAX_SECONDARY][128];
};

#endif

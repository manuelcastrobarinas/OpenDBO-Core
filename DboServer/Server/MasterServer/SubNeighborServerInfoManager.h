#ifndef __SERVER_NEIGHBORSERVERINFOMANAGER_MANAGER__
#define __SERVER_NEIGHBORSERVERINFOMANAGER_MANAGER__

#include "NtlSingleton.h"
#include <set>
#include <map>
#include <unordered_map>

#include "NeighborServerInfoManager.h"
#include "EventableObject.h"
#include "NtlCharWheel.h"


enum eMASTER_ACCOUNT_ONLINE
{
	MASTER_ACCOUNT_OFFLINE					= 0,
	MASTER_ACCOUNT_PRINCIPAL				= 1,
	MASTER_ACCOUNT_SECONDARY_ONLY			= 2,
	MASTER_ACCOUNT_PRINCIPAL_AND_SECONDARY	= 3
};

struct sMASTER_WHEEL_SECONDARY
{
	CHARACTERID			charId;
	SERVERINDEX			charServerIndex;
	SERVERFARMID		serverFarmId;
	SERVERCHANNELID		serverChannelId;
	bool				bOnChar;
	bool				bOnGame;

	sMASTER_WHEEL_SECONDARY()
		: charId(INVALID_CHARACTERID)
		, charServerIndex(INVALID_SERVERINDEX)
		, serverFarmId(INVALID_SERVERFARMID)
		, serverChannelId(INVALID_SERVERCHANNELID)
		, bOnChar(false)
		, bOnGame(false)
	{
	}
};

struct sMASTER_WHEEL_ACCOUNT
{
	ACCOUNTID					accountId;
	CHARACTERID					principalCharId;
	bool						bFrozen;
	DWORD						dwFreezeTick;
	sMASTER_WHEEL_SECONDARY		secondary[NTL_CHAR_WHEEL_MAX_SECONDARY];

	sMASTER_WHEEL_ACCOUNT()
		: accountId(0)
		, principalCharId(INVALID_CHARACTERID)
		, bFrozen(false)
		, dwFreezeTick(0)
	{
	}
};

struct sMASTER_WHEEL_PENDING
{
	ACCOUNTID			accountId;
	CHARACTERID			principalCharId;
	CHARACTERID			secondaryCharId;
	HOBJECT				gameHandle;
	SERVERFARMID		serverFarmId;
	SERVERCHANNELID		serverChannelId;
	BYTE				byFromGame;
};

class CSubNeighborServerInfoManager : public CNeighborServerInfoManager, public EventableObject, public CNtlSingleton<CSubNeighborServerInfoManager>
{

public:
	CSubNeighborServerInfoManager();
	virtual ~CSubNeighborServerInfoManager();

private:

	EventableObjectHolder *		m_pEventHolder;

public:

	void						TickProcess(DWORD dwTickDiff);

	void						UpdateScrambleChannel(BYTE byServerType, SERVERFARMID serverFarmId, SERVERCHANNELID byServerChannelIndex, bool bIsScrambleChannel);

	void						StartEvents();
	void						OnEvent_ServerLoadUpdate();

	/////

//SERVER SESSIONS
private:

	std::map<SERVERINDEX, CAuthServerPassiveSession *>	m_mapAuthServerSession;
	std::map<SERVERINDEX, CCharServerPassiveSession *>	m_mapCharacterServerSession;
	std::map<SERVERINDEX, CChatServerPassiveSession *>	m_mapChatServerSession;
	std::map<_SERVER_PAIR_ID, CGameServerPassiveSession *>	m_mapGameServerSession;

public:

	void						AddAuthServerSession(SERVERINDEX serverIndex, CAuthServerPassiveSession* pSession);
	void						AddCharServerSession(SERVERINDEX serverIndex, CCharServerPassiveSession* pSession);
	void						AddChatServerSession(SERVERINDEX serverIndex, CChatServerPassiveSession* pSession);
	void						AddGameServerSession(_SERVER_PAIR_ID serverPairID, CGameServerPassiveSession* pSession);


// PLAYER
private:

	std::unordered_map<ACCOUNTID, SERVERINDEX> m_map_CharServerPlayers;
	std::unordered_map<ACCOUNTID, _SERVER_PAIR_ID> m_map_GameServerPlayers; //for gameservers

	// rueda fase 1: hasta 3 sesiones por cuenta (1 principal + 2 secundarias)
	std::unordered_map<ACCOUNTID, sMASTER_WHEEL_ACCOUNT> m_map_WheelAccounts;
	std::map<std::pair<ACCOUNTID, CHARACTERID>, sAUTHINFO*> m_map_SecondaryAuthKeys;
	std::map<std::pair<ACCOUNTID, CHARACTERID>, sMASTER_WHEEL_PENDING> m_map_PendingToken;
	std::map<std::pair<ACCOUNTID, CHARACTERID>, sMASTER_WHEEL_PENDING> m_map_PendingValidate;

	sMASTER_WHEEL_ACCOUNT*		GetOrCreateWheelAccount(ACCOUNTID AccID);
	sMASTER_WHEEL_ACCOUNT*		FindWheelAccount(ACCOUNTID AccID);
	sMASTER_WHEEL_SECONDARY*	FindSecondarySlot(sMASTER_WHEEL_ACCOUNT* pAccount, CHARACTERID secondaryCharId);
	sMASTER_WHEEL_SECONDARY*	FindFreeSecondarySlot(sMASTER_WHEEL_ACCOUNT* pAccount);
	int							CountOnlineSecondaries(const sMASTER_WHEEL_ACCOUNT* pAccount) const;
	void						ClearSecondarySlot(sMASTER_WHEEL_SECONDARY* pSlot);
	void						ClearSecondaryAuthKeys(ACCOUNTID AccID);
	void						ProcessWheelFreezeTimeouts();
	void						BroadcastWheelKick(ACCOUNTID AccID, CHARACTERID principalCharId, BYTE byReason);
	void						BroadcastWheelFreeze(ACCOUNTID AccID, CHARACTERID principalCharId, bool bFreeze);

public:

	void						AddPlayerGameServer(ACCOUNTID AccID, SERVERFARMID serverfarm, SERVERCHANNELID channel);
	void						AddPlayerCharServer(ACCOUNTID AccID, SERVERINDEX serverIndex);
	// removes the account only when it is registered on that char server; false when it is not
	bool						RemovePlayerCharServer(ACCOUNTID AccID, SERVERINDEX serverIndex);

	void						RemoveAllPlayerFromCharServer(SERVERINDEX serverIndex);
	void						RemoveAllPlayerFromGameServer(_SERVER_PAIR_ID serverPairID);

	void						DelPlayer(ACCOUNTID AccID, bool bIsGameServer, SERVERFARMID serverfarmId = INVALID_SERVERFARMID, SERVERCHANNELID channelId = INVALID_SERVERCHANNELID);
	bool						IsPlayerOnline(ACCOUNTID AccID);
	BYTE						QueryAccountOnlineState(ACCOUNTID AccID);
	bool						IsPrincipalOnline(ACCOUNTID AccID);
	bool						IsSecondaryOnline(ACCOUNTID AccID, CHARACTERID secondaryCharId);
	int							GetSecondaryOnlineCount(ACCOUNTID AccID);
	int							GetSecondaryOnlineCountTotal();

	void						PrintOnlinePlayers();

	int							GetPlayerInCharServer(SERVERINDEX serverIndex = INVALID_SERVERINDEX);
	int							GetPlayerInGameServer(SERVERCHANNELID byChannel = INVALID_SERVERCHANNELID);

	// rueda: claves de autenticacion distintas por secundaria (no pisan m_mapAuthKeys del principal)
	bool						GenerateSecondaryAuthKey(ACCOUNTID AccID, CHARACTERID secondaryCharId, BYTE* pvAuthKey);
	bool						CheckSecondaryAuthKey(const BYTE (&proof)[NTL_MAX_SIZE_AUTH_KEY], ACCOUNTID AccID, CHARACTERID secondaryCharId, const BYTE (&channel)[NTL_SIZE_CHANNEL_BINDING], BYTE (&rabyServerProof)[NTL_MAX_SIZE_AUTH_KEY]);

	WORD						AdmitSecondaryLogin(ACCOUNTID AccID, CHARACTERID principalCharId, CHARACTERID secondaryCharId, const BYTE* pWheelToken);
	bool						AddSecondaryCharServer(ACCOUNTID AccID, CHARACTERID secondaryCharId, SERVERINDEX serverIndex);
	bool						RemoveSecondaryCharServer(ACCOUNTID AccID, CHARACTERID secondaryCharId, SERVERINDEX serverIndex);
	bool						AddSecondaryGameServer(ACCOUNTID AccID, CHARACTERID principalCharId, CHARACTERID secondaryCharId, SERVERFARMID serverfarm, SERVERCHANNELID channel);
	bool						RemoveSecondaryGameServer(ACCOUNTID AccID, CHARACTERID secondaryCharId);

	void						RememberPendingToken(const sMASTER_WHEEL_PENDING& pending);
	bool						TakePendingToken(ACCOUNTID AccID, CHARACTERID secondaryCharId, sMASTER_WHEEL_PENDING& outPending);
	void						RememberPendingValidate(const sMASTER_WHEEL_PENDING& pending);
	bool						TakePendingValidate(ACCOUNTID AccID, CHARACTERID secondaryCharId, sMASTER_WHEEL_PENDING& outPending);

	void						FreezeWheelAccount(ACCOUNTID AccID, CHARACTERID principalCharId);
	void						UnfreezeWheelAccount(ACCOUNTID AccID, CHARACTERID principalCharId);
	void						RevokeWheelAccount(ACCOUNTID AccID, CHARACTERID principalCharId, BYTE byReason);
	void						SetPrincipalCharId(ACCOUNTID AccID, CHARACTERID principalCharId);
	CHARACTERID					GetPrincipalCharId(ACCOUNTID AccID);


//
public:

	void						SendToServer(BYTE byServerType, SERVERINDEX serverIndex, SERVERFARMID serverFarmID, SERVERCHANNELID serverChannelID, CNtlPacket* pPacket);
	void						BroadcastServer(BYTE byServerType, CNtlPacket* pPacket, SERVERINDEX exceptServerIndex = INVALID_SERVERINDEX, SERVERFARMID excepServerFarmID = INVALID_SERVERFARMID);
	void						BroadcastFarmServer(BYTE byServerType, SERVERFARMID serverFarmID, SERVERCHANNELID exceptionChannelID, CNtlPacket* pPacket);

	virtual bool				OnServerTurnedOn(sDBO_SERVER_INFO *pServerInfo);
	virtual bool				OnServerTurnedOff(sDBO_SERVER_INFO *pServerInfo);

	void						UpdatePlayerCount(BYTE byServerType, SERVERINDEX serverIndex, SERVERFARMID serverFarmID, SERVERCHANNELID serverChannelID, bool bPlus, DWORD dwCount);

};

#define GetServerManager()		CSubNeighborServerInfoManager::GetInstance()
#define g_pSrvMgr				GetServerManager()

#endif

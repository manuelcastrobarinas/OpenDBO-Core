#pragma once

#include "NtlSfx.h"
#include "NtlSharedDef.h"
#include "NtlServer.h"

#include "GameSessionFactory.h"
#include "NtlSharedWeather.h"
#include <atomic>


class CChatServerSession;
class CMasterServerSession;
class CQueryServerSession;
class CGameProcessor;
class CGameMain;
class CGameData;
class CActionPatternSystem;


class CGameServer : public CNtlServerApp
{

public:

	CGameServer();
	virtual ~CGameServer();

private:

	DWORD			m_dwCurTickCount;
	DWORD			m_dwLastTimePerformanceLogged;
	DWORD			m_dwLastTimeLoadReported;
	DWORD			m_dwLastTimeMemoryUseLogged;

	time_t			m_tmCurrentTime;

public:

	virtual int		OnInitApp();
	virtual int		OnAppStart();
	virtual int		OnCreate();

	virtual int		OnConfiguration(const char * lpszConfigFile);
	virtual BOOL	OnCommandInput(std::string& sCmd);

	virtual void	Run();

private:

	void			Init();
	void			Destroy();

private:

	void			DoUpdatePerformanceLog(DWORD dwNow);
	void			DoReportLoad(DWORD dwNow);
	void			DoUpdateMemoryUseLog(DWORD dwNow);

public:

	inline DWORD			GetCurTickCount() { return m_dwCurTickCount; }
	inline time_t			GetTime()			{ return m_tmCurrentTime; }

	BOOL			IsTestServer()					{ return m_config.bTestServer; }

	CNtlString		GetConfigChatServerIP()			{ return m_config.strChatServerIP; }
	WORD			GetConfigChatServerPort()		{ return m_config.wChatServerPort; }
	CNtlString		GetConfigCharServerIP()			{ return m_config.strCharServerIP; }
	WORD			GetConfigCharServerPort()		{ return m_config.wCharServerPort; }

	CNtlString		GetLogPath()					{ return m_config.strLogPath; }
	CNtlString		GetTsPath()						{ return m_config.strTsPath; }

	SERVERCHANNELID	GetGsChannel()	{ return m_config.byChannel; }
	SERVERFARMID	GetGsServerId()	{ return m_config.byServerID; }

	BYTE			GetPlayerMaxLevel()		{ return m_config.MaxLevel; }
	int				GetSoloExpRate()		{ return m_config.SoloExpRate; }
	int				GetPartyExpRate()		{ return m_config.PartyExpRate; }
	int				GetItemDropRate()		{ return m_config.ItemDropRate; }
	int				GetZeniDropRate()		{ return m_config.ZeniDropRate; }
	int				GetZeniBonusRate()		{ return m_config.ZeniBonusRate; }
	int				GetZeniPartyBonusRate() { return m_config.ZeniPartyBonusRate; }
	int				GetQuestMoneyRate()		{ return m_config.QuestMoneyRate; }
	int				GetQuestExpRate()		{ return m_config.QuestExpRate; }

	bool			IsMonsterTargetFallbackEnabled() { return m_bMonsterTargetFallback; }

	// Phase 1 loop switches ([FEATURES], all optional: a missing key keeps the behaviour from before phase 1).
	bool			IsGmPacketTraceEnabled() const	{ return m_bGmPacketTrace; }
	int				GetLoopEventWait() const		{ return m_nLoopEventWait; }
	int				GetQueryDownPolicy() const		{ return m_nQueryDownPolicy; }

	// QueryServer link ([FEATURES] QueryDownPolicy). The Query connector never reconnects (OnAppStart), so a lost
	// link lasts until this process is restarted.
	bool			IsQueryDown() const				{ return m_bQueryDown.load(); }
	bool			IsQueryDownRejecting() const	{ return m_nQueryDownPolicy >= 1 && m_bQueryDown.load(); }
	void			OnQueryServerConnected();
	void			OnQueryServerLost(const char * pszReason);
	void			NoteQueryRefusedEnter()			{ ++m_nQueryRefusedEnters; }
	void			PrintQueryLinkStatus();

	// Hides CNtlServerApp::SendTo with the same result. With QueryDownPolicy >= 1 it also counts what the game
	// tries to send to a QueryServer that is not there (NoteQueryDrop), which used to be dropped without a trace.
	int				SendTo(CNtlSession * pSession, CNtlPacket * pPacket)
	{
		if (pSession == NULL && m_nQueryDownPolicy >= 1)
			NoteQueryDrop(pPacket);
		return CNtlServerApp::SendTo(pSession, pPacket);
	}

	inline bool		IsDojoChannel() { return m_config.byChannel == DOJO_CHANNEL_INDEX; }
	std::string		m_strNaviBackend;				// [Navigator] Backend=pathengine|detour|shadow (empty = pathengine)
	std::string		m_strNaviBackendOverride;		// [Navigator] BackendOverride=1:detour,2:pathengine (empty = none)
	std::string		m_strNaviDetourDataPath;		// [Navigator] DetourDataPath (empty = <DataPath>/../path_navi_detour)
	DWORD			m_dwNaviSelfTest = 0;			// [Navigator] SelfTest: N random queries per detour/shadow world after loading (0 = off)
	DWORD			m_dwNaviPreload = 0;			// [Navigator] Preload: 0 lazy (as before), 1 non-dynamic worlds, 2 every world (Detour data only)
	DWORD			m_dwNaviShadowSampleRate = 100;	// [Navigator] ShadowSampleRate: compare 1 of every N calls in shadow mode
	std::string		m_strNaviShadowLogPath;		// [Navigator] ShadowLogPath (empty = ./logs/navi_shadow.log)


	CActionPatternSystem*			GetActionPatternSystem() { return m_pActionPatternSystem; }
	CGameData*						GetGameData() { return m_pGameData; }
	CGameMain*						GetGameMain() { return m_pGameMain; }
	CGameProcessor*					GetGameProcessor() { return m_pGameProcessor; }

	CNtlLog*						GetLog() { return &m_log; }



public:
	sGAME_SERVERCONFIG			m_config;
	bool						m_bMonsterTargetFallback = false;	// [GAMECONFIG] MonsterTargetFallback
	bool						m_bGmPacketTrace = true;			// [FEATURES] GmPacketTrace
	int							m_nLoopEventWait = 0;				// [FEATURES] LoopEventWait
	int							m_nQueryDownPolicy = 0;				// [FEATURES] QueryDownPolicy

private:

	void			NoteQueryDrop(CNtlPacket * pPacket);
	void			DoQueryLinkWatch(DWORD dwNow);

	std::atomic<bool>			m_bQueryDown{ false };			// link lost, or never made
	bool						m_bQueryDownHandled = false;	// main loop already closed the channel (policy 2)
	time_t						m_tmQueryDownSince = 0;
	DWORD						m_dwQueryNullSince = 0;			// main loop: first time the session was seen NULL
	DWORD						m_dwQueryLastSummary = 0;
	std::atomic<unsigned int>	m_nQueryDropTotal{ 0 };			// GQ packets not delivered
	std::atomic<unsigned int>	m_nQueryDropLastOpCode{ 0 };
	std::atomic<unsigned int>	m_nQueryRefusedEnters{ 0 };		// UG_GAME_ENTER_REQ answered with GAME_SERVER_LOCKED
	unsigned int				m_nQueryDropReported = 0;
	unsigned int				m_nQueryRefusedReported = 0;

private:

	CNtlLog  					m_log;

private:

	CChatServerSession *		m_pChatServerSession;
	CMasterServerSession *		m_pMasterServerSession;
	CQueryServerSession *		m_pQueryServerSession;

private:

	CNtlConnector				m_serverChatConnector;
	CNtlConnector				m_serverQueryConnector;
	CNtlConnector				m_serverMasterConnector;
	CNtlAcceptor				m_clientAcceptor;

private:

	CGameProcessor*				m_pGameProcessor;
	CGameMain *					m_pGameMain;
	CGameData *					m_pGameData;
	CActionPatternSystem *		m_pActionPatternSystem;

	NtlSharedWeather::Policy	m_sharedWeather;

public:

	const NtlSharedWeather::Policy& GetSharedWeather() const { return m_sharedWeather; }


	CChatServerSession* GetChatServerSession() { return m_pChatServerSession; }
	void SetChatServerSession(CChatServerSession * pServerSession)
	{
		m_pChatServerSession = pServerSession;
	}

	CQueryServerSession* GetQueryServerSession() { return m_pQueryServerSession; }
	void SetQueryServerSession(CQueryServerSession * pServerSession)
	{
		m_pQueryServerSession = pServerSession;
	}

	CNtlConnector*		GetMasterServerConnector() { return &m_serverMasterConnector; }

	CMasterServerSession* GetMasterServerSession() { return m_pMasterServerSession; }
	void SetMasterServerSession(CMasterServerSession * pServerSession)
	{
		m_pMasterServerSession = pServerSession;
	}

};


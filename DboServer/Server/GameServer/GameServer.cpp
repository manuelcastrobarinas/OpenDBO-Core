#include "stdafx.h"
#include "TickStats.h"
#include "GameServer.h"
#include "NtlRandom.h"

#include "SubNeighborServerInfoManager.h"
#include "EventMgr.h"

#include "ItemManager.h"
#include "freebattle.h"
#include "trade.h"
#include "Party.h"
#include "DungeonManager.h"
#include "TriggerManager.h"
#include "ObjectManager.h"
#include "privateshop.h"
#include "RankBattle.h"
#include "PartyMatching.h"
#include "ShenronManager.h"
#include "DojoManager.h"
#include "Guild.h"

#include "GameProcessor.h"
#include "GameData.h"
#include "GameMain.h"
#include "ActionPatternSystem.h"
#include "ug_opcodes.h"
#include "qg_opcodes.h"
#include "tg_opcodes.h"
#include "mg_opcodes.h"
#include "ScriptAlgoObjectManager.h"
#include "ChipFusionPolicy.h"
#include "DynamicFieldSystemEvent.h"
#include "DragonballHunt.h"
#include "DragonballScramble.h"
#include "DojoWar.h"
#include "BudokaiManager.h"
#include "ExpEvent.h"
#include "BusSystem.h"
#include "scsManager.h"
#include "HoneyBeeEvent.h"
#include "FairyEvent.h"
#include "MasterServerSession.h"
#include "QueryServerSession.h"
#include "NtlPacketGQ.h"
#include "NtlPacketGM.h"
#include "NtlPacketUtil.h"
#include "CharWheelGame.h"
#include "DefaultAllyGame.h"
#include "NtlCharWheel.h"



CGameServer::CGameServer()
{
	Init();
}


CGameServer::~CGameServer()
{
	Destroy();
}



int CGameServer::OnInitApp()
{
	m_tmCurrentTime = time(NULL);
	NtlRandInit(m_tmCurrentTime);

	m_nMaxSessionCount = m_config.nMaxConnection * NTL_CHAR_WHEEL_MAX_SESSIONS + 3;
	
	m_dwCurTickCount = 0;

	NTL_PRINT(PRINT_APP, "Init Session Factory ");
	m_pSessionFactory = new CGameSessionFactory;

	NTL_PRINT(PRINT_APP, "Init Timed-Event Manager");
	EventMgr* m_pEventMgr = new EventMgr;
	UNREFERENCED_PARAMETER(m_pEventMgr);

	NTL_PRINT(PRINT_APP, "Create Neighborserverinfomanager");
	CSubNeighborServerInfoManager* m_pNeighborServerInfoManager = new CSubNeighborServerInfoManager;
	UNREFERENCED_PARAMETER(m_pNeighborServerInfoManager);

	CScriptAlgoObjectManager* pScriptAlgoMgr = new CScriptAlgoObjectManager;
	UNREFERENCED_PARAMETER(pScriptAlgoMgr);

	NTL_PRINT(PRINT_APP, "Create Game Data");
	m_pGameData = new CGameData;
	m_pGameData->Create(0);

	NTL_PRINT(PRINT_APP, "Create Game Main");
	m_pGameMain = new CGameMain;
	m_pGameMain->Create(m_pGameData);

	NTL_PRINT(PRINT_APP, "Create Game Processor");
	m_pGameProcessor = new CGameProcessor;
	m_pGameProcessor->Create(100, m_pGameMain);

	NTL_PRINT(PRINT_APP, "Create Actionpatter System");
	m_pActionPatternSystem = new CActionPatternSystem;
	m_pActionPatternSystem->Create();

	NTL_PRINT(PRINT_APP,"Init Trigger Manager");
	CTriggerManager* trigger_manager = new CTriggerManager;
	trigger_manager->Init(m_config.bLoadTriggersEnc);

	NTL_PRINT(PRINT_APP,"Init Trade Manager ");
	CTradeManager* trade_manager = new CTradeManager;
	UNREFERENCED_PARAMETER(trade_manager);

	NTL_PRINT(PRINT_APP,"Init Dungeon Manager ");
	CDungeonManager* dungeon_manager = new CDungeonManager;
	UNREFERENCED_PARAMETER(dungeon_manager);

	NTL_PRINT(PRINT_APP, "Init Guild System");
	CGuildManager* guild = new CGuildManager;
	UNREFERENCED_PARAMETER(guild);

	NTL_PRINT(PRINT_APP, "Init Char Wheel Game");
	CCharWheelGame* pCharWheelGame = new CCharWheelGame;
	UNREFERENCED_PARAMETER(pCharWheelGame);

	NTL_PRINT(PRINT_APP, "Init Default Ally Game");
	CDefaultAllyGame* pDefaultAllyGame = new CDefaultAllyGame;
	UNREFERENCED_PARAMETER(pDefaultAllyGame);

	NTL_PRINT(PRINT_APP,"Init Party Manager ");
	CPartyManager* party_manager = new CPartyManager;
	UNREFERENCED_PARAMETER(party_manager);

	NTL_PRINT(PRINT_APP,"Init Item Manager ");
	CItemManager* item_manager = new CItemManager;
	UNREFERENCED_PARAMETER(item_manager);

	NTL_PRINT(PRINT_APP,"Init Free Battle Manager ");
	CFreeBattleManager* freebattle_manager = new CFreeBattleManager;
	UNREFERENCED_PARAMETER(freebattle_manager);

	NTL_PRINT(PRINT_APP, "Init Private shop Manager ");
	CShopManager* privateshop_manager = new CShopManager;
	UNREFERENCED_PARAMETER(privateshop_manager);

	NTL_PRINT(PRINT_APP, "Init Rank Battle Manager ");
	CRankbattle* rankbattle_manager = new CRankbattle;
	UNREFERENCED_PARAMETER(rankbattle_manager);

	NTL_PRINT(PRINT_APP, "Init Party Matching");
	CPartyMatching* partymatching_manager = new CPartyMatching;
	UNREFERENCED_PARAMETER(partymatching_manager);

	NTL_PRINT(PRINT_APP, "Init Shenron Manager");
	CShenronManager* shenron_manager = new CShenronManager;
	UNREFERENCED_PARAMETER(shenron_manager);

	NTL_PRINT(PRINT_APP, "Prepare Opcodes System");
	CUG_Opcodes* cUG_opcodes = new CUG_Opcodes;
	UNREFERENCED_PARAMETER(cUG_opcodes);
	CQG_Opcodes* cQG_opcodes = new CQG_Opcodes;
	UNREFERENCED_PARAMETER(cQG_opcodes);
	CTG_Opcodes* cTG_opcodes = new CTG_Opcodes;
	UNREFERENCED_PARAMETER(cTG_opcodes);
	CMG_Opcodes* cMG_opcodes = new CMG_Opcodes;
	UNREFERENCED_PARAMETER(cMG_opcodes);

	CDynamicFieldSystemEvent* pDynEvent = new CDynamicFieldSystemEvent;
	UNREFERENCED_PARAMETER(pDynEvent);

	NTL_PRINT(PRINT_APP, "Prepare DragonballHunt Event System");
	CDragonballHunt* pDragonballHunt = new CDragonballHunt;
	UNREFERENCED_PARAMETER(pDragonballHunt);

	NTL_PRINT(PRINT_APP, "Prepare DragonballScramble Event System");
	CDragonballScramble* pDragonballScramble = new CDragonballScramble;
	UNREFERENCED_PARAMETER(pDragonballScramble);

	NTL_PRINT(PRINT_APP, "Prepare DojoWar System");
	CDojoWar* pDojoWar = new CDojoWar;
	UNREFERENCED_PARAMETER(pDojoWar);

	NTL_PRINT(PRINT_APP, "Exp Event System");
	CExpEvent* pExpEvent = new CExpEvent;
	UNREFERENCED_PARAMETER(pExpEvent);

	NTL_PRINT(PRINT_APP, "Bus System");
	CBusSystem* pBusSystem = new CBusSystem;
	UNREFERENCED_PARAMETER(pBusSystem);

	NTL_PRINT(PRINT_APP, "SCS System");
	CScsManager* pScs = new CScsManager;
	UNREFERENCED_PARAMETER(pScs);

	NTL_PRINT(PRINT_APP, "HoneyBee System");
	CHoneyBeeEvent* pHoneyBee = new CHoneyBeeEvent;
	UNREFERENCED_PARAMETER(pScs);

	NTL_PRINT(PRINT_APP, "Fairy System");
	CFairyEvent* pFairy = new CFairyEvent;
	UNREFERENCED_PARAMETER(pFairy);

	if (!m_pGameMain->PrepareWorldAndObject())
	{
		NTL_PRINT(PRINT_APP, "m_pGameMain->PrepareWorldAndObject() == FALSE");
		return NTL_FAIL;
	}

	return NTL_SUCCESS;
}

int CGameServer::OnAppStart()
{
	NTL_PRINT(PRINT_APP, "Init Dojo Manager");
	CDojoManager* dojo_manager = new CDojoManager;
	UNREFERENCED_PARAMETER(dojo_manager);

	NTL_PRINT(PRINT_APP, "Prepare Budokai System");
	CBudokaiManager* pBudokaiManager = new CBudokaiManager;
	UNREFERENCED_PARAMETER(pBudokaiManager);

	int rc = NTL_SUCCESS;

	const int nSocketCap = m_config.nMaxConnection * NTL_CHAR_WHEEL_MAX_SESSIONS; // 330 principals * 3 sessions; logical cap stays 330
	rc = m_clientAcceptor.Create(m_config.strClientAcceptAddr.c_str(), m_config.wClientAcceptPort, 1, m_config.wClientAcceptPort, SESSION_CLIENT, nSocketCap, nSocketCap, nSocketCap, nSocketCap);
	if (NTL_SUCCESS != rc)
		return rc;
	rc = m_network.Associate(&m_clientAcceptor, true);
	if (NTL_SUCCESS != rc)
		return rc;

	//Connect chat server
	rc = m_serverChatConnector.Create(m_config.strChatServerConAddr.c_str(), m_config.wChatServerConPort, SESSION_SERVER_CON_CHAT, 1000);
	if (NTL_SUCCESS != rc)
		return rc;
	rc = m_network.Associate(&m_serverChatConnector, true);
	if (NTL_SUCCESS != rc)
		return rc;

	//Query server connector
	rc = m_serverQueryConnector.Create(m_config.strQueryServerIP.c_str(), m_config.wQueryServerPort, SESSION_SERVER_CON_QUERY_GAME, INVALID_DWORD, INVALID_DWORD); //dont try to reconnect. Server will shut down once dc
	if (NTL_SUCCESS != rc)
		return rc;
	rc = m_network.Associate(&m_serverQueryConnector, true);
	if (NTL_SUCCESS != rc)
		return rc;

	//Connect master server
	rc = m_serverMasterConnector.Create(m_config.strMasterServerIP.c_str(), m_config.wMasterServerPort, SESSION_SERVER_CON_GAME_TO_MASTER, INVALID_DWORD, INVALID_DWORD); //dont try to reconnect. Server will shut down once dc
	if (NTL_SUCCESS != rc)
		return rc;
	rc = m_network.Associate(&m_serverMasterConnector, true);
	if (NTL_SUCCESS != rc)
		return rc;


	NTL_PRINT(PRINT_APP, "GAME SERVER READY ");

	return NTL_SUCCESS;
}


int CGameServer::OnCreate()
{
	return NTL_SUCCESS;
}


void CGameServer::Run()
{
	DWORD dwNow, dwLastLoop = 0;

	// The counter frequency is fixed while the system runs: read it once, not on every pass.
	LARGE_INTEGER m_freq;
	QueryPerformanceFrequency(&m_freq);

	// [FEATURES] LoopEventWait: a packet posted to the game queue wakes this thread.
	if (m_nLoopEventWait > 0)
		m_pGameProcessor->SetWakeThread(GetThread());

	while (true)
	{
		LARGE_INTEGER rStart, rEnd, rLoadReport, rMemoryUsage;

		QueryPerformanceCounter(&rStart);

		dwNow = GetTickCount();
		m_dwCurTickCount = dwNow;
		m_tmCurrentTime = time(NULL);

	//	DoUpdatePerformanceLog(dwNow); //requires too much time
		DoReportLoad(dwNow);
		DoQueryLinkWatch(dwNow);
		QueryPerformanceCounter(&rLoadReport);

		DoUpdateMemoryUseLog( dwNow);
		QueryPerformanceCounter(&rMemoryUsage);

		if(GetMasterServerSession())		//master server is the last one we connect.. So only loop when we are connected to master server
			m_pGameProcessor->Run(dwNow);

		dwLastLoop = GetTickCount();
		QueryPerformanceCounter(&rEnd);

		float fDur = ((float)(rEnd.QuadPart - rStart.QuadPart)) * 1000.f / ((float)m_freq.QuadPart);

		if (fDur > 200.f)
		{
			NTL_PRINT(PRINT_APP, "dwLastLoop %u - m_dwCurTickCount %u = %u > 200.", dwLastLoop, m_dwCurTickCount, dwLastLoop - m_dwCurTickCount);
			ERR_LOG(LOG_SYSTEM, "MainLoop: Total %f, LoadReport %f, MemoryUsage %f, GameProcess %f",
				fDur,
				((float)(rLoadReport.QuadPart - rStart.QuadPart)) * 1000.f / ((float)m_freq.QuadPart),
				((float)(rMemoryUsage.QuadPart - rLoadReport.QuadPart)) * 1000.f / ((float)m_freq.QuadPart),
				((float)(rEnd.QuadPart - rMemoryUsage.QuadPart)) * 1000.f / ((float)m_freq.QuadPart)
			);
		}

		// [FEATURES] LoopEventWait. 0 = fixed 1 ms, as before. Otherwise sleep until the next tick or timed
		// event, or until a packet arrives (CGameProcessor::GetLoopWaitMs).
		if (m_nLoopEventWait <= 0)
			Wait(1);
		else
			Wait(m_pGameProcessor->GetLoopWaitMs(m_nLoopEventWait, dwLastLoop));
	}

	ERR_LOG(LOG_SYSTEM, "CGameServer::Run(): IsRunnable() == false");
}


int	CGameServer::OnConfiguration(const char * lpszConfigFile)
{
	CNtlIniFile file;
	int rc = file.Create(lpszConfigFile);
	if (NTL_SUCCESS != rc)
		return rc;

	if (!file.Read("Game Server", "Address", m_config.strClientAcceptAddr))
	{
		return NTL_ERR_SYS_CONFIG_FILE_READ_FAIL;
	}
	if (!file.Read("Game Server", "PublicAddress", m_config.strPublicClientAcceptAddr))
	{
		return NTL_ERR_SYS_CONFIG_FILE_READ_FAIL;
	}
	if (!file.Read("Game Server", "Port", m_config.wClientAcceptPort))
	{
		return NTL_ERR_SYS_CONFIG_FILE_READ_FAIL;
	}
	if (!file.Read("Game Server", "ServerID", m_config.byServerID))
	{
		return NTL_ERR_SYS_CONFIG_FILE_READ_FAIL;
	}
	if (!file.Read("Game Server", "Channel", m_config.byChannel))
	{
		return NTL_ERR_SYS_CONFIG_FILE_READ_FAIL;
	}
	if (!file.Read("Game Server", "Servername", m_config.ServerName))
	{
		return NTL_ERR_SYS_CONFIG_FILE_READ_FAIL;
	}
	file.Read("Game Server", "Channelname", m_config.ChannelName);
	


	//CONNECT CHAT SERVER
	if (!file.Read("Chat Connect", "Address", m_config.strChatServerIP))
	{
		return NTL_ERR_SYS_CONFIG_FILE_READ_FAIL;
	}
	if (!file.Read("Chat Connect", "Port", m_config.wChatServerPort))
	{
		return NTL_ERR_SYS_CONFIG_FILE_READ_FAIL;
	}
	if (!file.Read("Chat Connect", "ServerConAddr", m_config.strChatServerConAddr))
	{
		return NTL_ERR_SYS_CONFIG_FILE_READ_FAIL;
	}
	if (!file.Read("Chat Connect", "ServerConPort", m_config.wChatServerConPort))
	{
		return NTL_ERR_SYS_CONFIG_FILE_READ_FAIL;
	}

	//CONNECT MASTER SERVER
	if (!file.Read("Master Connect", "Address", m_config.strMasterServerIP))
	{
		return NTL_ERR_SYS_CONFIG_FILE_READ_FAIL;
	}
	if (!file.Read("Master Connect", "Port", m_config.wMasterServerPort))
	{
		return NTL_ERR_SYS_CONFIG_FILE_READ_FAIL;
	}


	if (!file.Read("Query Connect", "Address", m_config.strQueryServerIP))
	{
		return NTL_ERR_SYS_CONFIG_FILE_READ_FAIL;
	}
	if (!file.Read("Query Connect", "Port", m_config.wQueryServerPort))
	{
		return NTL_ERR_SYS_CONFIG_FILE_READ_FAIL;
	}

	// CONFIG
	if (!file.Read("CONFIG", "MaxConnection", m_config.nMaxConnection))
	{
		return NTL_ERR_SYS_CONFIG_FILE_READ_FAIL;
	}

	// TABLES
	if (!file.Read("TABLE", "LoadTableFormat", m_config.LoadTableFormat))
	{
		return NTL_ERR_SYS_CONFIG_FILE_READ_FAIL;
	}
	if (!file.Read("TABLE", "Path", m_config.TablePath))
	{
		return NTL_ERR_SYS_CONFIG_FILE_READ_FAIL;
	}

	//SETTINGS
	if (!file.Read("SETTINGS", "TestServer", m_config.bTestServer))
		return NTL_ERR_SYS_CONFIG_FILE_READ_FAIL;
	if (!file.Read("SETTINGS", "LoadTriggersEnc", m_config.bLoadTriggersEnc))
		return NTL_ERR_SYS_CONFIG_FILE_READ_FAIL;
	if (!file.Read("SETTINGS", "LogPath", m_config.strLogPath))
		return NTL_ERR_SYS_CONFIG_FILE_READ_FAIL;
	if (!file.Read("SETTINGS", "TsPath", m_config.strTsPath))
		return NTL_ERR_SYS_CONFIG_FILE_READ_FAIL;


	if (!file.Read("Play Script", "DataPath", m_config.strPlayScriptPath))
		return NTL_ERR_SYS_CONFIG_FILE_READ_FAIL;

	if (!file.Read("AI Script", "DataPath", m_config.strAIScriptPath))
		return NTL_ERR_SYS_CONFIG_FILE_READ_FAIL;

	if (!file.Read("World Play Script", "DataPath", m_config.strWorldPlayScriptPath))
		return NTL_ERR_SYS_CONFIG_FILE_READ_FAIL;

	if (!file.Read("Time Quest Script", "DataPath", m_config.strTimeQuestScriptPath))
		return NTL_ERR_SYS_CONFIG_FILE_READ_FAIL;


	//GRAPHIC
	if (!file.Read("Graphic Data", "CharacterDataBinaryPath", m_config.m_strGraphicCharacterDataPath))
		return NTL_ERR_SYS_CONFIG_FILE_READ_FAIL;
	if (!file.Read("Graphic Data", "ObjectDataBinaryPath", m_config.m_strGraphicObjectDataPath))
		return NTL_ERR_SYS_CONFIG_FILE_READ_FAIL;
	if (!file.Read("Graphic Data", "WorldDataPath", m_config.m_strWorldDataPath))
		return NTL_ERR_SYS_CONFIG_FILE_READ_FAIL;

	//NAVI
	if (!file.Read("Navigator", "PathEngineDllName", m_config.m_strPathEngineDllName))
		return NTL_ERR_SYS_CONFIG_FILE_READ_FAIL;
	if (!file.Read("Navigator", "DataPath", m_config.m_strNavDataPath))
		return NTL_ERR_SYS_CONFIG_FILE_READ_FAIL;
	if (!file.Read("Navigator", "EnableNavigator", m_config.m_bEnableNavigator))
		return NTL_ERR_SYS_CONFIG_FILE_READ_FAIL;
	{
		// Navigation backend selection, pathengine when absent (original behaviour). Validated in CGameMain::PrepareNavi.
		CNtlString naviBackend, naviBackendOverride;
		m_strNaviBackend = file.Read("Navigator", "Backend", naviBackend) ? naviBackend.c_str() : "";
		m_strNaviBackendOverride = file.Read("Navigator", "BackendOverride", naviBackendOverride) ? naviBackendOverride.c_str() : "";

		// Detour backend data and shadow comparison (used only when Backend/BackendOverride asks for detour or shadow).
		CNtlString naviDetourPath, naviShadowLog;
		m_strNaviDetourDataPath = file.Read("Navigator", "DetourDataPath", naviDetourPath) ? naviDetourPath.c_str() : "";
		int naviShadowRate = 0;
		if (file.Read("Navigator", "ShadowSampleRate", naviShadowRate) && naviShadowRate > 0)
			m_dwNaviShadowSampleRate = (DWORD)naviShadowRate;
		m_strNaviShadowLogPath = file.Read("Navigator", "ShadowLogPath", naviShadowLog) ? naviShadowLog.c_str() : "";
		int naviSelfTest = 0;
		if (file.Read("Navigator", "SelfTest", naviSelfTest) && naviSelfTest > 0)
			m_dwNaviSelfTest = (DWORD)naviSelfTest;
		// Optional. Absent or 0 = the Detour navmesh loads on first use, as before.
		int naviPreload = 0;
		if (file.Read("Navigator", "Preload", naviPreload) && naviPreload > 0)
			m_dwNaviPreload = (DWORD)naviPreload;
	}

	//GAME CONFIGS
	if (!file.Read("GAMECONFIG", "MaxLevel", m_config.MaxLevel))
	{
		return NTL_ERR_SYS_CONFIG_FILE_READ_FAIL;
	}
	if (!file.Read("GAMECONFIG", "SoloExpRate", m_config.SoloExpRate))
	{
		return NTL_ERR_SYS_CONFIG_FILE_READ_FAIL;
	}
	if (!file.Read("GAMECONFIG", "PartyExpRate", m_config.PartyExpRate))
	{
		return NTL_ERR_SYS_CONFIG_FILE_READ_FAIL;
	}
	if (!file.Read("GAMECONFIG", "ItemDropRate", m_config.ItemDropRate))
	{
		return NTL_ERR_SYS_CONFIG_FILE_READ_FAIL;
	}
	if (!file.Read("GAMECONFIG", "QuestExpRate", m_config.QuestExpRate))
	{
		return NTL_ERR_SYS_CONFIG_FILE_READ_FAIL;
	}
	if (!file.Read("GAMECONFIG", "ZeniDropRate", m_config.ZeniDropRate))
	{
		return NTL_ERR_SYS_CONFIG_FILE_READ_FAIL;
	}
	if (!file.Read("GAMECONFIG", "ZeniBonusRate", m_config.ZeniBonusRate))
	{
		return NTL_ERR_SYS_CONFIG_FILE_READ_FAIL;
	}
	if (!file.Read("GAMECONFIG", "ZeniPartyBonusRate", m_config.ZeniPartyBonusRate))
	{
		return NTL_ERR_SYS_CONFIG_FILE_READ_FAIL;
	}
	if (!file.Read("GAMECONFIG", "QuestMoneyRate", m_config.QuestMoneyRate))
	{
		return NTL_ERR_SYS_CONFIG_FILE_READ_FAIL;
	}

	// Optional. A missing section leaves Chip Fusion off (ChipFusionPolicy.h).
	{
		chip_fusion_policy::Config cf;
		CNtlString raw;
		if (file.Read("CHIP_FUSION", "Enabled", raw)) cf.bEnabled = atoi(raw.c_str()) != 0;
		if (file.Read("CHIP_FUSION", "FirstChipTblidx", raw)) cf.firstChip = (std::uint32_t)strtoul(raw.c_str(), NULL, 10);
		if (file.Read("CHIP_FUSION", "FamilyCount", raw)) cf.familyCount = (std::uint32_t)strtoul(raw.c_str(), NULL, 10);
		if (file.Read("CHIP_FUSION", "LevelCount", raw)) cf.levelCount = (std::uint32_t)strtoul(raw.c_str(), NULL, 10);
		if (file.Read("CHIP_FUSION", "SuccessPercent", raw)) cf.nSuccessPercent = atoi(raw.c_str());
		for (unsigned level = 2; level <= chip_fusion_policy::MAX_LEVELS; ++level)
		{
			char key[16];
			sprintf_s(key, "Cost%u", level);
			if (file.Read("CHIP_FUSION", key, raw)) cf.adwCost[level] = (DWORD)strtoul(raw.c_str(), NULL, 10);
		}
		if (file.Read("CHIP_FUSION", "FailConsumes", raw)) cf.nFailConsumes = atoi(raw.c_str());
		if (file.Read("CHIP_FUSION", "RequireSameFamily", raw)) cf.bRequireSameFamily = atoi(raw.c_str()) != 0;
		if (file.Read("CHIP_FUSION", "MaxNpcDistance", raw)) cf.fMaxNpcDistance = (float)atof(raw.c_str());
		if (file.Read("CHIP_FUSION", "CooldownMs", raw)) cf.dwCooldownMs = (unsigned int)strtoul(raw.c_str(), NULL, 10);
		chip_fusion_policy::Cfg() = chip_fusion_policy::Sanitize(cf);
		if (chip_fusion_policy::Cfg().bEnabled)
			NTL_PRINT(PRINT_APP, "[CHIP_FUSION] enabled: chips %u..%u, %u%% success", chip_fusion_policy::Cfg().firstChip,
				chip_fusion_policy::LastChip(chip_fusion_policy::Cfg()), (unsigned)chip_fusion_policy::Cfg().nSuccessPercent);
		else if (cf.bEnabled)
			NTL_PRINT(PRINT_APP, "[CHIP_FUSION] invalid FirstChipTblidx, Chip Fusion disabled");
	}

	// Optional, off when missing.
	int nMonsterTargetFallback = 0;
	file.Read("GAMECONFIG", "MonsterTargetFallback", nMonsterTargetFallback);
	m_bMonsterTargetFallback = nMonsterTargetFallback == 1;
	// Optional. A missing section leaves shared weather off.
	{
		CNtlString enabled = "0", worlds = "*", interval = "900", fade = "7000", mode = "rotation", biomes = "";
		file.Read("SHARED_WEATHER", "Enabled", enabled);
		file.Read("SHARED_WEATHER", "WorldTableIndices", worlds);
		file.Read("SHARED_WEATHER", "IntervalSeconds", interval);
		file.Read("SHARED_WEATHER", "FadeMs", fade);
		file.Read("SHARED_WEATHER", "Mode", mode);
		file.Read("SHARED_WEATHER", "BiomeZones", biomes);
		if (!m_sharedWeather.Configure(enabled.c_str(), worlds.c_str(), interval.c_str(), fade.c_str(), mode.c_str(), biomes.c_str()))
			NTL_PRINT(PRINT_APP, "[SHARED_WEATHER] invalid configuration, shared weather disabled");
		else if (m_sharedWeather.enabled)
			NTL_PRINT(PRINT_APP, "[SHARED_WEATHER] enabled, interval %u s, %u biome zones", m_sharedWeather.intervalSeconds, (unsigned)m_sharedWeather.biomes.size());
	}

	//FEATURES (optional)
	{
		// Idle mob tick slicing: idle mobs with no player around are ticked once every N object ticks. 0 or absent = off.
		int nTickSleepSlices = 0;
		file.Read("FEATURES", "TickSleepSlices", nTickSleepSlices);
		CObjectManager::SetTickSleepSlices(nTickSleepSlices);
		if (CObjectManager::IsTickSlicingEnabled())
			NTL_PRINT(PRINT_APP, "Idle mob tick slicing on: TickSleepSlices %d", nTickSleepSlices);

		int nTickStats = 0;
		file.Read("FEATURES", "TickStats", nTickStats);
		CTickStats::SetEnabled(nTickStats);
		if (CTickStats::IsEnabled())
			NTL_PRINT(PRINT_APP, "TickStats on: una linea cada 10 s en el log de archivo");

		// Console trace of every packet received from a GM account. Absent or 1 = print, as before.
		int nGmPacketTrace = 1;
		file.Read("FEATURES", "GmPacketTrace", nGmPacketTrace);
		m_bGmPacketTrace = nGmPacketTrace != 0;

		// Main loop wait. Absent or 0 = fixed Wait(1), as before. 1 = wake on packet, 1 ms while timed events
		// are pending. 2 = also sleep until the nearest timed event.
		int nLoopEventWait = 0;
		file.Read("FEATURES", "LoopEventWait", nLoopEventWait);
		m_nLoopEventWait = nLoopEventWait < 0 ? 0 : (nLoopEventWait > 2 ? 2 : nLoopEventWait);

		// QueryServer loss. Absent or 0 = as before (silent). 1 = visible, counted, new entries refused.
		// 2 = also closes the channel in Master and disconnects the players.
		int nQueryDownPolicy = 0;
		file.Read("FEATURES", "QueryDownPolicy", nQueryDownPolicy);
		m_nQueryDownPolicy = nQueryDownPolicy < 0 ? 0 : (nQueryDownPolicy > 2 ? 2 : nQueryDownPolicy);

		// One line with every switch, to check a deployment against what was asked for.
		NTL_PRINT(PRINT_APP, "[FEATURES] TickSleepSlices %d, TickStats %d, GmPacketTrace %d, LoopEventWait %d, QueryDownPolicy %d; [Navigator] Preload %u",
			nTickSleepSlices, nTickStats, m_bGmPacketTrace ? 1 : 0, m_nLoopEventWait, m_nQueryDownPolicy, (unsigned int)m_dwNaviPreload);
	}

	return NTL_SUCCESS;
}


//-----------------------------------------------------------------------------------
//		Purpose	:
//		Return	:
//-----------------------------------------------------------------------------------
BOOL CGameServer::OnCommandInput(std::string& sCmd)
{
	if (sCmd == "help")
	{
		printf("shutdown - Shutdown the server after 30 seconds \n");

		printf("\n");

		printf("playercount - return amount of players online\n");
		printf("querystatus - QueryServer link state and packets not stored\n");

		printf("\n");

		printf("startdbhunt - start dragonball hunt event\n");
		printf("stopdbhunt - stop dragonball hunt event\n");
		printf("startbossspawnevent - start boss spawn event\n");

		printf("\n");
	}
	else if (sCmd == "shutdown")
	{
		printf("Server shut down begin\n");
		g_pGameProcessor->StartServerShutdownEvent();
	}
	else if (sCmd == "playercount")
	{
		printf("Currently %zu players online \n", g_pObjectManager->GetPlayerCount());
	}
	else if (sCmd == "querystatus")
	{
		PrintQueryLinkStatus();
	}
	else if (sCmd == "logwpsscript")
	{
		g_pScriptAlgoManager->LogAllActiveScripts();
	}
	else if (sCmd == "startdbhunt")
	{
		g_pDragonballHuntEvent->StartEvent();
		NTL_PRINT(PRINT_APP, "Dragonball Hunt Event Started");
	}
	else if (sCmd == "stopdbhunt")
	{
		g_pDragonballHuntEvent->EndEvent();
		NTL_PRINT(PRINT_APP, "Dragonball Hunt Event Stopped");
	}
	else if (sCmd == "dumpthreads")
	{
		tThreadFactory::Instance().AllThreadDump();
	}
	else if (sCmd == "StartAdultSolo")
	{
		g_pBudokaiManager->StartSoloAdultBudokai();
	}
	else if (sCmd == "StartAdultTeam")
	{
		g_pBudokaiManager->StartPartyAdultBudokai();
	}
	else if (sCmd == "StartJuniorSolo")
	{
		g_pBudokaiManager->StartSoloJuniorBudokai();
	}
	else if (sCmd == "StartJuniorTeam")
	{
		g_pBudokaiManager->StartPartyJuniorBudokai();
	}
	else if (sCmd == "startdbscramble")
	{
		g_pDragonballScramble->StartEvent();
		NTL_PRINT(PRINT_APP, "DragonballScramble Started");
	}
	else if (sCmd == "stopdbscramble")
	{
		g_pDragonballScramble->EndEvent(true);
		NTL_PRINT(PRINT_APP, "DragonballScramble Stopped");
	}
	else if (sCmd == "startbeeevent")
	{
		g_pHoneyBeeEvent->StartEvent();
		NTL_PRINT(PRINT_APP, "HoneybeeEvent Started");
	}
	else if (sCmd == "stopbeeevent")
	{
		g_pHoneyBeeEvent->EndEvent();
		NTL_PRINT(PRINT_APP, "HoneybeeEvent Stopped");
	}
	else if (sCmd == "startfairy")
	{
		g_pFairyEvent->StartEvent();
		NTL_PRINT(PRINT_APP, "Fairy Event Started");
	}
	else if (sCmd == "stopfairy")
	{
		g_pFairyEvent->EndEvent();
		NTL_PRINT(PRINT_APP, "Fairy Event Stopped");
	}

	return TRUE;
}


void CGameServer::Init()
{
	m_dwCurTickCount = 0;
	m_dwLastTimePerformanceLogged = 0;
	m_dwLastTimeLoadReported = 0;
	m_dwLastTimeMemoryUseLogged = 0;
	m_pChatServerSession = NULL;
	m_pMasterServerSession = NULL;
	m_pQueryServerSession = NULL;
	m_pGameProcessor = NULL;
	m_pGameMain = NULL;
	m_pGameData = NULL;
	m_pActionPatternSystem = NULL;
}


void CGameServer::Destroy()
{
	SAFE_DELETE(m_pSessionFactory);

	m_pChatServerSession = NULL;
	m_pMasterServerSession = NULL;
	m_pQueryServerSession = NULL;

	SAFE_DELETE(m_pGameProcessor);
	SAFE_DELETE(m_pGameMain);
	SAFE_DELETE(m_pGameData);
}


void CGameServer::DoUpdatePerformanceLog(DWORD dwNow)
{
	if (dwNow - m_dwLastTimePerformanceLogged >= 10000)
	{
	//	m_performance.UpdateLog();

		m_dwLastTimePerformanceLogged = dwNow;
	}
}


void CGameServer::DoReportLoad(DWORD dwNow)
{
	if (dwNow - m_dwLastTimeLoadReported >= 10000)
	{
		if (m_dwLastTimeLoadReported)
		{
		//	ERR_LOG(LOG_SYSTEM, "GetProcessProcessorLoad() = %u, GetSystemProcessorLoad() = %u, GetProcessMemoryUsage() = %u", m_performance.GetProcessProcessorLoad(), m_performance.GetSystemProcessorLoad(), m_performance.GetProcessMemoryUsage());
			g_pServerInfoManager->SendMasterServerAlive();
		}

		m_dwLastTimeLoadReported = dwNow;
	}
}


//-----------------------------------------------------------------------------------
// QueryServer link ([FEATURES] QueryDownPolicy).
//
// The Query connector is created without retry (OnAppStart), so once the link is lost, or if it was
// never made, nothing this process sends to QueryServer is stored until the process is restarted.
//   0: as before. The session pointer is NULL and every SendTo() to it fails without anybody looking.
//   1: the loss is logged, what the game keeps trying to store is counted and summarized (one line
//      every 10 s at most, and only while the count moves) and new players are refused
//      (CClientSession::RecvGameEnterReq).
//   2: also tells Master that this channel is closed and disconnects the players, because nothing
//      they do from now on would be saved. The process stays up so the cause can be looked at.
// OnQueryServerLost() runs on a network thread (CQueryServerSession::OnClose); everything that
// touches players runs on the main loop (DoQueryLinkWatch).
//-----------------------------------------------------------------------------------
void CGameServer::OnQueryServerConnected()
{
	if (m_bQueryDown.load())
	{
		// Not reachable with today's connector. Kept so the state is right if it ever retries.
		unsigned int nSecs = (unsigned int)(time(NULL) - m_tmQueryDownSince);
		NTL_PRINT(PRINT_APP, "QUERY SERVER LINK RESTORED after %u s. Packets not stored meanwhile: %u", nSecs, m_nQueryDropTotal.load());
		ERR_LOG(LOG_SYSTEM, "QUERY SERVER LINK RESTORED after %u s. Packets not stored meanwhile: %u", nSecs, m_nQueryDropTotal.load());
		m_bQueryDownHandled = false;
		m_bQueryDown = false;
	}
}


void CGameServer::OnQueryServerLost(const char * pszReason)
{
	if (m_nQueryDownPolicy <= 0 || m_bQueryDown.load())
		return;

	m_tmQueryDownSince = time(NULL);
	if (m_bQueryDown.exchange(true))
		return;

	NTL_PRINT(PRINT_APP, "QUERY SERVER DOWN (%s). QueryDownPolicy %d. Player Online: %u. Nothing is saved from now on: restart this channel once QueryServer is back.",
		pszReason, m_nQueryDownPolicy, (unsigned int)g_pObjectManager->GetPlayerCount());
	ERR_LOG(LOG_SYSTEM, "QUERY SERVER DOWN (%s). QueryDownPolicy %d. Player Online: %u. Nothing is saved from now on: restart this channel once QueryServer is back.",
		pszReason, m_nQueryDownPolicy, (unsigned int)g_pObjectManager->GetPlayerCount());
}


void CGameServer::NoteQueryDrop(CNtlPacket * pPacket)
{
	if (pPacket == NULL || pPacket->GetPacketData() == NULL)
		return;

	sNTLPACKETHEADER * pHeader = (sNTLPACKETHEADER *)pPacket->GetPacketData();
	if (pHeader->wOpCode < GQ_OPCODE_BEGIN || pHeader->wOpCode > GQ_OPCODE_END)
		return;		// a missing Master or Chat session, not the QueryServer

	m_nQueryDropLastOpCode = pHeader->wOpCode;
	++m_nQueryDropTotal;
}


void CGameServer::DoQueryLinkWatch(DWORD dwNow)
{
	if (m_nQueryDownPolicy <= 0)
		return;

	if (!m_bQueryDown.load())
	{
		if (m_pQueryServerSession != NULL)
		{
			m_dwQueryNullSince = 0;
			return;
		}

		// No session and no close seen: QueryServer was not reachable when this process started.
		if (m_dwQueryNullSince == 0)
		{
			m_dwQueryNullSince = dwNow ? dwNow : 1;
			return;
		}
		if (dwNow - m_dwQueryNullSince < 15000)
			return;

		OnQueryServerLost("never connected");
	}

	if (!m_bQueryDownHandled)
	{
		m_bQueryDownHandled = true;
		m_dwQueryLastSummary = dwNow;

		if (m_nQueryDownPolicy >= 2)
		{
			// Same notice as the "shutdown" console command: Master marks the channel down and sends nobody else here.
			CNtlPacket packet(sizeof(sGM_SERVER_SHUT_DOWN));
			sGM_SERVER_SHUT_DOWN * res = (sGM_SERVER_SHUT_DOWN *)packet.GetPacketData();
			res->wOpCode = GM_SERVER_SHUT_DOWN;
			packet.SetPacketLen(sizeof(sGM_SERVER_SHUT_DOWN));
			SendTo(GetMasterServerSession(), &packet);

			unsigned int nPlayers = (unsigned int)g_pObjectManager->GetPlayerCount();
			g_pObjectManager->DisconnectAll();

			NTL_PRINT(PRINT_APP, "QUERY SERVER DOWN: channel closed in Master, %u player(s) disconnected", nPlayers);
			ERR_LOG(LOG_SYSTEM, "QUERY SERVER DOWN: channel closed in Master, %u player(s) disconnected", nPlayers);
		}
		return;
	}

	if (dwNow - m_dwQueryLastSummary < 10000)
		return;
	m_dwQueryLastSummary = dwNow;

	// Anybody who was half way in when the link went.
	if (m_nQueryDownPolicy >= 2 && g_pObjectManager->GetPlayerCount() > 0)
		g_pObjectManager->DisconnectAll();

	unsigned int nDropped = m_nQueryDropTotal.load();
	unsigned int nRefused = m_nQueryRefusedEnters.load();
	if (nDropped != m_nQueryDropReported || nRefused != m_nQueryRefusedReported)
	{
		unsigned int nLastOp = m_nQueryDropLastOpCode.load();
		ERR_LOG(LOG_SYSTEM, "QUERY SERVER DOWN for %u s: %u packet(s) not stored since the last report (%u in total, last %u [%s]), %u entry request(s) refused (%u in total). Player Online: %u",
			(unsigned int)(time(NULL) - m_tmQueryDownSince), nDropped - m_nQueryDropReported, nDropped, nLastOp, nLastOp ? NtlGetPacketName((WORD)nLastOp) : "-",
			nRefused - m_nQueryRefusedReported, nRefused, (unsigned int)g_pObjectManager->GetPlayerCount());
		NTL_PRINT(PRINT_APP, "QUERY SERVER DOWN for %u s: %u packet(s) not stored since the last report (%u in total), %u entry request(s) refused",
			(unsigned int)(time(NULL) - m_tmQueryDownSince), nDropped - m_nQueryDropReported, nDropped, nRefused - m_nQueryRefusedReported);

		m_nQueryDropReported = nDropped;
		m_nQueryRefusedReported = nRefused;
	}
}


void CGameServer::PrintQueryLinkStatus()
{
	printf("QueryDownPolicy %d. QueryServer link: %s\n", m_nQueryDownPolicy,
		m_bQueryDown.load() ? "DOWN" : (m_pQueryServerSession ? "up" : "not connected"));
	if (m_bQueryDown.load())
		printf("Down for %u s\n", (unsigned int)(time(NULL) - m_tmQueryDownSince));
	if (m_nQueryDownPolicy >= 1)
		printf("Packets not stored: %u. Entry requests refused: %u\n", m_nQueryDropTotal.load(), m_nQueryRefusedEnters.load());
	else
		printf("Packets sent to a missing QueryServer are not counted with QueryDownPolicy 0\n");
}


void CGameServer::DoUpdateMemoryUseLog(DWORD dwNow)
{
	if (dwNow - m_dwLastTimeMemoryUseLogged >= 60000)
	{


		m_dwLastTimeMemoryUseLogged = dwNow;
	}
}


//-----------------------------------------------------------------------------------
//		GameServerMain
//-----------------------------------------------------------------------------------
int main(int argc, _TCHAR* argv[])
{
	CGameServer app;
	CNtlFileStream traceFileStream;

	SYSTEMTIME ti;
	GetLocalTime( &ti );

// CHECK INI FILE AND START PROGRAM
	int rc = app.Create(argc, argv, argv[1]);
	if( NTL_SUCCESS != rc )
		return rc;

	CNtlString consolename;
	consolename.Format("OpenDBO Game Server - Server %d Channel %d", app.GetGsServerId(), app.GetGsChannel());
	SetConsoleTitle(consolename.c_str());

	// LOG FILE
	char m_LogFile[256];
	sprintf(m_LogFile,"%s\\channel%u\\gamelog_%02u-%02u-%02u.txt", app.GetLogPath().c_str() ,app.GetGsChannel(), ti.wYear, ti.wMonth, ti.wDay);

	rc = traceFileStream.Create( m_LogFile );
	if( NTL_SUCCESS != rc )
		return rc;

	app.GetLog()->AttachLogStream(traceFileStream.GetFilePtr());


	NtlSetPrintFlag( PRINT_APP | PRINT_SYSTEM );

	app.Start();
	app.WaitCommandInput();
	app.WaitForTerminate();	

	return 0;
}

#pragma once

#include "NtlSfx.h"

#include "NtlSharedType.h"

#include "SessionFactory.h"
#include "SubNeighborServerInfoManager.h"

#include "DatabaseEnv.h"
#include "NtlLoginProof.h"
#include "CharWheelTokenStore.h"

#include <unordered_map>
#include <mutex>


struct sSERVERCONFIG
{
	CNtlString		strClientAcceptAddr;
	WORD			wClientAcceptPort;
	SERVERINDEX		byServerId;

	CNtlString		AccDatabaseHost;
	UINT			AccDatabasePort;
	CNtlString		AccDatabaseUser;
	CNtlString		AccDatabasePassword;
	CNtlString		AccDatabaseName;

	CNtlString		LogDatabaseHost;
	UINT			LogDatabasePort;
	CNtlString		LogDatabaseUser;
	CNtlString		LogDatabasePassword;
	CNtlString		LogDatabaseName;

	CNtlString		CharDatabaseHost;
	UINT			CharDatabasePort;
	CNtlString		CharDatabaseUser;
	CNtlString		CharDatabasePassword;
	CNtlString		CharDatabaseName;

	CNtlString		strMasterServerIP;
	WORD			wMasterServerPort;

	BOOL			bDisableConnection;
	int				nMaxConnection;
	BOOL			bAllowFounderConnection;
};



class CAuthServer : public CNtlServerApp
{

public:

	CAuthServer();
	virtual ~CAuthServer();

public:

	CNtlString		GetAccDatabaseHost()		{ return m_config.AccDatabaseHost; }
	UINT			GetAccDatabasePort()		{ return m_config.AccDatabasePort; }
	CNtlString		GetAccDatabaseUser()		{ return m_config.AccDatabaseUser; }
	CNtlString		GetAccDatabasePassword()	{ return m_config.AccDatabasePassword; }
	CNtlString		GetAccDatabaseName()		{ return m_config.AccDatabaseName; }

	CNtlString		GetLogDatabaseHost()		{ return m_config.LogDatabaseHost; }
	UINT			GetLogDatabasePort()		{ return m_config.LogDatabasePort; }
	CNtlString		GetLogDatabaseUser()		{ return m_config.LogDatabaseUser; }
	CNtlString		GetLogDatabasePassword()	{ return m_config.LogDatabasePassword; }
	CNtlString		GetLogDatabaseName()		{ return m_config.LogDatabaseName; }

	CNtlString		GetCharDatabaseHost()		{ return m_config.CharDatabaseHost; }
	UINT			GetCharDatabasePort()		{ return m_config.CharDatabasePort; }
	CNtlString		GetCharDatabaseUser()		{ return m_config.CharDatabaseUser; }
	CNtlString		GetCharDatabasePassword()	{ return m_config.CharDatabasePassword; }
	CNtlString		GetCharDatabaseName()		{ return m_config.CharDatabaseName; }

	BOOL			GetDisableConnection()	{ return m_config.bDisableConnection; }
	BOOL			GetFounderConnection()	{ return m_config.bAllowFounderConnection; }

	virtual int		OnInitApp();
	virtual int		OnCreate();
	virtual void	OnDestroy();
	virtual int		OnAppStart();

	virtual int		OnConfiguration(const char * lpszConfigFile)
	{
		CNtlIniFile file;

		int rc = file.Create( lpszConfigFile );
		if( NTL_SUCCESS != rc )
		{
			return rc;
		}
		if( !file.Read("Auth Server", "Address", m_config.strClientAcceptAddr) )
		{
			return NTL_ERR_SYS_CONFIG_FILE_READ_FAIL;
		}
		if( !file.Read("Auth Server", "Port",  m_config.wClientAcceptPort) )
		{
			return NTL_ERR_SYS_CONFIG_FILE_READ_FAIL;
		}
		if( !file.Read("Auth Server", "ServerID",  m_config.byServerId) )
		{
			return NTL_ERR_SYS_CONFIG_FILE_READ_FAIL;
		}

		// DATABASE_ACCOUNT
		if (!file.Read("DATABASE_ACCOUNT", "Host", m_config.AccDatabaseHost))
		{
			return NTL_ERR_SYS_CONFIG_FILE_READ_FAIL;
		}
		if (!file.Read("DATABASE_ACCOUNT", "Port", m_config.AccDatabasePort))
		{
			return NTL_ERR_SYS_CONFIG_FILE_READ_FAIL;
		}
		if (!file.Read("DATABASE_ACCOUNT", "User", m_config.AccDatabaseUser))
		{
			return NTL_ERR_SYS_CONFIG_FILE_READ_FAIL;
		}
		if (!file.Read("DATABASE_ACCOUNT", "Password", m_config.AccDatabasePassword))
		{
			return NTL_ERR_SYS_CONFIG_FILE_READ_FAIL;
		}
		if (!file.Read("DATABASE_ACCOUNT", "DbName", m_config.AccDatabaseName))
		{
			return NTL_ERR_SYS_CONFIG_FILE_READ_FAIL;
		}

		// DATABASE_LOG
		if (!file.Read("DATABASE_LOG", "Host", m_config.LogDatabaseHost))
		{
			return NTL_ERR_SYS_CONFIG_FILE_READ_FAIL;
		}
		if (!file.Read("DATABASE_LOG", "Port", m_config.LogDatabasePort))
		{
			return NTL_ERR_SYS_CONFIG_FILE_READ_FAIL;
		}
		if (!file.Read("DATABASE_LOG", "User", m_config.LogDatabaseUser))
		{
			return NTL_ERR_SYS_CONFIG_FILE_READ_FAIL;
		}
		if (!file.Read("DATABASE_LOG", "Password", m_config.LogDatabasePassword))
		{
			return NTL_ERR_SYS_CONFIG_FILE_READ_FAIL;
		}
		if (!file.Read("DATABASE_LOG", "DbName", m_config.LogDatabaseName))
		{
			return NTL_ERR_SYS_CONFIG_FILE_READ_FAIL;
		}

		// DATABASE_CHARACTER: Auth comprueba que el aliado pertenece a la cuenta (HC-27)
		if (!file.Read("DATABASE_CHARACTER", "Host", m_config.CharDatabaseHost))
		{
			return NTL_ERR_SYS_CONFIG_FILE_READ_FAIL;
		}
		if (!file.Read("DATABASE_CHARACTER", "Port", m_config.CharDatabasePort))
		{
			return NTL_ERR_SYS_CONFIG_FILE_READ_FAIL;
		}
		if (!file.Read("DATABASE_CHARACTER", "User", m_config.CharDatabaseUser))
		{
			return NTL_ERR_SYS_CONFIG_FILE_READ_FAIL;
		}
		if (!file.Read("DATABASE_CHARACTER", "Password", m_config.CharDatabasePassword))
		{
			return NTL_ERR_SYS_CONFIG_FILE_READ_FAIL;
		}
		if (!file.Read("DATABASE_CHARACTER", "DbName", m_config.CharDatabaseName))
		{
			return NTL_ERR_SYS_CONFIG_FILE_READ_FAIL;
		}

		//master server
		if( !file.Read("Master Connect", "Address", m_config.strMasterServerIP) )
		{
			return NTL_ERR_SYS_CONFIG_FILE_READ_FAIL;
		}
		if( !file.Read("Master Connect", "Port",  m_config.wMasterServerPort) )
		{
			return NTL_ERR_SYS_CONFIG_FILE_READ_FAIL;
		}

		// CONFIG
		if( !file.Read("CONFIG", "DisableConnection",  m_config.bDisableConnection) )
			return NTL_ERR_SYS_CONFIG_FILE_READ_FAIL;
		if (!file.Read("CONFIG", "MaxConnection", m_config.nMaxConnection))
			return NTL_ERR_SYS_CONFIG_FILE_READ_FAIL;
		if (!file.Read("CONFIG", "FounderConnection", m_config.bAllowFounderConnection))
			return NTL_ERR_SYS_CONFIG_FILE_READ_FAIL;


		return NTL_SUCCESS;
	}


	virtual void	Run();

	virtual BOOL	OnCommandInput(std::string& sCmd);

private:

	CNtlAcceptor*				m_pClientAcceptor;
	CNtlConnector*				m_pServerConnector;

public:

	sSERVERCONFIG				m_config;
	CNtlLog  					m_log;
	CSubNeighborServerInfoManager	*m_pNeighborServerInfoManager;

public:

	CMasterServerSession*		m_pMasterServerSession;

	void	SetMasterServerSession(CMasterServerSession * pServerSession)
	{
		m_pMasterServerSession = pServerSession;
	}


	HOBJECT						GetMasterServerHandle() { return m_pMasterServerSession->GetHandle(); }


private:

	std::unordered_map<ACCOUNTID, CClientSession*> m_map_Players;
	struct sWHEEL_AUTH_BIND
	{
		CHARACTERID		aCharId[NTL_CHAR_WHEEL_MAX_SECONDARY];
		CClientSession*	aSession[NTL_CHAR_WHEEL_MAX_SECONDARY];
		sWHEEL_AUTH_BIND()
		{
			for (int i = 0; i < NTL_CHAR_WHEEL_MAX_SECONDARY; ++i)
			{
				aCharId[i] = INVALID_CHARACTERID;
				aSession[i] = NULL;
			}
		}
	};
	std::unordered_map<ACCOUNTID, sWHEEL_AUTH_BIND> m_map_WheelPlayers;
	CCharWheelTokenStore	m_wheelStore;

public:

	bool			AddPlayer(ACCOUNTID AccID, CClientSession* session);
	void			DelPlayer(ACCOUNTID AccID);
	CClientSession*	FindPlayer(ACCOUNTID AccID);

	bool			AddWheelPlayer(ACCOUNTID AccID, CHARACTERID secondaryCharId, CClientSession* session);
	void			DelWheelPlayer(ACCOUNTID AccID, CClientSession* session);
	CClientSession*	FindWheelPlayer(ACCOUNTID AccID, CHARACTERID secondaryCharId);

	CCharWheelTokenStore&	GetWheelStore() { return m_wheelStore; }


public:

	bool			IsAccountTempBlocked(const char* strUsername);
	void			RegisterAccountTempBann(const char* strUsername);

	// failed logins: too many for one account lock it for a while, too many from one IP block the IP
	void			RegisterLoginFailure(const char* strUsername, unsigned int uiIp);
	void			ClearLoginFailures(const char* strUsername);

	// the salt an unknown username gets: stable, so the answer does not tell that there is no such account
	void			GetUnknownUserSalt(const char* strUsername, BYTE (&rabySalt)[NtlLoginProof::SALT_SIZE]);

private:

	struct sLOGIN_FAILURES
	{
		DWORD	dwCount;
		QWORD	qwFirstTick;
	};

	std::map<std::string, QWORD>	m_mapBlockedAccounts;
	std::map<std::string, sLOGIN_FAILURES>	m_mapLoginFailuresByAccount;
	std::map<unsigned int, sLOGIN_FAILURES>	m_mapLoginFailuresByIp;
	std::recursive_mutex	m_loginFailureMutex;	// the network threads dispatch logins

};
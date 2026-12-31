#include "stdafx.h"
#include "DefaultAlly.h"
#include "CPlayer.h"
#include "TableContainerManager.h"
#include "GameServer.h"
#include "GameMain.h"
#include "NtlPacketGU.h"
#include "ObjectManager.h"
#include "NtlResultCode.h"
#include "FormulaTable.h"


CDefaultAlly::CDefaultAlly()
	: CSummonPet(OBJTYPE_DEFAULT_ALLY)
{
	m_bySlot = 0;
	m_byTemplate = 0;
	m_templateId = INVALID_CHARACTERID;
	m_pcTblidx = INVALID_TBLIDX;
	memset(static_cast<void*>(&m_npcProxy), 0, sizeof(m_npcProxy));
	memset(m_awchName, 0, sizeof(m_awchName));
}

CDefaultAlly::~CDefaultAlly()
{
}

TBLIDX CDefaultAlly::ResolvePcTblidx(BYTE byTemplate, BYTE byOwnerLevel)
{
	if (byTemplate == NTL_CHAR_WHEEL_DEFAULT_HEALER)
		return (byOwnerLevel >= 30) ? 27 : 8;
	if (byTemplate == NTL_CHAR_WHEEL_DEFAULT_TANK)
		return (byOwnerLevel >= 30) ? 31 : 9;
	return INVALID_TBLIDX;
}

void CDefaultAlly::FillProxyFromPc(sPC_TBLDAT* pPc, BYTE byLevel)
{
	memset(static_cast<void*>(&m_npcProxy), 0, sizeof(m_npcProxy));
	m_npcProxy.tblidx = pPc->tblidx;
	m_npcProxy.bValidity_Able = true;
	m_npcProxy.byLevel = byLevel;
	m_npcProxy.fScale = pPc->fScale;
	// Table_PC_Data trae Basic_LP/EP a 0; el PC real suma la formula de Con/Eng.
	// El bot usa dwBasic_LP tal cual, asi que aqui se deja el maximo ya calculado.
	float fLv = (float)byLevel;
	WORD wCon = (WORD)(pPc->wBasicCon + pPc->fLevel_Up_Con * fLv);
	WORD wEng = (WORD)(pPc->wBasicEng + pPc->fLevel_Up_Eng * fLv);
	int nLp = pPc->dwBasic_LP;
	nLp += (int)(CFormulaTable::m_afRate[200 + pPc->byClass + 1][1] + wCon * CFormulaTable::m_afRate[200 + pPc->byClass + 1][2]);
	if (nLp < 1)
		nLp = 1;
	WORD wEp = pPc->wBasic_EP;
	wEp = (WORD)(wEp + (WORD)(CFormulaTable::m_afRate[1300 + pPc->byClass + 1][1] + wEng * CFormulaTable::m_afRate[1300 + pPc->byClass + 1][2]));
	m_npcProxy.dwBasic_LP = nLp;
	m_npcProxy.wBasic_EP = wEp;
	m_npcProxy.wBasic_Physical_Defence = pPc->wBasic_Physical_Defence;
	m_npcProxy.wBasic_Energy_Defence = pPc->wBasic_Energy_Defence;
	m_npcProxy.wBasic_Physical_Offence = pPc->wBasic_Physical_Offence;
	m_npcProxy.wBasic_Energy_Offence = pPc->wBasic_Energy_Offence;
	m_npcProxy.wBasicStr = pPc->wBasicStr;
	m_npcProxy.wBasicCon = wCon;
	m_npcProxy.wBasicFoc = pPc->wBasicFoc;
	m_npcProxy.wBasicDex = pPc->wBasicDex;
	m_npcProxy.wBasicSol = pPc->wBasicSol;
	m_npcProxy.wBasicEng = wEng;
	m_npcProxy.wAttack_Speed_Rate = pPc->wAttack_Speed_Rate;
	m_npcProxy.byAttack_Type = pPc->byAttack_Type;
	m_npcProxy.fAttack_Range = pPc->fAttack_Range;
	m_npcProxy.wAttack_Rate = pPc->wAttack_Rate;
	m_npcProxy.wDodge_Rate = pPc->wDodge_Rate;
	m_npcProxy.fRadius_X = pPc->fRadius;
	m_npcProxy.fRadius_Z = pPc->fRadius;
	m_npcProxy.wBasic_Aggro_Point = pPc->wBasic_Aggro_Point;
	m_npcProxy.fRun_Speed = pPc->fAdult_Run_Speed;
	m_npcProxy.fRun_Speed_Origin = pPc->fAdult_Run_Speed_Origin;
	m_npcProxy.fWalk_Speed = pPc->fAdult_Run_Speed * 0.5f;
	m_npcProxy.fWalk_Speed_Origin = m_npcProxy.fWalk_Speed;
	strncpy(m_npcProxy.szModel, pPc->szModel_Adult, NTL_MAX_LENGTH_MODEL_NAME);
	m_npcProxy.szModel[NTL_MAX_LENGTH_MODEL_NAME] = 0;
}

void CDefaultAlly::CopyToObjectInfo(sOBJECT_INFO* pObjectInfo, CHARACTERID playerCharID)
{
	UNREFERENCED_PARAMETER(playerCharID);
	pObjectInfo->objType = GetObjType();
	m_pStateManager->CopyTo(&pObjectInfo->defaultAllyState);

	sDEFAULT_ALLY_BRIEF& brief = pObjectInfo->defaultAllyBrief;
	memset(&brief, 0, sizeof(brief));
	brief.hOwner = GetOwnerID();
	brief.templateId = m_templateId;
	brief.pcTblidx = m_pcTblidx;
	brief.byLevel = GetLevel();
	brief.byTemplate = m_byTemplate;
	brief.bySlot = m_bySlot;
	brief.bIsAdult = true;
	wcscpy_s(brief.awchName, NTL_MAX_SIZE_CHAR_NAME + 1, m_awchName);
	brief.sPcShape.byFace = 1;
	brief.sPcShape.byHair = 1;
	brief.sPcShape.byHairColor = 1;
	brief.sPcShape.bySkinColor = 1;
	brief.curLp = GetCurLP();
	brief.maxLp = GetMaxLP();
	brief.wCurEP = GetCurEP();
	brief.wMaxEP = GetMaxEP();
	brief.fLastRunSpeed = GetRunSpeed();
	brief.bySizeRate = m_bySizeRate;
}

void CDefaultAlly::FillPcBrief(sPC_BRIEF* pBrief)
{
	memset(pBrief, 0, sizeof(sPC_BRIEF));
	pBrief->charId = m_templateId;
	pBrief->tblidx = m_pcTblidx;
	pBrief->bIsAdult = true;
	wcscpy_s(pBrief->awchName, NTL_MAX_SIZE_CHAR_NAME + 1, m_awchName);
	pBrief->sPcShape.byFace = 1;
	pBrief->sPcShape.byHair = 1;
	pBrief->sPcShape.byHairColor = 1;
	pBrief->sPcShape.bySkinColor = 1;
	pBrief->curLp = GetCurLP();
	pBrief->maxLp = GetMaxLP();
	pBrief->wCurEP = GetCurEP();
	pBrief->wMaxEP = GetMaxEP();
	pBrief->byLevel = GetLevel();
	pBrief->fLastRunSpeed = GetRunSpeed();
	pBrief->wAttackSpeedRate = GetAttackSpeedRate();
	pBrief->fSkillAnimationSpeedModifier = GetSkillAnimationSpeedModifier();
	pBrief->bySizeRate = m_bySizeRate;
}

bool CDefaultAlly::CreateDataAndSpawnAlly(CPlayer* pOwner, BYTE bySlot, BYTE byTemplate, WORLDID worldId, CNtlVector& rCurLoc, CNtlVector& rCurDir)
{
	if (!pOwner)
		return false;

	TBLIDX pcTblidx = ResolvePcTblidx(byTemplate, pOwner->GetLevel());
	sPC_TBLDAT* pPc = (sPC_TBLDAT*)g_pTableContainer->GetPcTable()->FindData(pcTblidx);
	if (!pPc)
	{
		ERR_LOG(LOG_SYSTEM, "DefaultAlly missing PC tblidx %u", pcTblidx);
		return false;
	}

	m_bySlot = bySlot;
	m_byTemplate = byTemplate;
	m_templateId = (byTemplate == NTL_CHAR_WHEEL_DEFAULT_HEALER) ? NTL_CHAR_WHEEL_DEFAULT_HEALER_ID : NTL_CHAR_WHEEL_DEFAULT_TANK_ID;
	m_pcTblidx = pcTblidx;
	if (byTemplate == NTL_CHAR_WHEEL_DEFAULT_HEALER)
		wcscpy_s(m_awchName, NTL_MAX_SIZE_CHAR_NAME + 1, NTL_W("Curandero"));
	else
		wcscpy_s(m_awchName, NTL_MAX_SIZE_CHAR_NAME + 1, NTL_W("Tanque"));

	FillProxyFromPc(pPc, pOwner->GetLevel());

	SetWorldID(worldId);
	m_hOwner = pOwner->GetID();
	m_pTbldat = &m_npcProxy;
	m_sourceTblidx = pcTblidx;

	sCHARSTATE sTempState;
	memset(&sTempState, 0, sizeof(sTempState));
	sTempState.sCharStateBase.bFightMode = false;
	sTempState.sCharStateBase.byStateID = CHARSTATE_STANDING;
	sTempState.sCharStateBase.dwConditionFlag = 0;
	sTempState.sCharStateBase.dwStateTime = 0;
	sTempState.sCharStateBase.eAirState = AIR_STATE_OFF;
	rCurDir.CopyTo(sTempState.sCharStateBase.vCurDir);
	if (rCurLoc.y == 0.0f)
	{
		CGameServer* app = (CGameServer*)g_pApp;
		rCurLoc.y = app->GetGameMain()->GetWorldManager()->GetAdjustedHeight(worldId, rCurLoc.x, rCurLoc.y, rCurLoc.z, PATH_VERT_RANGE);
	}
	rCurLoc.CopyTo(sTempState.sCharStateBase.vCurLoc);
	sTempState.sCharStateBase.aspectState.sAspectStateBase.byAspectStateId = ASPECTSTATE_INVALID;

	bot_profile.nicknameTblidx = INVALID_TBLIDX;
	SetPartyID(INVALID_PARTYID);
	SetTblidx(m_npcProxy.tblidx);
	m_dwAi_Bit_Flag = 0;
	m_byImmortalMode = eIMMORTAL_MODE_NORMAL;	// bloque A: no recibe dano
	SetLevel(pOwner->GetLevel());
	SetEffectiveLevel(pOwner->GetLevel());
	m_bySizeRate = 10;

	bot_profile.vSpawnLoc = rCurLoc;
	bot_profile.vSpawnDir = rCurDir;

	m_pAniTbldat = g_pTableContainer->GetModelToolCharDataTable()->FindData(m_npcProxy.szModel);
	if (!m_pAniTbldat)
	{
		ERR_LOG(LOG_SYSTEM, "DefaultAlly can't find Animation Data[%s]", m_npcProxy.szModel);
		return false;
	}

	m_fScale = m_npcProxy.fScale;
	if (!RefreshObjectRadius())
		return false;

	if (!RefreshActionPatternData(BOTAP_MOVE))
		return false;

	if (!Create(&sTempState))
		return false;

	LoadSkillTable(INVALID_TBLIDX);
	GetCharAtt()->CalculateAll();
	return true;
}

void CDefaultAlly::SpawnAlly(CPlayer* pOwner)
{
	CGameServer* app = (CGameServer*)g_pApp;

	SetCurLP(GetCharAtt()->GetMaxLP());
	SetExp(0);
	SetZeni(0);
	SetCurEP(GetCharAtt()->GetMaxEP());

	m_vecFirstBattleLoc.operator=(GetEnterLoc());
	m_vecFirstBattleDir.operator=(GetEnterDir());

	SetMoveDirection(NTL_MOVE_NONE);
	SetMoveFlag(NTL_MOVE_FLAG_INVALID);
	SetInitialized(true);
	m_bIsInRespawn = false;

	GetBotController()->ChangeControlState_Enter();
	app->GetGameMain()->GetWorldManager()->EnterObject(this, m_worldID, false);

	UNREFERENCED_PARAMETER(pOwner);
}

void CDefaultAlly::DespawnAlly(bool bSendNfy, BYTE byReason)
{
	CGameServer* app = (CGameServer*)g_pApp;
	CPlayer* pOwner = GetOwner();
	BYTE bySlot = m_bySlot;
	HOBJECT hAlly = GetID();

	app->GetGameMain()->GetWorldManager()->LeaveObject(this);

	if (pOwner && pOwner->IsInitialized())
	{
		pOwner->ClearDefaultAllyHandle(bySlot, hAlly);
		if (bSendNfy)
			pOwner->SendDefaultAllyNfy(GAME_SUCCESS, bySlot, hAlly, byReason);
	}

	SetInitialized(false);
	g_pObjectManager->DestroyCharacter(this);
}

void CDefaultAlly::LeaveGame()
{
	if (CPlayer* pOwner = GetOwner())
	{
		if (pOwner->IsInitialized())
			pOwner->ClearDefaultAllyHandle(m_bySlot, GetID());
	}
	CNpc::LeaveGame();
}

HOBJECT CDefaultAlly::ConsiderAttackTarget(DWORD dwTickTime)
{
	UNREFERENCED_PARAMETER(dwTickTime);
	return INVALID_HOBJECT;	// bloque A: sin combate
}

bool CDefaultAlly::AttackProgress(DWORD dwTickDiff, float fMultiple)
{
	UNREFERENCED_PARAMETER(dwTickDiff);
	UNREFERENCED_PARAMETER(fMultiple);
	return false;
}

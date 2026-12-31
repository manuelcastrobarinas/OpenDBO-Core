#ifndef __CDEFAULTALLY__
#define __CDEFAULTALLY__

#include "SummonPet.h"
#include "NPCTable.h"
#include "NtlCharWheel.h"

class CPlayer;

// Aliado por defecto de la rueda (bloque A: presencia).
// Ciclo de vida del summon pet, aspecto de PC. Sin combate todavia.
class CDefaultAlly : public CSummonPet
{
public:
	CDefaultAlly();
	virtual ~CDefaultAlly();

	const static int FOLLOW_BEGIN_DISTANCE_IN_METERS = 4;	// D59 (Manuel 2026-12-30 21:10: antes 10)
	const static int FOLLOW_END_DISTANCE_IN_METERS = 2;		// D59 (Manuel 2026-12-30 21:10: antes 8); distancia lateral del hueco de su lado
	const static int TELEPORT_BEGIN_DISTANCE_IN_METERS = 35;	// D59

protected:
	virtual void CopyToObjectInfo(sOBJECT_INFO* pObjectInfo, CHARACTERID playerCharID);

public:
	bool CreateDataAndSpawnAlly(CPlayer* pOwner, BYTE bySlot, BYTE byTemplate, WORLDID worldId, CNtlVector& rCurLoc, CNtlVector& rCurDir);
	void DespawnAlly(bool bSendNfy, BYTE byReason);
	void SpawnAlly(CPlayer* pOwner);

	virtual void LeaveGame();
	virtual HOBJECT ConsiderAttackTarget(DWORD dwTickTime);
	virtual bool AttackProgress(DWORD dwTickDiff, float fMultiple);

	virtual float GetFollowBeginDistance() const { return (float)FOLLOW_BEGIN_DISTANCE_IN_METERS; }
	virtual float GetFollowEndDistance() const { return (float)FOLLOW_END_DISTANCE_IN_METERS; }
	virtual float GetTeleportFollowDistance() const { return (float)TELEPORT_BEGIN_DISTANCE_IN_METERS; }

	BYTE GetSlot() const { return m_bySlot; }
	BYTE GetTemplate() const { return m_byTemplate; }
	CHARACTERID GetTemplateId() const { return m_templateId; }
	TBLIDX GetPcTblidx() const { return m_pcTblidx; }
	void FillPcBrief(sPC_BRIEF* pBrief);

private:
	void FillProxyFromPc(sPC_TBLDAT* pPc, BYTE byLevel);
	static TBLIDX ResolvePcTblidx(BYTE byTemplate, BYTE byOwnerLevel);

	BYTE			m_bySlot;
	BYTE			m_byTemplate;
	CHARACTERID		m_templateId;
	TBLIDX			m_pcTblidx;
	sNPC_TBLDAT		m_npcProxy;
	WCHAR			m_awchName[NTL_MAX_SIZE_CHAR_NAME + 1];
};

#endif

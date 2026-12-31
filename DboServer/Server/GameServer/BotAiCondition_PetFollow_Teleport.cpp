#include "stdafx.h"
#include "BotAiCondition_PetFollow_Teleport.h"
#include "SummonPet.h"
#include "DefaultAlly.h"
#include "RuedaSrvTrace.h"
#include <math.h>


CBotAiCondition_PetFollow_Teleport::CBotAiCondition_PetFollow_Teleport(CNpc* pBot)
	:CBotAiCondition(pBot, BOTCONTROL_CONDITION_PET_FOLLOW_TELEPORT, "BOTCONTROL_CONDITION_PET_FOLLOW_TELEPORT")
{
}

CBotAiCondition_PetFollow_Teleport::~CBotAiCondition_PetFollow_Teleport()
{
	if (GetBot() && GetBot()->GetObjType() == OBJTYPE_DEFAULT_ALLY)
		RuedaSrvTrace::Log("teleport_condicion_destruida handle=%u en_lista=0 estado=%u", (unsigned)GetBot()->GetID(), (unsigned)GetBot()->GetCharStateID());
}


int CBotAiCondition_PetFollow_Teleport::OnUpdate(DWORD dwTickDiff, float fMultiple)
{
	const bool bTraceAlly = GetBot()->GetObjType() == OBJTYPE_DEFAULT_ALLY;
	if (!GetBot()->IsMoveAble())
	{
		if (bTraceAlly && RuedaSrvTrace::AllowPerSecond((unsigned)GetBot()->GetID()))
			RuedaSrvTrace::Log("teleport_eval handle=%u descartado=IsMoveAble_falso estado=%u ai=%d colision=%d en_lista=1",
				(unsigned)GetBot()->GetID(), (unsigned)GetBot()->GetCharStateID(),
				GetBot()->GetBotController() ? GetBot()->GetBotController()->GetCurrentStateID() : -1,
				GetBot()->GetCollision() ? 1 : 0);
		return m_status;
	}

	if (GetBot()->GetObjType() != OBJTYPE_SUMMON_PET && GetBot()->GetObjType() != OBJTYPE_DEFAULT_ALLY)
	{
		m_status = FAILED;
		return m_status;
	}

	CSummonPet* pPet = dynamic_cast<CSummonPet*>(GetBot());
	if (pPet == NULL)
	{
		ERR_LOG(LOG_SYSTEM, "\"pPet\" is not CSummonPet type., GetBot() = %016x", GetBot());
		m_status = FAILED;
		return m_status;
	}

	CCharacter* pOwner = (CCharacter*)pPet->GetOwner();
	if (pOwner == NULL || pOwner->IsInitialized() == false)
	{
		if (bTraceAlly)
			RuedaSrvTrace::Log("teleport_eval handle=%u descartado=dueno_ausente condicion_completada_y_se_quita_de_la_lista estado=%u",
				(unsigned)GetBot()->GetID(), (unsigned)GetBot()->GetCharStateID());
		m_status = COMPLETED;
		return m_status;
	}

	if (pPet->IsInRange(pOwner, pPet->GetTeleportFollowDistance()))
	{
		if (bTraceAlly)
		{
			float dx = pOwner->GetCurLoc().x - GetBot()->GetCurLoc().x;
			float dz = pOwner->GetCurLoc().z - GetBot()->GetCurLoc().z;
			float dist = sqrtf(dx * dx + dz * dz);
			if (dist > 20.0f && RuedaSrvTrace::AllowPerSecond((unsigned)GetBot()->GetID()))
				RuedaSrvTrace::Log("teleport_eval handle=%u dist=%.2f dentro_de_%.0f estado=%u colision=%d en_lista=1 aliado=(%.2f,%.2f,%.2f) dueno=(%.2f,%.2f,%.2f)",
					(unsigned)GetBot()->GetID(), dist, pPet->GetTeleportFollowDistance(), (unsigned)GetBot()->GetCharStateID(), GetBot()->GetCollision() ? 1 : 0,
					GetBot()->GetCurLoc().x, GetBot()->GetCurLoc().y, GetBot()->GetCurLoc().z,
					pOwner->GetCurLoc().x, pOwner->GetCurLoc().y, pOwner->GetCurLoc().z);
		}
		return m_status;
	}

	const bool bTeleported = GetBot()->GetBotController()->ChangeControlState_Teleporting(pOwner->GetWorldID(), pOwner->GetWorldTblidx(), pOwner->GetCurLoc(), pOwner->GetCurDir());
	if (bTraceAlly)
	{
		float dx = pOwner->GetCurLoc().x - GetBot()->GetCurLoc().x;
		float dz = pOwner->GetCurLoc().z - GetBot()->GetCurLoc().z;
		RuedaSrvTrace::Log("teleport_eval handle=%u dist=%.2f fuera_de_%.0f orden_teletransporte=%d estado=%u ai=%d colision=%d en_lista=1 aliado=(%.2f,%.2f,%.2f) dueno=(%.2f,%.2f,%.2f)",
			(unsigned)GetBot()->GetID(), sqrtf(dx * dx + dz * dz), pPet->GetTeleportFollowDistance(), bTeleported ? 1 : 0,
			(unsigned)GetBot()->GetCharStateID(),
			GetBot()->GetBotController() ? GetBot()->GetBotController()->GetCurrentStateID() : -1,
			GetBot()->GetCollision() ? 1 : 0,
			GetBot()->GetCurLoc().x, GetBot()->GetCurLoc().y, GetBot()->GetCurLoc().z,
			pOwner->GetCurLoc().x, pOwner->GetCurLoc().y, pOwner->GetCurLoc().z);
	}
	if (bTeleported)
		m_status = CHANGED;
	else
		m_status = FAILED;

	return m_status;
}


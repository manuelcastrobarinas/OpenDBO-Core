#include "precomp_dboclient.h"
#include "MaterialDisassembleGui.h"

// presentation
#include "NtlPLGuiManager.h"

// simulation
#include "NtlSLGlobal.h"
#include "NtlSLLogic.h"
#include "NtlWorldConcept.h"
#include "NtlWorldConceptNPCCommu.h"

// dbo
#include "DboDef.h"
#include "DboEvent.h"
#include "DboEventGenerator.h"
#include "DboGlobal.h"
#include "DboLogic.h"
#include "DialogManager.h"
#include "DisplayStringManager.h"


CMaterialDisassembleGui::CMaterialDisassembleGui(const RwChar* pName)
: CNtlPLGui(pName)
{
	m_pbtnClose = NULL;
	m_pbtnCloseDialog = NULL;
	m_pbtnDisassemble = NULL;
	m_pstbTitle = NULL;
	m_pflsDisassembleEffect = NULL;
	m_hNPCSerial = INVALID_SERIAL_ID;
}

CMaterialDisassembleGui::~CMaterialDisassembleGui(VOID)
{
}

RwBool CMaterialDisassembleGui::Create(VOID)
{
	NTL_FUNCTION("CMaterialDisassembleGui::Create");

	// Game.rsr / GameCommon.srf are already loaded by CGameGuiGroup::LoadCommonScript.
	// MaterialDisassemble.srf also needs Mascot.rsr (rsrMascot / wnd_mascot.png).
	if (!CNtlPLGui::Create("gui\\Mascot.rsr", "gui\\MaterialDisassemble.srf", "gui\\MaterialDisassemble.frm"))
		NTL_RETURN(FALSE);

	CNtlPLGui::CreateComponents(GetNtlGuiManager()->GetGuiManager());

	m_pThis = (gui::CDialog*)GetComponent("dlgMain");
	m_pstbTitle = (gui::CStaticBox*)GetComponent("stbTitle");
	m_pbtnClose = (gui::CButton*)GetComponent("btnClose");
	m_pbtnDisassemble = (gui::CButton*)GetComponent("btnDisassemble");
	m_pbtnCloseDialog = (gui::CButton*)GetComponent("btnCloseDialog");
	m_pflsDisassembleEffect = (gui::CFlash*)GetComponent("flsDisassembleEffect");

	if (!m_pThis || !m_pstbTitle || !m_pbtnClose || !m_pbtnDisassemble || !m_pbtnCloseDialog)
		NTL_RETURN(FALSE);

	m_pstbTitle->SetText(GetDisplayStringManager()->GetString("DST_DISASSEMBLE_TITLE"));
	m_pbtnDisassemble->SetText(GetDisplayStringManager()->GetString("DST_DISASSEMBLE_EXCUTE"));
	m_pbtnCloseDialog->SetText(GetDisplayStringManager()->GetString("DST_DISASSEMBLE_CLOSE"));

	if (m_pflsDisassembleEffect)
		m_pflsDisassembleEffect->Show(false);

	m_slotClickClose = m_pbtnClose->SigClicked().Connect(this, &CMaterialDisassembleGui::OnClickClose);
	m_slotClickCloseDialog = m_pbtnCloseDialog->SigClicked().Connect(this, &CMaterialDisassembleGui::OnClickClose);
	m_slotClickDisassemble = m_pbtnDisassemble->SigClicked().Connect(this, &CMaterialDisassembleGui::OnClickDisassemble);
	m_slotCaptureMouseDown = GetNtlGuiManager()->GetGuiManager()->SigCaptureMouseDown().Connect(this, &CMaterialDisassembleGui::OnCaptureMouseDown);

	Show(false);

	LinkMsg(g_EventNPCDialogOpen, 0);
	LinkMsg(g_EventDialog, 0);
	LinkMsg(g_EventGameServerChangeOut);

	m_pThis->SetPriority(dDIALOGPRIORITY_DEFAULT);

	NTL_RETURN(TRUE);
}

VOID CMaterialDisassembleGui::Destroy(VOID)
{
	UnLinkMsg(g_EventNPCDialogOpen);
	UnLinkMsg(g_EventDialog);
	UnLinkMsg(g_EventGameServerChangeOut);

	CNtlPLGui::DestroyComponents();
	CNtlPLGui::Destroy();
}

RwInt32 CMaterialDisassembleGui::SwitchDialog(bool bOpen)
{
	if (bOpen)
	{
		CNtlWorldConceptNPCCOMMU* pWorldConceptController = reinterpret_cast<CNtlWorldConceptNPCCOMMU*>(GetNtlWorldConcept()->GetWorldConceptController(WORLD_PLAY_NPC_COMMU));
		if (pWorldConceptController)
			pWorldConceptController->ChangeState(WORLD_NPC_ITEM_UPGRADE);

		RaiseTop();
		PositionAlign(GetDboGlobal()->GetScreenWidth(), GetDboGlobal()->GetScreenHeight());
		Show(true);
	}
	else
	{
		Show(false);
		Logic_CancelNpcFacing();
		m_hNPCSerial = INVALID_SERIAL_ID;
	}

	return 1;
}

VOID CMaterialDisassembleGui::HandleEvents(RWS::CMsg& msg)
{
	if (msg.Id == g_EventNPCDialogOpen)
	{
		SDboNpcDialogOpen* pData = reinterpret_cast<SDboNpcDialogOpen*>(msg.pData);

		if (pData->eDialog != DIALOG_MATERIAL_DISASSEMBLE)
			return;

		m_hNPCSerial = pData->hSerialId;
		GetDialogManager()->OpenDialog(DIALOG_MATERIAL_DISASSEMBLE, GetNtlSLGlobal()->GetSobAvatar()->GetSerialID());
	}
	else if (msg.Id == g_EventDialog)
	{
		SDboEventDialog* pData = reinterpret_cast<SDboEventDialog*>(msg.pData);
		if (pData->iType == DIALOGEVENT_NPC_BYEBYE && pData->iDestDialog == DIALOG_MATERIAL_DISASSEMBLE)
			GetDialogManager()->CloseDialog(DIALOG_MATERIAL_DISASSEMBLE);
	}
	else if (msg.Id == g_EventGameServerChangeOut)
	{
		GetDialogManager()->CloseDialog(DIALOG_MATERIAL_DISASSEMBLE);
	}
}

VOID CMaterialDisassembleGui::PositionAlign(RwInt32 nScreenWidth, RwInt32 nScreenHeight)
{
	m_pThis->SetPosition((nScreenWidth - m_pThis->GetWidth()) / 2, (nScreenHeight - m_pThis->GetHeight()) / 2);
}

VOID CMaterialDisassembleGui::OnClickClose(gui::CComponent* pComponent)
{
	GetDialogManager()->CloseDialog(DIALOG_MATERIAL_DISASSEMBLE);
}

VOID CMaterialDisassembleGui::OnClickDisassemble(gui::CComponent* pComponent)
{
	// Original client has no UG/GU packet for this window. Do not invent server logic.
}

VOID CMaterialDisassembleGui::OnCaptureMouseDown(const CKey& key)
{
	CAPTURE_MOUSEDOWN_RAISE(DIALOG_MATERIAL_DISASSEMBLE, key.m_fX, key.m_fY);
}

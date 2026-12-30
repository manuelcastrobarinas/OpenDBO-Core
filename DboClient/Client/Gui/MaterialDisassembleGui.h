////////////////////////////////////////////////////////////////////////////////
// File: MaterialDisassembleGui.h
// Desc: Minimal loader for gui\MaterialDisassemble.frm.
//       The original tree has no C++ class, DIALOG_ id, NPC flag or UG/GU
//       packet for this window. Open/close only; no server logic.
////////////////////////////////////////////////////////////////////////////////

#ifndef __MATERIAL_DISASSEMBLE_GUI_H__
#define __MATERIAL_DISASSEMBLE_GUI_H__

#include "NtlPLGui.h"
#include "ceventhandler.h"

class CMaterialDisassembleGui : public CNtlPLGui, public RWS::CEventHandler
{
public:
	CMaterialDisassembleGui(const RwChar* pName);
	~CMaterialDisassembleGui(VOID);

	RwBool	Create(VOID);
	VOID	Destroy(VOID);

	RwInt32	SwitchDialog(bool bOpen);
	VOID	HandleEvents(RWS::CMsg& msg);

	VOID	PositionAlign(RwInt32 nScreenWidth, RwInt32 nScreenHeight);

private:
	VOID	OnClickClose(gui::CComponent* pComponent);
	VOID	OnClickDisassemble(gui::CComponent* pComponent);
	VOID	OnCaptureMouseDown(const CKey& key);

	gui::CSlot			m_slotClickClose;
	gui::CSlot			m_slotClickCloseDialog;
	gui::CSlot			m_slotClickDisassemble;
	gui::CSlot			m_slotCaptureMouseDown;

	gui::CButton*		m_pbtnClose;
	gui::CButton*		m_pbtnCloseDialog;
	gui::CButton*		m_pbtnDisassemble;
	gui::CStaticBox*	m_pstbTitle;
	gui::CFlash*		m_pflsDisassembleEffect;

	RwUInt32			m_hNPCSerial;
};

#endif//__MATERIAL_DISASSEMBLE_GUI_H__

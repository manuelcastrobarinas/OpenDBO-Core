/******************************************************************************
* File			: CharWheelGui.h
* Abstract		: Minimal character-wheel window, built in code like ChipFusion.
*****************************************************************************/

#ifndef __CHAR_WHEEL_GUI_H__
#define __CHAR_WHEEL_GUI_H__

#pragma once

#include "ceventhandler.h"
#include "NtlPLGui.h"
#include "NtlSharedDef.h"

class CCharWheelGui : public CNtlPLGui, public RWS::CEventHandler
{
public:
	CCharWheelGui(const RwChar* pName);
	~CCharWheelGui(VOID);

	static CCharWheelGui* GetInstance(VOID) { return m_pInstance; }

	RwBool		Create(VOID);
	VOID		Destroy(VOID);
	RwInt32		SwitchDialog(bool bOpen);
	VOID		HandleEvents(RWS::CMsg& msg);
	VOID		Refresh(VOID);

private:
	VOID		OnClickInvoke1(gui::CComponent* pComponent);
	VOID		OnClickInvoke2(gui::CComponent* pComponent);
	VOID		OnClickCloseSlot1(gui::CComponent* pComponent);
	VOID		OnClickCloseSlot2(gui::CComponent* pComponent);
	VOID		OnClickClose(gui::CComponent* pComponent);
	CHARACTERID	ReadCharId(gui::CInputBox* pBox);

	gui::CSlot			m_slotInvoke1;
	gui::CSlot			m_slotInvoke2;
	gui::CSlot			m_slotClose1;
	gui::CSlot			m_slotClose2;
	gui::CSlot			m_slotClose;

	gui::CStaticBox*	m_pTitle;
	gui::CStaticBox*	m_pPrincipal;
	gui::CStaticBox*	m_pStatus1;
	gui::CStaticBox*	m_pStatus2;
	gui::CStaticBox*	m_pHint;
	gui::CInputBox*		m_pInput1;
	gui::CInputBox*		m_pInput2;
	gui::CButton*		m_pBtnInvoke1;
	gui::CButton*		m_pBtnInvoke2;
	gui::CButton*		m_pBtnClose1;
	gui::CButton*		m_pBtnClose2;
	gui::CButton*		m_pBtnClose;

	static CCharWheelGui* m_pInstance;
};

#endif

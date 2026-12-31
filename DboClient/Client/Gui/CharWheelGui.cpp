#include "precomp_dboclient.h"
#include "CharWheelGui.h"

#include "NtlPLGuiManager.h"
#include "NtlSLLogic.h"
#include "NtlSobAvatar.h"
#include "NtlSLGlobal.h"

#include "DboGlobal.h"
#include "DialogManager.h"
#include "CharWheelSession.h"
#include "LobbyManager.h"

namespace
{
	const int WND_W = 560;
	const int WND_H = 360;
	const int TITLE_H = 26;
	const COLORREF COL_TEXT = RGB(238, 238, 238);
	const COLORREF COL_GOLD = RGB(255, 208, 74);

	CRectangle Rect(int x, int y, int w, int h) { CRectangle r; r.SetRectWH(x, y, w, h); return r; }

	gui::CSurface ColorSurface(int w, int h, COLORREF color, unsigned char alpha)
	{
		gui::CSurface s;
		s.m_Original.rtRect = Rect(0, 0, w, h);
		s.m_Original.uRed = GetRValue(color);
		s.m_Original.uGreen = GetGValue(color);
		s.m_Original.uBlue = GetBValue(color);
		s.m_Original.uAlpha = alpha;
		s.m_SnapShot = s.m_Original;
		return s;
	}

	gui::CPanel* Panel(gui::CComponent* parent, int x, int y, int w, int h, COLORREF col, unsigned char alpha)
	{
		gui::CPanel* p = NTL_NEW gui::CPanel(Rect(x, y, w, h), parent, GetNtlGuiManager()->GetSurfaceManager());
		p->AddSurface(ColorSurface(w, h, col, alpha));
		p->Enable(false);
		return p;
	}

	gui::CStaticBox* Label(gui::CComponent* parent, int x, int y, int w, int h, DWORD style, COLORREF col, int fontSize, const WCHAR* text)
	{
		gui::CStaticBox* p = NTL_NEW gui::CStaticBox(Rect(x, y, w, h), parent, GetNtlGuiManager()->GetSurfaceManager(), style);
		p->CreateFontStd(DEFAULT_FONT, fontSize, DEFAULT_FONT_ATTR);
		p->SetTextColor(col);
		p->Enable(false);
		p->SetText(text);
		return p;
	}

	gui::CSurface CommonSurface(const char* name, int w, int h)
	{
		gui::CSurface s = GetNtlGuiManager()->GetSurfaceManager()->GetSurface("GameCommon.srf", name);
		if (w > 0 && h > 0)
		{
			s.m_Original.rtRect.SetRectWH(0, 0, w, h);
			s.m_SnapShot = s.m_Original;
		}
		return s;
	}

	void StyleButton(gui::CButton* pBtn, const WCHAR* pText)
	{
		pBtn->AddSurfaceUp(CommonSurface("srfCommonBtnUp", 0, 0));
		pBtn->AddSurfaceFocus(CommonSurface("srfCommonBtnFoc", 0, 0));
		pBtn->AddSurfaceDown(CommonSurface("srfCommonBtnDown", 0, 0));
		pBtn->AddSurfaceDisabled(CommonSurface("srfCommonBtnDown", 0, 0));
		pBtn->SetTextFont(DEFAULT_FONT, 90, DEFAULT_FONT_ATTR);
		pBtn->SetTextUpColor(RGB(255, 255, 255));
		pBtn->SetTextFocusColor(RGB(255, 232, 150));
		pBtn->SetTextDownColor(RGB(200, 200, 200));
		pBtn->SetTextDisableColor(RGB(120, 120, 120));
		pBtn->SetText(std::wstring(pText));
	}
}

CCharWheelGui* CCharWheelGui::m_pInstance = NULL;

CCharWheelGui::CCharWheelGui(const RwChar* pName)
	: CNtlPLGui(pName)
	, m_pTitle(NULL), m_pPrincipal(NULL), m_pStatus1(NULL), m_pStatus2(NULL), m_pHint(NULL)
	, m_pInput1(NULL), m_pInput2(NULL)
	, m_pBtnInvoke1(NULL), m_pBtnInvoke2(NULL), m_pBtnClose1(NULL), m_pBtnClose2(NULL), m_pBtnClose(NULL)
{
}

CCharWheelGui::~CCharWheelGui(VOID)
{
}

RwBool CCharWheelGui::Create(VOID)
{
	NTL_FUNCTION("CCharWheelGui::Create");

	if (!CNtlPLGui::Create("", "", ""))
		NTL_RETURN(FALSE);

	m_pInstance = this;

	m_pThis = NTL_NEW gui::CDialog(Rect(0, 0, WND_W, WND_H), GetNtlGuiManager()->GetGuiManager(), GetNtlGuiManager()->GetSurfaceManager());
	m_pThis->SetMovable(TRUE);
	m_pThis->SetFrameSize(Rect(0, 0, WND_W, TITLE_H));

	Panel(m_pThis, 0, 0, WND_W, WND_H, RGB(176, 140, 56), 240);
	Panel(m_pThis, 1, 1, WND_W - 2, WND_H - 2, RGB(18, 20, 30), 240);
	Panel(m_pThis, 1, 1, WND_W - 2, TITLE_H - 1, RGB(34, 30, 18), 240);
	Panel(m_pThis, 1, TITLE_H - 1, WND_W - 2, 1, RGB(200, 160, 60), 230);

	m_pTitle = Label(m_pThis, 10, 0, 500, TITLE_H, COMP_TEXT_LEFT | COMP_TEXT_VERTICAL_CENTER, COL_GOLD, 110, L"Rueda de personajes");
	m_pPrincipal = Label(m_pThis, 16, 36, 528, 22, COMP_TEXT_LEFT | COMP_TEXT_VERTICAL_CENTER, COL_TEXT, 90, L"Principal: -");

	Label(m_pThis, 16, 68, 280, 20, COMP_TEXT_LEFT | COMP_TEXT_VERTICAL_CENTER, COL_TEXT, 90, L"Aliado izquierda (charId)");
	m_pInput1 = NTL_NEW gui::CInputBox(Rect(16, 90, 120, 22), m_pThis, GetNtlGuiManager()->GetSurfaceManager());
	m_pInput1->SetNumberOnly(TRUE);
	m_pInput1->SetMaxLength(10);
	m_pBtnInvoke1 = NTL_NEW gui::CButton(Rect(146, 88, 120, 26), m_pThis, GetNtlGuiManager()->GetSurfaceManager());
	StyleButton(m_pBtnInvoke1, L"Invocar");
	m_pBtnClose1 = NTL_NEW gui::CButton(Rect(276, 88, 140, 26), m_pThis, GetNtlGuiManager()->GetSurfaceManager());
	StyleButton(m_pBtnClose1, L"Cerrar hueco");
	m_pStatus1 = Label(m_pThis, 16, 116, 528, 36, COMP_TEXT_LEFT, COL_TEXT, 90, L"Vacio");

	Label(m_pThis, 16, 156, 280, 20, COMP_TEXT_LEFT | COMP_TEXT_VERTICAL_CENTER, COL_TEXT, 90, L"Aliado derecha (charId)");
	m_pInput2 = NTL_NEW gui::CInputBox(Rect(16, 178, 120, 22), m_pThis, GetNtlGuiManager()->GetSurfaceManager());
	m_pInput2->SetNumberOnly(TRUE);
	m_pInput2->SetMaxLength(10);
	m_pBtnInvoke2 = NTL_NEW gui::CButton(Rect(146, 176, 120, 26), m_pThis, GetNtlGuiManager()->GetSurfaceManager());
	StyleButton(m_pBtnInvoke2, L"Invocar");
	m_pBtnClose2 = NTL_NEW gui::CButton(Rect(276, 176, 140, 26), m_pThis, GetNtlGuiManager()->GetSurfaceManager());
	StyleButton(m_pBtnClose2, L"Cerrar hueco");
	m_pStatus2 = Label(m_pThis, 16, 204, 528, 36, COMP_TEXT_LEFT, COL_TEXT, 90, L"Vacio");

	m_pHint = Label(m_pThis, 16, 248, 528, 96, COMP_TEXT_LEFT, COL_TEXT, 85, L"Alt abre o cierra. Hueco vacio: curandero (izq) o tanque (der). charId real invoca secundario de la cuenta.");

	m_pBtnClose = NTL_NEW gui::CButton(Rect(WND_W - 21, 6, 14, 14), m_pThis, GetNtlGuiManager()->GetSurfaceManager());
	m_pBtnClose->AddSurfaceUp(CommonSurface("srfCloseBtnUp", 0, 0));
	m_pBtnClose->AddSurfaceFocus(CommonSurface("srfCloseBtnFoc", 0, 0));
	m_pBtnClose->AddSurfaceDown(CommonSurface("srfCloseBtnDown", 0, 0));
	m_pBtnClose->AddSurfaceDisabled(CommonSurface("srfCloseBtnDis", 0, 0));

	m_slotInvoke1 = m_pBtnInvoke1->SigClicked().Connect(this, &CCharWheelGui::OnClickInvoke1);
	m_slotInvoke2 = m_pBtnInvoke2->SigClicked().Connect(this, &CCharWheelGui::OnClickInvoke2);
	m_slotClose1 = m_pBtnClose1->SigClicked().Connect(this, &CCharWheelGui::OnClickCloseSlot1);
	m_slotClose2 = m_pBtnClose2->SigClicked().Connect(this, &CCharWheelGui::OnClickCloseSlot2);
	m_slotClose = m_pBtnClose->SigClicked().Connect(this, &CCharWheelGui::OnClickClose);

	Show(false);
	NTL_RETURN(TRUE);
}

VOID CCharWheelGui::Destroy(VOID)
{
	NTL_FUNCTION("CCharWheelGui::Destroy");
	if (m_pInstance == this)
		m_pInstance = NULL;
	if (m_pThis)
	{
		NTL_DELETE(m_pThis);
		m_pThis = NULL;
	}
	CNtlPLGui::Destroy();
	NTL_RETURNVOID();
}

RwInt32 CCharWheelGui::SwitchDialog(bool bOpen)
{
	if (bOpen)
	{
		m_pThis->SetPosition(GetDboGlobal()->GetScreenWidth() / 2 - WND_W / 2, GetDboGlobal()->GetScreenHeight() / 2 - WND_H / 2);
		Refresh();
	}
	Show(bOpen);
	return TRUE;
}

VOID CCharWheelGui::HandleEvents(RWS::CMsg& msg)
{
	UNREFERENCED_PARAMETER(msg);
}

VOID CCharWheelGui::Refresh(VOID)
{
	CCharWheelSession* pWheel = CCharWheelSession::GetInstance();
	WCHAR awch[256];
	swprintf_s(awch, L"Principal: %u", pWheel->GetPrincipalCharId());
	m_pPrincipal->SetText(awch);
	m_pStatus1->SetText(pWheel->GetSlotStatus(1));
	m_pStatus2->SetText(pWheel->GetSlotStatus(2));

	WCHAR hint[512];
	wcscpy_s(hint, L"Alt abre o cierra. Hueco vacio: curandero (izq) o tanque (der). Personajes de esta cuenta:");
	int nOwned = 0;
	CLobbyManager* pMgr = GetLobbyManager();
	CLobby* pLobby = pMgr ? pMgr->GetLobby(pMgr->GetSelectedServerHandle()) : NULL;
	if (pLobby)
	{
		for (RwUInt8 i = 0; i < pLobby->GetCharacterCount(); ++i)
		{
			sLOBBY_CHARACTER* pChar = pLobby->GetCharacter(i);
			if (!pChar)
				continue;
			WCHAR one[32];
			swprintf_s(one, L" %u", pChar->tSummary.charId);
			wcscat_s(hint, one);
			++nOwned;
		}
	}
	if (nOwned < 2)
		wcscat_s(hint, L" (sin otro personaje; deja vacio para aliado por defecto).");
	m_pHint->SetText(hint);
}

CHARACTERID CCharWheelGui::ReadCharId(gui::CInputBox* pBox)
{
	if (!pBox || !pBox->GetText())
		return 0;
	return (CHARACTERID)_wtoi(pBox->GetText());
}

VOID CCharWheelGui::OnClickInvoke1(gui::CComponent* pComponent)
{
	UNREFERENCED_PARAMETER(pComponent);
	CHARACTERID charId = ReadCharId(m_pInput1);
	CCharWheelSession* pWheel = CCharWheelSession::GetInstance();
	if (charId == 0 || charId == NTL_CHAR_WHEEL_DEFAULT_HEALER_ID)
		pWheel->RequestDefaultAlly(1, NTL_CHAR_WHEEL_DEFAULT_HEALER);
	else if (charId == NTL_CHAR_WHEEL_DEFAULT_TANK_ID)
		pWheel->RequestDefaultAlly(1, NTL_CHAR_WHEEL_DEFAULT_TANK);
	else
		pWheel->RequestSecondary(1, charId);
	Refresh();
}

VOID CCharWheelGui::OnClickInvoke2(gui::CComponent* pComponent)
{
	UNREFERENCED_PARAMETER(pComponent);
	CHARACTERID charId = ReadCharId(m_pInput2);
	CCharWheelSession* pWheel = CCharWheelSession::GetInstance();
	if (charId == 0 || charId == NTL_CHAR_WHEEL_DEFAULT_TANK_ID)
		pWheel->RequestDefaultAlly(2, NTL_CHAR_WHEEL_DEFAULT_TANK);
	else if (charId == NTL_CHAR_WHEEL_DEFAULT_HEALER_ID)
		pWheel->RequestDefaultAlly(2, NTL_CHAR_WHEEL_DEFAULT_HEALER);
	else
		pWheel->RequestSecondary(2, charId);
	Refresh();
}

VOID CCharWheelGui::OnClickCloseSlot1(gui::CComponent* pComponent)
{
	UNREFERENCED_PARAMETER(pComponent);
	CCharWheelSession::GetInstance()->CloseSlot(1);
	Refresh();
}

VOID CCharWheelGui::OnClickCloseSlot2(gui::CComponent* pComponent)
{
	UNREFERENCED_PARAMETER(pComponent);
	CCharWheelSession::GetInstance()->CloseSlot(2);
	Refresh();
}

VOID CCharWheelGui::OnClickClose(gui::CComponent* pComponent)
{
	UNREFERENCED_PARAMETER(pComponent);
	GetDialogManager()->CloseDialog(DIALOG_CHAR_WHEEL);
}

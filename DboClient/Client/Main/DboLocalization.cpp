#include "precomp_dboclient.h"
#include "DboLocalization.h"

#include <stdio.h>
#include <map>

#include "DisplayStringManager.h"
#include "NtlSLApi.h"
#include "TableContainer.h"
#include "TextAllTable.h"
#include "QuestTextDataTable.h"
#include "NtlPLResourcePack.h"
#include "NtlPackImage.h"
#include "NtlDebug.h"
#include <string.h>
// m_mapFontResource es privado en gui::CFontManager; se expone solo en esta unidad para leer las fuentes sin cambiar NtlGui.
#define private public
#include "gui_fontmanager.h"
#undef private

namespace
{
	std::string g_strLanguage = "english";

	std::string Lower(std::string s)
	{
		for (size_t i = 0; i < s.size(); ++i)
			if (s[i] >= 'A' && s[i] <= 'Z') s[i] = (char)(s[i] - 'A' + 'a');
		return s;
	}

	bool ReadBytes(const char* pszPath, std::vector<unsigned char>& out)
	{
		FILE* fp = NULL;
		if (fopen_s(&fp, pszPath, "rb") != 0 || fp == NULL)
			return false;
		fseek(fp, 0, SEEK_END);
		long n = ftell(fp);
		fseek(fp, 0, SEEK_SET);
		if (n < 0)
		{
			fclose(fp);
			return false;
		}
		out.resize((size_t)n);
		if (n > 0)
			fread(&out[0], 1, (size_t)n, fp);
		fclose(fp);
		return true;
	}

	bool FileExists(const char* pszPath)
	{
		FILE* fp = NULL;
		if (fopen_s(&fp, pszPath, "rb") != 0 || fp == NULL)
			return false;
		fclose(fp);
		return true;
	}

	void AppendUtf8(std::wstring& out, unsigned int cp)
	{
		if (cp >= 0x10000)
		{
			cp -= 0x10000;
			out.push_back((wchar_t)(0xD800 + (cp >> 10)));
			out.push_back((wchar_t)(0xDC00 + (cp & 0x3FF)));
		}
		else
			out.push_back((wchar_t)cp);
	}

	// Devuelve false si los bytes no son UTF-8 valido.
	bool DecodeUtf8(const unsigned char* p, size_t n, std::wstring& out)
	{
		size_t i = 0;
		while (i < n)
		{
			unsigned char c = p[i];
			unsigned int cp = 0;
			size_t extra = 0;
			if (c < 0x80) { cp = c; extra = 0; }
			else if ((c & 0xE0) == 0xC0) { cp = c & 0x1F; extra = 1; }
			else if ((c & 0xF0) == 0xE0) { cp = c & 0x0F; extra = 2; }
			else if ((c & 0xF8) == 0xF0) { cp = c & 0x07; extra = 3; }
			else return false;
			if (i + extra >= n) return false;
			for (size_t k = 1; k <= extra; ++k)
			{
				unsigned char cc = p[i + k];
				if ((cc & 0xC0) != 0x80) return false;
				cp = (cp << 6) | (cc & 0x3F);
			}
			if ((extra == 1 && cp < 0x80) || (extra == 2 && cp < 0x800) || (extra == 3 && cp < 0x10000)) return false;
			if (cp > 0x10FFFF || (cp >= 0xD800 && cp <= 0xDFFF)) return false;
			AppendUtf8(out, cp);
			i += extra + 1;
		}
		return true;
	}

	void DecodeBytes(const std::vector<unsigned char>& b, std::wstring& out)
	{
		out.clear();
		if (b.size() >= 2 && b[0] == 0xFF && b[1] == 0xFE)
		{
			size_t n = (b.size() - 2) / 2;
			out.resize(n);
			for (size_t i = 0; i < n; ++i)
				out[i] = (wchar_t)(b[2 + i * 2] | (b[3 + i * 2] << 8));
			return;
		}
		size_t off = 0;
		bool bUtf8Bom = false;
		if (b.size() >= 3 && b[0] == 0xEF && b[1] == 0xBB && b[2] == 0xBF)
		{
			off = 3;
			bUtf8Bom = true;
		}
		if (b.size() > off && DecodeUtf8(&b[off], b.size() - off, out))
			return;
		out.clear();
		if (bUtf8Bom)
		{
			// BOM UTF-8 pero contenido invalido: se intenta igual sin validar.
		}
		if (b.size() > off)
		{
			int n = MultiByteToWideChar(GetACP(), 0, (const char*)&b[off], (int)(b.size() - off), NULL, 0);
			if (n > 0)
			{
				out.resize((size_t)n);
				MultiByteToWideChar(GetACP(), 0, (const char*)&b[off], (int)(b.size() - off), &out[0], n);
			}
		}
	}

	std::string LangPath(const char* pszLanguage, const char* pszRelative)
	{
		std::string s = ".\\localization\\";
		s += pszLanguage;
		s += "\\";
		s += pszRelative;
		return s;
	}

	bool IsSpaceW(wchar_t c) { return c == L' ' || c == L'\t' || c == L'\r' || c == L'\n'; }
	bool IsOperatorW(wchar_t c) { return wcschr(L",=();{}<+-*/>", c) != NULL; }

	// Analiza CLAVE="texto" igual que CNtlTokenizerW: "" es comilla, // y # comentan fuera de comillas.
	void ParseLangDat(const std::wstring& s, std::map<std::string, std::wstring>& out)
	{
		size_t i = 0, n = s.size();
		std::string key;
		bool bHaveKey = false;
		while (i < n)
		{
			wchar_t c = s[i];
			if (IsSpaceW(c)) { ++i; continue; }
			if (c == L'#' || (c == L'/' && i + 1 < n && s[i + 1] == L'/'))
			{
				while (i < n && s[i] != L'\n') ++i;
				continue;
			}
			if (c == L'=') { ++i; continue; }
			if (c == L'"')
			{
				std::wstring val;
				++i;
				while (i < n)
				{
					if (s[i] == L'"')
					{
						if (i + 1 < n && s[i + 1] == L'"') { val.push_back(L'"'); i += 2; continue; }
						++i;
						break;
					}
					val.push_back(s[i]);
					++i;
				}
				if (bHaveKey && !val.empty())
					out[key] = val;
				bHaveKey = false;
				continue;
			}
			if (IsOperatorW(c)) { ++i; continue; }
			size_t st = i;
			while (i < n && !IsSpaceW(s[i]) && !IsOperatorW(s[i]) && s[i] != L'"' && s[i] != L'#') ++i;
			std::string tok;
			for (size_t k = st; k < i; ++k)
				tok.push_back(s[k] < 128 ? (char)s[k] : '?');
			key = tok;
			bHaveKey = true;
		}
	}

	struct SRow { unsigned int id; std::wstring text; };

	bool ReadU32(const std::vector<unsigned char>& b, size_t& p, unsigned int& v)
	{
		if (p + 4 > b.size()) return false;
		v = (unsigned int)b[p] | ((unsigned int)b[p + 1] << 8) | ((unsigned int)b[p + 2] << 16) | ((unsigned int)b[p + 3] << 24);
		p += 4;
		return true;
	}

	void ReadRows(const std::vector<unsigned char>& b, size_t& p, size_t end, std::vector<SRow>& rows)
	{
		if (p >= end) return;
		++p; // margen
		while (p + 6 <= end)
		{
			unsigned int id = 0;
			ReadU32(b, p, id);
			unsigned int len = (unsigned int)b[p] | ((unsigned int)b[p + 1] << 8);
			p += 2;
			if (p + len * 2 > end) break;
			SRow r;
			r.id = id;
			r.text.resize(len);
			for (unsigned int k = 0; k < len; ++k)
				r.text[k] = (wchar_t)(b[p + k * 2] | (b[p + k * 2 + 1] << 8));
			p += len * 2;
			rows.push_back(r);
		}
		p = end;
	}

	bool IsUsable(const std::wstring& t)
	{
		if (t.empty()) return false;
		if (t == L"@") return false;
		return true;
	}

	int OverlayTextAll(const char* pszPath)
	{
		std::vector<unsigned char> b;
		if (!ReadBytes(pszPath, b)) return -1;
		CTextAllTable* pAll = API_GetTableContainer() ? API_GetTableContainer()->GetTextAllTable() : NULL;
		if (!pAll) return -1;
		int nApplied = 0;
		size_t p = 0;
		while (p + 8 <= b.size())
		{
			unsigned int type = 0, len = 0;
			ReadU32(b, p, type);
			ReadU32(b, p, len);
			if (p + len > b.size()) break;
			size_t end = p + len;
			std::vector<SRow> rows;
			ReadRows(b, p, end, rows);
			if (type >= (unsigned int)CTextAllTable::TABLE_COUNT) continue;
			CTextTable* pTbl = pAll->GetTextTbl((CTextAllTable::TABLETYPE)type);
			if (!pTbl) continue;
			for (size_t k = 0; k < rows.size(); ++k)
			{
				if (!IsUsable(rows[k].text)) continue;
				sTEXT_TBLDAT* pDat = reinterpret_cast<sTEXT_TBLDAT*>(pTbl->FindData(rows[k].id));
				if (pDat)
				{
					pDat->wstrText = rows[k].text.c_str();
					++nApplied;
				}
			}
		}
		return nApplied;
	}

	int OverlayQuestText(const char* pszPath)
	{
		std::vector<unsigned char> b;
		if (!ReadBytes(pszPath, b)) return -1;
		CQuestTextDataTable* pTbl = API_GetTableContainer() ? API_GetTableContainer()->GetQuestTextDataTable() : NULL;
		if (!pTbl) return -1;
		size_t p = 0;
		std::vector<SRow> rows;
		ReadRows(b, p, b.size(), rows);
		int nApplied = 0;
		for (size_t k = 0; k < rows.size(); ++k)
		{
			if (!IsUsable(rows[k].text)) continue;
			sQUEST_TEXT_DATA_TBLDAT* pDat = reinterpret_cast<sQUEST_TEXT_DATA_TBLDAT*>(pTbl->FindData(rows[k].id));
			if (pDat)
			{
				pDat->wstrText = rows[k].text.c_str();
				++nApplied;
			}
		}
		return nApplied;
	}

	void OverlayDisplay(const char* pszLanguage, const char* pszFileName, unsigned int eType)
	{
		std::vector<unsigned char> b;
		std::string path = LangPath(pszLanguage, "language\\");
		path += pszFileName;
		if (!ReadBytes(path.c_str(), b)) return;
		std::wstring text;
		DecodeBytes(b, text);
		std::map<std::string, std::wstring> m;
		ParseLangDat(text, m);
		CDisplayStringManager* pMgr = GetDisplayStringManager();
		for (std::map<std::string, std::wstring>::const_iterator it = m.begin(); it != m.end(); ++it)
			pMgr->OverrideString(it->first, it->second, eType);
	}
}

void DboLoc_Init(const std::string& strLocalizeFolder)
{
	std::string s = Lower(strLocalizeFolder);
	if (s == "spanish" || s == "espanol" || s == "es")
		g_strLanguage = "spanish";
	else
		g_strLanguage = "english";
}

bool DboLoc_IsSpanish()
{
	return g_strLanguage == "spanish";
}

const char* DboLoc_GetLanguage()
{
	return g_strLanguage.c_str();
}

void DboLoc_OverlayDisplayStrings(const char* pszFileName, unsigned int eType)
{
	// El ingles corregido, si existe como archivo suelto, se aplica primero y sirve de respaldo.
	OverlayDisplay("english", pszFileName, eType);
	if (DboLoc_IsSpanish())
		OverlayDisplay("spanish", pszFileName, eType);
}

void DboLoc_OverlayTables()
{
	OverlayTextAll(LangPath("english", "data\\table_text_all_data.rdf").c_str());
	OverlayQuestText(LangPath("english", "data\\table_quest_text_data.rdf").c_str());
	if (DboLoc_IsSpanish())
	{
		OverlayTextAll(LangPath("spanish", "data\\table_text_all_data.rdf").c_str());
		OverlayQuestText(LangPath("spanish", "data\\table_quest_text_data.rdf").c_str());
	}
}

void DboLoc_ApplyFont()
{
	if (!DboLoc_IsSpanish())
		return;
	gui::CFontManager* pFm = gui::GetGuiFontManager();
	if (!pFm) return;
	std::map<std::string, gui::stGUIFONTINFO>::iterator itDefault = pFm->m_mapFontResource.find("Default");
	gui::stGUIFONTINFO* pDefault = (itDefault != pFm->m_mapFontResource.end()) ? &itDefault->second : NULL;
	std::map<std::string, gui::stGUIFONTINFO>::iterator itDetail = pFm->m_mapFontResource.find("detail");
	gui::stGUIFONTINFO* pDetail = (itDetail != pFm->m_mapFontResource.end()) ? &itDetail->second : NULL;
	if (pDefault && pDetail)
	{
		// "detail" usa DFHeiMedium.TTF, que tiene tildes y enie; SomaM no las tiene.
		pDefault->strFontname = pDetail->strFontname;
	}
}

std::string DboLoc_ResolveScriptPath(const char* pszPath)
{
	std::string orig = pszPath ? pszPath : "";
	if (!DboLoc_IsSpanish())
		return orig;
	std::string rel = orig;
	if (rel.size() > 2 && rel[0] == '.' && rel[1] == '\\')
		rel = rel.substr(2);
	for (size_t i = 0; i < rel.size(); ++i)
		if (rel[i] == '/') rel[i] = '\\';
	std::string cand = LangPath("spanish", rel.c_str());
	if (FileExists(cand.c_str()))
		return cand;
	return orig;
}

bool DboLoc_ReadTextFile(const char* pszPath, std::wstring& wstrOut)
{
	std::vector<unsigned char> b;
	if (!ReadBytes(pszPath, b))
		return false;
	DecodeBytes(b, wstrOut);
	return true;
}

void DboLoc_FlashPackLoad(const char* pFileName, void** pData, int* iSize)
{
	if (pData)
		*pData = NULL;
	if (iSize)
		*iSize = 0;
	if (DboLoc_IsSpanish() && pFileName && pFileName[0])
	{
		std::string rel = pFileName;
		if (rel.size() > 2 && rel[0] == '.' && (rel[1] == '\\' || rel[1] == '/'))
			rel = rel.substr(2);
		for (size_t i = 0; i < rel.size(); ++i)
			if (rel[i] == '/')
				rel[i] = '\\';
		std::string cand = LangPath("spanish", rel.c_str());
		std::vector<unsigned char> b;
		if (ReadBytes(cand.c_str(), b) && !b.empty())
		{
			BYTE* buf = NTL_NEW BYTE[b.size()];
			memcpy(buf, &b[0], b.size());
			if (pData)
				*pData = buf;
			if (iSize)
				*iSize = (int)b.size();
			return;
		}
	}
	FlashPackLoad(pFileName, pData, iSize);
}

namespace
{
	std::string LocNormalizeRel(const char* pszPath)
	{
		std::string rel = pszPath ? pszPath : "";
		if (rel.size() > 2 && rel[0] == '.' && (rel[1] == '\\' || rel[1] == '/'))
			rel = rel.substr(2);
		for (size_t i = 0; i < rel.size(); ++i)
		{
			if (rel[i] == '/')
				rel[i] = '\\';
			else if (rel[i] >= 'A' && rel[i] <= 'Z')
				rel[i] = (char)(rel[i] - 'A' + 'a');
		}
		return rel;
	}

	std::string LocBaseName(const std::string& rel)
	{
		size_t p = rel.find_last_of("\\/");
		if (p == std::string::npos)
			return rel;
		return rel.substr(p + 1);
	}

	bool LocContainsGuiTexPath(const char* pszPath)
	{
		if (!pszPath || !pszPath[0])
			return false;
		std::string p = LocNormalizeRel(pszPath);
		return p.find("texture\\gui") != std::string::npos;
	}
}

void DboLoc_GuiPackLoad(const char* pFileName, void** pData, unsigned int* uiSize)
{
	if (pData)
		*pData = NULL;
	if (uiSize)
		*uiSize = 0;
	if (DboLoc_IsSpanish() && pFileName && pFileName[0])
	{
		std::string rel = LocNormalizeRel(pFileName);
		std::string cand = LangPath("spanish", rel.c_str());
		std::vector<unsigned char> b;
		bool bOk = ReadBytes(cand.c_str(), b) && !b.empty();
		if (!bOk)
		{
			std::string base = LocBaseName(rel);
			if (!base.empty())
			{
				cand = LangPath("spanish", "gui\\");
				cand += base;
				bOk = ReadBytes(cand.c_str(), b) && !b.empty();
			}
		}
		if (bOk)
		{
			BYTE* buf = NTL_NEW BYTE[b.size()];
			memcpy(buf, &b[0], b.size());
			if (pData)
				*pData = buf;
			if (uiSize)
				*uiSize = (unsigned int)b.size();
			return;
		}
	}
	GuiPackLoad(pFileName, pData, uiSize);
}

struct RwTexture* DboLoc_TextureLoad(const char* pPath, const char* pFileName, const char* pMaskName)
{
	if (DboLoc_IsSpanish() && pFileName && pFileName[0] && LocContainsGuiTexPath(pPath))
	{
		std::string base = LocBaseName(LocNormalizeRel(pFileName));
		if (!base.empty())
		{
			std::string dir = ".\\localization\\spanish\\gui\\";
			std::string cand = dir + base;
			if (FileExists(cand.c_str()))
			{
				RwTexture* pTex = Ntl_LooseTextureRead(dir.c_str(), base.c_str(), pMaskName);
				if (pTex)
					return pTex;
			}
			dir = ".\\localization\\spanish\\texture\\gui\\";
			cand = dir + base;
			if (FileExists(cand.c_str()))
			{
				RwTexture* pTex = Ntl_LooseTextureRead(dir.c_str(), base.c_str(), pMaskName);
				if (pTex)
					return pTex;
			}
		}
	}
	return ResourcPackTextureLoad(pPath, pFileName, pMaskName);
}

namespace
{
	bool LocReadAll(const char* pszPath, std::string& out)
	{
		FILE* fp = NULL;
		if (fopen_s(&fp, pszPath, "rb") != 0 || fp == NULL)
			return false;
		out.clear();
		char buf[4096];
		size_t n = 0;
		while ((n = fread(buf, 1, sizeof(buf), fp)) > 0)
			out.append(buf, n);
		fclose(fp);
		return true;
	}

	bool LocWriteAll(const char* pszPath, const std::string& data)
	{
		FILE* fp = NULL;
		if (fopen_s(&fp, pszPath, "wb") != 0 || fp == NULL)
			return false;
		bool ok = data.empty() || fwrite(data.data(), 1, data.size(), fp) == data.size();
		fclose(fp);
		return ok;
	}
}

bool DboLoc_SaveLanguageToConfig(const char* pszFolder)
{
	if (pszFolder == NULL)
		return false;
	std::string folder = pszFolder;
	if (folder != "english" && folder != "spanish")
		return false;

	const char* pszPath = ".\\ConfigOptions.xml";
	std::string xml;
	if (!LocReadAll(pszPath, xml))
		return false;

	size_t tag = xml.find("<localize");
	if (tag != std::string::npos)
	{
		size_t tagEnd = xml.find('>', tag);
		if (tagEnd == std::string::npos)
			return false;
		size_t attr = xml.find("folder", tag);
		if (attr != std::string::npos && attr < tagEnd)
		{
			size_t eq = xml.find('=', attr + 6);
			if (eq == std::string::npos || eq > tagEnd)
				return false;
			size_t q1 = xml.find('"', eq + 1);
			if (q1 == std::string::npos || q1 > tagEnd)
				return false;
			size_t q2 = xml.find('"', q1 + 1);
			if (q2 == std::string::npos || q2 > tagEnd)
				return false;
			xml.replace(q1 + 1, q2 - q1 - 1, folder);
		}
		else
		{
			size_t ins = tagEnd;
			if (ins > tag && xml[ins - 1] == '/')
				--ins;
			xml.insert(ins, " folder=\"" + folder + "\" ");
		}
	}
	else
	{
		std::string elem = "<localize folder=\"" + folder + "\" />";
		size_t end = xml.find("</config_options>");
		if (end != std::string::npos)
			xml.insert(end, elem + "\r\n");
		else
			xml += "\r\n" + elem + "\r\n";
	}

	return LocWriteAll(pszPath, xml);
}

bool DboLoc_ChangeLanguageAndRestart(const char* pszFolder)
{
	if (pszFolder == NULL)
		return false;
	std::string folder = pszFolder;
	if (folder == DboLoc_GetLanguage())
		return false;
	if (!DboLoc_SaveLanguageToConfig(folder.c_str()))
		return false;

	WCHAR wszExe[MAX_PATH] = { 0, };
	WCHAR wszDir[MAX_PATH] = { 0, };
	if (GetModuleFileNameW(NULL, wszExe, MAX_PATH) == 0)
		return false;
	GetCurrentDirectoryW(MAX_PATH, wszDir);

	STARTUPINFOW si;
	PROCESS_INFORMATION pi;
	ZeroMemory(&si, sizeof(si));
	ZeroMemory(&pi, sizeof(pi));
	si.cb = sizeof(si);
	std::wstring cmd = L"\"";
	cmd += wszExe;
	cmd += L"\"";
	std::vector<WCHAR> cmdBuf(cmd.begin(), cmd.end());
	cmdBuf.push_back(L'\0');
	if (!CreateProcessW(wszExe, &cmdBuf[0], NULL, NULL, FALSE, 0, NULL, wszDir, &si, &pi))
		return false;
	CloseHandle(pi.hThread);
	CloseHandle(pi.hProcess);

	PostQuitMessage(0);
	return true;
}

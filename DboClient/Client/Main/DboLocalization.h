#pragma once

// DboLocalization.h - Soporte multiidioma nativo del cliente OpenDBO.
// El idioma se elige con <localize folder="..." /> de ConfigOptions.xml (english / spanish).
// El ingles es el idioma por defecto y el respaldo: cualquier texto que falte en el idioma
// elegido se queda en ingles. Los archivos traducidos son archivos sueltos en
// .\localization\<idioma>\ y no dependen de los packs.

#include <string>
#include <vector>

// Lee ConfigOptions.xml (ya cargado en CDboGlobal) y fija el idioma activo.
void DboLoc_Init(const std::string& strLocalizeFolder);

// true solo si el idioma activo es spanish.
bool DboLoc_IsSpanish();

// Nombre del idioma activo: "english" o "spanish".
const char* DboLoc_GetLanguage();

// Superpone los textos de interfaz traducidos sobre los ya cargados en ingles.
// eType: CDisplayStringManager::CLIENT_ONLY_MSG o SERVER_SYNC_RESULT_MSG.
void DboLoc_OverlayDisplayStrings(const char* pszFileName, unsigned int eType);

// Superpone las tablas de texto y de misiones traducidas. Llamar despues de API_SLInit.
void DboLoc_OverlayTables();

// Usa una fuente con tildes y enie solo si el idioma es spanish. Llamar despues de iniciar la GUI.
void DboLoc_ApplyFont();

// Devuelve la ruta del script traducido si existe para el idioma activo; si no, la ruta original.
// pszPath usa barras invertidas, por ejemplo "script\\help\\x.htm".
std::string DboLoc_ResolveScriptPath(const char* pszPath);

// Carga un Flash: si el idioma es spanish y existe .\localization\spanish\<ruta pedida>,
// usa esa copia suelta; si no, lee el pack original. La memoria se libera con NTL_ARRAY_DELETE.
void DboLoc_FlashPackLoad(const char* pFileName, void** pData, int* iSize);

// Carga GUI (.frm / .srf / .rsr): si el idioma es spanish y existe
// .\localization\spanish\<ruta pedida> (p. ej. gui\CharSelecter.frm) o
// .\localization\spanish\gui\<nombre>, usa esa copia suelta; si no, GuiPackLoad.
// No toca gui.pak. La memoria se libera con NTL_ARRAY_DELETE.
void DboLoc_GuiPackLoad(const char* pFileName, void** pData, unsigned int* uiSize);

// Carga de textura: si el idioma es spanish, la ruta es de GUI (texture\gui) y existe
// .\localization\spanish\gui\<archivo> (o spanish\texture\gui\<archivo>), lee el suelto;
// si no, ResourcPackTextureLoad. No toca tex.pak.
struct RwTexture;
struct RwTexture* DboLoc_TextureLoad(const char* pPath, const char* pFileName, const char* pMaskName);

// Lee un archivo suelto y lo convierte a UTF-16 (UTF-16 LE con BOM, UTF-8 con BOM o UTF-8 valido; si no, pagina ANSI).
bool DboLoc_ReadTextFile(const char* pszPath, std::wstring& wstrOut);

// Guarda pszFolder ("english" o "spanish") en <localize folder="..." /> de .\ConfigOptions.xml.
// Solo cambia ese valor; conserva el resto del archivo, incluido el BOM. Si no existe el elemento localize,
// lo inserta antes de </config_options>. Devuelve true si el archivo quedo guardado.
bool DboLoc_SaveLanguageToConfig(const char* pszFolder);

// Si pszFolder es distinto del idioma activo: lo guarda con DboLoc_SaveLanguageToConfig, lanza otra vez este
// mismo ejecutable con el mismo directorio de trabajo y pide cerrar la instancia actual (PostQuitMessage).
// Devuelve true si se guardo y se lanzo el nuevo proceso. Si es el idioma activo o falla el guardado, devuelve false.
bool DboLoc_ChangeLanguageAndRestart(const char* pszFolder);

#pragma once
// Traza acotada de la rueda (R33). Archivo junto al ejecutable: rueda_trace.log, 5 MB x 2.
// Solo escribe mientras hay una secundaria real o un aliado por defecto invocado.
#include <windows.h>
#include <stdio.h>
#include <stdarg.h>
#include <string.h>

namespace RuedaTrace
{
	enum { RT_MAX_WATCH = 8, RT_LIMIT = 5 * 1024 * 1024 };

	struct Watch { unsigned int charId; unsigned int handle; int slot; int kind; }; // kind 1 secundaria real, 2 aliado por defecto

	struct State
	{
		Watch w[RT_MAX_WATCH];
		int n;
		CRITICAL_SECTION cs;
		bool csInit;
		FILE* fp;
		char path[MAX_PATH];
		unsigned int lastSecKey[64];
		DWORD lastSecTick[64];
		int nSec;
	};

	inline State& S()
	{
		static State s;
		return s;
	}

	inline void Lock()
	{
		State& s = S();
		if (!s.csInit) { InitializeCriticalSection(&s.cs); s.csInit = true; }
		EnterCriticalSection(&s.cs);
	}
	inline void Unlock() { LeaveCriticalSection(&S().cs); }

	inline bool Active() { return S().n > 0; }

	inline void BuildPath()
	{
		State& s = S();
		if (s.path[0]) return;
		char exe[MAX_PATH];
		DWORD n = GetModuleFileNameA(NULL, exe, MAX_PATH);
		if (n == 0 || n >= MAX_PATH) { strcpy_s(s.path, "rueda_trace.log"); return; }
		char* slash = strrchr(exe, '\\');
		if (slash) { *(slash + 1) = 0; strcpy_s(s.path, exe); strcat_s(s.path, "rueda_trace.log"); }
		else strcpy_s(s.path, "rueda_trace.log");
	}

	inline void Stamp(FILE* fp, const char* tag)
	{
		SYSTEMTIME st;
		GetLocalTime(&st);
		fprintf(fp, "%04u-%02u-%02u %02u:%02u:%02u.%03u tick=%lu %s ",
			st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond, st.wMilliseconds,
			(unsigned long)GetTickCount(), tag);
	}

	inline void RotateIfNeeded()
	{
		State& s = S();
		if (!s.fp) return;
		long pos = ftell(s.fp);
		if (pos < RT_LIMIT) return;
		fclose(s.fp);
		s.fp = NULL;
		char p1[MAX_PATH], p2[MAX_PATH];
		strcpy_s(p1, s.path); strcat_s(p1, ".1");
		strcpy_s(p2, s.path); strcat_s(p2, ".2");
		DeleteFileA(p2);
		MoveFileA(p1, p2);
		MoveFileA(s.path, p1);
	}

	inline void OpenIfNeeded()
	{
		State& s = S();
		BuildPath();
		RotateIfNeeded();
		if (!s.fp) fopen_s(&s.fp, s.path, "a");
	}

	// Escribe aunque la vigilancia se este apagando. El llamador tiene el lock.
	inline void WriteAlways(const char* fmt, ...)
	{
		State& s = S();
		OpenIfNeeded();
		if (!s.fp) return;
		Stamp(s.fp, "CLI");
		va_list ap; va_start(ap, fmt);
		vfprintf(s.fp, fmt, ap);
		va_end(ap);
		fputc('\n', s.fp);
		fflush(s.fp);
	}

	inline void Log(const char* fmt, ...)
	{
		if (!Active()) return;
		Lock();
		State& s = S();
		OpenIfNeeded();
		if (s.fp)
		{
			Stamp(s.fp, "CLI");
			va_list ap; va_start(ap, fmt);
			vfprintf(s.fp, fmt, ap);
			va_end(ap);
			fputc('\n', s.fp);
			fflush(s.fp);
		}
		Unlock();
	}

	inline bool AllowPerSecond(unsigned int key)
	{
		State& s = S();
		DWORD now = GetTickCount();
		for (int i = 0; i < s.nSec; ++i)
		{
			if (s.lastSecKey[i] == key)
			{
				if (now - s.lastSecTick[i] < 1000) return false;
				s.lastSecTick[i] = now;
				return true;
			}
		}
		if (s.nSec < 64) { s.lastSecKey[s.nSec] = key; s.lastSecTick[s.nSec] = now; ++s.nSec; }
		return true;
	}

	inline void LogRate(unsigned int key, const char* fmt, ...)
	{
		if (!Active()) return;
		Lock();
		if (AllowPerSecond(key))
		{
			State& s = S();
			OpenIfNeeded();
			if (s.fp)
			{
				Stamp(s.fp, "CLI");
				va_list ap; va_start(ap, fmt);
				vfprintf(s.fp, fmt, ap);
				va_end(ap);
				fputc('\n', s.fp);
				fflush(s.fp);
			}
		}
		Unlock();
	}

	inline void SetWatch(int slot, unsigned int charId, unsigned int handle, int kind, bool on)
	{
		Lock();
		State& s = S();
		int found = -1;
		for (int i = 0; i < s.n; ++i)
			if (s.w[i].slot == slot && s.w[i].kind == kind) { found = i; break; }
		if (!on)
		{
			if (found >= 0)
			{
				WriteAlways("watch_off slot=%d kind=%d charId=%u handle=%u", slot, kind, s.w[found].charId, s.w[found].handle);
				s.w[found] = s.w[s.n - 1];
				--s.n;
			}
			Unlock();
			return;
		}
		if (found < 0 && s.n < RT_MAX_WATCH)
		{
			found = s.n++;
			s.w[found].handle = 0;
			s.w[found].charId = 0;
			WriteAlways("watch_on slot=%d kind=%d charId=%u handle=%u", slot, kind, charId, handle);
		}
		if (found >= 0)
		{
			s.w[found].slot = slot;
			s.w[found].kind = kind;
			if (charId) s.w[found].charId = charId;
			if (handle) s.w[found].handle = handle;
		}
		Unlock();
	}

	inline void RememberHandle(unsigned int charId, unsigned int handle)
	{
		if (!charId || !handle) return;
		Lock();
		State& s = S();
		for (int i = 0; i < s.n; ++i)
			if (s.w[i].kind == 1 && s.w[i].charId == charId) s.w[i].handle = handle;
		Unlock();
	}

	inline bool WatchedChar(unsigned int charId)
	{
		if (!charId) return false;
		State& s = S();
		for (int i = 0; i < s.n; ++i)
			if (s.w[i].kind == 1 && s.w[i].charId == charId) return true;
		return false;
	}

	inline bool WatchedHandle(unsigned int handle)
	{
		if (!handle) return false;
		State& s = S();
		for (int i = 0; i < s.n; ++i)
			if (s.w[i].handle == handle) return true;
		return false;
	}
}

#pragma once
// Traza acotada de la rueda en el GameServer (R33).
// /srv/dbo/logs/gameserver/channelN/rueda_trace.log, 5 MB x 2.
#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include <time.h>
#include <sys/time.h>

namespace RuedaSrvTrace
{
	enum { RT_LIMIT = 5 * 1024 * 1024 };

	struct State
	{
		FILE* fp;
		char path[512];
		unsigned int keys[128];
		unsigned long long lastMs[128];
		int nKeys;
		unsigned long long secStart;
		int secCount;
		int dropped;
	};

	inline State& S() { static State s; return s; }

	inline unsigned long long NowMs()
	{
		struct timeval tv;
		gettimeofday(&tv, NULL);
		return (unsigned long long)tv.tv_sec * 1000ULL + (unsigned long long)tv.tv_usec / 1000ULL;
	}

	inline void BuildPath()
	{
		State& s = S();
		if (s.path[0]) return;
		snprintf(s.path, sizeof(s.path), "/srv/dbo/logs/gameserver/channel0/rueda_trace.log");
	}

	inline void RotateIfNeeded()
	{
		State& s = S();
		if (!s.fp) return;
		long pos = ftell(s.fp);
		if (pos < RT_LIMIT) return;
		fclose(s.fp);
		s.fp = NULL;
		char p1[560], p2[560];
		snprintf(p1, sizeof(p1), "%s.1", s.path);
		snprintf(p2, sizeof(p2), "%s.2", s.path);
		remove(p2);
		rename(p1, p2);
		rename(s.path, p1);
	}

	inline bool GlobalCap()
	{
		State& s = S();
		unsigned long long now = NowMs();
		if (now - s.secStart >= 1000)
		{
			if (s.dropped > 0 && s.fp)
			{
				fprintf(s.fp, "SRV dropped_last_second=%d\n", s.dropped);
				s.dropped = 0;
			}
			s.secStart = now;
			s.secCount = 0;
		}
		if (s.secCount >= 40) { ++s.dropped; return false; }
		++s.secCount;
		return true;
	}

	inline void Log(const char* fmt, ...)
	{
		State& s = S();
		BuildPath();
		RotateIfNeeded();
		if (!s.fp) s.fp = fopen(s.path, "a");
		if (!s.fp) return;
		if (!GlobalCap()) return;
		struct timeval tv;
		gettimeofday(&tv, NULL);
		struct tm tmv;
		localtime_r(&tv.tv_sec, &tmv);
		fprintf(s.fp, "%04d-%02d-%02d %02d:%02d:%02d.%03d SRV ",
			tmv.tm_year + 1900, tmv.tm_mon + 1, tmv.tm_mday, tmv.tm_hour, tmv.tm_min, tmv.tm_sec, (int)(tv.tv_usec / 1000));
		va_list ap; va_start(ap, fmt);
		vfprintf(s.fp, fmt, ap);
		va_end(ap);
		fputc('\n', s.fp);
		fflush(s.fp);
	}

	inline bool AllowPerSecond(unsigned int key)
	{
		State& s = S();
		unsigned long long now = NowMs();
		for (int i = 0; i < s.nKeys; ++i)
		{
			if (s.keys[i] == key)
			{
				if (now - s.lastMs[i] < 1000) return false;
				s.lastMs[i] = now;
				return true;
			}
		}
		if (s.nKeys < 128) { s.keys[s.nKeys] = key; s.lastMs[s.nKeys] = now; ++s.nKeys; }
		return true;
	}
}

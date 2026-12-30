#include "stdafx.h"
#include "PacketEvent.h"
#include "NtlServerApp.h"
#include "NtlLog.h"
#include "NtlSession.h"
#include "NtlTickNetStats.h"
#include "NtlThread.h"


CPacketEvent::CPacketEvent()
{
	Init();
}

CPacketEvent::~CPacketEvent()
{
	Destroy();
}


void CPacketEvent::Init()
{
	m_nQueueMax = 0;
	m_nProcessed = 0;
	m_nSlow = 0;
	m_pWakeThread = NULL;
	QueryPerformanceFrequency(&m_qpcFreq);
}

unsigned int CPacketEvent::GetAndResetQueueMax()
{
	unsigned int n = m_nQueueMax;
	m_nQueueMax = 0;
	return n;
}

unsigned int CPacketEvent::GetAndResetProcessed()
{
	unsigned int n = m_nProcessed;
	m_nProcessed = 0;
	return n;
}

unsigned int CPacketEvent::GetAndResetSlow()
{
	unsigned int n = m_nSlow;
	m_nSlow = 0;
	return n;
}


void CPacketEvent::Destroy()
{
	ReleaseEvent();
}


void CPacketEvent::ReleaseEvent()
{
	for (CPacketEventObj* j = (CPacketEventObj*)m_processQueue.PopFront(); j; j = (CPacketEventObj*)m_processQueue.PopFront())
		SAFE_DELETE(j);

	m_eventQueueMutex.Lock();

	for (CPacketEventObj* j = (CPacketEventObj*)m_eventQueue.PopFront(); j; j = (CPacketEventObj*)m_eventQueue.PopFront())
		SAFE_DELETE(j);

	m_eventQueueMutex.Unlock();
}


void CPacketEvent::ProcessEventQueue()
{
	m_eventQueueMutex.Lock();

	m_eventQueue.Move(&m_processQueue);

	m_eventQueueMutex.Unlock();

	ProcessEvent();
}


void CPacketEvent::PostEvent(CPacketEventObj* pEvent)
{
	bool bWake = false;

	m_eventQueueMutex.Lock();
	m_eventQueue.PushBack(pEvent);
	{
		unsigned int nQ = (unsigned int)m_eventQueue.GetCount();
		if (nQ > m_nQueueMax)
			m_nQueueMax = nQ;
		bWake = nQ == 1;
	}
	m_eventQueueMutex.Unlock();

	// First packet of an empty queue: wake the main loop instead of letting it finish its wait.
	// The event stays signaled until the loop waits again, so nothing posted in between is missed.
	if (bWake && m_pWakeThread)
		CNtlThread::Notify(m_pWakeThread);
}

#include "NtlPacketCommon.h"
#include "NtlPacketUtil.h"
void CPacketEvent::ProcessEvent()
{
	LARGE_INTEGER freq, start, end;
	int nPackets = m_processQueue.GetCount();

	freq = m_qpcFreq;
	QueryPerformanceCounter(&start);

	for (CPacketEventObj* pEvent = (CPacketEventObj*)m_processQueue.GetFirst();
		pEvent;
		pEvent = (CPacketEventObj*)m_processQueue.GetFirst())
	{
		//if this dont work fine then use version 2
		if (pEvent->GetSession()->GetUniqueHandle() != INVALID_HSESSION && pEvent->GetUniqueSessionID() == pEvent->GetSession()->GetUniqueHandle())
		{
		//	sNTLPACKETHEADER * pHeader = (sNTLPACKETHEADER *)pEvent->GetPacket()->GetPacketData();
		//	printf("pEvent->GetUniqueSessionID() %u, %s, wOpCode %u \n", pEvent->GetUniqueSessionID(), NtlGetPacketName(pHeader->wOpCode), pHeader->wOpCode);
			pEvent->Call();
			NtlTickNetStatsAddRecvPacket();
		}

		m_processQueue.PopFront();
		SAFE_DELETE(pEvent);
		++m_nProcessed;
	}

	QueryPerformanceCounter(&end);

	float fTimeDif = ((float)(end.QuadPart - start.QuadPart)) * 1000.f / ((float)freq.QuadPart);
	if (fTimeDif > 50.0f)
	{
		++m_nSlow;
		ERR_LOG(LOG_SYSTEM, "INFO: Processing session packets took longer than 50 ms. Duration (ms) required: %f, packets %u", fTimeDif, nPackets);
	}
}

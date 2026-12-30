#ifndef __INC_DBOG_PACKET_EVENT_H__
#define __INC_DBOG_PACKET_EVENT_H__


#include "PacketEventObj.h"
#include "NtlMutex.h"


class CNtlThread;

class CPacketEvent
{

public:

	CPacketEvent();
	virtual ~CPacketEvent();

public:

	void						Init();

	void						Destroy();

	void						ProcessEventQueue();

	void						PostEvent(CPacketEventObj* pEvent);

	unsigned int				GetAndResetQueueMax();
	unsigned int				GetAndResetProcessed();
	unsigned int				GetAndResetSlow();

	// Thread woken when a packet enters an empty queue ([FEATURES] LoopEventWait). NULL = nobody, as before.
	void						SetWakeThread(CNtlThread* pThread) { m_pWakeThread = pThread; }


protected:

	void						ReleaseEvent();

	void						ProcessEvent();

private:

	CNtlMutex					m_eventQueueMutex;

	CNtlLinkList				m_eventQueue;

	CNtlLinkList				m_processQueue;

	unsigned int				m_nQueueMax;
	unsigned int				m_nProcessed;
	unsigned int				m_nSlow;

	CNtlThread*					m_pWakeThread;

	LARGE_INTEGER				m_qpcFreq;		// counter frequency, read once in Init()

};


#endif
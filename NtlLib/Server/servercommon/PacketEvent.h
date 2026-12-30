#ifndef __INC_DBOG_PACKET_EVENT_H__
#define __INC_DBOG_PACKET_EVENT_H__


#include "PacketEventObj.h"
#include "NtlMutex.h"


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

	LARGE_INTEGER				m_qpcFreq;		// counter frequency, read once in Init()

};


#endif
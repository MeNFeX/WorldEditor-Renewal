#ifndef __PYTHON_NETWORK_STREAM_PHASE_GAME_H__
#define __PYTHON_NETWORK_STREAM_PHASE_GAME_H__

#include "PythonNetworkStreamPhase.h"

class UserInterface;

class PythonNetworkStreamPhaseGame : public PythonNetworkStreamPhase
{
public:
	PythonNetworkStreamPhaseGame(UserInterface* ui);

private:
	UserInterface* m_ui;

	bool RecvDigMotionPacket();

	bool RecvWarpPacket();
	bool RecvWarpLocalPacket();
	bool RecvPVPPacket();
	bool RecvDuelStartPacket();
	bool RecvGlobalTimePacket();
};

#endif
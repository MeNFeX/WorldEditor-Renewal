#include "StdAfx.h"
#include "PythonNetworkStream.h"
//#include "PythonNetworkDatagram.h"
#include "AccountConnector.h"
#include "PythonGuild.h"
#include "Test.h"
#include "AbstractPlayer.h"
#ifdef ENABLE_CHANNEL_WARP_DEBUG
#include "WarpChannelDebug.h"
#endif
#ifdef ENABLE_PINGTIME
#include "PingManager.h"
#endif

static std::string gs_stServerInfo;
extern BOOL gs_bEmpireLanuageEnable;
std::list<std::string> g_kList_strCommand;

#ifdef ENABLE_PINGTIME
char global_ip[64] = "127.0.0.1";
WORD global_port = 0;
#endif

PyObject* netGetBettingGuildWarValue(PyObject* poSelf, PyObject* poArgs)
{
	char* szName;
	if (!PyTuple_GetString(poArgs, 0, &szName))
		return Py_BuildException();


	CPythonNetworkStream& rkNetStream=CPythonNetworkStream::Instance();
	return Py_BuildValue("i", rkNetStream.EXPORT_GetBettingGuildWarValue(szName));
}
#ifdef ENABLE_MESSENGER_BLOCK
PyObject* netSendMessengerBlockAddByVIDPacket(PyObject* poSelf, PyObject* poArgs)
{
	int vid;
	if (!PyTuple_GetInteger(poArgs, 0, &vid))
		return Py_BuildException();

	CPythonNetworkStream& rns = CPythonNetworkStream::Instance();
	rns.SendMessengerBlockAddByVIDPacket(vid);

	return Py_BuildNone();
}

PyObject* netSendMessengerBlockRemoveByVIDPacket(PyObject* poSelf, PyObject* poArgs)
{
	int vid;
	if (!PyTuple_GetInteger(poArgs, 0, &vid))
		return Py_BuildException();

	CPythonNetworkStream& rns = CPythonNetworkStream::Instance();
	rns.SendMessengerBlockRemoveByVIDPacket(vid);

	return Py_BuildNone();
}

PyObject* netSendMessengerBlockAddByNamePacket(PyObject* poSelf, PyObject* poArgs)
{
	char* szName;
	if (!PyTuple_GetString(poArgs, 0, &szName))
		return Py_BuildException();

	CPythonNetworkStream& rns = CPythonNetworkStream::Instance();
	rns.SendMessengerBlockAddByNamePacket(szName);

	return Py_BuildNone();
}

PyObject* netSendMessengerBlockRemovePacket(PyObject* poSelf, PyObject* poArgs)
{
	char* szKey;
	if (!PyTuple_GetString(poArgs, 0, &szKey))
		return Py_BuildException();

	char* szName;
	if (!PyTuple_GetString(poArgs, 1, &szName))
		return Py_BuildException();

	CPythonNetworkStream& rns = CPythonNetworkStream::Instance();
	rns.SendMessengerBlockRemovePacket(szKey, szName);

	return Py_BuildNone();
}
#endif

#ifdef ENABLE_AURA_SYSTEM
PyObject* netSendAuraRefineCheckIn(PyObject* poSelf, PyObject* poArgs)
{
	TItemPos InventoryPos;
	TItemPos AuraPos;
	BYTE bAuraRefineWindowType;
	switch (PyTuple_Size(poArgs))
	{
	case 3:
		if (!PyTuple_GetInteger(poArgs, 0, &InventoryPos.cell))
			return Py_BuildException();
		AuraPos.window_type = AURA_REFINE;
		if (!PyTuple_GetInteger(poArgs, 1, &AuraPos.cell))
			return Py_BuildException();
		if (!PyTuple_GetByte(poArgs, 2, &bAuraRefineWindowType))
			return Py_BuildException();
		break;
	case 5:
		if (!PyTuple_GetByte(poArgs, 0, &InventoryPos.window_type))
			return Py_BuildException();
		if (!PyTuple_GetInteger(poArgs, 1, &InventoryPos.cell))
			return Py_BuildException();
		if (!PyTuple_GetByte(poArgs, 2, &AuraPos.window_type))
			return Py_BuildException();
		if (!PyTuple_GetInteger(poArgs, 3, &AuraPos.cell))
			return Py_BuildException();
		if (!PyTuple_GetByte(poArgs, 4, &bAuraRefineWindowType))
			return Py_BuildException();
		break;
	default:
		return Py_BuildException();
	}

	CPythonNetworkStream& rkNetStream = CPythonNetworkStream::Instance();
	rkNetStream.SendAuraRefineCheckIn(InventoryPos, AuraPos, bAuraRefineWindowType);
	return Py_BuildNone();
}

PyObject* netSendAuraRefineCheckOut(PyObject* poSelf, PyObject* poArgs)
{
	TItemPos AuraPos;
	BYTE byAuraRefineWindowType;
	switch (PyTuple_Size(poArgs))
	{
	case 2:
		AuraPos.window_type = AURA_REFINE;
		if (!PyTuple_GetInteger(poArgs, 0, &AuraPos.cell))
			return Py_BuildException();
		if (!PyTuple_GetByte(poArgs, 1, &byAuraRefineWindowType))
			return Py_BuildException();
		break;
	case 3:
		if (!PyTuple_GetByte(poArgs, 0, &AuraPos.window_type))
			return Py_BuildException();
		if (!PyTuple_GetInteger(poArgs, 1, &AuraPos.cell))
			return Py_BuildException();
		if (!PyTuple_GetByte(poArgs, 2, &byAuraRefineWindowType))
			return Py_BuildException();
		break;
	default:
		return Py_BuildException();
	}

	CPythonNetworkStream& rkNetStream = CPythonNetworkStream::Instance();
	rkNetStream.SendAuraRefineCheckOut(AuraPos, byAuraRefineWindowType);
	return Py_BuildNone();
}

PyObject* netSendAuraRefineAccept(PyObject* poSelf, PyObject* poArgs)
{
	BYTE byAuraRefineWindowType;
	if (!PyTuple_GetByte(poArgs, 0, &byAuraRefineWindowType))
		return Py_BuildException();

	CPythonNetworkStream& rkNetStream = CPythonNetworkStream::Instance();
	rkNetStream.SendAuraRefineAccept(byAuraRefineWindowType);
	return Py_BuildNone();
}

PyObject* netSendAuraRefineCancel(PyObject* poSelf, PyObject* poArgs)
{
	CPythonNetworkStream& rkNetStream = CPythonNetworkStream::Instance();
	rkNetStream.SendAuraRefineCancel();
	return Py_BuildNone();
}
#endif

PyObject* netSetServerInfo(PyObject* poSelf, PyObject* poArgs)
{
	char* szFileName;
	if (!PyTuple_GetString(poArgs, 0, &szFileName))
		return Py_BuildException();

	gs_stServerInfo=szFileName;
	return Py_BuildNone();
}

PyObject* netGetServerInfo(PyObject* poSelf, PyObject* poArgs)
{
	return Py_BuildValue("s", gs_stServerInfo.c_str());
}

PyObject* netPreserveServerCommand(PyObject* poSelf, PyObject* poArgs)
{
	char* szLine;
	if (!PyTuple_GetString(poArgs, 0, &szLine))
		return Py_BuildException();

	g_kList_strCommand.push_back(szLine);

	return Py_BuildNone();
}

PyObject* netGetPreservedServerCommand(PyObject* poSelf, PyObject* poArgs)
{
	if (g_kList_strCommand.empty())
		return Py_BuildValue("s", "");

	std::string strCommand = g_kList_strCommand.front();
	g_kList_strCommand.pop_front();

	return Py_BuildValue("s", strCommand.c_str());
}

PyObject* netStartGame(PyObject* poSelf, PyObject* poArgs)
{
	CPythonNetworkStream& rkNetStream=CPythonNetworkStream::Instance();
	rkNetStream.StartGame();

	return Py_BuildNone();
}

PyObject* netIsTest(PyObject* poSelf, PyObject* poArgs)
{
	return Py_BuildValue("i", __IS_TEST_SERVER_MODE__);
}

PyObject* netWarp(PyObject* poSelf, PyObject* poArgs)
{
	int nX;
	if (!PyTuple_GetInteger(poArgs, 0, &nX))
		return Py_BuildException();

	int nY;
	if (!PyTuple_GetInteger(poArgs, 1, &nY))
		return Py_BuildException();

	CPythonNetworkStream& rkNetStream=CPythonNetworkStream::Instance();
	rkNetStream.Warp(nX, nY);

	return Py_BuildNone();
}

PyObject* netLoadInsultList(PyObject* poSelf, PyObject* poArgs)
{
	char* szFileName;
	if (!PyTuple_GetString(poArgs, 0, &szFileName))
		return Py_BuildException();

	CPythonNetworkStream& rkNetStream=CPythonNetworkStream::Instance();
	return Py_BuildValue("i", rkNetStream.LoadInsultList(szFileName));
}

PyObject* netUploadMark(PyObject* poSelf, PyObject* poArgs)
{
	char* szFileName;
	if (!PyTuple_GetString(poArgs, 0, &szFileName))
		return Py_BuildException();

	CPythonNetworkStream& rkNetStream=CPythonNetworkStream::Instance();
	return Py_BuildValue("i", rkNetStream.UploadMark(szFileName));
}

#ifdef ENABLE_GUILD_MARK_INSTANT_REFRESH
PyObject* netForceDownloadMark(PyObject* poSelf, PyObject* poArgs)
{
	CPythonNetworkStream::Instance().ForceDownloadMark();
	return Py_BuildNone();
}
#endif

PyObject* netUploadSymbol(PyObject* poSelf, PyObject* poArgs)
{
	char* szFileName;
	if (!PyTuple_GetString(poArgs, 0, &szFileName))
		return Py_BuildException();

	CPythonNetworkStream& rkNetStream=CPythonNetworkStream::Instance();
	return Py_BuildValue("i", rkNetStream.UploadSymbol(szFileName));
}

PyObject* netGetGuildID(PyObject* poSelf, PyObject* poArgs)
{
	CPythonNetworkStream& rkNetStream=CPythonNetworkStream::Instance();
	return Py_BuildValue("i", rkNetStream.GetGuildID());
}

#ifdef ENABLE_GUILD_MARK_PASS
PyObject* netSetGuildMarkPass(PyObject* poSelf, PyObject* poArgs)
{
	int pass;
	if (!PyTuple_GetInteger(poArgs, 0, &pass))
		return Py_BuildException();

	CPythonNetworkStream::Instance().SetGuildMarkPass((DWORD)pass);
	return Py_BuildNone();
}

PyObject* netGetGuildMarkPass(PyObject* poSelf, PyObject* poArgs)
{
	return Py_BuildValue("i", CPythonNetworkStream::Instance().GetGuildMarkPass());
}
#endif

PyObject* netGetEmpireID(PyObject* poSelf, PyObject* poArgs)
{
	CPythonNetworkStream& rkNetStream=CPythonNetworkStream::Instance();
	return Py_BuildValue("i", rkNetStream.GetEmpireID());
}

PyObject* netGetMainActorVID(PyObject* poSelf, PyObject* poArgs)
{
	CPythonNetworkStream& rkNetStream=CPythonNetworkStream::Instance();
	return Py_BuildValue("i", rkNetStream.GetMainActorVID());
}

PyObject* netGetMainActorRace(PyObject* poSelf, PyObject* poArgs)
{
	CPythonNetworkStream& rkNetStream=CPythonNetworkStream::Instance();
	return Py_BuildValue("i", rkNetStream.GetMainActorRace());
}

PyObject* netGetMainActorEmpire(PyObject* poSelf, PyObject* poArgs)
{
	CPythonNetworkStream& rkNetStream=CPythonNetworkStream::Instance();
	return Py_BuildValue("i", rkNetStream.GetMainActorEmpire());
}

PyObject* netGetMainActorSkillGroup(PyObject* poSelf, PyObject* poArgs)
{
	CPythonNetworkStream& rkNetStream=CPythonNetworkStream::Instance();
	return Py_BuildValue("i", rkNetStream.GetMainActorSkillGroup());
}

PyObject* netIsSelectedEmpire(PyObject* poSelf, PyObject* poArgs)
{
	CPythonNetworkStream& rkNetStream=CPythonNetworkStream::Instance();
	return Py_BuildValue("i", rkNetStream.IsSelectedEmpire());
}


PyObject* netGetAccountCharacterSlotDataInteger(PyObject* poSelf, PyObject* poArgs)
{
	int nIndex;
	if (!PyTuple_GetInteger(poArgs, 0, &nIndex))
		return Py_BuildException();

	int nType;
	if (!PyTuple_GetInteger(poArgs, 1, &nType))
		return Py_BuildException();

	CPythonNetworkStream& rkNetStream=CPythonNetworkStream::Instance();
	UINT uResult=rkNetStream.GetAccountCharacterSlotDatau(nIndex, nType);
	return Py_BuildValue("i", uResult);
}

PyObject* netGetAccountCharacterSlotDataString(PyObject* poSelf, PyObject* poArgs)
{
	int nIndex;
	if (!PyTuple_GetInteger(poArgs, 0, &nIndex))
		return Py_BuildException();

	int nType;
	if (!PyTuple_GetInteger(poArgs, 1, &nType))
		return Py_BuildException();

	CPythonNetworkStream& rkNetStream=CPythonNetworkStream::Instance();
	return Py_BuildValue("s", rkNetStream.GetAccountCharacterSlotDataz(nIndex, nType));
}

// SUPPORT_BGM
PyObject* netGetFieldMusicFileName(PyObject* poSelf, PyObject* poArgs)
{
	CPythonNetworkStream& rkNetStream=CPythonNetworkStream::Instance();
	return Py_BuildValue("s", rkNetStream.GetFieldMusicFileName());
}

PyObject* netGetFieldMusicVolume(PyObject* poSelf, PyObject* poArgs)
{
	CPythonNetworkStream& rkNetStream=CPythonNetworkStream::Instance();
	return Py_BuildValue("f", rkNetStream.GetFieldMusicVolume());
}
// END_OF_SUPPORT_BGM

PyObject* netSetPhaseWindow(PyObject* poSelf, PyObject* poArgs)
{
	int ePhaseWnd;
	if (!PyTuple_GetInteger(poArgs, 0, &ePhaseWnd))
		return Py_BuildException();

	PyObject* poPhaseWnd;
	if (!PyTuple_GetObject(poArgs, 1, &poPhaseWnd))
		return Py_BuildException();

	CPythonNetworkStream& rkNetStream=CPythonNetworkStream::Instance();
	rkNetStream.SetPhaseWindow(ePhaseWnd, poPhaseWnd);
	return Py_BuildNone();
}

PyObject* netClearPhaseWindow(PyObject* poSelf, PyObject* poArgs)
{
	int ePhaseWnd;
	if (!PyTuple_GetInteger(poArgs, 0, &ePhaseWnd))
		return Py_BuildException();

	PyObject* poPhaseWnd;
	if (!PyTuple_GetObject(poArgs, 1, &poPhaseWnd))
		return Py_BuildException();

	CPythonNetworkStream& rkNetStream=CPythonNetworkStream::Instance();
	rkNetStream.ClearPhaseWindow(ePhaseWnd, poPhaseWnd);
	return Py_BuildNone();
}

PyObject* netClearLoadingPhaseWindow(PyObject* poSelf, PyObject* poArgs)
{
	CPythonNetworkStream::Instance().ClearLoadingPhaseWindow();
	return Py_BuildNone();
}

PyObject* netClearGamePhaseWindow(PyObject* poSelf, PyObject* poArgs)
{
	CPythonNetworkStream::Instance().ClearGamePhaseWindow();
	return Py_BuildNone();
}

PyObject* netHasGamePhaseWindow(PyObject* poSelf, PyObject* poArgs)
{
	return Py_BuildValue("i", CPythonNetworkStream::Instance().HasGamePhaseWindow() ? 1 : 0);
}

PyObject* netSetServerCommandParserWindow(PyObject* poSelf, PyObject* poArgs)
{
	PyObject* poPhaseWnd;
	if (!PyTuple_GetObject(poArgs, 0, &poPhaseWnd))
		return Py_BuildException();

	CPythonNetworkStream& rkNetStream=CPythonNetworkStream::Instance();
	rkNetStream.SetServerCommandParserWindow(poPhaseWnd);
	return Py_BuildNone();
}

PyObject* netSetAccountConnectorHandler(PyObject* poSelf, PyObject* poArgs)
{
	PyObject* poPhaseWnd;
	if (!PyTuple_GetObject(poArgs, 0, &poPhaseWnd))
		return Py_BuildException();

	CAccountConnector & rkAccountConnector = CAccountConnector::Instance();
	rkAccountConnector.SetHandler(poPhaseWnd);
	return Py_BuildNone();
}

PyObject* netSetHandler(PyObject* poSelf, PyObject* poArgs)
{
	PyObject* poHandler;

	if (!PyTuple_GetObject(poArgs, 0, &poHandler))
		return Py_BuildException();

	CPythonNetworkStream& rkNetStream=CPythonNetworkStream::Instance();
	rkNetStream.SetHandler(poHandler);
	return Py_BuildNone();
}

PyObject* netSetTCPRecvBufferSize(PyObject* poSelf, PyObject* poArgs)
{
	int bufSize;
	if (!PyTuple_GetInteger(poArgs, 0, &bufSize))
		return Py_BuildException();

#ifdef ENABLE_LARGE_DYNAMIC_PACKETS
	bufSize = MAX(bufSize, (600 * 1024));
#endif

	CPythonNetworkStream& rkNetStream=CPythonNetworkStream::Instance();
	rkNetStream.SetRecvBufferSize(bufSize);
	return Py_BuildNone();
}

PyObject* netSetTCPSendBufferSize(PyObject* poSelf, PyObject* poArgs)
{
	int bufSize;
	if (!PyTuple_GetInteger(poArgs, 0, &bufSize))
		return Py_BuildException();

	CPythonNetworkStream& rkNetStream=CPythonNetworkStream::Instance();
	rkNetStream.SetSendBufferSize(bufSize);
	return Py_BuildNone();
}

PyObject* netSetUDPRecvBufferSize(PyObject* poSelf, PyObject* poArgs)
{
	int bufSize;
	if (!PyTuple_GetInteger(poArgs, 0, &bufSize))
		return Py_BuildException();

	//CPythonNetworkDatagram::Instance().SetRecvBufferSize(bufSize);
	return Py_BuildNone();
}

PyObject* netSetMarkServer(PyObject* poSelf, PyObject* poArgs)
{
	char* szAddr;
	if (!PyTuple_GetString(poArgs, 0, &szAddr))
		return Py_BuildException();

	int port;
	if (!PyTuple_GetInteger(poArgs, 1, &port))
		return Py_BuildException();

	CPythonNetworkStream& rkNetStream=CPythonNetworkStream::Instance();
	rkNetStream.SetMarkServer(szAddr, port);
	return Py_BuildNone();
}

PyObject* netConnectTCP(PyObject* poSelf, PyObject* poArgs)
{
	char* szAddr;
	if (!PyTuple_GetString(poArgs, 0, &szAddr))
		return Py_BuildException();

	int port;
	if (!PyTuple_GetInteger(poArgs, 1, &port))
		return Py_BuildException();

	CPythonNetworkStream& rkNetStream=CPythonNetworkStream::Instance();
	rkNetStream.ConnectLoginServer(szAddr, port);
	return Py_BuildNone();
}

PyObject* netConnectUDP(PyObject* poSelf, PyObject* poArgs)
{
	char * c_szIP;
	if (!PyTuple_GetString(poArgs, 0, &c_szIP))
		return Py_BuildException();
	int iPort;
	if (!PyTuple_GetInteger(poArgs, 1, &iPort))
		return Py_BuildException();

	//CPythonNetworkDatagram::Instance().SetConnection(c_szIP, iPort);
	return Py_BuildNone();
}

PyObject* netConnectToAccountServer(PyObject* poSelf, PyObject* poArgs)
{
	char* addr;
	if (!PyTuple_GetString(poArgs, 0, &addr))
		return Py_BuildException();

	int port;
	if (!PyTuple_GetInteger(poArgs, 1, &port))
		return Py_BuildException();

	char* account_addr;
	if (!PyTuple_GetString(poArgs, 2, &account_addr))
		return Py_BuildException();

	int account_port;
	if (!PyTuple_GetInteger(poArgs, 3, &account_port))
		return Py_BuildException();

#ifdef ENABLE_PINGTIME
	// Copiem IP-ul in buffer static - addr e pointer temporar Python, devine invalid dupa return
	strncpy(global_ip, addr, sizeof(global_ip) - 1);
	global_ip[sizeof(global_ip) - 1] = '\0';
	global_port = (WORD)port;
	// Porneste thread-ul de ping in background (o singura data).
	// IcmpSendEcho e BLOCKING - nu trebuie apelat din main thread.
	static bool s_bPingThreadStarted = false;
	if (!s_bPingThreadStarted) {
		s_bPingThreadStarted = true;
		CPingManager::StartBackgroundPing();
	}
#endif

	CPythonNetworkStream& rkNetStream=CPythonNetworkStream::Instance();
	rkNetStream.SetLoginConnectPort((UINT)port);

	CAccountConnector & rkAccountConnector = CAccountConnector::Instance();
	rkAccountConnector.Connect(addr, port, account_addr, account_port);
	return Py_BuildNone();
}

PyObject* netGetLoginConnectPort(PyObject* poSelf, PyObject* poArgs)
{
	return Py_BuildValue("i", (int)CPythonNetworkStream::Instance().GetLoginConnectPort());
}

#ifdef ENABLE_TARGET_PING
PyObject* netSendReportPingPacket(PyObject* poSelf, PyObject* poArgs)
{
	int iPing = 0;
	if (!PyTuple_GetInteger(poArgs, 0, &iPing))
		return Py_BuildException();

	CPythonNetworkStream::Instance().SendReportPingPacket((DWORD)iPing);
	return Py_BuildNone();
}
#endif

#ifdef ENABLE_SEND_TARGET_INFO
PyObject* netTargetInfoLoad(PyObject* poSelf, PyObject* poArgs)
{
	DWORD dwVID;

	if (!PyArg_ParseTuple(poArgs, "i", &dwVID))
	{
		return Py_BuildException();
	}
	if (dwVID < 0)
	{
		return Py_BuildNone();
	}

	CPythonNetworkStream& rns = CPythonNetworkStream::Instance();
	rns.SendTargetInfoLoadPacket(dwVID);

	return Py_BuildNone();
}
#endif
///////////////////////////////////////////////////////////////////////////////////////////////////

PyObject* netSetLoginInfo(PyObject* poSelf, PyObject* poArgs)
{
	char* szName;
	if (!PyTuple_GetString(poArgs, 0, &szName))
		return Py_BuildException();

	char* szPwd;
	if (!PyTuple_GetString(poArgs, 1, &szPwd))
		return Py_BuildException();

	CPythonNetworkStream& rkNetStream=CPythonNetworkStream::Instance();
	CAccountConnector & rkAccountConnector = CAccountConnector::Instance();
	rkNetStream.SetLoginInfo(szName, szPwd);
	rkAccountConnector.SetLoginInfo(szName, szPwd);
	return Py_BuildNone();
}

PyObject* netSetOfflinePhase(PyObject* poSelf, PyObject* poArgs)
{
	CPythonNetworkStream& rkNetStream=CPythonNetworkStream::Instance();
	rkNetStream.SetOffLinePhase();
	return Py_BuildNone();
}

PyObject* netSendSelectEmpirePacket(PyObject* poSelf, PyObject* poArgs)
{
	int iEmpireIndex;
	if (!PyTuple_GetInteger(poArgs, 0, &iEmpireIndex))
		return Py_BuildException();

	CPythonNetworkStream& rkNetStream=CPythonNetworkStream::Instance();
	rkNetStream.SendSelectEmpirePacket(iEmpireIndex);
	return Py_BuildNone();
}

PyObject* netSendLoginPacket(PyObject* poSelf, PyObject* poArgs)
{
	char* szName;
	if (!PyTuple_GetString(poArgs, 0, &szName))
		return Py_BuildException();

	char* szPwd;
	if (!PyTuple_GetString(poArgs, 1, &szPwd))
		return Py_BuildException();

	CPythonNetworkStream& rkNetStream=CPythonNetworkStream::Instance();
	rkNetStream.SendLoginPacket(szName, szPwd);
	return Py_BuildNone();
}

PyObject* netDirectEnter(PyObject* poSelf, PyObject* poArgs)
{
	int nChrSlot;
	if (!PyTuple_GetInteger(poArgs, 0, &nChrSlot))
		return Py_BuildException();

	CPythonNetworkStream& rkNetStream=CPythonNetworkStream::Instance();
	const std::string& phase = rkNetStream.GetPhaseName();

	bool bNeedsCrossCoreReconnect = false;
	if (nChrSlot >= 0 && nChrSlot < PLAYER_PER_ACCOUNT4)
	{
		const WORD wLoginPort = rkNetStream.GetLoginConnectPort();
		const WORD wMapPort = (WORD)rkNetStream.GetAccountCharacterSlotDatau((UINT)nChrSlot, CPythonNetworkStream::ACCOUNT_CHARACTER_SLOT_PORT);
		if (wLoginPort != 0 && wMapPort != 0 && wMapPort != wLoginPort)
			bNeedsCrossCoreReconnect = true;
	}

#ifdef ENABLE_CHANNEL_WARP_DEBUG
	ENTER_DBG_BEGIN("net.DirectEnter");
	ENTER_DBG("PY", "DirectEnter slot=%d phase=%s online=%d crossCore=%d loginPort=%u mapPort=%u",
		nChrSlot, phase.c_str(), rkNetStream.IsOnline() ? 1 : 0, bNeedsCrossCoreReconnect ? 1 : 0,
		(unsigned)rkNetStream.GetLoginConnectPort(),
		(nChrSlot >= 0 && nChrSlot < PLAYER_PER_ACCOUNT4)
			? (unsigned)rkNetStream.GetAccountCharacterSlotDatau((UINT)nChrSlot, CPythonNetworkStream::ACCOUNT_CHARACTER_SLOT_PORT)
			: 0u);
#endif

	// Same game-server session: reuse socket only when character lives on this core.
	if (!bNeedsCrossCoreReconnect && rkNetStream.IsOnline() && phase != "HandShake" && phase != "OffLine")
	{
#ifdef ENABLE_CHANNEL_WARP_DEBUG
		ENTER_DBG("PY", "path=EnterGameFromSelect (same core)");
#endif
		rkNetStream.EnterGameFromSelect((UINT)nChrSlot);
	}
	else
	{
#ifdef ENABLE_CHANNEL_WARP_DEBUG
		ENTER_DBG("PY", "path=ConnectGameServer (cross-core/reconnect)");
#endif
		rkNetStream.ConnectGameServer(nChrSlot);
	}

	return Py_BuildNone();
}

PyObject* netDirectEnterMode_Set(PyObject* poSelf, PyObject* poArgs)
{
	int nChrSlot;
	if (!PyTuple_GetInteger(poArgs, 0, &nChrSlot))
		return Py_BuildException();

	CPythonNetworkStream& rkNetStream = CPythonNetworkStream::Instance();
	rkNetStream.SetDirectEnterMode((UINT)nChrSlot, false);
	return Py_BuildNone();
}

PyObject* netSendSelectCharacterPacket(PyObject* poSelf, PyObject* poArgs)
{
	int Index;
	if (!PyTuple_GetInteger(poArgs, 0, &Index))
		return Py_BuildException();

	CPythonNetworkStream& rkNetStream=CPythonNetworkStream::Instance();
	rkNetStream.SendSelectCharacterPacket((BYTE) Index);
	return Py_BuildNone();
}

PyObject* netSendChangeNamePacket(PyObject* poSelf, PyObject* poArgs)
{
	int iIndex;
	if (!PyTuple_GetInteger(poArgs, 0, &iIndex))
		return Py_BuildException();
	char* szName;
	if (!PyTuple_GetString(poArgs, 1, &szName))
		return Py_BuildException();

	CPythonNetworkStream& rkNetStream=CPythonNetworkStream::Instance();
	rkNetStream.SendChangeNamePacket((BYTE)iIndex, szName);
	return Py_BuildNone();
}

PyObject* netEnableChatInsultFilter(PyObject* poSelf, PyObject* poArgs)
{
	int nEnable;
	if (!PyTuple_GetInteger(poArgs, 0, &nEnable))
		return Py_BuildException();

	CPythonNetworkStream& rkNetStream=CPythonNetworkStream::Instance();
	rkNetStream.EnableChatInsultFilter(nEnable ? true : false);
	return Py_BuildNone();
}

PyObject* netIsChatInsultIn(PyObject* poSelf, PyObject* poArgs)
{
	char* szMsg;
	if (!PyTuple_GetString(poArgs, 0, &szMsg))
		return Py_BuildException();

	CPythonNetworkStream& rkNetStream=CPythonNetworkStream::Instance();
	return Py_BuildValue("i", rkNetStream.IsChatInsultIn(szMsg));
}


PyObject* netIsInsultIn(PyObject* poSelf, PyObject* poArgs)
{
	char* szMsg;
	if (!PyTuple_GetString(poArgs, 0, &szMsg))
		return Py_BuildException();

	CPythonNetworkStream& rkNetStream=CPythonNetworkStream::Instance();
	return Py_BuildValue("i", rkNetStream.IsInsultIn(szMsg));
}

PyObject* netSendWhisperPacket(PyObject* poSelf, PyObject* poArgs)
{
	char* szName;
	char* szLine;
	int iLocalMessageID = 0;

	if (!PyTuple_GetString(poArgs, 0, &szName))
		return Py_BuildException();

	if (!PyTuple_GetString(poArgs, 1, &szLine))
		return Py_BuildException();

	if (PyTuple_Size(poArgs) >= 3)
	{
		if (!PyTuple_GetInteger(poArgs, 2, &iLocalMessageID))
			return Py_BuildException();
	}

	CPythonNetworkStream& rkNetStream=CPythonNetworkStream::Instance();
	rkNetStream.SendWhisperPacket(szName, szLine, (DWORD)iLocalMessageID);
	return Py_BuildNone();
}

#ifdef ENABLE_NEW_WHISPER_MESSENGER
PyObject* netSendWhisperReadPacket(PyObject* poSelf, PyObject* poArgs)
{
	char* szName;
	int iMessageID = 0;

	if (!PyTuple_GetString(poArgs, 0, &szName))
		return Py_BuildException();
	if (!PyTuple_GetInteger(poArgs, 1, &iMessageID))
		return Py_BuildException();

	CPythonNetworkStream& rkNetStream = CPythonNetworkStream::Instance();
	rkNetStream.SendWhisperReadPacket(szName, (DWORD)iMessageID);
	return Py_BuildNone();
}

PyObject* netSendGetWhisperDetails(PyObject* poSelf, PyObject* poArgs)
{
	char* szName;
	if (!PyTuple_GetString(poArgs, 0, &szName))
		return Py_BuildException();

	CPythonNetworkStream& rkNetStream = CPythonNetworkStream::Instance();
	rkNetStream.SendWhisperDetailsPacket(szName);
	return Py_BuildNone();
}

PyObject* netSendWhisperAdminPacket(PyObject* poSelf, PyObject* poArgs)
{
	char* szLine;
	char* szLang;
	int iColor = 0;

	if (!PyTuple_GetString(poArgs, 0, &szLine))
		return Py_BuildException();
	if (!PyTuple_GetString(poArgs, 1, &szLang))
		return Py_BuildException();
	if (!PyTuple_GetInteger(poArgs, 2, &iColor))
		return Py_BuildException();

	CPythonNetworkStream& rkNetStream = CPythonNetworkStream::Instance();
	rkNetStream.SendWhisperAdminPacket(szLine, szLang, (BYTE)iColor);
	return Py_BuildNone();
}
#endif

PyObject* netSendCharacterPositionPacket(PyObject* poSelf, PyObject* poArgs)
{
	int iPosition;
	if (!PyTuple_GetInteger(poArgs, 0, &iPosition))
		return Py_BuildException();

	CPythonNetworkStream& rkNetStream=CPythonNetworkStream::Instance();
	rkNetStream.SendCharacterPositionPacket((BYTE) iPosition);
	return Py_BuildNone();
}

PyObject* netSendChatPacket(PyObject* poSelf, PyObject* poArgs)
{
	char* szLine;
	if (!PyTuple_GetString(poArgs, 0, &szLine))
		return Py_BuildException();
	int iType;
	if (!PyTuple_GetInteger(poArgs, 1, &iType))
	{
		iType = CHAT_TYPE_TALKING;
	}

	CPythonNetworkStream& rkNetStream=CPythonNetworkStream::Instance();
	rkNetStream.SendChatPacket(szLine, iType);
	return Py_BuildNone();
}

PyObject* netSendEmoticon(PyObject* poSelf, PyObject* poArgs)
{
	int eEmoticon;
	if (!PyTuple_GetInteger(poArgs, 0, &eEmoticon))
		return Py_BuildException();

	CPythonNetworkStream& rkNetStream=CPythonNetworkStream::Instance();
	rkNetStream.SendEmoticon(eEmoticon);
	return Py_BuildNone();
}

PyObject* netSendCreateCharacterPacket(PyObject* poSelf, PyObject* poArgs)
{
	int index;
	if (!PyTuple_GetInteger(poArgs, 0, &index))
		return Py_BuildException();

	char* name;
	if (!PyTuple_GetString(poArgs, 1, &name))
		return Py_BuildException();

	int job;
	if (!PyTuple_GetInteger(poArgs, 2, &job))
		return Py_BuildException();

	int shape;
	if (!PyTuple_GetInteger(poArgs, 3, &shape))
		return Py_BuildException();

	int stat1;
	if (!PyTuple_GetInteger(poArgs, 4, &stat1))
		return Py_BuildException();
	int stat2;
	if (!PyTuple_GetInteger(poArgs, 5, &stat2))
		return Py_BuildException();
	int stat3;
	if (!PyTuple_GetInteger(poArgs, 6, &stat3))
		return Py_BuildException();
	int stat4;
	if (!PyTuple_GetInteger(poArgs, 7, &stat4))
		return Py_BuildException();

	if (index<0 && index>3)
		return Py_BuildException();

	CPythonNetworkStream& rkNetStream=CPythonNetworkStream::Instance();
	rkNetStream.SendCreateCharacterPacket((BYTE) index, name, (BYTE) job, (BYTE) shape, stat1, stat2, stat3, stat4);
	return Py_BuildNone();
}

PyObject* netSendDestroyCharacterPacket(PyObject* poSelf, PyObject* poArgs)
{
	int index;
	if (!PyTuple_GetInteger(poArgs, 0, &index))
		return Py_BuildException();

	char * szPrivateCode;
	if (!PyTuple_GetString(poArgs, 1, &szPrivateCode))
		return Py_BuildException();

	if (index<0 && index>3)
		return Py_BuildException();

	CPythonNetworkStream& rkNetStream=CPythonNetworkStream::Instance();
	rkNetStream.SendDestroyCharacterPacket((BYTE) index, szPrivateCode);
	return Py_BuildNone();
}

PyObject* netSendChangeCharacterHairPacket(PyObject* poSelf, PyObject* poArgs)
{
	int index;
	if (!PyTuple_GetInteger(poArgs, 0, &index))
		return Py_BuildException();

	int hairIndex;
	if (!PyTuple_GetInteger(poArgs, 1, &hairIndex))
		return Py_BuildException();

	CPythonNetworkStream& rkNetStream = CPythonNetworkStream::Instance();
	rkNetStream.SendChangeCharacterHairPacket((BYTE)index, hairIndex);
	return Py_BuildNone();
}

PyObject* netSendEnterGamePacket(PyObject* poSelf, PyObject* poArgs)
{
	CPythonNetworkStream& rkNetStream=CPythonNetworkStream::Instance();
	rkNetStream.SendEnterGame();
	return Py_BuildNone();
}

#ifdef ENABLE_MULTILANGUAGE_SYSTEM
PyObject* netSetVisualLanguage(PyObject* poSelf, PyObject* poArgs)
{
	int index;
	if (!PyTuple_GetInteger(poArgs, 0, &index))
		return Py_BuildException();

	CPythonNetworkStream& rkNetStream = CPythonNetworkStream::Instance();
	rkNetStream.SetVisualLanguage((BYTE)index);
	return Py_BuildNone();
}

PyObject* netGetVisualLanguage(PyObject* poSelf, PyObject* poArgs)
{
	CPythonNetworkStream& rkNetStream = CPythonNetworkStream::Instance();
	return Py_BuildValue("i", (int)rkNetStream.GetVisualLanguage());
}

PyObject* netHasVisualLanguage(PyObject* poSelf, PyObject* poArgs)
{
	CPythonNetworkStream& rkNetStream = CPythonNetworkStream::Instance();
	return Py_BuildValue("i", rkNetStream.HasVisualLanguage() ? 1 : 0);
}
#endif

PyObject* netOnClickPacket(PyObject* poSelf, PyObject* poArgs)
{
	int index;
	if (!PyTuple_GetInteger(poArgs, 0, &index))
		return Py_BuildException();

	CPythonNetworkStream& rkNetStream=CPythonNetworkStream::Instance();
	rkNetStream.SendOnClickPacket(index);

	return Py_BuildNone();
}

PyObject* netSendItemUsePacket(PyObject* poSelf, PyObject* poArgs)
{
	TItemPos Cell;
	switch (PyTuple_Size(poArgs))
	{
	case 1:
		if (!PyTuple_GetInteger(poArgs, 0, &Cell.cell))
			return Py_BuildException();
		break;
	case 2:
		if (!PyTuple_GetByte(poArgs, 0, &Cell.window_type))
			return Py_BuildException();
		if (!PyTuple_GetInteger(poArgs, 1, &Cell.cell))
			return Py_BuildException();
		break;
	default:
		return Py_BuildException();
	}

	CPythonNetworkStream& rkNetStream=CPythonNetworkStream::Instance();
	rkNetStream.SendItemUsePacket(Cell);
	return Py_BuildNone();
}

PyObject* netSendItemUseToItemPacket(PyObject* poSelf, PyObject* poArgs)
{
	TItemPos SourceCell;
	TItemPos TargetCell;
	BYTE bExtra = 0;
	switch (PyTuple_Size(poArgs))
	{
	case 2:
		if (!PyTuple_GetInteger(poArgs, 0, &SourceCell.cell))
			return Py_BuildException();

		if (!PyTuple_GetInteger(poArgs, 1, &TargetCell.cell))
			return Py_BuildException();
		break;
	case 3:
		if (!PyTuple_GetInteger(poArgs, 0, &SourceCell.cell))
			return Py_BuildException();

		if (!PyTuple_GetInteger(poArgs, 1, &TargetCell.cell))
			return Py_BuildException();

		if (!PyTuple_GetByte(poArgs, 2, &bExtra))
			return Py_BuildException();
		break;
	case 4:
		if (!PyTuple_GetByte(poArgs, 0, &SourceCell.window_type))
			return Py_BuildException();

		if (!PyTuple_GetInteger(poArgs, 1, &SourceCell.cell))
			return Py_BuildException();

		if (!PyTuple_GetByte(poArgs, 2, &TargetCell.window_type))
			return Py_BuildException();

		if (!PyTuple_GetInteger(poArgs, 3, &TargetCell.cell))
			return Py_BuildException();
		break;
	case 5:
		if (!PyTuple_GetByte(poArgs, 0, &SourceCell.window_type))
			return Py_BuildException();

		if (!PyTuple_GetInteger(poArgs, 1, &SourceCell.cell))
			return Py_BuildException();

		if (!PyTuple_GetByte(poArgs, 2, &TargetCell.window_type))
			return Py_BuildException();

		if (!PyTuple_GetInteger(poArgs, 3, &TargetCell.cell))
			return Py_BuildException();

		if (!PyTuple_GetByte(poArgs, 4, &bExtra))
			return Py_BuildException();
		break;
	default:
		return Py_BuildException();
	}
	CPythonNetworkStream& rkNetStream=CPythonNetworkStream::Instance();
	rkNetStream.SendItemUseToItemPacket(SourceCell, TargetCell, bExtra);
	return Py_BuildNone();
}

PyObject* netSendItemDropPacket(PyObject* poSelf, PyObject* poArgs)
{
	TItemPos Cell;
	switch (PyTuple_Size(poArgs))
	{
	case 1:
		if (!PyTuple_GetInteger(poArgs, 0, &Cell.cell))
			return Py_BuildException();
		break;
	case 2:
		if (!PyTuple_GetByte(poArgs, 0, &Cell.window_type))
			return Py_BuildException();
		if (!PyTuple_GetInteger(poArgs, 1, &Cell.cell))
			return Py_BuildException();
		break;
	default:
		return Py_BuildException();
	}


	CPythonNetworkStream& rkNetStream=CPythonNetworkStream::Instance();
	rkNetStream.SendItemDropPacket(Cell, 0);
	return Py_BuildNone();
}

PyObject* netSendItemDropPacketNew(PyObject* poSelf, PyObject* poArgs)
{
	TItemPos Cell;
	int count;
	switch (PyTuple_Size(poArgs))
	{
	case 2:
		if (!PyTuple_GetInteger(poArgs, 0, &Cell.cell))
			return Py_BuildException();
		if (!PyTuple_GetInteger(poArgs, 1, &count))
			return Py_BuildException();

		break;
	case 3:
		if (!PyTuple_GetByte(poArgs, 0, &Cell.window_type))
			return Py_BuildException();
		if (!PyTuple_GetInteger(poArgs, 1, &Cell.cell))
			return Py_BuildException();
		if (!PyTuple_GetInteger(poArgs, 2, &count))
			return Py_BuildException();

		break;
	default:
		return Py_BuildException();
	}
	CPythonNetworkStream& rkNetStream=CPythonNetworkStream::Instance();
	rkNetStream.SendItemDropPacketNew(Cell, 0, count);
	return Py_BuildNone();
}

PyObject* netSendElkDropPacket(PyObject* poSelf, PyObject* poArgs)
{
	int iElk;
	if (!PyTuple_GetInteger(poArgs, 0, &iElk))
		return Py_BuildException();

	CPythonNetworkStream& rkNetStream=CPythonNetworkStream::Instance();
	rkNetStream.SendItemDropPacket(TItemPos(RESERVED_WINDOW, 0), (DWORD) iElk);
	return Py_BuildNone();
}

PyObject* netSendGoldDropPacketNew(PyObject* poSelf, PyObject* poArgs)
{
	int iElk;
	if (!PyTuple_GetInteger(poArgs, 0, &iElk))
		return Py_BuildException();

	CPythonNetworkStream& rkNetStream=CPythonNetworkStream::Instance();
	rkNetStream.SendItemDropPacketNew(TItemPos (RESERVED_WINDOW, 0), (DWORD) iElk, 0);
	return Py_BuildNone();
}

#ifdef ENABLE_TRACK_FARM
PyObject* netSendFarmingSessionPacket(PyObject* poSelf, PyObject* poArgs)
{
	int subheader;
	if (!PyTuple_GetInteger(poArgs, 0, &subheader))
		return Py_BuildException();

	CPythonNetworkStream::Instance().SendFarmingSessionPacket((BYTE)subheader);
	return Py_BuildNone();
}
#endif

PyObject* netSendItemMovePacket(PyObject* poSelf, PyObject* poArgs)
{
	TItemPos Cell;
	TItemPos ChangeCell;
	int num;

	switch (PyTuple_Size(poArgs))
	{
	case 3:
		if (!PyTuple_GetInteger(poArgs, 0, &Cell.cell))
			return Py_BuildException();
		if (!PyTuple_GetInteger(poArgs, 1, &ChangeCell.cell))
			return Py_BuildException();
		if (!PyTuple_GetInteger(poArgs, 2, &num))
			return Py_BuildException();
		break;
	case 5:
		{
			if (!PyTuple_GetByte(poArgs, 0, &Cell.window_type))
				return Py_BuildException();
			if (!PyTuple_GetInteger(poArgs, 1, &Cell.cell))
				return Py_BuildException();
			if (!PyTuple_GetByte(poArgs, 2, &ChangeCell.window_type))
				return Py_BuildException();
			if (!PyTuple_GetInteger(poArgs, 3, &ChangeCell.cell))
				return Py_BuildException();
			if (!PyTuple_GetInteger(poArgs, 4, &num))
				return Py_BuildException();
		}
		break;
	default:
		return Py_BuildException();
	}

	CPythonNetworkStream& rkNetStream=CPythonNetworkStream::Instance();
	rkNetStream.SendItemMovePacket(Cell, ChangeCell, num);
	return Py_BuildNone();
}

PyObject* netSendItemPickUpPacket(PyObject* poSelf, PyObject* poArgs)
{
	int vid;
	if (!PyTuple_GetInteger(poArgs, 0, &vid))
		return Py_BuildException();

	CPythonNetworkStream& rkNetStream=CPythonNetworkStream::Instance();
	rkNetStream.SendItemPickUpPacket(vid);
	return Py_BuildNone();
}

PyObject* netSendGiveItemPacket(PyObject* poSelf, PyObject* poArgs)
{
	int iTargetVID;
	TItemPos Cell;
	int iItemCount;
	switch (PyTuple_Size(poArgs))
	{
	case 3:
		if (!PyTuple_GetInteger(poArgs, 0, &iTargetVID))
			return Py_BuildException();
		if (!PyTuple_GetInteger(poArgs, 1, &Cell.cell))
			return Py_BuildException();
		if (!PyTuple_GetInteger(poArgs, 2, &iItemCount))
			return Py_BuildException();
		break;
	case 4:
		if (!PyTuple_GetInteger(poArgs, 0, &iTargetVID))
			return Py_BuildException();
		if (!PyTuple_GetByte(poArgs, 1, &Cell.window_type))
			return Py_BuildException();
		if (!PyTuple_GetInteger(poArgs, 2, &Cell.cell))
			return Py_BuildException();
		if (!PyTuple_GetInteger(poArgs, 3, &iItemCount))
			return Py_BuildException();
		break;
	default:
		break;
	}

	CPythonNetworkStream& rkNetStream=CPythonNetworkStream::Instance();
	rkNetStream.SendGiveItemPacket(iTargetVID, Cell, iItemCount);
	return Py_BuildNone();
}

PyObject* netSendShopEndPacket(PyObject* poSelf, PyObject* poArgs)
{
	CPythonNetworkStream& rkNetStream=CPythonNetworkStream::Instance();
	rkNetStream.SendShopEndPacket();
	return Py_BuildNone();
}

PyObject* netSendShopBuyPacket(PyObject* poSelf, PyObject* poArgs)
{
	int iCount;
	if (!PyTuple_GetInteger(poArgs, 0, &iCount))
		return Py_BuildException();

	if (iCount < 0 || iCount > 0xFFFF)
		return Py_BuildNone();

	CPythonNetworkStream& rkNetStream=CPythonNetworkStream::Instance();
	rkNetStream.SendShopBuyPacket((WORD)iCount);
	return Py_BuildNone();
}

PyObject* netSendShopSellPacket(PyObject* poSelf, PyObject* poArgs)
{
	int iSlotNumber;
	if (!PyTuple_GetInteger(poArgs, 0, &iSlotNumber))
		return Py_BuildException();
	CPythonNetworkStream& rkNetStream=CPythonNetworkStream::Instance();
	rkNetStream.SendShopSellPacket(iSlotNumber);
	return Py_BuildNone();
}

PyObject* netSendShopSellPacketNew(PyObject* poSelf, PyObject* poArgs)
{
	int iSlotInv;
	if (!PyTuple_GetInteger(poArgs, 0, &iSlotInv))
		return Py_BuildException();
	int iSlotNumber;
	if (!PyTuple_GetInteger(poArgs, 1, &iSlotNumber))
		return Py_BuildException();
	int iCount;
	if (!PyTuple_GetInteger(poArgs, 2, &iCount))
		return Py_BuildException();


	CPythonNetworkStream& rkNetStream=CPythonNetworkStream::Instance();

#ifdef ENABLE_SPECIAL_STORAGE
	rkNetStream.SendShopSellPacketNew(iSlotInv, iSlotNumber, iCount);
#else
	rkNetStream.SendShopSellPacketNew(iSlotNumber, iCount);
#endif

	return Py_BuildNone();
}

PyObject* netSendExchangeStartPacket(PyObject* poSelf, PyObject* poArgs)
{
	int vid;
	if (!PyTuple_GetInteger(poArgs, 0, &vid))
		return Py_BuildException();

	CPythonNetworkStream& rkNetStream=CPythonNetworkStream::Instance();
	rkNetStream.SendExchangeStartPacket(vid);
	return Py_BuildNone();
}

PyObject* netSendExchangeElkAddPacket(PyObject*/* poSelf*/, PyObject* poArgs)
{
	long long lldValue;
	if (!PyTuple_GetLongLong(poArgs, 0, &lldValue))
	{
		return Py_BuildException();
	}

	auto& netMgr = CPythonNetworkStream::Instance();
#ifdef USE_CHEQUE_CURRENCY
	netMgr.SendExchangeElkAddPacket(lldValue, EXCHANGE_SUBHEADER_GOLD_ADD);
#else
	netMgr.SendExchangeElkAddPacket(lldValue);
#endif
	return Py_BuildNone();
}

#ifdef USE_CHEQUE_CURRENCY
PyObject* netSendExchangeChequeAddPacket(PyObject*/* poSelf*/, PyObject* poArgs)
{
	long long lldValue;
	if (!PyTuple_GetLongLong(poArgs, 0, &lldValue))
	{
		return Py_BuildException();
	}

	auto& netMgr = CPythonNetworkStream::Instance();
#ifdef USE_CHEQUE_CURRENCY
	netMgr.SendExchangeElkAddPacket(lldValue, EXCHANGE_SUBHEADER_CHEQUE_ADD);
#else
	netMgr.SendExchangeElkAddPacket(lldValue);
#endif
	return Py_BuildNone();
}
#endif

PyObject* netSendExchangeItemAddPacket(PyObject* poSelf, PyObject* poArgs)
{
	BYTE bWindowType;
	if (!PyTuple_GetInteger(poArgs, 0, &bWindowType))
		return Py_BuildException();
	WORD wSlotIndex;
	if (!PyTuple_GetInteger(poArgs, 1, &wSlotIndex))
		return Py_BuildException();
	int iDisplaySlotIndex;
	if (!PyTuple_GetInteger(poArgs, 2, &iDisplaySlotIndex))
		return Py_BuildException();

	CPythonNetworkStream& rkNetStream=CPythonNetworkStream::Instance();
	rkNetStream.SendExchangeItemAddPacket(TItemPos(bWindowType, wSlotIndex), iDisplaySlotIndex);
	return Py_BuildNone();
}

PyObject* netSendExchangeItemDelPacket(PyObject* poSelf, PyObject* poArgs)
{
	int pos;
	if (!PyTuple_GetInteger(poArgs, 0, &pos))
		return Py_BuildException();

	CPythonNetworkStream& rkNetStream=CPythonNetworkStream::Instance();
	rkNetStream.SendExchangeItemDelPacket((BYTE) pos);
	return Py_BuildNone();
}

PyObject* netSendExchangeAcceptPacket(PyObject* poSelf, PyObject* poArgs)
{
	CPythonNetworkStream& rkNetStream=CPythonNetworkStream::Instance();
	rkNetStream.SendExchangeAcceptPacket();
	return Py_BuildNone();
}

PyObject* netSendExchangeExitPacket(PyObject* poSelf, PyObject* poArgs)
{
	CPythonNetworkStream& rkNetStream=CPythonNetworkStream::Instance();
	rkNetStream.SendExchangeExitPacket();
	return Py_BuildNone();
}

PyObject* netExitApplication(PyObject* poSelf, PyObject* poArgs)
{
	CPythonNetworkStream& rkNetStream=CPythonNetworkStream::Instance();
	rkNetStream.ExitApplication();
	return Py_BuildNone();
}

PyObject* netExitGame(PyObject* poSelf, PyObject* poArgs)
{
	CPythonNetworkStream& rkNetStream=CPythonNetworkStream::Instance();
	rkNetStream.ExitGame();
	return Py_BuildNone();
}

PyObject* netLogOutGame(PyObject* poSelf, PyObject* poArgs)
{
	CPythonNetworkStream& rkNetStream=CPythonNetworkStream::Instance();
	rkNetStream.LogOutGame();
	return Py_BuildNone();
}

PyObject* netDisconnect(PyObject* poSelf, PyObject* poArgs)
{
	CPythonNetworkStream& rkNetStream=CPythonNetworkStream::Instance();
	rkNetStream.SetOffLinePhase();
	rkNetStream.Disconnect();

	return Py_BuildNone();
}

#if defined(__BL_67_ATTR__)
PyObject* netSend67AttrPacket(PyObject* poSelf, PyObject* poArgs)
{
	int iMaterialCount;
	if (!PyTuple_GetInteger(poArgs, 0, &iMaterialCount))
		return Py_BuildException();

	int iSupportCount;
	if (!PyTuple_GetInteger(poArgs, 1, &iSupportCount))
		return Py_BuildException();

	int iSupportPos;
	if (!PyTuple_GetInteger(poArgs, 2, &iSupportPos))
		return Py_BuildException();

	int iItemPos;
	if (!PyTuple_GetInteger(poArgs, 3, &iItemPos))
		return Py_BuildException();

	CPythonNetworkStream::Instance().Send67AttrPacket(iMaterialCount, iSupportCount, iSupportPos, iItemPos);
	return Py_BuildNone();
}

PyObject* netSend67AttrClosePacket(PyObject* poSelf, PyObject* poArgs)
{
	CPythonNetworkStream::Instance().Send67AttrClosePacket();
	return Py_BuildNone();
}
#endif

PyObject* netIsConnect(PyObject* poSelf, PyObject* poArgs)
{
	CPythonNetworkStream& rkNetStream=CPythonNetworkStream::Instance();
	return Py_BuildValue("i", rkNetStream.IsOnline());
}

PyObject* netToggleGameDebugInfo(PyObject* poSelf, PyObject* poArgs)
{
	CPythonNetworkStream& rkNetStream=CPythonNetworkStream::Instance();
	rkNetStream.ToggleGameDebugInfo();
	return Py_BuildNone();
}

PyObject* netRegisterEmoticonString(PyObject* poSelf, PyObject* poArgs)
{
	char * pcEmoticonString;
	if (!PyTuple_GetString(poArgs, 0, &pcEmoticonString))
		return Py_BuildException();

	CPythonNetworkStream& rkNetStream=CPythonNetworkStream::Instance();
	rkNetStream.RegisterEmoticonString(pcEmoticonString);
	return Py_BuildNone();
}

PyObject* netSendMessengerAddByVIDPacket(PyObject* poSelf, PyObject* poArgs)
{
	int vid;
	if (!PyTuple_GetInteger(poArgs, 0, &vid))
		return Py_BuildException();

	CPythonNetworkStream& rns=CPythonNetworkStream::Instance();
	rns.SendMessengerAddByVIDPacket(vid);

	return Py_BuildNone();
}

PyObject* netSendMessengerAddByNamePacket(PyObject* poSelf, PyObject* poArgs)
{
	char * szName;
	if (!PyTuple_GetString(poArgs, 0, &szName))
		return Py_BuildException();

	CPythonNetworkStream& rns=CPythonNetworkStream::Instance();
	rns.SendMessengerAddByNamePacket(szName);

	return Py_BuildNone();
}

PyObject* netSendMessengerRemovePacket(PyObject* poSelf, PyObject* poArgs)
{
	char * szKey;
	if (!PyTuple_GetString(poArgs, 0, &szKey))
		return Py_BuildException();
	char * szName;
	if (!PyTuple_GetString(poArgs, 1, &szName))
		return Py_BuildException();

	CPythonNetworkStream& rns=CPythonNetworkStream::Instance();
	rns.SendMessengerRemovePacket(szKey, szName);

	return Py_BuildNone();
}

#ifdef ENABLE_FRIENDLIST_DETAILS
PyObject* netSendMessengerSetHideInfoPacket(PyObject* poSelf, PyObject* poArgs)
{
	int iHide;
	if (!PyTuple_GetInteger(poArgs, 0, &iHide))
		return Py_BuildException();

	CPythonNetworkStream& rns = CPythonNetworkStream::Instance();
	rns.SendMessengerSetHideInfoPacket(iHide ? 1 : 0);
	return Py_BuildNone();
}
#endif

PyObject* netSendPartyInvitePacket(PyObject* poSelf, PyObject* poArgs)
{
	int vid;
	if (!PyTuple_GetInteger(poArgs, 0, &vid))
		return Py_BuildException();

	CPythonNetworkStream& rns=CPythonNetworkStream::Instance();
	rns.SendPartyInvitePacket(vid);

	return Py_BuildNone();
}

PyObject* netSendPartyInviteAnswerPacket(PyObject* poSelf, PyObject* poArgs)
{
	int vid;
	if (!PyTuple_GetInteger(poArgs, 0, &vid))
		return Py_BuildException();
	int answer;
	if (!PyTuple_GetInteger(poArgs, 1, &answer))
		return Py_BuildException();

	CPythonNetworkStream& rns=CPythonNetworkStream::Instance();
	rns.SendPartyInviteAnswerPacket(vid, answer);

	return Py_BuildNone();
}

PyObject* netSendPartyExitPacket(PyObject* poSelf, PyObject* poArgs)
{
	IAbstractPlayer& rPlayer=IAbstractPlayer::GetSingleton();

	CPythonNetworkStream& rns=CPythonNetworkStream::Instance();

	DWORD dwVID = rPlayer.GetMainCharacterIndex();
	DWORD dwPID;
	if (rPlayer.PartyMemberVIDToPID(dwVID, &dwPID))
		rns.SendPartyRemovePacket(dwPID);

	return Py_BuildNone();
}

PyObject* netSendPartyRemovePacketPID(PyObject* poSelf, PyObject* poArgs)
{
	int pid;
	if (!PyTuple_GetInteger(poArgs, 0, &pid))
		return Py_BuildException();

	CPythonNetworkStream& rns=CPythonNetworkStream::Instance();
	rns.SendPartyRemovePacket(pid);

	return Py_BuildNone();
}

PyObject* netSendPartyRemovePacketVID(PyObject* poSelf, PyObject* poArgs)
{
	int vid;
	if (!PyTuple_GetInteger(poArgs, 0, &vid))
		return Py_BuildException();

	IAbstractPlayer& rPlayer=IAbstractPlayer::GetSingleton();
	CPythonNetworkStream& rns=CPythonNetworkStream::Instance();
	DWORD dwPID;
	if (rPlayer.PartyMemberVIDToPID(vid, &dwPID))
		rns.SendPartyRemovePacket(dwPID);

	return Py_BuildNone();
}

PyObject* netSendPartySetStatePacket(PyObject* poSelf, PyObject* poArgs)
{
	int iVID;
	if (!PyTuple_GetInteger(poArgs, 0, &iVID))
		return Py_BuildException();
	int iState;
	if (!PyTuple_GetInteger(poArgs, 1, &iState))
		return Py_BuildException();
	int iFlag;
	if (!PyTuple_GetInteger(poArgs, 2, &iFlag))
		return Py_BuildException();

	CPythonNetworkStream& rns=CPythonNetworkStream::Instance();
	rns.SendPartySetStatePacket(iVID, iState, iFlag);

	return Py_BuildNone();
}

PyObject* netSendPartyUseSkillPacket(PyObject* poSelf, PyObject* poArgs)
{
	int iSkillIndex;
	if (!PyTuple_GetInteger(poArgs, 0, &iSkillIndex))
		return Py_BuildException();
	int iVID;
	if (!PyTuple_GetInteger(poArgs, 1, &iVID))
		return Py_BuildException();

	CPythonNetworkStream& rns=CPythonNetworkStream::Instance();
	rns.SendPartyUseSkillPacket(iSkillIndex, iVID);

	return Py_BuildNone();
}

PyObject* netSendPartyParameterPacket(PyObject* poSelf, PyObject* poArgs)
{
	int iMode;
	if (!PyTuple_GetInteger(poArgs, 0, &iMode))
		return Py_BuildException();

	CPythonNetworkStream& rns=CPythonNetworkStream::Instance();
	rns.SendPartyParameterPacket(iMode);

	return Py_BuildNone();
}

PyObject* netSendSafeboxSaveMoneyPacket(PyObject* poSelf, PyObject* poArgs)
{
	int iMoney;
	if (!PyTuple_GetInteger(poArgs, 0, &iMoney))
		return Py_BuildException();

	CPythonNetworkStream& rns=CPythonNetworkStream::Instance();
	rns.SendSafeBoxMoneyPacket(SAFEBOX_MONEY_STATE_SAVE, iMoney);

	return Py_BuildNone();
}

PyObject* netSendSafeboxWithdrawMoneyPacket(PyObject* poSelf, PyObject* poArgs)
{
	int iMoney;
	if (!PyTuple_GetInteger(poArgs, 0, &iMoney))
		return Py_BuildException();

	CPythonNetworkStream& rns=CPythonNetworkStream::Instance();
	rns.SendSafeBoxMoneyPacket(SAFEBOX_MONEY_STATE_WITHDRAW, iMoney);

	return Py_BuildNone();
}

PyObject* netSendSafeboxCheckinPacket(PyObject* poSelf, PyObject* poArgs)
{
	TItemPos InventoryPos;
	int iSafeBoxPos;

	switch (PyTuple_Size(poArgs))
	{
	case 2:
		InventoryPos.window_type = INVENTORY;
		if (!PyTuple_GetInteger(poArgs, 0, &InventoryPos.cell))
			return Py_BuildException();
		if (!PyTuple_GetInteger(poArgs, 1, &iSafeBoxPos))
			return Py_BuildException();
		break;
	case 3:
		if (!PyTuple_GetInteger(poArgs, 0, &InventoryPos.window_type))
			return Py_BuildException();
		if (!PyTuple_GetInteger(poArgs, 1, &InventoryPos.cell))
			return Py_BuildException();
		if (!PyTuple_GetInteger(poArgs, 2, &iSafeBoxPos))
			return Py_BuildException();
		break;

	}

	CPythonNetworkStream& rns=CPythonNetworkStream::Instance();
	rns.SendSafeBoxCheckinPacket(InventoryPos, iSafeBoxPos);

	return Py_BuildNone();
}

PyObject* netSendSafeboxCheckoutPacket(PyObject* poSelf, PyObject* poArgs)
{
	int iSafeBoxPos;
	TItemPos InventoryPos;

	switch (PyTuple_Size(poArgs))
	{
	case 2:
		if (!PyTuple_GetInteger(poArgs, 0, &iSafeBoxPos))
			return Py_BuildException();
		if (!PyTuple_GetInteger(poArgs, 1, &InventoryPos.cell))
			return Py_BuildException();
		break;
	case 3:
		if (!PyTuple_GetInteger(poArgs, 0, &iSafeBoxPos))
			return Py_BuildException();
		if (!PyTuple_GetInteger(poArgs, 1, &InventoryPos.window_type))
			return Py_BuildException();
		if (!PyTuple_GetInteger(poArgs, 2, &InventoryPos.cell))
			return Py_BuildException();
		break;
	default:
		break;
	}

	CPythonNetworkStream& rns=CPythonNetworkStream::Instance();
	rns.SendSafeBoxCheckoutPacket(iSafeBoxPos, InventoryPos);

	return Py_BuildNone();
}

PyObject* netSendSafeboxItemMovePacket(PyObject* poSelf, PyObject* poArgs)
{
	int iSourcePos;
	if (!PyTuple_GetInteger(poArgs, 0, &iSourcePos))
		return Py_BuildException();
	int iTargetPos;
	if (!PyTuple_GetInteger(poArgs, 1, &iTargetPos))
		return Py_BuildException();
	int iCount;
	if (!PyTuple_GetInteger(poArgs, 2, &iCount))
		return Py_BuildException();

	CPythonNetworkStream& rns=CPythonNetworkStream::Instance();
	rns.SendSafeBoxItemMovePacket(iSourcePos, iTargetPos, iCount);

	return Py_BuildNone();
}

PyObject* netSendMallCheckoutPacket(PyObject* poSelf, PyObject* poArgs)
{
	int iMallPos;
	TItemPos InventoryPos;

	switch (PyTuple_Size(poArgs))
	{
	case 2:
		if (!PyTuple_GetInteger(poArgs, 0, &iMallPos))
			return Py_BuildException();
		if (!PyTuple_GetInteger(poArgs, 1, &InventoryPos.cell))
			return Py_BuildException();
		break;
	case 3:
		if (!PyTuple_GetInteger(poArgs, 0, &iMallPos))
			return Py_BuildException();
		if (!PyTuple_GetInteger(poArgs, 1, &InventoryPos.window_type))
			return Py_BuildException();
		if (!PyTuple_GetInteger(poArgs, 2, &InventoryPos.cell))
			return Py_BuildException();
		break;
	default:
		return Py_BuildException();
	}
	CPythonNetworkStream& rns=CPythonNetworkStream::Instance();
	rns.SendMallCheckoutPacket(iMallPos, InventoryPos);

	return Py_BuildNone();
}

PyObject* netSendAnswerMakeGuildPacket(PyObject* poSelf, PyObject* poArgs)
{
	char * szName;
	if (!PyTuple_GetString(poArgs, 0, &szName))
		return Py_BuildException();

	CPythonNetworkStream& rns=CPythonNetworkStream::Instance();
	rns.SendAnswerMakeGuildPacket(szName);

	return Py_BuildNone();
}

PyObject* netSendQuestInputStringPacket(PyObject* poSelf, PyObject* poArgs)
{
	char * szString;
	if (!PyTuple_GetString(poArgs, 0, &szString))
		return Py_BuildException();

	CPythonNetworkStream& rns=CPythonNetworkStream::Instance();
	rns.SendQuestInputStringPacket(szString);

	return Py_BuildNone();
}

PyObject * netSendQuestInputLongStringPacket(PyObject * poSelf, PyObject * poArgs)
{
	char * szString;
	if (!PyTuple_GetString(poArgs, 0, &szString))
		return Py_BuildException();

	CPythonNetworkStream & rns = CPythonNetworkStream::Instance();
	rns.SendQuestInputStringLongPacket(szString);
	return Py_BuildNone();
}

PyObject* netSendQuestConfirmPacket(PyObject* poSelf, PyObject* poArgs)
{
	int iAnswer;
	if (!PyTuple_GetInteger(poArgs, 0, &iAnswer))
		return Py_BuildException();
	int iPID;
	if (!PyTuple_GetInteger(poArgs, 1, &iPID))
		return Py_BuildException();

	CPythonNetworkStream& rns=CPythonNetworkStream::Instance();
	rns.SendQuestConfirmPacket(iAnswer, iPID);

	return Py_BuildNone();
}

PyObject* netSendGuildAddMemberPacket(PyObject* poSelf, PyObject* poArgs)
{
	int iVID;
	if (!PyTuple_GetInteger(poArgs, 0, &iVID))
		return Py_BuildException();

	CPythonNetworkStream& rns=CPythonNetworkStream::Instance();
	rns.SendGuildAddMemberPacket(iVID);

	return Py_BuildNone();
}

PyObject* netSendGuildRemoveMemberPacket(PyObject* poSelf, PyObject* poArgs)
{
	char * szKey;
	if (!PyTuple_GetString(poArgs, 0, &szKey))
		return Py_BuildException();

	CPythonGuild::TGuildMemberData * pGuildMemberData;
	if (!CPythonGuild::Instance().GetMemberDataPtrByName(szKey, &pGuildMemberData))
	{
		TraceError("netSendGuildRemoveMemberPacket(szKey=%s) - Can't Find Guild Member\n", szKey);
		return Py_BuildNone();
	}

	CPythonNetworkStream& rns=CPythonNetworkStream::Instance();
	rns.SendGuildRemoveMemberPacket(pGuildMemberData->dwPID);

	return Py_BuildNone();
}

PyObject* netSendGuildChangeGradeNamePacket(PyObject* poSelf, PyObject* poArgs)
{
	int iGradeNumber;
	if (!PyTuple_GetInteger(poArgs, 0, &iGradeNumber))
		return Py_BuildException();
	char * szGradeName;
	if (!PyTuple_GetString(poArgs, 1, &szGradeName))
		return Py_BuildException();

	CPythonNetworkStream& rns=CPythonNetworkStream::Instance();
	rns.SendGuildChangeGradeNamePacket(iGradeNumber, szGradeName);

	return Py_BuildNone();
}

PyObject* netSendGuildChangeGradeAuthorityPacket(PyObject* poSelf, PyObject* poArgs)
{
	int iGradeNumber;
	if (!PyTuple_GetInteger(poArgs, 0, &iGradeNumber))
		return Py_BuildException();
	int iAuthority;
	if (!PyTuple_GetInteger(poArgs, 1, &iAuthority))
		return Py_BuildException();

	CPythonNetworkStream& rns=CPythonNetworkStream::Instance();
	rns.SendGuildChangeGradeAuthorityPacket(iGradeNumber, iAuthority);

	return Py_BuildNone();
}

PyObject* netSendGuildOfferPacket(PyObject* poSelf, PyObject* poArgs)
{
	int iExperience;
	if (!PyTuple_GetInteger(poArgs, 0, &iExperience))
		return Py_BuildException();

	CPythonNetworkStream& rns=CPythonNetworkStream::Instance();
	rns.SendGuildOfferPacket(iExperience);

	return Py_BuildNone();
}

PyObject* netSnedGuildPostCommentPacket(PyObject* poSelf, PyObject* poArgs)
{
	char * szComment;
	if (!PyTuple_GetString(poArgs, 0, &szComment))
		return Py_BuildException();

	CPythonNetworkStream& rns=CPythonNetworkStream::Instance();
	rns.SendGuildPostCommentPacket(szComment);

	return Py_BuildNone();
}

PyObject* netSnedGuildDeleteCommentPacket(PyObject* poSelf, PyObject* poArgs)
{
	int iIndex;
	if (!PyTuple_GetInteger(poArgs, 0, &iIndex))
		return Py_BuildException();

	CPythonNetworkStream& rns=CPythonNetworkStream::Instance();
	rns.SendGuildDeleteCommentPacket(iIndex);

	return Py_BuildNone();
}

PyObject* netSendGuildRefreshCommentsPacket(PyObject* poSelf, PyObject* poArgs)
{
	int iHightestIndex;
	if (!PyTuple_GetInteger(poArgs, 0, &iHightestIndex))
		return Py_BuildException();

	CPythonNetworkStream& rns=CPythonNetworkStream::Instance();
	rns.SendGuildRefreshCommentsPacket(iHightestIndex);

	return Py_BuildNone();
}

#ifdef ENABLE_GUILD_HISTORY
PyObject* netSendGuildRefreshHistoryPacket(PyObject* poSelf, PyObject* poArgs)
{
	CPythonNetworkStream& rns = CPythonNetworkStream::Instance();
	rns.SendGuildRefreshHistoryPacket();
	return Py_BuildNone();
}
#endif

#ifdef ENABLE_GUILD_BUILDING
PyObject* netSendGuildRefreshBuildingListPacket(PyObject* poSelf, PyObject* poArgs)
{
	CPythonNetworkStream& rns = CPythonNetworkStream::Instance();
	rns.SendGuildRefreshBuildingListPacket();
	return Py_BuildNone();
}
#endif

#ifdef ENABLE_GUILD_PASSIVE_SYSTEM
PyObject* netSendGuildDelivery(PyObject* poSelf, PyObject* poArgs)
{
	int iSlot;
	if (!PyTuple_GetInteger(poArgs, 0, &iSlot))
		return Py_BuildException();

	long long llValue;
	if (!PyTuple_GetLongLong(poArgs, 1, &llValue))
		return Py_BuildException();

	CPythonNetworkStream& rns = CPythonNetworkStream::Instance();
	rns.SendGuildDelivery((BYTE)iSlot, llValue);
	return Py_BuildNone();
}

#	ifdef ENABLE_GUILD_PASSIVE_TRANSFER_ITEM
PyObject* netSendGuildPassiveTransferAnswer(PyObject* poSelf, PyObject* poArgs)
{
	int iAnswer;
	if (!PyTuple_GetInteger(poArgs, 0, &iAnswer))
		return Py_BuildException();

	int iCell;
	if (!PyTuple_GetInteger(poArgs, 1, &iCell))
		return Py_BuildException();

	int iAction;
	if (!PyTuple_GetInteger(poArgs, 2, &iAction))
		return Py_BuildException();

	char* szTargetGuildName = const_cast<char*>("");
	PyTuple_GetString(poArgs, 3, &szTargetGuildName);

	CPythonNetworkStream& rns = CPythonNetworkStream::Instance();
	rns.SendGuildPassiveTransferAnswer((BYTE)iAnswer, (WORD)iCell, (BYTE)iAction, szTargetGuildName);
	return Py_BuildNone();
}

PyObject* netSendGuildPassiveTransferOfferAnswer(PyObject* poSelf, PyObject* poArgs)
{
	int iAnswer;
	if (!PyTuple_GetInteger(poArgs, 0, &iAnswer))
		return Py_BuildException();

	int iItemID;
	if (!PyTuple_GetInteger(poArgs, 1, &iItemID))
		return Py_BuildException();

	CPythonNetworkStream& rns = CPythonNetworkStream::Instance();
	rns.SendGuildPassiveTransferOfferAnswer((BYTE)iAnswer, (DWORD)iItemID);
	return Py_BuildNone();
}
#	endif
#endif

PyObject* netSendGuildChangeMemberGradePacket(PyObject* poSelf, PyObject* poArgs)
{
	int iPID;
	if (!PyTuple_GetInteger(poArgs, 0, &iPID))
		return Py_BuildException();
	int iGradeNumber;
	if (!PyTuple_GetInteger(poArgs, 1, &iGradeNumber))
		return Py_BuildException();

	CPythonNetworkStream& rns=CPythonNetworkStream::Instance();
	rns.SendGuildChangeMemberGradePacket(iPID, iGradeNumber);

	return Py_BuildNone();
}

PyObject* netSendGuildUseSkillPacket(PyObject* poSelf, PyObject* poArgs)
{
	int iSkillID;
	if (!PyTuple_GetInteger(poArgs, 0, &iSkillID))
		return Py_BuildException();
	int iTargetVID;
	if (!PyTuple_GetInteger(poArgs, 1, &iTargetVID))
		return Py_BuildException();

	CPythonNetworkStream& rns=CPythonNetworkStream::Instance();
	rns.SendGuildUseSkillPacket(iSkillID, iTargetVID);

	return Py_BuildNone();
}

PyObject* netSendGuildChangeMemberGeneralPacket(PyObject* poSelf, PyObject* poArgs)
{
	int iPID;
	if (!PyTuple_GetInteger(poArgs, 0, &iPID))
		return Py_BuildException();
	int iFlag;
	if (!PyTuple_GetInteger(poArgs, 1, &iFlag))
		return Py_BuildException();

	CPythonNetworkStream& rns=CPythonNetworkStream::Instance();
	rns.SendGuildChangeMemberGeneralPacket(iPID, iFlag);

	return Py_BuildNone();
}

PyObject* netSendGuildInviteAnswerPacket(PyObject* poSelf, PyObject* poArgs)
{
	int iGuildID;
	if (!PyTuple_GetInteger(poArgs, 0, &iGuildID))
		return Py_BuildException();
	int iAnswer;
	if (!PyTuple_GetInteger(poArgs, 1, &iAnswer))
		return Py_BuildException();

	CPythonNetworkStream& rns=CPythonNetworkStream::Instance();
	rns.SendGuildInviteAnswerPacket(iGuildID, iAnswer);

	return Py_BuildNone();
}

PyObject* netSendGuildChargeGSPPacket(PyObject* poSelf, PyObject* poArgs)
{
	int iGSP;
	if (!PyTuple_GetInteger(poArgs, 0, &iGSP))
		return Py_BuildException();

	CPythonNetworkStream& rns=CPythonNetworkStream::Instance();
	rns.SendGuildChargeGSPPacket(iGSP);

	return Py_BuildNone();
}

PyObject* netSendGuildDepositMoneyPacket(PyObject* poSelf, PyObject* poArgs)
{
	int iGSP;
	if (!PyTuple_GetInteger(poArgs, 0, &iGSP))
		return Py_BuildException();

	CPythonNetworkStream& rns=CPythonNetworkStream::Instance();
	rns.SendGuildDepositMoneyPacket(iGSP);

	return Py_BuildNone();
}

PyObject* netSendGuildWithdrawMoneyPacket(PyObject* poSelf, PyObject* poArgs)
{
	int iGSP;
	if (!PyTuple_GetInteger(poArgs, 0, &iGSP))
		return Py_BuildException();

	CPythonNetworkStream& rns=CPythonNetworkStream::Instance();
	rns.SendGuildWithdrawMoneyPacket(iGSP);

	return Py_BuildNone();
}

#ifdef __GUILD_NAMECOLOR_SYSTEM__
PyObject* netSendGuildSetNameColorPacket(PyObject* poSelf, PyObject* poArgs)
{
	int iStatus;
	int iTextR, iTextG, iTextB;
	int iOutlineR, iOutlineG, iOutlineB, iOutlineA;
	
	if (!PyTuple_GetInteger(poArgs, 0, &iStatus))
		return Py_BuildException();
	if (!PyTuple_GetInteger(poArgs, 1, &iTextR))
		return Py_BuildException();
	if (!PyTuple_GetInteger(poArgs, 2, &iTextG))
		return Py_BuildException();
	if (!PyTuple_GetInteger(poArgs, 3, &iTextB))
		return Py_BuildException();
	if (!PyTuple_GetInteger(poArgs, 4, &iOutlineR))
		return Py_BuildException();
	if (!PyTuple_GetInteger(poArgs, 5, &iOutlineG))
		return Py_BuildException();
	if (!PyTuple_GetInteger(poArgs, 6, &iOutlineB))
		return Py_BuildException();
	if (!PyTuple_GetInteger(poArgs, 7, &iOutlineA))
		return Py_BuildException();
	
	BYTE bColorsText[4] = {(BYTE)iTextR, (BYTE)iTextG, (BYTE)iTextB, 0};
	BYTE bColorsOutline[5] = {(BYTE)iOutlineR, (BYTE)iOutlineG, (BYTE)iOutlineB, (BYTE)iOutlineA, 0};
	
	CPythonNetworkStream& rns = CPythonNetworkStream::Instance();
	rns.SendGuildSetNameColorPacket((BYTE)iStatus, bColorsText, bColorsOutline);
	
	return Py_BuildNone();
}
#endif

PyObject* netSendRequestRefineInfoPacket(PyObject* poSelf, PyObject* poArgs)
{
	int iSlotIndex;
	if (!PyTuple_GetInteger(poArgs, 0, &iSlotIndex))
		return Py_BuildException();

//	CPythonNetworkStream& rns=CPythonNetworkStream::Instance();
//	rns.SendRequestRefineInfoPacket(iSlotIndex);
	assert(!"netSendRequestRefineInfoPacket - This function is not used anymore");

	return Py_BuildNone();
}

PyObject* netSendRefinePacket(PyObject*/* poSelf*/, PyObject* poArgs)
{
	WORD wPos;
	if (!PyTuple_GetInteger(poArgs, 0, &wPos))
	{
		return Py_BuildException();
	}

	BYTE byType;
	if (!PyTuple_GetByte(poArgs, 1, &byType))
	{
		return Py_BuildException();
	}

	BYTE bySpecialStorage;
	if (!PyTuple_GetByte(poArgs, 2, &bySpecialStorage))
	{
		return Py_BuildException();
	}

#ifdef ENABLE_PITTY_REFINE
	bool bUseSealOfGod;
	if (!PyTuple_GetBoolean(poArgs, 3, &bUseSealOfGod))
	{
		return Py_BuildException();
	}
#endif

	auto& netMgr = CPythonNetworkStream::Instance();
	netMgr.SendRefinePacket(wPos, byType, bySpecialStorage
#ifdef ENABLE_PITTY_REFINE
, bUseSealOfGod
#endif
	);

	return Py_BuildNone();
}

PyObject* netSendSelectItemPacket(PyObject* poSelf, PyObject* poArgs)
{
	int iItemPos;
	if (!PyTuple_GetInteger(poArgs, 0, &iItemPos))
		return Py_BuildException();

	CPythonNetworkStream& rns=CPythonNetworkStream::Instance();
	rns.SendSelectItemPacket(iItemPos);

	return Py_BuildNone();
}

PyObject* netSetPacketSequenceMode(PyObject* poSelf, PyObject* poArgs)
{
	CPythonNetworkStream& rns=CPythonNetworkStream::Instance();
	CAccountConnector & rkAccountConnector = CAccountConnector::Instance();
	rns.SetPacketSequenceMode(true);
	rkAccountConnector.SetPacketSequenceMode(true);

	return Py_BuildNone();
}

PyObject* netSetEmpireLanguageMode(PyObject* poSelf, PyObject* poArgs)
{
	int iMode;
	if (!PyTuple_GetInteger(poArgs, 0, &iMode))
		return Py_BuildException();

	//CPythonNetworkStream& rns=CPythonNetworkStream::Instance();
	gs_bEmpireLanuageEnable = iMode;

	return Py_BuildNone();
}

PyObject* netSetSkillGroupFake(PyObject* poSelf, PyObject* poArgs)
{
	int iIndex;
	if (!PyTuple_GetInteger(poArgs, 0, &iIndex))
		return Py_BuildException();

	CPythonNetworkStream& rns=CPythonNetworkStream::Instance();
	rns.__TEST_SetSkillGroupFake(iIndex);

	return Py_BuildNone();
}

#include "GuildMarkUploader.h"
#include "GuildMarkDownloader.h"

PyObject* netSendGuildSymbol(PyObject* poSelf, PyObject* poArgs)
{
	char * szIP;
	if (!PyTuple_GetString(poArgs, 0, &szIP))
		return Py_BuildException();
	int iPort;
	if (!PyTuple_GetInteger(poArgs, 1, &iPort))
		return Py_BuildException();
	char * szFileName;
	if (!PyTuple_GetString(poArgs, 2, &szFileName))
		return Py_BuildException();
	int iGuildID;
	if (!PyTuple_GetInteger(poArgs, 3, &iGuildID))
		return Py_BuildException();

	CNetworkAddress kAddress;
	kAddress.Set(szIP, iPort);

	UINT uiError;

	CGuildMarkUploader& rkGuildMarkUploader=CGuildMarkUploader::Instance();
#ifdef ENABLE_GUILD_MARK_PASS
	if (!rkGuildMarkUploader.ConnectToSendSymbol(kAddress, 0, 0, iGuildID, CPythonNetworkStream::Instance().GetGuildMarkPass(), szFileName, &uiError))
#else
	if (!rkGuildMarkUploader.ConnectToSendSymbol(kAddress, 0, 0, iGuildID, szFileName, &uiError))
#endif
	{
		assert(!"Failed connecting to send symbol");
	}

	return Py_BuildNone();
}

PyObject* netDisconnectUploader(PyObject* poSelf, PyObject* poArgs)
{
	CGuildMarkUploader& rkGuildMarkUploader=CGuildMarkUploader::Instance();
	rkGuildMarkUploader.Disconnect();
	return Py_BuildNone();
}

PyObject* netRecvGuildSymbol(PyObject* poSelf, PyObject* poArgs)
{
	char * szIP;
	if (!PyTuple_GetString(poArgs, 0, &szIP))
		return Py_BuildException();
	int iPort;
	if (!PyTuple_GetInteger(poArgs, 1, &iPort))
		return Py_BuildException();
	int iGuildID;
	if (!PyTuple_GetInteger(poArgs, 2, &iGuildID))
		return Py_BuildException();

	CNetworkAddress kAddress;
	kAddress.Set(szIP, iPort);

	std::vector<DWORD> kVec_dwGuildID;
	kVec_dwGuildID.clear();
	kVec_dwGuildID.push_back(iGuildID);

	// @fixme006
	if (kVec_dwGuildID.size()>0)
	{
		CGuildMarkDownloader& rkGuildMarkDownloader=CGuildMarkDownloader::Instance();
		if (!rkGuildMarkDownloader.ConnectToRecvSymbol(kAddress, 0, 0, kVec_dwGuildID))
		{
			assert(!"Failed connecting to recv symbol");
		}
	}

	return Py_BuildNone();
}

PyObject* netRegisterErrorLog(PyObject* poSelf, PyObject* poArgs)
{
	char * szLog;
	if (!PyTuple_GetString(poArgs, 0, &szLog))
		return Py_BuildException();

	return Py_BuildNone();
}

#ifdef ENABLE_CALENDAR_SYSTEM

PyObject* netSendCalendarSystemOpen(PyObject* poSelf, PyObject* poArgs)
{
	CPythonNetworkStream& rkNetStream=CPythonNetworkStream::Instance();
	rkNetStream.SendCalendarSystemOpen();
	return Py_BuildNone();
}

PyObject* netSendCalendarSystemClose(PyObject* poSelf, PyObject* poArgs)
{
	CPythonNetworkStream& rkNetStream=CPythonNetworkStream::Instance();
	rkNetStream.SendCalendarSystemClose();
	return Py_BuildNone();
}

PyObject* netSendCalendarSystemSend(PyObject* poSelf, PyObject* poArgs)
{
	int day;
	if (!PyTuple_GetInteger(poArgs, 0, &day))
		return Py_BuildException();

	int index_event;
	if (!PyTuple_GetInteger(poArgs, 1, &index_event))
		return Py_BuildException();

	char * hora_inicio;
	if (!PyTuple_GetString(poArgs, 2, &hora_inicio))
		return Py_BuildException();

	char * hora_final;
	if (!PyTuple_GetString(poArgs, 3, &hora_final))
		return Py_BuildException();

	CPythonNetworkStream& rkNetStream = CPythonNetworkStream::Instance();
	rkNetStream.SendCalendarSystem(day, index_event, hora_inicio, hora_final);

	return Py_BuildNone();
}

#endif

#ifdef ENABLE_EVENT_MANAGER
PyObject* netSendEventActivate(PyObject* poSelf, PyObject* poArgs)
{
	int eventID;
	if (!PyTuple_GetInteger(poArgs, 0, &eventID))
		return Py_BuildException();

	int confirm = 0;
	PyTuple_GetInteger(poArgs, 1, &confirm);

	CPythonNetworkStream& rkNetStream = CPythonNetworkStream::Instance();
	rkNetStream.SendEventActivate(static_cast<WORD>(eventID), confirm != 0);
	return Py_BuildNone();
}

PyObject* netSendEventPause(PyObject* poSelf, PyObject* poArgs)
{
	int eventID;
	if (!PyTuple_GetInteger(poArgs, 0, &eventID))
		return Py_BuildException();

	CPythonNetworkStream::Instance().SendEventPause(static_cast<WORD>(eventID));
	return Py_BuildNone();
}

PyObject* netSendEventResume(PyObject* poSelf, PyObject* poArgs)
{
	int eventID;
	if (!PyTuple_GetInteger(poArgs, 0, &eventID))
		return Py_BuildException();

	CPythonNetworkStream::Instance().SendEventResume(static_cast<WORD>(eventID));
	return Py_BuildNone();
}
#endif

#ifdef ENABLE_MINI_GAME_CATCH_KING
PyObject* netSendMiniGameCatchKingStart(PyObject* poSelf, PyObject* poArgs)
{
	int ibetNumber;
	if (!PyTuple_GetInteger(poArgs, 0, &ibetNumber))
		return Py_BuildException();

	CPythonNetworkStream::Instance().SendMiniGameCatchKingStart(ibetNumber);
	return Py_BuildNone();
}

PyObject* netSendMiniGameCatchKingDeckCardClick(PyObject* poSelf, PyObject* poArgs)
{
	CPythonNetworkStream::Instance().SendMiniGameCatchKingDeckCardClick();
	return Py_BuildNone();
}

PyObject* netSendMiniGameCatchKingFieldCardClick(PyObject* poSelf, PyObject* poArgs)
{
	int icardNumber;
	if (!PyTuple_GetInteger(poArgs, 0, &icardNumber))
		return Py_BuildException();

	CPythonNetworkStream::Instance().SendMiniGameCatchKingFieldCardClick(icardNumber);
	return Py_BuildNone();
}

PyObject* netSendMiniGameCatchKingReward(PyObject* poSelf, PyObject* poArgs)
{
	CPythonNetworkStream::Instance().SendMiniGameCatchKingReward();
	return Py_BuildNone();
}

PyObject* netOpenCatchKing(PyObject* poSelf, PyObject* poArgs)
{
	CPythonNetworkStream::Instance().SendOpenCatchKing();
	return Py_BuildNone();
}
#endif	// ENABLE_MINI_GAME_CATCH_KING

#ifdef ENABLE_FISH_EVENT
PyObject* netSendUseFishBox(PyObject* poSelf, PyObject* poArgs)
{
	BYTE bWindow = 0;
	WORD wCell = 0;
	BYTE bPlayCount = 0;
	int playCount = 0;

	if (!PyTuple_GetByte(poArgs, 0, &bWindow))
		return Py_BuildException();
	if (!PyTuple_GetInteger(poArgs, 1, &wCell))
		return Py_BuildException();

	if (PyTuple_Size(poArgs) >= 3)
	{
		if (!PyTuple_GetInteger(poArgs, 2, &playCount))
			return Py_BuildException();
		bPlayCount = (BYTE) playCount;
	}

	CPythonNetworkStream::Instance().SendUseFishBox(bWindow, wCell, bPlayCount);
	return Py_BuildNone();
}

PyObject* netSendAddFishBox(PyObject* poSelf, PyObject* poArgs)
{
	BYTE shapePos = 0;
	if (!PyTuple_GetInteger(poArgs, 0, &shapePos))
		return Py_BuildException();

	CPythonNetworkStream::Instance().SendAddFishBox(shapePos);
	return Py_BuildNone();
}

PyObject* netSendMiniGameFishStart(PyObject* poSelf, PyObject* poArgs)
{
	CPythonNetworkStream::Instance().SendMiniGameFishStart();
	return Py_BuildNone();
}

PyObject* netSendMiniGameFishChangePlayCount(PyObject* poSelf, PyObject* poArgs)
{
	int playCount = 0;
	if (!PyTuple_GetInteger(poArgs, 0, &playCount))
		return Py_BuildException();

	CPythonNetworkStream::Instance().SendMiniGameFishChangePlayCount(playCount);
	return Py_BuildNone();
}

PyObject* netSendFishEventReset(PyObject* poSelf, PyObject* poArgs)
{
	CPythonNetworkStream::Instance().SendFishEventReset();
	return Py_BuildNone();
}
#endif

#ifdef ENABLE_MINIGAME_BNW
PyObject* netMinigameBnwStart(PyObject* poSelf, PyObject* poArgs)
{
	CPythonNetworkStream::Instance().SendMinigameBnwStart();
	return Py_BuildNone();
}

PyObject* netMinigameBnwCardSelected(PyObject* poSelf, PyObject* poArgs)
{
	BYTE bCard = 0;
	if (!PyTuple_GetByte(poArgs, 0, &bCard))
		return Py_BuildException();

	CPythonNetworkStream::Instance().SendMinigameBnwCardSelected(bCard);
	return Py_BuildNone();
}

PyObject* netMinigameBnwFinished(PyObject* poSelf, PyObject* poArgs)
{
	CPythonNetworkStream::Instance().SendMinigameBnwFinished();
	return Py_BuildNone();
}

PyObject* netMinigameBnwAbandon(PyObject* poSelf, PyObject* poArgs)
{
	CPythonNetworkStream::Instance().SendMinigameBnwAbandon();
	return Py_BuildNone();
}
#endif

#ifdef ENABLE_SELL_ITEM
PyObject* netSendItemSellPacket(PyObject* poSelf, PyObject* poArgs)
{
	TItemPos Cell;
	
	switch (PyTuple_Size(poArgs))
	{
		case 1:
			if (!PyTuple_GetInteger(poArgs, 0, &Cell.cell))
				return Py_BuildException();
			break;
		case 2:
			if (!PyTuple_GetByte(poArgs, 0, &Cell.window_type))
				return Py_BuildException();
			if (!PyTuple_GetInteger(poArgs, 1, &Cell.cell))
				return Py_BuildException();
			break;
		default:
			return Py_BuildException();
	}


	CPythonNetworkStream& rkNetStream=CPythonNetworkStream::Instance();
	rkNetStream.SendItemSellPacket(Cell, 0);
	return Py_BuildNone();
}
#endif

#ifdef ENABLE_SWITCHBOT_WORLDARD
PyObject* netSendSwitchBotClose(PyObject* poSelf, PyObject* poArgs)
{
	CPythonNetworkStream& rkNetStream=CPythonNetworkStream::Instance();
	rkNetStream.SendSwitchBotClose();
	return Py_BuildNone();
}

PyObject* netSendSwitchBotOpen(PyObject* poSelf, PyObject* poArgs)
{
	CPythonNetworkStream& rkNetStream=CPythonNetworkStream::Instance();
	rkNetStream.SendSwitchBotOpen();
	return Py_BuildNone();
}

PyObject* netSendSwitchBotChange(PyObject* poSelf, PyObject* poArgs)
{

	PyObject* attr;
	if (!PyTuple_GetObject(poArgs, 0, &attr))
		return Py_BuildException();

	CPythonNetworkStream& rkNetStream=CPythonNetworkStream::Instance();
	rkNetStream.SendSwitchBotChange(attr);
	return Py_BuildNone();
}
#endif

#ifdef ENABLE_INVENTORY_VIEWER
PyObject* netSendRequestInventory(PyObject* poSelf, PyObject* poArgs)
{
	int vid;
	if (!PyTuple_GetInteger(poArgs, 0, &vid))
		return Py_BuildException();

	CPythonNetworkStream::Instance().SendRequestInventory((DWORD)vid);
	return Py_BuildNone();
}
#endif

#ifdef ENABLE_EQUIPMENT_CHANGER
PyObject* netSendEquipmentChangerRequestOpen(PyObject* poSelf, PyObject* poArgs)
{
	CPythonNetworkStream::Instance().SendEquipmentChangerRequestOpen();
	return Py_BuildNone();
}

PyObject* netSendEquipmentChangerAttachItem(PyObject* poSelf, PyObject* poArgs)
{
	int pageIndex;
	int slotIndex;
	int invPos;
	int invWindow = INVENTORY;
	if (!PyTuple_GetInteger(poArgs, 0, &pageIndex))
		return Py_BuildException();
	if (!PyTuple_GetInteger(poArgs, 1, &slotIndex))
		return Py_BuildException();
	if (!PyTuple_GetInteger(poArgs, 2, &invPos))
		return Py_BuildException();
	if (PyTuple_Size(poArgs) >= 4)
	{
		if (!PyTuple_GetInteger(poArgs, 3, &invWindow))
			return Py_BuildException();
	}

	CPythonNetworkStream::Instance().SendEquipmentChangerAttachItem((BYTE) pageIndex, (BYTE) slotIndex, (BYTE) invWindow, invPos);
	return Py_BuildNone();
}

PyObject* netSendEquipmentChangerEquip(PyObject* poSelf, PyObject* poArgs)
{
	int pageIndex;
	if (!PyTuple_GetInteger(poArgs, 0, &pageIndex))
		return Py_BuildException();

	CPythonNetworkStream::Instance().SendEquipmentChangerEquip((BYTE) pageIndex);
	return Py_BuildNone();
}

PyObject* netSendEquipmentChangerResetPage(PyObject* poSelf, PyObject* poArgs)
{
	int pageIndex;
	if (!PyTuple_GetInteger(poArgs, 0, &pageIndex))
		return Py_BuildException();

	CPythonNetworkStream::Instance().SendEquipmentChangerResetPage((BYTE) pageIndex);
	return Py_BuildNone();
}

PyObject* netSendEquipmentChangerPageName(PyObject* poSelf, PyObject* poArgs)
{
	int pageIndex;
	char* name;
	if (!PyTuple_GetInteger(poArgs, 0, &pageIndex))
		return Py_BuildException();
	if (!PyTuple_GetString(poArgs, 1, &name))
		return Py_BuildException();

	CPythonNetworkStream::Instance().SendEquipmentChangerPageName((BYTE) pageIndex, name);
	return Py_BuildNone();
}

PyObject* netSendEquipmentChangerSelectDragonSoulDeck(PyObject* poSelf, PyObject* poArgs)
{
	int pageIndex;
	int deckIndex;
	if (!PyTuple_GetInteger(poArgs, 0, &pageIndex))
		return Py_BuildException();
	if (!PyTuple_GetInteger(poArgs, 1, &deckIndex))
		return Py_BuildException();

	CPythonNetworkStream::Instance().SendEquipmentChangerSelectDragonSoulDeck((BYTE) pageIndex, (BYTE) deckIndex);
	return Py_BuildNone();
}

PyObject* netSendEquipmentChangerPartyBonus(PyObject* poSelf, PyObject* poArgs)
{
	int pageIndex;
	int bonusIndex;
	if (!PyTuple_GetInteger(poArgs, 0, &pageIndex))
		return Py_BuildException();
	if (!PyTuple_GetInteger(poArgs, 1, &bonusIndex))
		return Py_BuildException();

	CPythonNetworkStream::Instance().SendEquipmentChangerPartyBonus((BYTE) pageIndex, (BYTE) bonusIndex);
	return Py_BuildNone();
}

PyObject* netSendEquipmentChangerRequestPageUnlock(PyObject* poSelf, PyObject* poArgs)
{
	int pageIndex;
	if (!PyTuple_GetInteger(poArgs, 0, &pageIndex))
		return Py_BuildException();

	CPythonNetworkStream::Instance().SendEquipmentChangerRequestPageUnlock((BYTE) pageIndex);
	return Py_BuildNone();
}

PyObject* netSendEquipmentChangerPageUnlock(PyObject* poSelf, PyObject* poArgs)
{
	int pageIndex;
	if (!PyTuple_GetInteger(poArgs, 0, &pageIndex))
		return Py_BuildException();

	CPythonNetworkStream::Instance().SendEquipmentChangerPageUnlock((BYTE) pageIndex);
	return Py_BuildNone();
}
#endif

#ifdef ENABLE_ITEM_STICKER_SYSTEM
PyObject* netSendItemStickerApplyPacket(PyObject* poSelf, PyObject* poArgs)
{
	int stickerWindow, stickerSlot, targetWindow, targetSlot;
	int u, v, scale, rotation;
	unsigned long surfaceId, flags;
	if (!PyTuple_GetInteger(poArgs, 0, &stickerWindow)) return Py_BuildException();
	if (!PyTuple_GetInteger(poArgs, 1, &stickerSlot)) return Py_BuildException();
	if (!PyTuple_GetInteger(poArgs, 2, &targetWindow)) return Py_BuildException();
	if (!PyTuple_GetInteger(poArgs, 3, &targetSlot)) return Py_BuildException();
	if (!PyTuple_GetInteger(poArgs, 4, &u)) return Py_BuildException();
	if (!PyTuple_GetInteger(poArgs, 5, &v)) return Py_BuildException();
	if (!PyTuple_GetInteger(poArgs, 6, &scale)) return Py_BuildException();
	if (!PyTuple_GetInteger(poArgs, 7, &rotation)) return Py_BuildException();
	if (!PyTuple_GetUnsignedLong(poArgs, 8, &surfaceId)) return Py_BuildException();
	if (!PyTuple_GetUnsignedLong(poArgs, 9, &flags)) return Py_BuildException();

	CPythonNetworkStream::Instance().SendItemStickerApplyPacket(
		(BYTE) stickerWindow, (WORD) stickerSlot, (BYTE) targetWindow, (WORD) targetSlot,
		(WORD) u, (WORD) v, (WORD) scale, (WORD) rotation, (DWORD) surfaceId, (DWORD) flags);
	return Py_BuildNone();
}

PyObject* netSendItemStickerScaleLimitsRequestPacket(PyObject* poSelf, PyObject* poArgs)
{
	int stickerWindow, stickerSlot, targetWindow, targetSlot;
	if (!PyTuple_GetInteger(poArgs, 0, &stickerWindow)) return Py_BuildException();
	if (!PyTuple_GetInteger(poArgs, 1, &stickerSlot)) return Py_BuildException();
	if (!PyTuple_GetInteger(poArgs, 2, &targetWindow)) return Py_BuildException();
	if (!PyTuple_GetInteger(poArgs, 3, &targetSlot)) return Py_BuildException();

	CPythonNetworkStream::Instance().SendItemStickerScaleLimitsRequestPacket(
		(BYTE) stickerWindow, (WORD) stickerSlot, (BYTE) targetWindow, (WORD) targetSlot);
	return Py_BuildNone();
}
#endif

#ifdef ENABLE_MAILBOX
PyObject* netSendPostWriteConfirm(PyObject* poSelf, PyObject* poArgs)
{
	char* szName;
	if (!PyTuple_GetString(poArgs, 0, &szName))
		return Py_BuildException();

	CPythonNetworkStream::Instance().SendPostWriteConfirm(szName);
	return Py_BuildNone();
}

PyObject* netSendMailBoxClose(PyObject* poSelf, PyObject* poArgs)
{
	CPythonNetworkStream::Instance().SendMailBoxClose();
	return Py_BuildNone();
}

PyObject* netSendPostAllDelete(PyObject* poSelf, PyObject* poArgs)
{
	CPythonNetworkStream::Instance().SendPostAllDelete();
	return Py_BuildNone();
}

PyObject* netSendPostAllGetItems(PyObject* poSelf, PyObject* poArgs)
{
	CPythonNetworkStream::Instance().SendPostAllGetItems();
	return Py_BuildNone();
}

PyObject* netSendPostDelete(PyObject* poSelf, PyObject* poArgs)
{
	BYTE index;
	if (!PyTuple_GetByte(poArgs, 0, &index))
		return Py_BuildException();

	CPythonNetworkStream::Instance().SendPostDelete(index);
	return Py_BuildNone();
}

PyObject* netSendPostGetItems(PyObject* poSelf, PyObject* poArgs)
{
	BYTE index;
	if (!PyTuple_GetByte(poArgs, 0, &index))
		return Py_BuildException();

	CPythonNetworkStream::Instance().SendPostGetItems(index);
	return Py_BuildNone();
}

PyObject* netSendPostWrite(PyObject* poSelf, PyObject* poArgs)
{
	BYTE Idx = 0;

	char* szName;
	if (!PyTuple_GetString(poArgs, Idx++, &szName))
		return Py_BuildException();

	char* szTitle;
	if (!PyTuple_GetString(poArgs, Idx++, &szTitle))
		return Py_BuildException();

	char* szMessage;
	if (!PyTuple_GetString(poArgs, Idx++, &szMessage))
		return Py_BuildException();

	TItemPos Cell;
	if (!PyTuple_GetByte(poArgs, Idx++, &Cell.window_type))
		return Py_BuildException();
	if (!PyTuple_GetInteger(poArgs, Idx++, &Cell.cell))
		return Py_BuildException();

	long long iYang;
	if (!PyTuple_GetLongLong(poArgs, Idx++, &iYang))
		return Py_BuildException();

	int iWon;
	if (!PyTuple_GetInteger(poArgs, Idx++, &iWon))
		return Py_BuildException();

	CPythonNetworkStream::Instance().SendPostWrite(szName, szTitle, szMessage, Cell, iYang, iWon);
	return Py_BuildNone();
}

PyObject* netRequestPostAddData(PyObject* poSelf, PyObject* poArgs)
{
	BYTE ButtonIndex;
	if (!PyTuple_GetByte(poArgs, 0, &ButtonIndex))
		return Py_BuildException();

	BYTE DataIndex;
	if (!PyTuple_GetByte(poArgs, 1, &DataIndex))
		return Py_BuildException();

	CPythonNetworkStream::Instance().RequestPostAddData(ButtonIndex, DataIndex);
	return Py_BuildNone();
}
#endif

#ifdef NEW_SELECT_CHARACTER
PyObject* netGetLoginID(PyObject* poSelf, PyObject* poArgs)
{
	CPythonNetworkStream& rkNetStream = CPythonNetworkStream::Instance();
	return Py_BuildValue("s", rkNetStream.GetLoginID());
}
#endif

#ifdef USE_CAPTCHA_SYSTEM
PyObject* netSendConfirmCaptcha(PyObject* poSelf, PyObject* poArgs)
{
    int32_t code;
    if (!PyTuple_GetInteger(poArgs, 0, &code))
    {
        return Py_BuildException();
    }

    if (code < 0 || code > 9999)
    {
        return Py_BuildException();
    } 

    CPythonNetworkStream::Instance().SendCaptcha(code);
    return Py_BuildNone();
}
#endif

#ifdef USE_CURRENCY_EXCHANGE
PyObject* netSendCurrencyExchange(PyObject*/* poSelf*/, PyObject* poArgs)
{
	long long exchangeAmount;
	if (!PyTuple_GetLongLong(poArgs, 0, &exchangeAmount))
	{
		return Py_BuildException();
	}

	uint8_t exchangeType;
	if (!PyTuple_GetInteger(poArgs, 1, &exchangeType))
	{
		return Py_BuildException();
	}

	auto& netMgr = CPythonNetworkStream::Instance();
	netMgr.SendCurrencyExchange(exchangeAmount, exchangeType);
	return Py_BuildNone();
}
#endif

#if defined(__BL_BATTLE_ROYALE__)
PyObject* netSendBattleRoyaleApplication(PyObject* poSelf, PyObject* poArgs)
{
	CPythonNetworkStream::Instance().SendBattleRoyaleApplication();
	return Py_BuildNone();
}

PyObject* netSendBattleRoyaleApplicationCancel(PyObject* poSelf, PyObject* poArgs)
{
	CPythonNetworkStream::Instance().SendBattleRoyaleApplicationCancel();
	return Py_BuildNone();
}

PyObject* netSendBattleRoyaleExit(PyObject* poSelf, PyObject* poArgs)
{
	CPythonNetworkStream::Instance().SendBattleRoyaleExit();
	return Py_BuildNone();
}

PyObject* netSendBattleRoyaleRanking(PyObject* poSelf, PyObject* poArgs)
{
	CPythonNetworkStream::Instance().SendBattleRoyaleRanking();
	return Py_BuildNone();
}

PyObject* netSendBattleRoyaleStart(PyObject* poSelf, PyObject* poArgs)
{
	bool bUseSpecialItem;
	if (!PyTuple_GetBoolean(poArgs, 0, &bUseSpecialItem))
		return Py_BuildException();
	
	CPythonNetworkStream::Instance().SendBattleRoyaleStart(bUseSpecialItem);
	return Py_BuildNone();
}

PyObject* netSendBattleRoyaleClaimReward(PyObject* poSelf, PyObject* poArgs)
{
	CPythonNetworkStream::Instance().SendBattleRoyaleClaimReward();
	return Py_BuildNone();
}
#endif

#ifdef ENABLE_AFK_SYSTEM
PyObject* netSendAfkPacket(PyObject* poSelf, PyObject* poArgs)
{
	int iSubHeader;
	if (!PyTuple_GetInteger(poArgs, 0, &iSubHeader))
		return Py_BuildException();

	int iValue;
	if (!PyTuple_GetInteger(poArgs, 1, &iValue))
		return Py_BuildException();

	CPythonNetworkStream::Instance().SendAfkPacket((BYTE)iSubHeader, (BYTE)iValue);
	return Py_BuildNone();
}
#endif

#ifdef USE_CRYSTAL_SYSTEM
PyObject* netSendShardCraft(PyObject*/* poSelf*/, PyObject* poArgs)
{
	uint8_t bSubHeader;
	if (!PyTuple_GetInteger(poArgs, 0, &bSubHeader))
	{
		return Py_BuildException();
	}

	switch (bSubHeader)
	{
		case SUBHEADER_SHARD_CRAFT_CLOSE:
		case SUBHEADER_SHARD_CRAFT_REFINE:
		{
			auto& netMgr = CPythonNetworkStream::Instance();
			netMgr.SendShardCraft(bSubHeader);
			return Py_BuildNone();
		}
		case SUBHEADER_SHARD_CRAFT_ADD:
		{
			if (PyTuple_Size(poArgs) != 3)
			{
				return Py_BuildException();
			}

			int32_t iSourceSlot;
			if (!PyTuple_GetInteger(poArgs, 1, &iSourceSlot))
			{
				return Py_BuildException();
			}

			int32_t iTargetSlot;
			if (!PyTuple_GetInteger(poArgs, 2, &iTargetSlot))
			{
				return Py_BuildException();
			}

			auto& netMgr = CPythonNetworkStream::Instance();
			netMgr.SendShardCraft(bSubHeader, iSourceSlot, iTargetSlot);
			return Py_BuildNone();
		}
		case SUBHEADER_SHARD_CRAFT_OUT:
		{
			if (PyTuple_Size(poArgs) != 2)
			{
				return Py_BuildException();
			}

			int32_t iTargetSlot;
			if (!PyTuple_GetInteger(poArgs, 1, &iTargetSlot))
			{
				return Py_BuildException();
			}

			auto& netMgr = CPythonNetworkStream::Instance();
			netMgr.SendShardCraft(bSubHeader, -1, iTargetSlot);
			return Py_BuildNone();
		}
		default:
		{
			TraceError("net.SendShardCraft >> invalid subHeader (%u).", bSubHeader);
			return Py_BuildException();
		}
	}
}
#endif

#ifdef ENABLE_HUNTING_SYSTEM
PyObject* netSendHuntingAction(PyObject* poSelf, PyObject* poArgs)
{
	int bAction;
	if (!PyTuple_GetInteger(poArgs, 0, &bAction))
		return Py_BuildException();

	int dValue;
	if (!PyTuple_GetInteger(poArgs, 1, &dValue))
		return Py_BuildException();

	CPythonNetworkStream::Instance().SendHuntingAction(bAction, dValue);
	return Py_BuildNone();
}
#endif

#ifdef ENABLE_MULTIPLE_BUY_ITEMS
PyObject* netSendShopBuyMultiplePacket(PyObject* poSelf, PyObject* poArgs) {
	int iPos;
	if (!PyTuple_GetInteger(poArgs, 0, &iPos)) {
		return Py_BuildException();
	}

	uint8_t c;
	if (!PyTuple_GetByte(poArgs, 1, &c)) {
		return Py_BuildException();
	}

	if (iPos < 0 || iPos > 0xFFFF)
		return Py_BuildNone();

	CPythonNetworkStream::Instance().SendShopBuyMultiplePacket((WORD)iPos, c);
	return Py_BuildNone();
}
#endif

#ifdef __RENEWAL_ADMIN_CHAT__
PyObject* netSendAdminChat(PyObject* poSelf, PyObject* poArgs)
{
	int szChatType;
	if (!PyTuple_GetInteger(poArgs, 0, &szChatType))
		return Py_BuildException();

	char* szChatLang;
	if (!PyTuple_GetString(poArgs, 1, &szChatLang))
		return Py_BuildException();

	char* szChat;
	if (!PyTuple_GetString(poArgs, 2, &szChat))
		return Py_BuildException();

	CPythonNetworkStream& rkNetStream = CPythonNetworkStream::Instance();
	rkNetStream.SendAdminChat(szChatType, szChatLang, szChat);
	return Py_BuildNone();
}
#endif

#ifdef __FATAL_FURY__
PyObject* netSendFatalFuryPacket(PyObject* poSelf, PyObject* poArgs)
{
	int iSubHeader;
	if (!PyTuple_GetInteger(poArgs, 0, &iSubHeader))
		return Py_BuildException();

	CPythonNetworkStream& rkNetStream = CPythonNetworkStream::Instance();
	rkNetStream.SendFatalFuryPacket((BYTE)iSubHeader);
	return Py_BuildNone();
}
#endif

#ifdef COSTUME_SHOP_RENEWAL
PyObject* netSendCostumeShopBuyPacket(PyObject* poSelf, PyObject* poArgs)
{
	PyObject* poItemList;
	if (!PyTuple_GetObject(poArgs, 0, &poItemList))
		return Py_BuildException();

	if (!PyList_Check(poItemList))
		return Py_BuildException();

	std::vector<DWORD> itemVnums;
	Py_ssize_t size = PyList_Size(poItemList);
	
	for (Py_ssize_t i = 0; i < size && i < COSTUME_SHOP_MAX_ITEMS; ++i)
	{
		PyObject* poItem = PyList_GetItem(poItemList, i);
		if (PyInt_Check(poItem) || PyLong_Check(poItem))
		{
			itemVnums.push_back((DWORD)PyLong_AsUnsignedLong(poItem));
		}
	}

	CPythonNetworkStream& rkNetStream = CPythonNetworkStream::Instance();
	rkNetStream.SendCostumeShopBuyPacket(itemVnums);
	return Py_BuildNone();
}

PyObject* netSendCostumeShopOpenPacket(PyObject* poSelf, PyObject* poArgs)
{
	CPythonNetworkStream& rkNetStream = CPythonNetworkStream::Instance();
	rkNetStream.SendCostumeShopOpenPacket();
	return Py_BuildNone();
}

PyObject* netSendCostumeShopClosePacket(PyObject* poSelf, PyObject* poArgs)
{
	CPythonNetworkStream& rkNetStream = CPythonNetworkStream::Instance();
	rkNetStream.SendCostumeShopClosePacket();
	return Py_BuildNone();
}
#endif

void initnet()
{
	static PyMethodDef s_methods[] =
	{
#ifdef ENABLE_HUNTING_SYSTEM
		{ "SendHuntingAction", netSendHuntingAction, METH_VARARGS },
#endif
#if defined(__BL_BATTLE_ROYALE__)
		{ "SendBattleRoyaleApplication",		netSendBattleRoyaleApplication,			METH_VARARGS },
		{ "SendBattleRoyaleApplicationCancel",	netSendBattleRoyaleApplicationCancel,	METH_VARARGS },
		{ "SendBattleRoyaleExit",				netSendBattleRoyaleExit,				METH_VARARGS },
		{ "SendBattleRoyaleRanking",			netSendBattleRoyaleRanking,				METH_VARARGS },
		{ "SendBattleRoyaleStart",				netSendBattleRoyaleStart,				METH_VARARGS },
		{ "SendBattleRoyaleClaimReward",		netSendBattleRoyaleClaimReward,			METH_VARARGS },
#endif
#ifdef ENABLE_AFK_SYSTEM
		{ "SendAfkPacket",						netSendAfkPacket,						METH_VARARGS },
#endif
		{ "GetBettingGuildWarValue",			netGetBettingGuildWarValue,				METH_VARARGS },
		{ "EnableChatInsultFilter",				netEnableChatInsultFilter,				METH_VARARGS },
		{ "SetServerInfo",						netSetServerInfo,						METH_VARARGS },
		{ "GetServerInfo",						netGetServerInfo,						METH_VARARGS },
		{ "PreserveServerCommand",				netPreserveServerCommand,				METH_VARARGS },
		{ "GetPreservedServerCommand",			netGetPreservedServerCommand,			METH_VARARGS },
#ifdef ENABLE_AURA_SYSTEM
		{ "SendAuraRefineCheckIn",					netSendAuraRefineCheckIn,					METH_VARARGS },
		{ "SendAuraRefineCheckOut",					netSendAuraRefineCheckOut,					METH_VARARGS },
		{ "SendAuraRefineAccept",					netSendAuraRefineAccept,					METH_VARARGS },
		{ "SendAuraRefineCancel",					netSendAuraRefineCancel,					METH_VARARGS },
#endif
#ifdef ENABLE_MESSENGER_BLOCK
		{ "SendMessengerBlockAddByVIDPacket", netSendMessengerBlockAddByVIDPacket, METH_VARARGS },
		{ "SendMessengerBlockRemoveByVIDPacket", netSendMessengerBlockRemoveByVIDPacket, METH_VARARGS },
		{ "SendMessengerBlockAddByNamePacket", netSendMessengerBlockAddByNamePacket, METH_VARARGS },
		{ "SendMessengerBlockRemovePacket", netSendMessengerBlockRemovePacket, METH_VARARGS },
#endif
		{ "StartGame",							netStartGame,							METH_VARARGS },
		{ "Warp",								netWarp,								METH_VARARGS },
		{ "IsTest",								netIsTest,								METH_VARARGS },
		{ "SetMarkServer",						netSetMarkServer,						METH_VARARGS },
		{ "IsChatInsultIn",						netIsChatInsultIn,						METH_VARARGS },
		{ "IsInsultIn",							netIsInsultIn,							METH_VARARGS },
		{ "LoadInsultList",						netLoadInsultList,						METH_VARARGS },
		{ "UploadMark",							netUploadMark,							METH_VARARGS },
#ifdef ENABLE_GUILD_MARK_INSTANT_REFRESH
		{ "ForceDownloadMark",					netForceDownloadMark,					METH_VARARGS },
#endif
		{ "UploadSymbol",						netUploadSymbol,						METH_VARARGS },
		{ "GetGuildID",							netGetGuildID,							METH_VARARGS },
#ifdef ENABLE_GUILD_MARK_PASS
		{ "SetGuildMarkPass",					netSetGuildMarkPass,					METH_VARARGS },
		{ "GetGuildMarkPass",					netGetGuildMarkPass,					METH_VARARGS },
#endif
		{ "GetEmpireID",						netGetEmpireID,							METH_VARARGS },
		{ "GetMainActorVID",					netGetMainActorVID,						METH_VARARGS },
		{ "GetMainActorRace",					netGetMainActorRace,					METH_VARARGS },
		{ "GetMainActorEmpire",					netGetMainActorEmpire,					METH_VARARGS },
		{ "GetMainActorSkillGroup",				netGetMainActorSkillGroup,				METH_VARARGS },
		{ "GetAccountCharacterSlotDataInteger",	netGetAccountCharacterSlotDataInteger,	METH_VARARGS },
		{ "GetAccountCharacterSlotDataString",	netGetAccountCharacterSlotDataString,	METH_VARARGS },
#ifdef ENABLE_SEND_TARGET_INFO
		{ "SendTargetInfoLoad",					netTargetInfoLoad,						METH_VARARGS },
#endif
		// FIELD_MUSIC
		{ "GetFieldMusicFileName",				netGetFieldMusicFileName,				METH_VARARGS },
		{ "GetFieldMusicVolume",				netGetFieldMusicVolume,					METH_VARARGS },
		// END_OF_FIELD_MUSIC

		{ "ToggleGameDebugInfo",				netToggleGameDebugInfo,					METH_VARARGS },
		{ "SetLoginInfo",						netSetLoginInfo,						METH_VARARGS },
		{ "SetPhaseWindow",						netSetPhaseWindow,						METH_VARARGS },
		{ "ClearPhaseWindow",					netClearPhaseWindow,					METH_VARARGS },
		{ "ClearLoadingPhaseWindow",			netClearLoadingPhaseWindow,				METH_VARARGS },
		{ "ClearGamePhaseWindow",				netClearGamePhaseWindow,				METH_VARARGS },
		{ "HasGamePhaseWindow",					netHasGamePhaseWindow,					METH_VARARGS },
		{ "SetServerCommandParserWindow",		netSetServerCommandParserWindow,		METH_VARARGS },
		{ "SetAccountConnectorHandler",			netSetAccountConnectorHandler,			METH_VARARGS },
		{ "SetHandler",							netSetHandler,							METH_VARARGS },
		{ "SetTCPRecvBufferSize",				netSetTCPRecvBufferSize,				METH_VARARGS },
		{ "SetTCPSendBufferSize",				netSetTCPSendBufferSize,				METH_VARARGS },
		{ "SetUDPRecvBufferSize",				netSetUDPRecvBufferSize,				METH_VARARGS },
		{ "DirectEnter",						netDirectEnter,							METH_VARARGS },
		{ "DirectEnterMode_Set", 				netDirectEnterMode_Set,				METH_VARARGS },

		{ "LogOutGame",							netLogOutGame,							METH_VARARGS },
		{ "ExitGame",							netExitGame,							METH_VARARGS },
		{ "ExitApplication",					netExitApplication,						METH_VARARGS },
		{ "ConnectTCP",							netConnectTCP,							METH_VARARGS },
		{ "GetLoginConnectPort",				netGetLoginConnectPort,					METH_VARARGS },
		{ "ConnectUDP",							netConnectUDP,							METH_VARARGS },
		{ "ConnectToAccountServer",				netConnectToAccountServer,				METH_VARARGS },

		{ "SendLoginPacket",					netSendLoginPacket,						METH_VARARGS },
		{ "SendSelectEmpirePacket",				netSendSelectEmpirePacket,				METH_VARARGS },
		{ "SendSelectCharacterPacket",			netSendSelectCharacterPacket,			METH_VARARGS },
		{ "SendChangeNamePacket",				netSendChangeNamePacket,				METH_VARARGS },
		{ "SendCreateCharacterPacket",			netSendCreateCharacterPacket,			METH_VARARGS },
		{ "SendDestroyCharacterPacket",			netSendDestroyCharacterPacket,			METH_VARARGS },
		{ "SendChangeCharacterHairPacket",		netSendChangeCharacterHairPacket,		METH_VARARGS },
		{ "SendEnterGamePacket",				netSendEnterGamePacket,					METH_VARARGS },
#ifdef ENABLE_MULTILANGUAGE_SYSTEM
		{ "SetVisualLanguage",					netSetVisualLanguage,					METH_VARARGS },
		{ "GetVisualLanguage",					netGetVisualLanguage,					METH_VARARGS },
		{ "HasVisualLanguage",					netHasVisualLanguage,					METH_VARARGS },
#endif

		{ "SendItemUsePacket",					netSendItemUsePacket,					METH_VARARGS },
		{ "SendItemUseToItemPacket",			netSendItemUseToItemPacket,				METH_VARARGS },
		{ "SendItemDropPacket",					netSendItemDropPacket,					METH_VARARGS },
		{ "SendItemDropPacketNew",				netSendItemDropPacketNew,				METH_VARARGS },
		{ "SendElkDropPacket",					netSendElkDropPacket,					METH_VARARGS },
		{ "SendGoldDropPacketNew",				netSendGoldDropPacketNew,				METH_VARARGS },
#ifdef ENABLE_TRACK_FARM
		{ "SendFarmingSessionPacket",			netSendFarmingSessionPacket,			METH_VARARGS },
#endif
		{ "SendItemMovePacket",					netSendItemMovePacket,					METH_VARARGS },
		{ "SendItemPickUpPacket",				netSendItemPickUpPacket,				METH_VARARGS },
		{ "SendGiveItemPacket",					netSendGiveItemPacket,					METH_VARARGS },

		{ "SetOfflinePhase",					netSetOfflinePhase,						METH_VARARGS },
		{ "Disconnect",							netDisconnect,							METH_VARARGS },
		{ "IsConnect",							netIsConnect,							METH_VARARGS },

		{ "SendChatPacket",						netSendChatPacket,						METH_VARARGS },
		{ "SendEmoticon",						netSendEmoticon,						METH_VARARGS },
		{ "SendWhisperPacket",					netSendWhisperPacket,					METH_VARARGS },
#ifdef ENABLE_NEW_WHISPER_MESSENGER
		{ "SendWhisperReadPacket",				netSendWhisperReadPacket,				METH_VARARGS },
		{ "SendGetWhisperDetails",				netSendGetWhisperDetails,				METH_VARARGS },
		{ "SendWhisperAdminPacket",				netSendWhisperAdminPacket,				METH_VARARGS },
#endif
		{ "SendCharacterPositionPacket",		netSendCharacterPositionPacket,			METH_VARARGS },

		{ "SendShopEndPacket",					netSendShopEndPacket,					METH_VARARGS },
		{ "SendShopBuyPacket",					netSendShopBuyPacket,					METH_VARARGS },
		{ "SendShopSellPacket",					netSendShopSellPacket,					METH_VARARGS },
		{ "SendShopSellPacketNew",				netSendShopSellPacketNew,				METH_VARARGS },

		{ "SendExchangeStartPacket",			netSendExchangeStartPacket,				METH_VARARGS },
		{ "SendExchangeItemAddPacket",			netSendExchangeItemAddPacket,			METH_VARARGS },
		{ "SendExchangeItemDelPacket",			netSendExchangeItemDelPacket,			METH_VARARGS },
		{ "SendExchangeElkAddPacket", netSendExchangeElkAddPacket, METH_VARARGS },
#ifdef USE_CHEQUE_CURRENCY
		{ "SendExchangeChequeAddPacket", netSendExchangeChequeAddPacket, METH_VARARGS },
#endif
		{ "SendExchangeAcceptPacket",			netSendExchangeAcceptPacket,			METH_VARARGS },
		{ "SendExchangeExitPacket",				netSendExchangeExitPacket,				METH_VARARGS },

		{ "SendOnClickPacket",					netOnClickPacket,						METH_VARARGS },
#ifdef ENABLE_TARGET_PING
		{ "SendReportPingPacket",				netSendReportPingPacket,				METH_VARARGS },
#endif

		// Emoticon String
		{ "RegisterEmoticonString",				netRegisterEmoticonString,				METH_VARARGS },

		// Messenger
		{ "SendMessengerAddByVIDPacket",		netSendMessengerAddByVIDPacket,			METH_VARARGS },
		{ "SendMessengerAddByNamePacket",		netSendMessengerAddByNamePacket,		METH_VARARGS },
		{ "SendMessengerRemovePacket",			netSendMessengerRemovePacket,			METH_VARARGS },
#ifdef ENABLE_FRIENDLIST_DETAILS
		{ "SendMessengerSetHideInfoPacket",		netSendMessengerSetHideInfoPacket,		METH_VARARGS },
#endif

		// Party
		{ "SendPartyInvitePacket",				netSendPartyInvitePacket,				METH_VARARGS },
		{ "SendPartyInviteAnswerPacket",		netSendPartyInviteAnswerPacket,			METH_VARARGS },
		{ "SendPartyExitPacket",				netSendPartyExitPacket,					METH_VARARGS },
		{ "SendPartyRemovePacket",				netSendPartyRemovePacketPID,			METH_VARARGS },
		{ "SendPartyRemovePacketPID",			netSendPartyRemovePacketPID,			METH_VARARGS },
		{ "SendPartyRemovePacketVID",			netSendPartyRemovePacketVID,			METH_VARARGS },
		{ "SendPartySetStatePacket",			netSendPartySetStatePacket,				METH_VARARGS },
		{ "SendPartyUseSkillPacket",			netSendPartyUseSkillPacket,				METH_VARARGS },
		{ "SendPartyParameterPacket",			netSendPartyParameterPacket,			METH_VARARGS },

		// Safebox
		{ "SendSafeboxSaveMoneyPacket",			netSendSafeboxSaveMoneyPacket,			METH_VARARGS },
		{ "SendSafeboxWithdrawMoneyPacket",		netSendSafeboxWithdrawMoneyPacket,		METH_VARARGS },
		{ "SendSafeboxCheckinPacket",			netSendSafeboxCheckinPacket,			METH_VARARGS },
		{ "SendSafeboxCheckoutPacket",			netSendSafeboxCheckoutPacket,			METH_VARARGS },
		{ "SendSafeboxItemMovePacket",			netSendSafeboxItemMovePacket,			METH_VARARGS },

		// Mall
		{ "SendMallCheckoutPacket",				netSendMallCheckoutPacket,				METH_VARARGS },

		// Guild
		{ "SendAnswerMakeGuildPacket",				netSendAnswerMakeGuildPacket,				METH_VARARGS },
		{ "SendQuestInputStringPacket",				netSendQuestInputStringPacket,				METH_VARARGS },
		{ "SendQuestInputLongStringPacket",			netSendQuestInputLongStringPacket,			METH_VARARGS },
		{ "SendQuestConfirmPacket",					netSendQuestConfirmPacket,					METH_VARARGS },
		{ "SendGuildAddMemberPacket",				netSendGuildAddMemberPacket,				METH_VARARGS },
		{ "SendGuildRemoveMemberPacket",			netSendGuildRemoveMemberPacket,				METH_VARARGS },
		{ "SendGuildChangeGradeNamePacket",			netSendGuildChangeGradeNamePacket,			METH_VARARGS },
		{ "SendGuildChangeGradeAuthorityPacket",	netSendGuildChangeGradeAuthorityPacket,		METH_VARARGS },
		{ "SendGuildOfferPacket",					netSendGuildOfferPacket,					METH_VARARGS },
		{ "SendGuildPostCommentPacket",				netSnedGuildPostCommentPacket,				METH_VARARGS },
		{ "SendGuildDeleteCommentPacket",			netSnedGuildDeleteCommentPacket,			METH_VARARGS },
		{ "SendGuildRefreshCommentsPacket",			netSendGuildRefreshCommentsPacket,			METH_VARARGS },
#ifdef ENABLE_GUILD_HISTORY
		{ "SendGuildRefreshHistoryPacket",			netSendGuildRefreshHistoryPacket,			METH_VARARGS },
#endif
#ifdef ENABLE_GUILD_BUILDING
		{ "SendGuildRefreshBuildingListPacket",		netSendGuildRefreshBuildingListPacket,		METH_VARARGS },
#endif
#ifdef ENABLE_GUILD_PASSIVE_SYSTEM
		{ "SendGuildDelivery",						netSendGuildDelivery,						METH_VARARGS },
#	ifdef ENABLE_GUILD_PASSIVE_TRANSFER_ITEM
		{ "SendGuildPassiveTransferAnswer",			netSendGuildPassiveTransferAnswer,			METH_VARARGS },
		{ "SendGuildPassiveTransferOfferAnswer",		netSendGuildPassiveTransferOfferAnswer,		METH_VARARGS },
#	endif
#endif
		{ "SendGuildChangeMemberGradePacket",		netSendGuildChangeMemberGradePacket,		METH_VARARGS },
		{ "SendGuildUseSkillPacket",				netSendGuildUseSkillPacket,					METH_VARARGS },
		{ "SendGuildChangeMemberGeneralPacket",		netSendGuildChangeMemberGeneralPacket,		METH_VARARGS },
		{ "SendGuildInviteAnswerPacket",			netSendGuildInviteAnswerPacket,				METH_VARARGS },
		{ "SendGuildChargeGSPPacket",				netSendGuildChargeGSPPacket,				METH_VARARGS },
		{ "SendGuildDepositMoneyPacket",			netSendGuildDepositMoneyPacket,				METH_VARARGS },
		{ "SendGuildWithdrawMoneyPacket",			netSendGuildWithdrawMoneyPacket,			METH_VARARGS },
#ifdef __GUILD_NAMECOLOR_SYSTEM__
		{ "SendGuildSetNameColorPacket",			netSendGuildSetNameColorPacket,				METH_VARARGS },
#endif

		// Refine
		{ "SendRequestRefineInfoPacket",			netSendRequestRefineInfoPacket,				METH_VARARGS },
		{ "SendRefinePacket", netSendRefinePacket, METH_VARARGS },
		{ "SendSelectItemPacket",					netSendSelectItemPacket,					METH_VARARGS },

		// SYSTEM
		{ "SetPacketSequenceMode",					netSetPacketSequenceMode,					METH_VARARGS },
		{ "SetEmpireLanguageMode",					netSetEmpireLanguageMode,					METH_VARARGS },

		// For Test
		{ "SetSkillGroupFake",						netSetSkillGroupFake,						METH_VARARGS },

		// Guild Symbol
		{ "SendGuildSymbol",						netSendGuildSymbol,							METH_VARARGS },
		{ "DisconnectUploader",						netDisconnectUploader,						METH_VARARGS },
		{ "RecvGuildSymbol",						netRecvGuildSymbol,							METH_VARARGS },

		// Log
		{ "RegisterErrorLog",						netRegisterErrorLog,						METH_VARARGS },
#if defined(__BL_67_ATTR__)
		{ "Send67AttrPacket",						netSend67AttrPacket,						METH_VARARGS },
		{ "Send67AttrClosePacket",					netSend67AttrClosePacket,					METH_VARARGS },
#endif
#ifdef ENABLE_CALENDAR_SYSTEM
		{ "CalendarOpen",								netSendCalendarSystemOpen,						METH_VARARGS },
		{ "CalendarClose",								netSendCalendarSystemClose,						METH_VARARGS },
		{ "CalendarSend",								netSendCalendarSystemSend,						METH_VARARGS },
#endif

#ifdef ENABLE_EVENT_MANAGER
		{ "EventActivate",								netSendEventActivate,							METH_VARARGS },
		{ "EventPause",									netSendEventPause,								METH_VARARGS },
		{ "EventResume",								netSendEventResume,								METH_VARARGS },
#endif

#ifdef ENABLE_MINI_GAME_CATCH_KING
		{ "SendMiniGameCatchKingStart",				netSendMiniGameCatchKingStart,				METH_VARARGS },
		{ "SendMiniGameCatchKingDeckCardClick",		netSendMiniGameCatchKingDeckCardClick,		METH_VARARGS },
		{ "SendMiniGameCatchKingFieldCardClick",	netSendMiniGameCatchKingFieldCardClick,		METH_VARARGS },
		{ "SendMiniGameCatchKingReward",			netSendMiniGameCatchKingReward,				METH_VARARGS },
		{ "OpenCatchKing",							netOpenCatchKing,							METH_VARARGS },
#endif
#ifdef ENABLE_FISH_EVENT
		{ "SendUseFishBox",							netSendUseFishBox,							METH_VARARGS },
		{ "SendAddFishBox",							netSendAddFishBox,							METH_VARARGS },
		{ "SendMiniGameFishStart",					netSendMiniGameFishStart,					METH_VARARGS },
		{ "SendMiniGameFishChangePlayCount",		netSendMiniGameFishChangePlayCount,			METH_VARARGS },
		{ "SendFishEventReset",						netSendFishEventReset,						METH_VARARGS },
#endif
#ifdef ENABLE_MINIGAME_BNW
		{ "MinigameBnwStart",						netMinigameBnwStart,						METH_VARARGS },
		{ "MinigameBnwCardSelected",				netMinigameBnwCardSelected,					METH_VARARGS },
		{ "MinigameBnwFinished",					netMinigameBnwFinished,						METH_VARARGS },
		{ "MinigameBnwAbandon",						netMinigameBnwAbandon,						METH_VARARGS },
#endif
#ifdef ENABLE_SELL_ITEM
		{ "SendItemSellPacket",					netSendItemSellPacket,					METH_VARARGS },
#endif
#ifdef ENABLE_SWITCHBOT_WORLDARD
		{ "SBOpen",									netSendSwitchBotOpen,					METH_VARARGS },
		{ "SBClose",								netSendSwitchBotClose,					METH_VARARGS },
		{ "SBChange",								netSendSwitchBotChange,					METH_VARARGS },
#endif
#ifdef ENABLE_EQUIPMENT_CHANGER
		{ "SendEquipmentChangerRequestOpen",		netSendEquipmentChangerRequestOpen,		METH_VARARGS },
		{ "SendEquipmentChangerAttachItem",			netSendEquipmentChangerAttachItem,		METH_VARARGS },
		{ "SendEquipmentChangerEquip",				netSendEquipmentChangerEquip,			METH_VARARGS },
		{ "SendEquipmentChangerResetPage",			netSendEquipmentChangerResetPage,		METH_VARARGS },
		{ "SendEquipmentChangerPageName",			netSendEquipmentChangerPageName,		METH_VARARGS },
		{ "SendEquipmentChangerSelectDragonSoulDeck", netSendEquipmentChangerSelectDragonSoulDeck, METH_VARARGS },
		{ "SendEquipmentChangerPartyBonus",			netSendEquipmentChangerPartyBonus,		METH_VARARGS },
		{ "SendEquipmentChangerRequestPageUnlock",	netSendEquipmentChangerRequestPageUnlock, METH_VARARGS },
		{ "SendEquipmentChangerPageUnlock",			netSendEquipmentChangerPageUnlock,		METH_VARARGS },
#endif
#ifdef ENABLE_ITEM_STICKER_SYSTEM
		{ "SendItemStickerApplyPacket",				netSendItemStickerApplyPacket,			METH_VARARGS },
		{ "SendItemStickerScaleLimitsRequestPacket", netSendItemStickerScaleLimitsRequestPacket, METH_VARARGS },
#endif
#ifdef ENABLE_INVENTORY_VIEWER
		{ "SendRequestInventory",					netSendRequestInventory,				METH_VARARGS },
#endif
#ifdef ENABLE_MAILBOX
		{ "SendPostDelete", netSendPostDelete, METH_VARARGS },
		{ "SendPostGetItems", netSendPostGetItems, METH_VARARGS },
		{ "SendPostWriteConfirm", netSendPostWriteConfirm, METH_VARARGS },
		{ "SendPostWrite", netSendPostWrite, METH_VARARGS },
		{ "SendMailBoxClose", netSendMailBoxClose, METH_VARARGS },
		{ "SendPostAllDelete", netSendPostAllDelete, METH_VARARGS },
		{ "SendPostAllGetItems", netSendPostAllGetItems, METH_VARARGS },
		{ "RequestPostAddData", netRequestPostAddData, METH_VARARGS },
#endif

#ifdef NEW_SELECT_CHARACTER
		{ "GetLoginID",		netGetLoginID,			METH_VARARGS },
#endif
#ifdef USE_CAPTCHA_SYSTEM
        { "ajf35iuhfs55539141", netSendConfirmCaptcha, METH_VARARGS },
#endif
#ifdef USE_CURRENCY_EXCHANGE
		{ "fdsak432ukgfdsjk25", netSendCurrencyExchange, METH_VARARGS },
#endif
#ifdef USE_CRYSTAL_SYSTEM
		{ "SendShardCraft", netSendShardCraft, METH_VARARGS },
#endif
#ifdef ENABLE_MULTIPLE_BUY_ITEMS
		{"SendShopBuyMultiplePacket",				netSendShopBuyMultiplePacket,				METH_VARARGS},
#endif
#ifdef __RENEWAL_ADMIN_CHAT__
		{ "SendAdminChat", netSendAdminChat, METH_VARARGS },
#endif
#ifdef __FATAL_FURY__
		{ "SendFatalFuryPacket", netSendFatalFuryPacket, METH_VARARGS },
#endif
#ifdef COSTUME_SHOP_RENEWAL
		{ "SendCostumeShopBuyPacket", netSendCostumeShopBuyPacket, METH_VARARGS },
		{ "SendCostumeShopOpenPacket", netSendCostumeShopOpenPacket, METH_VARARGS },
		{ "SendCostumeShopClosePacket", netSendCostumeShopClosePacket, METH_VARARGS },
#endif
		{ NULL,										NULL,										NULL },
	};

	PyObject* poModule = Py_InitModule ("net", s_methods);

	PyModule_AddIntConstant(poModule, "ERROR_NONE", CPythonNetworkStream::ERROR_NONE);
	PyModule_AddIntConstant(poModule, "ERROR_CONNECT_MARK_SERVER", CPythonNetworkStream::ERROR_CONNECT_MARK_SERVER);
	PyModule_AddIntConstant(poModule, "ERROR_LOAD_MARK", CPythonNetworkStream::ERROR_LOAD_MARK);
	PyModule_AddIntConstant(poModule, "ERROR_MARK_WIDTH", CPythonNetworkStream::ERROR_MARK_WIDTH);
	PyModule_AddIntConstant(poModule, "ERROR_MARK_HEIGHT", CPythonNetworkStream::ERROR_MARK_HEIGHT);

	// MARK_BUG_FIX
	PyModule_AddIntConstant(poModule, "ERROR_MARK_UPLOAD_NEED_RECONNECT", CPythonNetworkStream::ERROR_MARK_UPLOAD_NEED_RECONNECT);
	PyModule_AddIntConstant(poModule, "ERROR_MARK_CHECK_NEED_RECONNECT", CPythonNetworkStream::ERROR_MARK_CHECK_NEED_RECONNECT);
	// END_OF_MARK_BUG_FIX

	PyModule_AddIntConstant(poModule, "PHASE_WINDOW_LOGIN", CPythonNetworkStream::PHASE_WINDOW_LOGIN);
	PyModule_AddIntConstant(poModule, "PHASE_WINDOW_SELECT", CPythonNetworkStream::PHASE_WINDOW_SELECT);
	PyModule_AddIntConstant(poModule, "PHASE_WINDOW_CREATE", CPythonNetworkStream::PHASE_WINDOW_CREATE);
	PyModule_AddIntConstant(poModule, "PHASE_WINDOW_LOAD", CPythonNetworkStream::PHASE_WINDOW_LOAD);
	PyModule_AddIntConstant(poModule, "PHASE_WINDOW_GAME", CPythonNetworkStream::PHASE_WINDOW_GAME);
	PyModule_AddIntConstant(poModule, "PHASE_WINDOW_EMPIRE", CPythonNetworkStream::PHASE_WINDOW_EMPIRE);
	PyModule_AddIntConstant(poModule, "PHASE_WINDOW_LOGO", CPythonNetworkStream::PHASE_WINDOW_LOGO);

	PyModule_AddIntConstant(poModule, "ACCOUNT_CHARACTER_SLOT_ID", CPythonNetworkStream::ACCOUNT_CHARACTER_SLOT_ID);
	PyModule_AddIntConstant(poModule, "ACCOUNT_CHARACTER_SLOT_NAME", CPythonNetworkStream::ACCOUNT_CHARACTER_SLOT_NAME);
	PyModule_AddIntConstant(poModule, "ACCOUNT_CHARACTER_SLOT_RACE", CPythonNetworkStream::ACCOUNT_CHARACTER_SLOT_RACE);
	PyModule_AddIntConstant(poModule, "ACCOUNT_CHARACTER_SLOT_LEVEL", CPythonNetworkStream::ACCOUNT_CHARACTER_SLOT_LEVEL);
	PyModule_AddIntConstant(poModule, "ACCOUNT_CHARACTER_SLOT_STR", CPythonNetworkStream::ACCOUNT_CHARACTER_SLOT_STR);
	PyModule_AddIntConstant(poModule, "ACCOUNT_CHARACTER_SLOT_DEX", CPythonNetworkStream::ACCOUNT_CHARACTER_SLOT_DEX);
	PyModule_AddIntConstant(poModule, "ACCOUNT_CHARACTER_SLOT_INT", CPythonNetworkStream::ACCOUNT_CHARACTER_SLOT_INT);
	PyModule_AddIntConstant(poModule, "ACCOUNT_CHARACTER_SLOT_HTH", CPythonNetworkStream::ACCOUNT_CHARACTER_SLOT_HTH);
	PyModule_AddIntConstant(poModule, "ACCOUNT_CHARACTER_SLOT_PLAYTIME", CPythonNetworkStream::ACCOUNT_CHARACTER_SLOT_PLAYTIME);
	PyModule_AddIntConstant(poModule, "ACCOUNT_CHARACTER_SLOT_FORM", CPythonNetworkStream::ACCOUNT_CHARACTER_SLOT_FORM);
	PyModule_AddIntConstant(poModule, "ACCOUNT_CHARACTER_SLOT_ADDR", CPythonNetworkStream::ACCOUNT_CHARACTER_SLOT_ADDR);
	PyModule_AddIntConstant(poModule, "ACCOUNT_CHARACTER_SLOT_PORT", CPythonNetworkStream::ACCOUNT_CHARACTER_SLOT_PORT);
	PyModule_AddIntConstant(poModule, "ACCOUNT_CHARACTER_SLOT_GUILD_ID", CPythonNetworkStream::ACCOUNT_CHARACTER_SLOT_GUILD_ID);
	PyModule_AddIntConstant(poModule, "ACCOUNT_CHARACTER_SLOT_GUILD_NAME", CPythonNetworkStream::ACCOUNT_CHARACTER_SLOT_GUILD_NAME);
	PyModule_AddIntConstant(poModule, "ACCOUNT_CHARACTER_SLOT_CHANGE_NAME_FLAG", CPythonNetworkStream::ACCOUNT_CHARACTER_SLOT_CHANGE_NAME_FLAG);
	PyModule_AddIntConstant(poModule, "ACCOUNT_CHARACTER_SLOT_HAIR", CPythonNetworkStream::ACCOUNT_CHARACTER_SLOT_HAIR);
	PyModule_AddIntConstant(poModule, "ACCOUNT_CHARACTER_SLOT_HAIR_BASE", CPythonNetworkStream::ACCOUNT_CHARACTER_SLOT_HAIR_BASE);
	#ifdef ENABLE_SASH_SYSTEM
	PyModule_AddIntConstant(poModule, "ACCOUNT_CHARACTER_SLOT_SASH", CPythonNetworkStream::ACCOUNT_CHARACTER_SLOT_SASH);
	#endif
#ifdef ENABLE_INTROSELECT_EQUIP
	PyModule_AddIntConstant(poModule, "ACCOUNT_CHARACTER_SLOT_WEAPON", CPythonNetworkStream::ACCOUNT_CHARACTER_SLOT_WEAPON);
	PyModule_AddIntConstant(poModule, "ACCOUNT_CHARACTER_SLOT_AURA", CPythonNetworkStream::ACCOUNT_CHARACTER_SLOT_AURA);
#endif
#ifdef ENABLE_YOHARA_SYSTEM
	PyModule_AddIntConstant(poModule, "ACCOUNT_CHARACTER_SLOT_CONQUEROR_LEVEL", CPythonNetworkStream::ACCOUNT_CHARACTER_SLOT_CONQUEROR_LEVEL);
	PyModule_AddIntConstant(poModule, "ACCOUNT_CHARACTER_SLOT_SUNGMA_ST", CPythonNetworkStream::ACCOUNT_CHARACTER_SLOT_SUNGMA_ST);
	PyModule_AddIntConstant(poModule, "ACCOUNT_CHARACTER_SLOT_SUNGMA_HP", CPythonNetworkStream::ACCOUNT_CHARACTER_SLOT_SUNGMA_HP);
	PyModule_AddIntConstant(poModule, "ACCOUNT_CHARACTER_SLOT_SUNGMA_MOVE", CPythonNetworkStream::ACCOUNT_CHARACTER_SLOT_SUNGMA_MOVE);
	PyModule_AddIntConstant(poModule, "ACCOUNT_CHARACTER_SLOT_SUNGMA_IMMUNE", CPythonNetworkStream::ACCOUNT_CHARACTER_SLOT_SUNGMA_IMMUNE);
#endif
	PyModule_AddIntConstant(poModule, "SERVER_COMMAND_LOG_OUT",	CPythonNetworkStream::SERVER_COMMAND_LOG_OUT);
	PyModule_AddIntConstant(poModule, "SERVER_COMMAND_RETURN_TO_SELECT_CHARACTER",	CPythonNetworkStream::SERVER_COMMAND_RETURN_TO_SELECT_CHARACTER);
	PyModule_AddIntConstant(poModule, "SERVER_COMMAND_QUIT",	CPythonNetworkStream::SERVER_COMMAND_QUIT);

	PyModule_AddIntConstant(poModule, "EMPIRE_A", 1);
	PyModule_AddIntConstant(poModule, "EMPIRE_B", 2);
	PyModule_AddIntConstant(poModule, "EMPIRE_C", 3);
	PyModule_AddIntConstant(poModule, "DS_SUB_HEADER_REFINE_FAIL", DS_SUB_HEADER_REFINE_FAIL);
	PyModule_AddIntConstant(poModule, "DS_SUB_HEADER_REFINE_FAIL_MAX_REFINE", DS_SUB_HEADER_REFINE_FAIL_MAX_REFINE);
	PyModule_AddIntConstant(poModule, "DS_SUB_HEADER_REFINE_FAIL_INVALID_MATERIAL", DS_SUB_HEADER_REFINE_FAIL_INVALID_MATERIAL);
	PyModule_AddIntConstant(poModule, "DS_SUB_HEADER_REFINE_FAIL_NOT_ENOUGH_MONEY", DS_SUB_HEADER_REFINE_FAIL_NOT_ENOUGH_MONEY);
	PyModule_AddIntConstant(poModule, "DS_SUB_HEADER_REFINE_FAIL_NOT_ENOUGH_MATERIAL", DS_SUB_HEADER_REFINE_FAIL_NOT_ENOUGH_MATERIAL);
	PyModule_AddIntConstant(poModule, "DS_SUB_HEADER_REFINE_FAIL_TOO_MUCH_MATERIAL", DS_SUB_HEADER_REFINE_FAIL_TOO_MUCH_MATERIAL);
	PyModule_AddIntConstant(poModule, "DS_SUB_HEADER_REFINE_SUCCEED", DS_SUB_HEADER_REFINE_SUCCEED);

#ifdef NEW_SELECT_CHARACTER
	PyModule_AddIntConstant(poModule, "CHARACTER_SLOT_COUNT_MAX", PLAYER_PER_ACCOUNT4);
	PyModule_AddIntConstant(poModule, "ACCOUNT_CHARACTER_SLOT_LAST_PLAYTIME", CPythonNetworkStream::ACCOUNT_CHARACTER_SLOT_LAST_PLAYTIME);
#endif
#ifdef USE_CRYSTAL_SYSTEM
	PyModule_AddIntConstant(poModule, "SUBHEADER_SHARD_CRAFT_CLOSE", SUBHEADER_SHARD_CRAFT_CLOSE);
	PyModule_AddIntConstant(poModule, "SUBHEADER_SHARD_CRAFT_ADD", SUBHEADER_SHARD_CRAFT_ADD);
	PyModule_AddIntConstant(poModule, "SUBHEADER_SHARD_CRAFT_OUT", SUBHEADER_SHARD_CRAFT_OUT);
	PyModule_AddIntConstant(poModule, "SUBHEADER_SHARD_CRAFT_REFINE", SUBHEADER_SHARD_CRAFT_REFINE);
#endif

#ifdef __FATAL_FURY__
	// Fatal Fury CG Sub-headers (client -> server)
	PyModule_AddIntConstant(poModule, "FATAL_FURY_CG_SUB_REQUEST_QUEUE", FATAL_FURY_CG_SUB_REQUEST_QUEUE);
	PyModule_AddIntConstant(poModule, "FATAL_FURY_CG_SUB_CANCEL_QUEUE", FATAL_FURY_CG_SUB_CANCEL_QUEUE);
	PyModule_AddIntConstant(poModule, "FATAL_FURY_CG_SUB_ACCEPT_MATCH", FATAL_FURY_CG_SUB_ACCEPT_MATCH);
	PyModule_AddIntConstant(poModule, "FATAL_FURY_CG_SUB_DECLINE_MATCH", FATAL_FURY_CG_SUB_DECLINE_MATCH);
	PyModule_AddIntConstant(poModule, "FATAL_FURY_CG_SUB_REQUEST_RANKING", FATAL_FURY_CG_SUB_REQUEST_RANKING);
	PyModule_AddIntConstant(poModule, "FATAL_FURY_CG_SUB_REQUEST_STATUS", FATAL_FURY_CG_SUB_REQUEST_STATUS);

	// Fatal Fury Team Colors
	PyModule_AddIntConstant(poModule, "FATAL_FURY_TEAM_RED", FATAL_FURY_TEAM_RED);
	PyModule_AddIntConstant(poModule, "FATAL_FURY_TEAM_BLUE", FATAL_FURY_TEAM_BLUE);
	PyModule_AddIntConstant(poModule, "FATAL_FURY_TEAM_GREEN", FATAL_FURY_TEAM_GREEN);
	PyModule_AddIntConstant(poModule, "FATAL_FURY_TEAM_YELLOW", FATAL_FURY_TEAM_YELLOW);
	PyModule_AddIntConstant(poModule, "FATAL_FURY_TEAM_MAX", FATAL_FURY_TEAM_MAX);
#endif

#ifdef COSTUME_SHOP_RENEWAL
	// Costume Shop constants
	PyModule_AddIntConstant(poModule, "COSTUME_SHOP_MAX_ITEMS", COSTUME_SHOP_MAX_ITEMS);
	PyModule_AddIntConstant(poModule, "COSTUME_SHOP_BUY_FAIL_NOT_ENOUGH_MONEY", COSTUME_SHOP_BUY_FAIL_NOT_ENOUGH_MONEY);
	PyModule_AddIntConstant(poModule, "COSTUME_SHOP_BUY_FAIL_INVENTORY_FULL", COSTUME_SHOP_BUY_FAIL_INVENTORY_FULL);
	PyModule_AddIntConstant(poModule, "COSTUME_SHOP_BUY_FAIL_INVALID_ITEM", COSTUME_SHOP_BUY_FAIL_INVALID_ITEM);
	PyModule_AddIntConstant(poModule, "COSTUME_SHOP_BUY_FAIL_SHOP_CLOSED", COSTUME_SHOP_BUY_FAIL_SHOP_CLOSED);
#endif

#ifdef ENABLE_TRACK_FARM
	// Same values as farmingTrackerModel.CG_SUBHEADER_* (Origins)
	PyModule_AddIntConstant(poModule, "CG_SUBHEADER_START", FARMING_SESSION_CG_START);
	PyModule_AddIntConstant(poModule, "CG_SUBHEADER_STOP", FARMING_SESSION_CG_STOP);
	PyModule_AddIntConstant(poModule, "CG_SUBHEADER_RESET", FARMING_SESSION_CG_RESET);
	PyModule_AddIntConstant(poModule, "CG_SUBHEADER_REQUEST_SYNC", FARMING_SESSION_CG_REQUEST_SYNC);
	PyModule_AddIntConstant(poModule, "FARMING_SESSION_CG_START", FARMING_SESSION_CG_START);
	PyModule_AddIntConstant(poModule, "FARMING_SESSION_CG_STOP", FARMING_SESSION_CG_STOP);
	PyModule_AddIntConstant(poModule, "FARMING_SESSION_CG_RESET", FARMING_SESSION_CG_RESET);
	PyModule_AddIntConstant(poModule, "FARMING_SESSION_CG_REQUEST_SYNC", FARMING_SESSION_CG_REQUEST_SYNC);
#endif
#ifdef ENABLE_AFK_SYSTEM
	PyModule_AddIntConstant(poModule, "AFK_CG_WAIT_INDEX", AFK_CG_WAIT_INDEX);
	PyModule_AddIntConstant(poModule, "AFK_CG_LOGOUT_INDEX", AFK_CG_LOGOUT_INDEX);
	PyModule_AddIntConstant(poModule, "AFK_CG_OFF", AFK_CG_OFF);
#endif
}

#include "StdAfx.h"
#include "PingManager.h"

#ifdef ENABLE_PINGTIME

#include <iphlpapi.h>
#include <icmpapi.h>
#pragma comment(lib, "iphlpapi.lib")

extern char global_ip[64];
extern WORD global_port;

#define PING_INTERVAL_MS 500

DWORD CPingManager::s_dwLastPing = 0;

static DWORD MeasureIcmpPing(const char* szHost)
{
	if (!szHost || !*szHost)
		return 0;

	const unsigned long ipaddr = inet_addr(szHost);
	if (ipaddr == INADDR_NONE || ipaddr == INADDR_ANY)
		return 0;

	const HANDLE hIcmp = IcmpCreateFile();
	if (hIcmp == INVALID_HANDLE_VALUE)
		return 0;

	char acSendData[8] = { 'M', '2', 'P', 'I', 'N', 'G', 0, 0 };
	const DWORD dwReplySize = sizeof(ICMP_ECHO_REPLY) + sizeof(acSendData) + 16;
	char* pReplyBuf = new char[dwReplySize];
	memset(pReplyBuf, 0, dwReplySize);

	DWORD dwMeasuredPing = 0;
	const DWORD dwReplies = IcmpSendEcho(
		hIcmp,
		ipaddr,
		acSendData,
		sizeof(acSendData),
		NULL,
		pReplyBuf,
		dwReplySize,
		1000);

	if (dwReplies > 0)
	{
		const PICMP_ECHO_REPLY pReply = reinterpret_cast<PICMP_ECHO_REPLY>(pReplyBuf);
		if (pReply->Status == IP_SUCCESS && pReply->RoundTripTime > 0)
			dwMeasuredPing = pReply->RoundTripTime;
	}

	delete[] pReplyBuf;
	IcmpCloseHandle(hIcmp);
	return dwMeasuredPing;
}

static DWORD MeasureTcpPing(const char* szHost, WORD wPort)
{
	if (!szHost || !*szHost || wPort == 0)
		return 0;

	const unsigned long ipaddr = inet_addr(szHost);
	if (ipaddr == INADDR_NONE || strcmp(szHost, "127.0.0.1") == 0)
		return 0;

	SOCKET sock = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
	if (sock == INVALID_SOCKET)
		return 0;

	u_long nonblock = 1;
	ioctlsocket(sock, FIONBIO, &nonblock);

	struct sockaddr_in sa;
	memset(&sa, 0, sizeof(sa));
	sa.sin_family = AF_INET;
	sa.sin_addr.s_addr = ipaddr;
	sa.sin_port = htons(wPort);

	const DWORD dwStart = GetTickCount();
	connect(sock, (struct sockaddr*)&sa, sizeof(sa));

	fd_set wfds, efds;
	FD_ZERO(&wfds);
	FD_SET(sock, &wfds);
	FD_ZERO(&efds);
	FD_SET(sock, &efds);

	struct timeval tv;
	tv.tv_sec = 1;
	tv.tv_usec = 0;

	const int sel = select(0, NULL, &wfds, &efds, &tv);
	const DWORD dwElapsed = GetTickCount() - dwStart;

	closesocket(sock);

	if (sel > 0 && dwElapsed > 0)
		return dwElapsed;

	return 0;
}

void CPingManager::StartBackgroundPing()
{
	CreateThread(NULL, 0, PingThreadProc, NULL, 0, NULL);
}

DWORD WINAPI CPingManager::PingThreadProc(LPVOID)
{
	while (true)
	{
		Sleep(PING_INTERVAL_MS);

		if (!global_ip[0])
			continue;

		DWORD dwPing = MeasureIcmpPing(global_ip);
		if (dwPing == 0)
			dwPing = MeasureTcpPing(global_ip, global_port);

		if (dwPing > 0 && dwPing < 10000)
			s_dwLastPing = dwPing;
	}

	return 0;
}

int __cdecl CPingManager::PingTimeRev()
{
	return (int)s_dwLastPing;
}
#endif

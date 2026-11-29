#include "StdAfx.h"
#include "AccountConnector.h"
#include "Packet.h"
#include "PythonNetworkStream.h"
#include "../EterBase/tea.h"
#include "../EterBase/CRC32.h"
#include "../EterPack/EterPackManager.h"

#ifdef RENEWAL_HWID_BLOCK
#include <comdef.h>
#include <Wbemidl.h>
#pragma comment(lib, "wbemuuid.lib")
#endif

// CHINA_CRYPT_KEY
extern DWORD g_adwEncryptKey[4];
extern DWORD g_adwDecryptKey[4];
// END_OF_CHINA_CRYPT_KEY

void CAccountConnector::SetHandler(PyObject* poHandler)
{
	m_poHandler = poHandler;
}

void CAccountConnector::SetLoginInfo(const char * c_szName, const char * c_szPwd)
{
	m_strID = c_szName;
	m_strPassword = c_szPwd;
}


void CAccountConnector::ClearLoginInfo( void )
{
	m_strPassword = "";
}

bool CAccountConnector::Connect(const char * c_szAddr, int iPort, const char * c_szAccountAddr, int iAccountPort)
{
#ifndef _IMPROVED_PACKET_ENCRYPTION_
	__BuildClientKey();
#endif

	m_strAddr = c_szAddr;
	m_iPort = iPort;

	__OfflineState_Set();

	// CHINA_CRYPT_KEY
	if (LocaleService_IsYMIR())
	{
	}
	else
	{
		__BuildClientKey_20050304Myevan();
	}
	// END_OF_CHINA_CRYPT_KEY

	return CNetworkStream::Connect(c_szAccountAddr, iAccountPort);
}

void CAccountConnector::Disconnect()
{
	CNetworkStream::Disconnect();
	__OfflineState_Set();
}

void CAccountConnector::Process()
{
	CNetworkStream::Process();

	if (!__StateProcess())
	{
		__OfflineState_Set();
		Disconnect();
	}
}

bool CAccountConnector::__StateProcess()
{
	switch (m_eState)
	{
		case STATE_HANDSHAKE:
			return __HandshakeState_Process();
			break;
		case STATE_AUTH:
			return __AuthState_Process();
			break;
	}

	return true;
}

bool CAccountConnector::__HandshakeState_Process()
{
	if (!__AnalyzePacket(HEADER_GC_PHASE, sizeof(TPacketGCPhase), &CAccountConnector::__AuthState_RecvPhase))
		return false;

	if (!__AnalyzePacket(HEADER_GC_HANDSHAKE, sizeof(TPacketGCHandshake), &CAccountConnector::__AuthState_RecvHandshake))
		return false;

	if (!__AnalyzePacket(HEADER_GC_PING, sizeof(TPacketGCPing), &CAccountConnector::__AuthState_RecvPing))
		return false;

#ifdef _IMPROVED_PACKET_ENCRYPTION_
	if (!__AnalyzePacket(HEADER_GC_KEY_AGREEMENT, sizeof(TPacketKeyAgreement), &CAccountConnector::__AuthState_RecvKeyAgreement))
		return false;

	if (!__AnalyzePacket(HEADER_GC_KEY_AGREEMENT_COMPLETED, sizeof(TPacketKeyAgreementCompleted), &CAccountConnector::__AuthState_RecvKeyAgreementCompleted))
		return false;
#endif

	return true;
}

bool CAccountConnector::__AuthState_Process()
{
	if (!__AnalyzePacket(0, sizeof(BYTE), &CAccountConnector::__AuthState_RecvEmpty))
		return true;

	if (!__AnalyzePacket(HEADER_GC_PHASE, sizeof(TPacketGCPhase), &CAccountConnector::__AuthState_RecvPhase))
		return false;

	if (!__AnalyzePacket(HEADER_GC_PING, sizeof(TPacketGCPing), &CAccountConnector::__AuthState_RecvPing))
		return false;

#ifdef ENABLE_WARP_KEY
	if (!__AnalyzePacket(HEADER_GC_WARP_KEY, sizeof(TPacketGCWarpKey), &CAccountConnector::__AuthState_RecvAuthWarpKey))
		return true;
#endif

	if (!__AnalyzePacket(HEADER_GC_AUTH_SUCCESS, sizeof(TPacketGCAuthSuccess), &CAccountConnector::__AuthState_RecvAuthSuccess))
		return true;

	if (!__AnalyzePacket(HEADER_GC_LOGIN_FAILURE, sizeof(TPacketGCLoginFailure), &CAccountConnector::__AuthState_RecvAuthFailure))
		return true;

	if (!__AnalyzePacket(HEADER_GC_HANDSHAKE, sizeof(TPacketGCHandshake), &CAccountConnector::__AuthState_RecvHandshake))
		return false;

#ifdef _IMPROVED_PACKET_ENCRYPTION_
	if (!__AnalyzePacket(HEADER_GC_KEY_AGREEMENT, sizeof(TPacketKeyAgreement), &CAccountConnector::__AuthState_RecvKeyAgreement))
		return false;

	if (!__AnalyzePacket(HEADER_GC_KEY_AGREEMENT_COMPLETED, sizeof(TPacketKeyAgreementCompleted), &CAccountConnector::__AuthState_RecvKeyAgreementCompleted))
		return false;
#endif

	return true;
}

bool CAccountConnector::__AuthState_RecvEmpty()
{
	BYTE byEmpty;
	Recv(sizeof(BYTE), &byEmpty);
	return true;
}

#ifdef RENEWAL_HWID_BLOCK
int runCmd(const char* cmd, std::string& outOutput) {

	HANDLE g_hChildStd_OUT_Rd = NULL;
	HANDLE g_hChildStd_OUT_Wr = NULL;
	HANDLE g_hChildStd_ERR_Rd = NULL;
	HANDLE g_hChildStd_ERR_Wr = NULL;

	SECURITY_ATTRIBUTES sa;
	// Set the bInheritHandle flag so pipe handles are inherited.
	sa.nLength = sizeof(SECURITY_ATTRIBUTES);
	sa.bInheritHandle = TRUE;
	sa.lpSecurityDescriptor = NULL;
	if (!CreatePipe(&g_hChildStd_ERR_Rd, &g_hChildStd_ERR_Wr, &sa, 0)) { return 1; } // Create a pipe for the child process's STDERR.
	if (!SetHandleInformation(g_hChildStd_ERR_Rd, HANDLE_FLAG_INHERIT, 0)) { return 1; } // Ensure the read handle to the pipe for STDERR is not inherited.
	if (!CreatePipe(&g_hChildStd_OUT_Rd, &g_hChildStd_OUT_Wr, &sa, 0)) { return 1; } // Create a pipe for the child process's STDOUT.
	if (!SetHandleInformation(g_hChildStd_OUT_Rd, HANDLE_FLAG_INHERIT, 0)) { return 1; } // Ensure the read handle to the pipe for STDOUT is not inherited

	PROCESS_INFORMATION piProcInfo;
	STARTUPINFO siStartInfo;
	bool bSuccess = FALSE;

	// Set up members of the PROCESS_INFORMATION structure.
	ZeroMemory(&piProcInfo, sizeof(PROCESS_INFORMATION));

	// Set up members of the STARTUPINFO structure.
	// This structure specifies the STDERR and STDOUT handles for redirection.
	ZeroMemory(&siStartInfo, sizeof(STARTUPINFO));
	siStartInfo.cb = sizeof(STARTUPINFO);
	siStartInfo.hStdError = g_hChildStd_ERR_Wr;
	siStartInfo.hStdOutput = g_hChildStd_OUT_Wr;
	siStartInfo.dwFlags |= STARTF_USESTDHANDLES;

	// Create the child process.
	bSuccess = CreateProcess(
		NULL,             // program name
		(char*)cmd,       // command line
		NULL,             // process security attributes
		NULL,             // primary thread security attributes
		TRUE,             // handles are inherited
		CREATE_NO_WINDOW, // creation flags (this is what hides the window)
		NULL,             // use parent's environment
		NULL,             // use parent's current directory
		&siStartInfo,     // STARTUPINFO pointer
		&piProcInfo       // receives PROCESS_INFORMATION
	);

	CloseHandle(g_hChildStd_ERR_Wr);
	CloseHandle(g_hChildStd_OUT_Wr);

	// read output
#define BUFSIZE 4096
	DWORD dwRead;
	CHAR chBuf[BUFSIZE];
	bool bSuccess2 = FALSE;
	for (;;) { // read stdout
		bSuccess2 = ReadFile(g_hChildStd_OUT_Rd, chBuf, BUFSIZE, &dwRead, NULL);
		if (!bSuccess2 || dwRead == 0) break;
		std::string s(chBuf, dwRead);
		outOutput += s;
	}
	dwRead = 0;
	for (;;) { // read stderr
		bSuccess2 = ReadFile(g_hChildStd_ERR_Rd, chBuf, BUFSIZE, &dwRead, NULL);
		if (!bSuccess2 || dwRead == 0) break;
		std::string s(chBuf, dwRead);
		outOutput += s;
	}

	// The remaining open handles are cleaned up when this process terminates.
	// To avoid resource leaks in a larger application,
	// close handles explicitly.
	return 0;
}
std::string exec(const char* cmd)
{
	//new method
	std::string output("");
	runCmd(cmd, output);
	//old method
	//FILE* pipe = _popen(cmd, "r");
	//if (!pipe)
	//	return "";
	//char buffer[128];
	//std::string result = "";
	//try {
	//	while (fgets(buffer, sizeof buffer, pipe) != NULL)
	//		result += buffer;
	//}
	//catch (...) {
	//	_pclose(pipe);
	//	throw;
	//}
	//_pclose(pipe);
	return output;
}
std::vector<std::string> split_string(std::string s, std::string delimiter) {
	size_t pos_start = 0, pos_end, delim_len = delimiter.length();
	std::string token;
	std::vector<std::string> res;
	while ((pos_end = s.find(delimiter, pos_start)) != std::string::npos) {
		token = s.substr(pos_start, pos_end - pos_start);
		pos_start = pos_end + delim_len;
		res.push_back(token);
	}
	res.push_back(s.substr(pos_start));
	return res;
}
int check_character(char character)
{
	if (isdigit(*(&character)) || isalpha(*(&character)))
		return 1;
	switch (*(&character))
	{
	case '-':
	case '.':
		return 1;
	}
	return 0;
}

static std::string ReadMachineGuid()
{
	HKEY hKey = NULL;
	char szValue[256];
	DWORD dwType = 0;
	DWORD dwSize = sizeof(szValue);
	memset(szValue, 0, sizeof(szValue));

	LONG lRes = RegOpenKeyExA(HKEY_LOCAL_MACHINE, "SOFTWARE\\Microsoft\\Cryptography", 0, KEY_READ | KEY_WOW64_64KEY, &hKey);
	if (lRes != ERROR_SUCCESS)
		lRes = RegOpenKeyExA(HKEY_LOCAL_MACHINE, "SOFTWARE\\Microsoft\\Cryptography", 0, KEY_READ, &hKey);
	if (lRes != ERROR_SUCCESS)
		return "";

	lRes = RegQueryValueExA(hKey, "MachineGuid", NULL, &dwType, reinterpret_cast<LPBYTE>(szValue), &dwSize);
	RegCloseKey(hKey);
	if (lRes != ERROR_SUCCESS || dwType != REG_SZ)
		return "";
	return std::string(szValue);
}

static DWORD ReadVolumeSerial()
{
	DWORD dwSerial = 0;
	if (!GetVolumeInformationA("C:\\", NULL, 0, &dwSerial, NULL, NULL, NULL, 0))
		GetVolumeInformationA(NULL, NULL, 0, &dwSerial, NULL, NULL, NULL, 0);
	return dwSerial;
}

static bool QueryWmiString(const wchar_t* query, const wchar_t* field, std::string& outValue)
{
	outValue.clear();
	HRESULT hInit = CoInitializeEx(NULL, COINIT_MULTITHREADED);
	bool bNeedUninit = SUCCEEDED(hInit);
	if (hInit == RPC_E_CHANGED_MODE)
		bNeedUninit = false;
	else if (FAILED(hInit))
		return false;

	IWbemLocator* pLoc = NULL;
	IWbemServices* pSvc = NULL;
	IEnumWbemClassObject* pEnum = NULL;
	bool bOk = false;

	HRESULT hres = CoCreateInstance(CLSID_WbemLocator, 0, CLSCTX_INPROC_SERVER, IID_IWbemLocator, (LPVOID*)&pLoc);
	if (SUCCEEDED(hres) && pLoc)
	{
		hres = pLoc->ConnectServer(_bstr_t(L"ROOT\\CIMV2"), NULL, NULL, 0, NULL, 0, 0, &pSvc);
		if (SUCCEEDED(hres) && pSvc)
		{
			CoSetProxyBlanket(pSvc, RPC_C_AUTHN_WINNT, RPC_C_AUTHZ_NONE, NULL,
				RPC_C_AUTHN_LEVEL_CALL, RPC_C_IMP_LEVEL_IMPERSONATE, NULL, EOAC_NONE);
			hres = pSvc->ExecQuery(bstr_t("WQL"), bstr_t(query),
				WBEM_FLAG_FORWARD_ONLY | WBEM_FLAG_RETURN_IMMEDIATELY, NULL, &pEnum);
			if (SUCCEEDED(hres) && pEnum)
			{
				IWbemClassObject* pObj = NULL;
				ULONG uReturn = 0;
				if (pEnum->Next(WBEM_INFINITE, 1, &pObj, &uReturn) == S_OK && pObj)
				{
					VARIANT vt;
					VariantInit(&vt);
					if (SUCCEEDED(pObj->Get(field, 0, &vt, 0, 0)) && vt.vt == VT_BSTR && vt.bstrVal)
					{
						outValue = static_cast<const char*>(_bstr_t(vt.bstrVal));
						bOk = !outValue.empty();
					}
					VariantClear(&vt);
					pObj->Release();
				}
			}
		}
	}

	if (pEnum) pEnum->Release();
	if (pSvc) pSvc->Release();
	if (pLoc) pLoc->Release();
	if (bNeedUninit)
		CoUninitialize();
	return bOk;
}

static void SanitizeToken(std::string& s)
{
	for (size_t i = 0; i < s.size(); ++i)
	{
		const unsigned char c = static_cast<unsigned char>(s[i]);
		if (!(isalnum(c) || c == '-' || c == '_' || c == '.' || c == '{' || c == '}'))
			s[i] = 'X';
	}
}

std::string GetLocalComputerName()
{
	char szName[MAX_COMPUTERNAME_LENGTH + 1];
	DWORD dwSize = MAX_COMPUTERNAME_LENGTH + 1;
	memset(szName, 0, sizeof(szName));
	if (!GetComputerNameA(szName, &dwSize) || !szName[0])
		return "UNKNOWN-PC";
	return std::string(szName);
}

// Device fingerprint (MachineGuid + SMBIOS UUID + BaseBoard + VolumeSerial).
// Replaces weak router-MAC check so brothers on same WiFi are not treated as one PC.
std::string BuildDeviceFingerprint()
{
	std::string machineGuid = ReadMachineGuid();
	std::string smbiosUuid;
	std::string boardSerial;
	QueryWmiString(L"SELECT UUID FROM Win32_ComputerSystemProduct", L"UUID", smbiosUuid);
	QueryWmiString(L"SELECT SerialNumber FROM Win32_BaseBoard", L"SerialNumber", boardSerial);
	const DWORD volumeSerial = ReadVolumeSerial();

	SanitizeToken(machineGuid);
	SanitizeToken(smbiosUuid);
	SanitizeToken(boardSerial);

	if (machineGuid.empty() && smbiosUuid.empty() && boardSerial.empty() && volumeSerial == 0)
		return "FATAL-ERROR";

	char raw[1024];
	_snprintf(raw, sizeof(raw), "MG:%s|SU:%s|BS:%s|VS:%08X",
		machineGuid.c_str(), smbiosUuid.c_str(), boardSerial.c_str(), volumeSerial);
	raw[sizeof(raw) - 1] = '\0';

	const DWORD crcA = GetCRC32(raw, strlen(raw));
	char rawB[1024];
	_snprintf(rawB, sizeof(rawB), "%s|%08X|AMERIA-MF", raw, crcA);
	rawB[sizeof(rawB) - 1] = '\0';
	const DWORD crcB = GetCRC32(rawB, strlen(rawB));

	char out[19];
	_snprintf(out, sizeof(out), "%08X%08X", crcA, crcB);
	out[sizeof(out) - 1] = '\0';
	return std::string(out);
}

static const std::string& CachedDeviceFingerprint()
{
	static const std::string s_fp = BuildDeviceFingerprint();
	return s_fp;
}

static const std::string& CachedComputerName()
{
	static const std::string s_pc = GetLocalComputerName();
	return s_pc;
}

const std::string& CAccountConnector::GetCachedDeviceFingerprint()
{
	return CachedDeviceFingerprint();
}

const std::string& CAccountConnector::GetCachedComputerName()
{
	return CachedComputerName();
}
#endif

bool CAccountConnector::__AuthState_RecvPhase()
{
	TPacketGCPhase kPacketPhase;
	if (!Recv(sizeof(kPacketPhase), &kPacketPhase))
		return false;

	if (kPacketPhase.phase == PHASE_HANDSHAKE)
	{
		__HandshakeState_Set();
	}
	else if (kPacketPhase.phase == PHASE_AUTH)
	{
#ifndef _IMPROVED_PACKET_ENCRYPTION_
		const char* key = LocaleService_GetSecurityKey();
		SetSecurityMode(true, key);
#endif

		TPacketCGLogin3 LoginPacket;
		LoginPacket.header = HEADER_CG_LOGIN3;

		strncpy(LoginPacket.name, m_strID.c_str(), ID_MAX_NUM);
		strncpy(LoginPacket.pwd, m_strPassword.c_str(), PASS_MAX_NUM);
		LoginPacket.name[ID_MAX_NUM] = '\0';
		LoginPacket.pwd[PASS_MAX_NUM] = '\0';

		// ��й�ȣ�� �޸𸮿� ��� ���� �ִ� ������ �־, ��� ��� ������ ������ ����
		ClearLoginInfo();
		CPythonNetworkStream& rkNetStream=CPythonNetworkStream::Instance();
		rkNetStream.ClearLoginInfo();

		m_strPassword = "";

		for (DWORD i = 0; i < 4; ++i)
			LoginPacket.adwClientKey[i] = g_adwEncryptKey[i];
#ifdef ENABLE_VERSION_SYSTEM
		// version number.
		LoginPacket.versionKey = 14;
#endif
#ifdef RENEWAL_HWID_BLOCK
		strcpy(LoginPacket.hwid_router, CAccountConnector::GetCachedDeviceFingerprint().c_str());
		LoginPacket.hwid_router[18] = '\0';
#endif
		if (!Send(sizeof(LoginPacket), &LoginPacket))
		{
			Tracen(" CAccountConnector::__AuthState_RecvPhase - SendLogin3 Error");
			return false;
		}

		if (!SendSequence())
		{
			return false;
		}

		__AuthState_Set();
	}

	return true;
}

bool CAccountConnector::__AuthState_RecvHandshake()
{
	TPacketGCHandshake kPacketHandshake;
	if (!Recv(sizeof(kPacketHandshake), &kPacketHandshake))
		return false;

	// HandShake
	{
		Tracenf("HANDSHAKE RECV %u %d", kPacketHandshake.dwTime, kPacketHandshake.lDelta);

		ELTimer_SetServerMSec(kPacketHandshake.dwTime+ kPacketHandshake.lDelta);

		//DWORD dwBaseServerTime = kPacketHandshake.dwTime+ kPacketHandshake.lDelta;
		//DWORD dwBaseClientTime = ELTimer_GetMSec();

		kPacketHandshake.dwTime = kPacketHandshake.dwTime + kPacketHandshake.lDelta + kPacketHandshake.lDelta;
		kPacketHandshake.lDelta = 0;

		Tracenf("HANDSHAKE SEND %u", kPacketHandshake.dwTime);

		if (!Send(sizeof(kPacketHandshake), &kPacketHandshake))
		{
			Tracen(" CAccountConnector::__AuthState_RecvHandshake - SendHandshake Error");
			return false;
		}
	}

	return true;
}

bool CAccountConnector::__AuthState_RecvPing()
{
	TPacketGCPing kPacketPing;
	if (!Recv(sizeof(kPacketPing), &kPacketPing))
		return false;

	__AuthState_SendPong();

	return true;
}

bool CAccountConnector::__AuthState_SendPong()
{
	TPacketCGPong kPacketPong;
	kPacketPong.bHeader = HEADER_CG_PONG;
	if (!Send(sizeof(kPacketPong), &kPacketPong))
		return false;

	if (IsSecurityMode())
		return SendSequence();

	return true;
}

#ifdef ENABLE_WARP_KEY
bool CAccountConnector::__AuthState_RecvAuthWarpKey()
{
	TPacketGCWarpKey kWarpKeyPacket;
	if (!Recv(sizeof(kWarpKeyPacket), &kWarpKeyPacket))
		return false;

	CPythonNetworkStream::Instance().SetWarpKey(kWarpKeyPacket.warp_key);
	return true;
}
#endif

bool CAccountConnector::__AuthState_RecvAuthSuccess()
{
	TPacketGCAuthSuccess kAuthSuccessPacket;
	if (!Recv(sizeof(kAuthSuccessPacket), &kAuthSuccessPacket))
		return false;

	if (!kAuthSuccessPacket.bResult)
	{
		if (m_poHandler)
			PyCallClassMemberFunc(m_poHandler, "OnLoginFailure", Py_BuildValue("(s)", "BESAMEKEY"));
	}
	else
	{
		CPythonNetworkStream & rkNet = CPythonNetworkStream::Instance();
#ifdef ENABLE_SEPARATE_AUTH_MASTER
		rkNet.SetSessionId(kAuthSuccessPacket.qwSessionId);
#else
		rkNet.SetLoginKey(kAuthSuccessPacket.dwLoginKey);
#ifdef ENABLE_WARP_KEY
		if (!rkNet.HasWarpKey())
		{
			Tracen("AccountConnector: AUTH_SUCCESS without GC_WARP_KEY - rebuild auth server with ENABLE_WARP_KEY");
			if (m_poHandler)
				PyCallClassMemberFunc(m_poHandler, "OnLoginFailure", Py_BuildValue("(s)", "NOWARPKEY"));
			Disconnect();
			__OfflineState_Set();
			return true;
		}
#endif
#endif
		/* Fresh channel socket after auth: drop any leftover cipher/buffer state. */
		rkNet.ResetSecurityMode();
		rkNet.ClearRecvBuffer();
		rkNet.ClearPendingSendBuffer();
		rkNet.ConnectLoginServer(m_strAddr.c_str(), m_iPort);
	}

	Disconnect();
	__OfflineState_Set();

	return true;
}

bool CAccountConnector::__AuthState_RecvAuthFailure()
{
	TPacketGCLoginFailure packet_failure;
	if (!Recv(sizeof(TPacketGCLoginFailure), &packet_failure))
		return false;

	if (m_poHandler)
		PyCallClassMemberFunc(m_poHandler, "OnLoginFailure", Py_BuildValue("(s)", packet_failure.szStatus));

	Disconnect();
	__OfflineState_Set();

	return true;
}

#ifdef _IMPROVED_PACKET_ENCRYPTION_
bool CAccountConnector::__AuthState_RecvKeyAgreement()
{
	TPacketKeyAgreement packet;
	if (!Recv(sizeof(packet), &packet))
	{
		return false;
	}

	Tracenf("KEY_AGREEMENT RECV %u", packet.wDataLength);

	TPacketKeyAgreement packetToSend;
	size_t dataLength = TPacketKeyAgreement::MAX_DATA_LEN;
	size_t agreedLength = Prepare(packetToSend.data, &dataLength);
	if (agreedLength == 0)
	{
		// �ʱ�ȭ ����
		Disconnect();
		return false;
	}
	assert(dataLength <= TPacketKeyAgreement::MAX_DATA_LEN);

	if (Activate(packet.wAgreedLength, packet.data, packet.wDataLength))
	{
		// Key agreement ����, ���� ����
		packetToSend.bHeader = HEADER_CG_KEY_AGREEMENT;
		packetToSend.wAgreedLength = (WORD)agreedLength;
		packetToSend.wDataLength = (WORD)dataLength;

		if (!Send(sizeof(packetToSend), &packetToSend))
		{
			Tracen(" CAccountConnector::__AuthState_RecvKeyAgreement - SendKeyAgreement Error");
			return false;
		}
		Tracenf("KEY_AGREEMENT SEND %u", packetToSend.wDataLength);
	}
	else
	{
		// Ű ���� ����
		Disconnect();
		return false;
	}
	return true;
}

bool CAccountConnector::__AuthState_RecvKeyAgreementCompleted()
{
	TPacketKeyAgreementCompleted packet;
	if (!Recv(sizeof(packet), &packet))
	{
		return false;
	}

	Tracenf("KEY_AGREEMENT_COMPLETED RECV");

	ActivateCipher();

	return true;
}
#endif // _IMPROVED_PACKET_ENCRYPTION_

bool CAccountConnector::__AnalyzePacket(UINT uHeader, UINT uPacketSize, bool (CAccountConnector::*pfnDispatchPacket)())
{
	BYTE bHeader;
	if (!Peek(sizeof(bHeader), &bHeader))
		return true;

	if (bHeader!=uHeader)
		return true;

	if (!Peek(uPacketSize))
		return true;

	return (this->*pfnDispatchPacket)();
}

bool CAccountConnector::__AnalyzeVarSizePacket(UINT uHeader, bool (CAccountConnector::*pfnDispatchPacket)(int))
{
	BYTE bHeader;
	if (!Peek(sizeof(bHeader), &bHeader))
		return true;

	if (bHeader!=uHeader)
		return true;

	TDynamicSizePacketHeader dynamicHeader;

	if (!Peek(sizeof(dynamicHeader), &dynamicHeader))
		return true;

	if (!Peek(dynamicHeader.size))
		return true;

	return (this->*pfnDispatchPacket)(dynamicHeader.size);
}


void CAccountConnector::__OfflineState_Set()
{
	__Inialize();
}

void CAccountConnector::__HandshakeState_Set()
{
	m_eState=STATE_HANDSHAKE;
}

void CAccountConnector::__AuthState_Set()
{
	m_eState=STATE_AUTH;
}

void CAccountConnector::OnConnectFailure()
{
	if (m_poHandler)
		PyCallClassMemberFunc(m_poHandler, "OnConnectFailure", Py_BuildValue("()"));

	__OfflineState_Set();
}

void CAccountConnector::OnConnectSuccess()
{
	m_eState = STATE_HANDSHAKE;
}

void CAccountConnector::OnRemoteDisconnect()
{
	// Matrix Card Number �� ���� ���Ҵµ� close �Ǹ� ���α׷��� ���� �Ѵ�.
	if (m_isWaitKey)
	{
		if (m_poHandler)
		{
			PyCallClassMemberFunc(m_poHandler, "OnExit", Py_BuildValue("()"));
			return;
		}
	}

	__OfflineState_Set();
}

void CAccountConnector::OnDisconnect()
{
	__OfflineState_Set();
}

#ifndef _IMPROVED_PACKET_ENCRYPTION_
void CAccountConnector::__BuildClientKey()
{
	for (DWORD i = 0; i < 4; ++i)
		g_adwEncryptKey[i] = random();

	const BYTE * c_pszKey = (const BYTE *) "JyTxtHljHJlVJHorRM301vf@4fvj10-v";
	tea_encrypt((DWORD *) g_adwDecryptKey, (const DWORD *) g_adwEncryptKey, (const DWORD *) c_pszKey, 16);
}
#endif

void CAccountConnector::__Inialize()
{
	m_eState=STATE_OFFLINE;
	m_isWaitKey = FALSE;
}

CAccountConnector::CAccountConnector()
{
	m_poHandler = NULL;
	m_strAddr = "";
	m_iPort = 0;

	SetLoginInfo("", "");
	SetRecvBufferSize(1024 * 128);
	SetSendBufferSize(2048);
	__Inialize();
}

CAccountConnector::~CAccountConnector()
{
	__OfflineState_Set();
}

#include "StdAfx.h"

#include <stdio.h>
#include <time.h>
#include <winsock.h>
#include <imagehlp.h>
#include "ClientPath.h"

FILE * fException;

/*
static char __msg[4000], __cmsg[4000];
static int __idx;
CLZObject __l;
*/
/*
typedef BOOL
(CALLBACK *PENUMLOADED_MODULES_CALLBACK)(
    __in PCSTR ModuleName,
    __in ULONG ModuleBase,
    __in ULONG ModuleSize,
    __in_opt PVOID UserContext
    );
*/
#if _MSC_VER >= 1400
BOOL CALLBACK EnumerateLoadedModulesProc(PCSTR ModuleName, ULONG ModuleBase, ULONG ModuleSize, PVOID UserContext)
#else
BOOL CALLBACK EnumerateLoadedModulesProc(PSTR ModuleName, ULONG ModuleBase, ULONG ModuleSize, PVOID UserContext)
#endif
{
	DWORD offset = *((DWORD*)UserContext);

	if (offset >= ModuleBase && offset <= ModuleBase + ModuleSize)
	{
		fprintf(fException, "%s", ModuleName);
		return FALSE;
	}
	else
		return TRUE;
}

#ifdef _WIN64
BOOL CALLBACK EnumerateLoadedModulesProc64Ex(PCSTR ModuleName, DWORD64 ModuleBase, ULONG ModuleSize, PVOID UserContext)
{
	DWORD64 offset = *((DWORD64*)UserContext);

	if (offset >= ModuleBase && offset <= ModuleBase + ModuleSize)
	{
		fprintf(fException, "%s", ModuleName);
		return FALSE;
	}
	else
		return TRUE;
}
#endif

LONG __stdcall EterExceptionFilter(_EXCEPTION_POINTERS* pExceptionInfo)
{
	HANDLE		hProcess	= GetCurrentProcess();
	HANDLE		hThread		= GetCurrentThread();

	ClientPath_EnsureDir(CLIENT_LOGS_DIR);
	fException = fopen(CLIENT_LOG_PATH("ErrorLog.txt"), "wt");
	if (fException)
	{
		char module_name[256];
		time_t module_time;

		HMODULE hModule = GetModuleHandle(NULL);

		GetModuleFileName(hModule, module_name, sizeof(module_name));
		module_time = (time_t)GetTimestampForLoadedLibrary(hModule);

		fprintf(fException, "Module Name: %s\n", module_name);
		fprintf(fException, "Time Stamp: 0x%08I64x - %s\n", (unsigned long long)module_time, ctime(&module_time));
		fprintf(fException, "\n");
		fprintf(fException, "Exception Type: 0x%08x\n", pExceptionInfo->ExceptionRecord->ExceptionCode);
		fprintf(fException, "\n");

		/*
		{
			__idx+=sprintf(__msg+__idx,"Module Name: %s\n", module_name);
			__idx+=sprintf(__msg+__idx, "Time Stamp: 0x%08I64x - %s\n", (unsigned long long)module_time, ctime(&module_time));
			__idx+=sprintf(__msg+__idx, "\n");
			__idx+=sprintf(__msg+__idx, "Exception Type: 0x%08x\n", pExceptionInfo->ExceptionRecord->ExceptionCode);
			__idx+=sprintf(__msg+__idx, "\n");
		}
		*/

		CONTEXT&	context		= *pExceptionInfo->ContextRecord;

#ifdef _WIN64
		fprintf(fException, "rax: 0x%016llx\trbx: 0x%016llx\n", (unsigned long long)context.Rax, (unsigned long long)context.Rbx);
		fprintf(fException, "rcx: 0x%016llx\trdx: 0x%016llx\n", (unsigned long long)context.Rcx, (unsigned long long)context.Rdx);
		fprintf(fException, "rsi: 0x%016llx\trdi: 0x%016llx\n", (unsigned long long)context.Rsi, (unsigned long long)context.Rdi);
		fprintf(fException, "rbp: 0x%016llx\trsp: 0x%016llx\n", (unsigned long long)context.Rbp, (unsigned long long)context.Rsp);
		fprintf(fException, "rip: 0x%016llx\n", (unsigned long long)context.Rip);
		fprintf(fException, "ModuleBase: 0x%016llx\n", (unsigned long long)(ULONG_PTR)hModule);
		fprintf(fException, "RVA: 0x%016llx\n", (unsigned long long)(context.Rip - (ULONG_PTR)hModule));
		fprintf(fException, "\n");

		STACKFRAME64 stackFrame = {0,};
		stackFrame.AddrPC.Offset	= context.Rip;
		stackFrame.AddrPC.Mode		= AddrModeFlat;
		stackFrame.AddrStack.Offset	= context.Rsp;
		stackFrame.AddrStack.Mode	= AddrModeFlat;
		stackFrame.AddrFrame.Offset	= context.Rbp;
		stackFrame.AddrFrame.Mode	= AddrModeFlat;

		for (int i=0; i < 512 && stackFrame.AddrPC.Offset; ++i)
		{
			if (StackWalk64(IMAGE_FILE_MACHINE_AMD64, hProcess, hThread, &stackFrame, &context, NULL, NULL, NULL, NULL) != FALSE)
			{
				fprintf(fException, "0x%016llx\t", (unsigned long long)stackFrame.AddrPC.Offset);
				EnumerateLoadedModules64(hProcess, EnumerateLoadedModulesProc64Ex, &stackFrame.AddrPC.Offset);
				if (stackFrame.AddrPC.Offset >= (DWORD64)(ULONG_PTR)hModule)
					fprintf(fException, " rva=0x%016llx", (unsigned long long)(stackFrame.AddrPC.Offset - (ULONG_PTR)hModule));
				fprintf(fException, "\n");
			}
			else
			{
				break;
			}
		}
#else
		fprintf(fException, "eax: 0x%08x\tebx: 0x%08x\n", context.Eax, context.Ebx);
		fprintf(fException, "ecx: 0x%08x\tedx: 0x%08x\n", context.Ecx, context.Edx);
		fprintf(fException, "esi: 0x%08x\tedi: 0x%08x\n", context.Esi, context.Edi);
		fprintf(fException, "ebp: 0x%08x\tesp: 0x%08x\n", context.Ebp, context.Esp);
		fprintf(fException, "eip: 0x%08x\n", context.Eip);
		fprintf(fException, "ModuleBase: 0x%08x\n", (unsigned)(ULONG_PTR)hModule);
		fprintf(fException, "RVA: 0x%08x\n", (unsigned)(context.Eip - (DWORD)(ULONG_PTR)hModule));
		fprintf(fException, "\n");

		STACKFRAME stackFrame = {0,};
		stackFrame.AddrPC.Offset	= context.Eip;
		stackFrame.AddrPC.Mode		= AddrModeFlat;
		stackFrame.AddrStack.Offset	= context.Esp;
		stackFrame.AddrStack.Mode	= AddrModeFlat;
		stackFrame.AddrFrame.Offset	= context.Ebp;
		stackFrame.AddrFrame.Mode	= AddrModeFlat;

		for (int i=0; i < 512 && stackFrame.AddrPC.Offset; ++i)
		{
			if (StackWalk(IMAGE_FILE_MACHINE_I386, hProcess, hThread, &stackFrame, &context, NULL, NULL, NULL, NULL) != FALSE)
			{
				fprintf(fException, "0x%08x\t", stackFrame.AddrPC.Offset);
				EnumerateLoadedModules(hProcess, (PENUMLOADED_MODULES_CALLBACK) EnumerateLoadedModulesProc, &stackFrame.AddrPC.Offset);
				if (stackFrame.AddrPC.Offset >= (DWORD)(ULONG_PTR)hModule)
					fprintf(fException, " rva=0x%08x", (unsigned)(stackFrame.AddrPC.Offset - (DWORD)(ULONG_PTR)hModule));
				fprintf(fException, "\n");
			}
			else
			{
				break;
			}
		}
#endif

		fprintf(fException, "\n");
		//__idx+=sprintf(__msg+__idx, "\n");


/*
		BYTE* stack = (BYTE*)(context.Esp);
		fprintf(fException, "stack %08x - %08x\n", context.Esp, context.Esp+1024);
		//__idx+=sprintf(__msg+__idx, "stack %08x - %08x\n", context.Esp, context.Esp+1024);

		for(i=0; i<16; ++i)
		{
			fprintf(fException, "%08X : ", context.Esp+i*16);
			//__idx+=sprintf(__msg+__idx, "%08X : ", context.Esp+i*16);
			for(int j=0; j<16; ++j)
			{
				fprintf(fException, "%02X ", stack[i*16+j]);
				//__idx+=sprintf(__msg+__idx, "%02X ", stack[i*16+j]);
			}
			fprintf(fException, "\n");
			//__idx+=sprintf(__msg+__idx, "\n");
		}
		fprintf(fException, "\n");
		//__idx+=sprintf(__msg+__idx, "\n");
*/

		fflush(fException);

		fclose(fException);
		fException = NULL;

		//WinExec()
		/*CreateProcess("cmd.exe",NULL,NULL,NULL,FALSE,
			CREATE_NEW_PROCESS_GROUP|DETACHED_PROCESS,NULL,NULL,NULL,NULL);
		MessageBox(NULL,"???? ???? ??????? ?????? ???????????.\n?????? ??????? ???? ??? ??????.\n???? ??? ?????? ???????????","???? ???!",MB_YESNO);*/

		/*
		__l.BeginCompressInBuffer(__msg,__idx,__cmsg);
		if (__l.Compress())
		{
			//fprintf(fException,"Compress printing\n");
			// send this to server
			SOCKET s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);

			ioctlsocket(s,FIONBIO,0);

			if (s==INVALID_SOCKET)
			{
				//fprintf(fException,"INVALID %X\n",WSAGetLastError());
			}

			sockaddr_in sa;
			sa.sin_family = AF_INET;
			sa.sin_port = htons(19294);
			sa.sin_addr.s_addr = inet_addr("147.46.127.42");
			if (connect(s,(sockaddr*)&sa,sizeof(sa)))
			{
				//fprintf(fException,"%X\n",WSAGetLastError());
			}

			int total = 0;
			int ret=0;
			while(1)
			{
				//ret = send(s,(char*)__msg+total,__idx-total,0);
				ret = send(s,(char*)__l.GetBuffer()+total,__l.GetSize()-total,0);
				//fprintf(fException,"send %d\n",ret);
				if (ret<0)
				{
					//fprintf(fException,"%X\n",WSAGetLastError());
					break;
				}
				total+=ret;
				if (total>=__idx)
				//if (total>=__l.GetSize())
					break;
			}
			//__l.GetBuffer();
			Sleep(500);
			closesocket(s);
		}*/

		WinExec("errorlog.exe",SW_SHOW);


	}

	return EXCEPTION_EXECUTE_HANDLER;
}

void SetEterExceptionHandler()
{
	SetUnhandledExceptionFilter(EterExceptionFilter);
}
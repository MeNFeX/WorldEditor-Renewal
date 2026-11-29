#include "StdAfx.h"
#include "../eterPack/EterPackManager.h"
#include "../eterBase/CRC32.h"
#include "../eterBase/Timer.h"
#include "../eterBase/StartupLoadSync.h"

#include "Resource.h"
#include "ResourceManager.h"
#include <new>

bool CResource::ms_bDeleteImmediately = false;

CResource::CResource(const char* c_szFileName) : me_state(STATE_EMPTY)
{
	SetFileName(c_szFileName);
}

CResource::~CResource()
{
}

void CResource::SetDeleteImmediately(bool isSet)
{
	ms_bDeleteImmediately = isSet;
}

void CResource::OnConstruct()
{
	Load();
}

void CResource::OnSelfDestruct()
{
	if (ms_bDeleteImmediately)
		Clear();
	else
		CResourceManager::Instance().ReserveDeletingResource(this);
}

void CResource::Load()
{
	if (me_state != STATE_EMPTY)
		return;

	const char * c_szFileName = GetFileName();

	DWORD		dwStart = ELTimer_GetMSec();
	CMappedFile	file;
	LPCVOID		fileData;

	//Tracenf("Load %s", c_szFileName);

	if (CEterPackManager::Instance().Get(file, c_szFileName, &fileData, __FUNCTION__))
	{
		m_dwLoadCostMiliiSecond = ELTimer_GetMSec() - dwStart;
		// FoxFS read/decompress done — serialize Granny/decode only.
		StartupLoadLock lock;

		if (me_state != STATE_EMPTY)
			return;

        if (IsType(StringToType("CGraphicThing")))
        {
            if (CResourceManager::Instance().LoadGraphicThing(dynamic_cast<CGraphicThing*>(this), file.Size(), fileData, c_szFileName))
            {
                me_state = STATE_EXIST;
            }
            else
            {
                TraceError("CResource::Load Error %s", c_szFileName);
                me_state = STATE_ERROR;
            }

            return;
        }

		bool bLoaded = false;
		try
		{
			bLoaded = OnLoad(file.Size(), fileData);
		}
		catch (const std::bad_alloc&)
		{
			TraceError("CResource::Load bad_alloc while decoding %s (%u bytes)", c_szFileName, file.Size());
			bLoaded = false;
		}
		catch (...)
		{
			TraceError("CResource::Load exception while decoding %s (%u bytes)", c_szFileName, file.Size());
			bLoaded = false;
		}

		if (bLoaded)
		{
			me_state = STATE_EXIST;
		}
		else
		{
			TraceError("CResource::Load Error %s", c_szFileName);
			me_state = STATE_ERROR;
			return;
		}
	}
	else
	{
		if (OnLoad(0, NULL))
			me_state = STATE_EXIST;
		else
		{
			TraceError("CResource::Load file not exist %s", c_szFileName);
			me_state = STATE_ERROR;
		}
	}
}

void CResource::Load(int iSize, const void* c_pvBuf)
{
	if (me_state != STATE_EMPTY)
		return;

	try
	{
		if (OnLoad(iSize, c_pvBuf))
			me_state = STATE_EXIST;
		else
			me_state = STATE_ERROR;
	}
	catch (const std::bad_alloc&)
	{
		TraceError("CResource::Load bad_alloc in buffer load");
		me_state = STATE_ERROR;
	}
	catch (...)
	{
		TraceError("CResource::Load exception in buffer load");
		me_state = STATE_ERROR;
	}
}

void CResource::Reload()
{
	Clear();
	Tracef("CResource::Reload %s\n", GetFileName());

	CMappedFile	file;
	LPCVOID		fileData;

	if (CEterPackManager::Instance().Get(file, GetFileName(), &fileData, __FUNCTION__))
	{
		bool bLoaded = false;
		try
		{
			bLoaded = OnLoad(file.Size(), fileData);
		}
		catch (const std::bad_alloc&)
		{
			TraceError("CResource::Reload bad_alloc %s", GetFileName());
			bLoaded = false;
		}
		catch (...)
		{
			TraceError("CResource::Reload exception %s", GetFileName());
			bLoaded = false;
		}

		if (bLoaded)
		{
			me_state = STATE_EXIST;
		}
		else
		{
			me_state = STATE_ERROR;
			return;
		}
	}
	else
	{
		if (OnLoad(0, NULL))
			me_state = STATE_EXIST;
		else
		{
			TraceError("CResource::Reload file not exist %s", GetFileName());
			me_state = STATE_ERROR;
		}
	}
}

CResource::TType CResource::StringToType(const char* c_szType)
{
	return GetCRC32(c_szType, strlen(c_szType));
}

int CResource::ConvertPathName(const char * c_szPathName, char * pszRetPathName, int retLen)
{
	const char * pc;
	int len = 0;

	for (pc = c_szPathName; *pc && len < retLen; ++pc, ++len)
	{
		if (*pc == '/')
			*(pszRetPathName++) = '\\';
		else
			*(pszRetPathName++) = (char) korean_tolower(*pc);
	}

	*pszRetPathName = '\0';
	return len;
}

void CResource::SetFileName(const char* c_szFileName)
{
	// 2004. 2. 1. myevan. �����尡 ���Ǵ� ��Ȳ���� static ������ ������� �ʴ°��� ����.
	// 2004. 2. 1. myevan. ���� �̸� ó���� std::string ���
	m_stFileName=c_szFileName;
}

void CResource::Clear()
{
	OnClear();
	me_state = STATE_EMPTY;
}

bool CResource::IsType(TType type)
{
	return OnIsType(type);
}

CResource::TType CResource::Type()
{
	static TType s_type = StringToType("CResource");
	return s_type;
}

bool CResource::OnIsType(TType type)
{
	if (CResource::Type() == type)
		return true;

	return false;
}

bool CResource::IsData() const
{
	return me_state != STATE_EMPTY;
}

bool CResource::IsEmpty() const
{
	return OnIsEmpty();
}

bool CResource::CreateDeviceObjects()
{
	return true;
}

void CResource::DestroyDeviceObjects()
{
}

#include <FoxFS.h>

#include "FileSystem.h"

#include <algorithm>

namespace FoxFS
{
	FileSystem::FileSystem()
	{
		InitializeCriticalSection(&mutex);
	}

	FileSystem::~FileSystem()
	{
		for (auto iter = archives.begin(); iter != archives.end(); ++iter)
		{
			delete iter->second;
		}

		DeleteCriticalSection(&mutex);

	}

	int32_t FileSystem::load(const wchar_t* filename)
	{
		// Heavy Archive::load (disk I/O + index) runs OUTSIDE the mutex so
		// parallel PackInitialize workers can open different packs concurrently.
		// Only the archives map insert is serialized.
		std::basic_string<wchar_t> fn = filename;
		transform(fn.begin(), fn.end(), fn.begin(), tolower);

		EnterCriticalSection(&mutex);
		if (archives.find(fn) != archives.end())
		{
			LeaveCriticalSection(&mutex);
			return Archive::ERROR_OK;
		}

		char tmpname[MAX_PATH + 1] = {0};
		wcstombs(tmpname, filename, wcslen(filename));

		void* key = nullptr;
		void* iv = nullptr;
		auto keyiter = keys.find(tmpname);
		if (keyiter != keys.end())
		{
			key = keyiter->second.key;
			iv = keyiter->second.iv;
		}
		LeaveCriticalSection(&mutex);

		Archive* a = new Archive();
		if (!a)
			return Archive::ERROR_ARCHIVE_NOT_READABLE;

		const int32_t r = a->load(filename, key, iv);
		if (r != Archive::ERROR_OK)
		{
			delete a;
			return r;
		}

		EnterCriticalSection(&mutex);
		if (archives.find(fn) != archives.end())
		{
			// Another worker registered the same pack first.
			LeaveCriticalSection(&mutex);
			delete a;
			return Archive::ERROR_OK;
		}
		archives.emplace(fn, a);
		LeaveCriticalSection(&mutex);

		return Archive::ERROR_OK;
	}

	int32_t FileSystem::unload(const wchar_t* filename)
	{
		EnterCriticalSection(&mutex);
		
		std::basic_string<wchar_t> fn = filename;
		transform(fn.begin(), fn.end(), fn.begin(), tolower);

		auto iter = archives.find(fn);

		int32_t r = Archive::ERROR_ARCHIVE_NOT_FOUND;
		if (iter != archives.end())
		{
			delete iter->second;
			archives.erase(iter);
			r = Archive::ERROR_OK;
		}

		LeaveCriticalSection(&mutex);

		return r;
	}

	uint32_t FileSystem::size(const char* filename) const
	{
		EnterCriticalSection(&mutex);

		uint32_t r = 0;
		for (const auto & elem : archives)
		{
			if ((r = elem.second->size(filename)) > 0)
			{
				break;
			}
		}

		LeaveCriticalSection(&mutex);
		return r;
	}

	int32_t FileSystem::exists(const char* filename) const
	{
		EnterCriticalSection(&mutex);

		int32_t r = Archive::ERROR_FILE_WAS_NOT_FOUND;
		for (const auto & elem : archives)
		{
			if ((r = elem.second->exists(filename)) == Archive::ERROR_OK)
			{
				break;
			}
		}

		LeaveCriticalSection(&mutex);
		return r;
	}

	int32_t FileSystem::get(const char* filename, void* buffer, uint32_t maxsize, uint32_t* outsize) const
	{
		// Find owning archive under FS lock, then Archive::get outside so
		// decrypt/LZ4 from different packs can run on multiple cores.
		Archive* target = nullptr;

		EnterCriticalSection(&mutex);
		for (const auto& elem : archives)
		{
			if (elem.second->exists(filename) == Archive::ERROR_OK)
			{
				target = elem.second;
				break;
			}
		}
		LeaveCriticalSection(&mutex);

		if (!target)
			return Archive::ERROR_FILE_WAS_NOT_FOUND;

		return target->get(filename, buffer, maxsize, outsize);
	}
}

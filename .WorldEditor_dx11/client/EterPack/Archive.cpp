#include <FoxFS.h>
#include "Archive.h"

#include <cryptopp/modes.h>
#include <cryptopp/aes.h>

#include <lz4/xxhash.h>

#include <lz4/lz4.h>
#include <lz4/lz4hc.h>

namespace FoxFS
{
#ifdef MIN
#undef MIN
#endif

	template <typename typeA, typename typeB>
	typeA MIN(typeA a, typeB b)
	{
		return a < b ? a : b;
	}

#ifdef MAX
#undef MAX
#endif

	template <typename typeA, typename typeB>
	typeA MAX(typeA a, typeB b)
	{
		return a > b ? a : b;
	}

#ifdef MINMAX
#undef MINMAX
#endif

	template <typename typeMin, typename typeValue, typename typeMax>
	typeValue MINMAX(typeMin min, typeValue value, typeMax max)
	{
		return ((value) < (min) ? (min) : ((max) < (value) ? (max) : (value)));
	}

	Archive::Archive() :
		file(INVALID_HANDLE_VALUE)

	{
		InitializeCriticalSection(&m_ioCs);
	}

	Archive::~Archive()
	{
		unload();
		DeleteCriticalSection(&m_ioCs);
	}

	const wchar_t* Archive::getFilename() const
	{
		return filename;
	}

	int32_t Archive::exists(const char* filename) const
	{
		uint32_t index = generateFilenameIndex(filename);

		int32_t r = ERROR_FILE_WAS_NOT_FOUND;
		auto iter = files.find(index);
		if (iter != files.end())
		{
			r = ERROR_OK;
		}
		return r;
	}

	uint32_t Archive::size(const char* filename) const
	{
		auto index = generateFilenameIndex(filename);

		uint32_t r = 0;
		auto iter = files.find(index);
		if (iter != files.end())
		{
			r = iter->second.decompressed;
		}
		return r;
	}

	int32_t Archive::get(const char* filename, void* buffer, uint32_t maxsize, uint32_t* outsize) const
	{
		auto index = generateFilenameIndex(filename);

		int32_t r = ERROR_FILE_WAS_NOT_FOUND;
		auto iter = files.find(index);
		if (iter != files.end())
		{
			// Snapshot entry under no FS lock; serialize only the HANDLE seek/read.
			const FileListEntry entry = iter->second;

			if (entry.size == entry.decompressed)
			{
				uint32_t len = MIN(maxsize, entry.size);

				DWORD dwRead;
				LARGE_INTEGER m;
				m.QuadPart = entry.offset;
				EnterCriticalSection(&m_ioCs);
				SetFilePointerEx(file, m, nullptr, FILE_BEGIN);
				ReadFile(file, buffer, len, &dwRead, nullptr);
				LeaveCriticalSection(&m_ioCs);

				try
				{
					CryptoPP::CFB_Mode<CryptoPP::AES>::Decryption decoder(key, 32, iv);
					decoder.ProcessData(reinterpret_cast<unsigned char*>(buffer), reinterpret_cast<unsigned char*>(buffer), len);
				}
				catch (...)
				{
					return ERROR_DECRYPTION_FAILED;
				}
				if (len == entry.size && XXH32(reinterpret_cast<char*>(buffer), len, FOXFS_MAGIC) != entry.hash)
				{
					return ERROR_CORRUPTED_FILE;
				}
				if (outsize)
				{
					*outsize = len;
				}
			}
			else
			{
				std::vector<unsigned char> tmp(entry.size);

				DWORD dwRead;
				LARGE_INTEGER m;
				m.QuadPart = entry.offset;
				EnterCriticalSection(&m_ioCs);
				SetFilePointerEx(file, m, nullptr, FILE_BEGIN);
				ReadFile(file, &tmp[0], entry.size, &dwRead, nullptr);
				LeaveCriticalSection(&m_ioCs);

				try
				{
					CryptoPP::CFB_Mode<CryptoPP::AES>::Decryption decoder(key, 32, iv);
					decoder.ProcessData(&tmp[0], &tmp[0], entry.size);
				}
				catch (...)
				{
					return ERROR_DECRYPTION_FAILED;
				}
				//if (LZ4_decompress_fast(reinterpret_cast<char*>(&tmp[0]), reinterpret_cast<char*>(buffer), iter->second.decompressed) != iter->second.size)
                // uiSize = LZ4_decompress_safe((const char*)m_pbIn, (char*)m_pbBuffer, m_pHeader->dwCompressedSize, m_pHeader->dwRealSize);
                
                uint32_t uiSize = LZ4_decompress_safe(reinterpret_cast<char*>(&tmp[0]), reinterpret_cast<char*>(buffer), entry.size, entry.decompressed);
                if (uiSize != entry.decompressed)
                {
                    return ERROR_DECOMPRESSION_FAILED;
                }

				if (XXH32(reinterpret_cast<char*>(buffer), entry.decompressed, FOXFS_MAGIC) != entry.hash)
				{
					return ERROR_CORRUPTED_FILE;
				}
				if (outsize)
				{
					*outsize = MIN(maxsize, entry.decompressed);
				}
			}
			r = ERROR_OK;
		}
		return r;
	}

	int32_t Archive::load(const wchar_t* filename, const void* key, const void* iv)
	{
		unload();

		file = CreateFileW(filename, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
		if (file == INVALID_HANDLE_VALUE)
		{
			switch (GetLastError())
			{
			case ERROR_ACCESS_DENIED: return ERROR_ARCHIVE_ACCESS_DENIED;
			case ERROR_FILE_NOT_FOUND: return ERROR_ARCHIVE_NOT_FOUND;
			case ERROR_TOO_MANY_OPEN_FILES: return ERROR_ARCHIVE_NOT_READABLE;
			default: return ERROR_ARCHIVE_ACCESS_DENIED;
			}
		}
		wcscpy(this->filename, filename);
		DWORD dwRead = 0;
		ReadFile(file, &header, sizeof(header), &dwRead, nullptr);
		uint32_t size = GetFileSize(file, nullptr);

		if (header.magic != FOXFS_MAGIC)
		{
			unload();
			return ERROR_ARCHIVE_INVALID;
		}
		memcpy(this->key, header.key, 32);
		memcpy(this->iv, header.iv, 32);
		if (key)
		{
			for (int32_t i = 0; i < 4; ++i)
			{
				reinterpret_cast<uint64_t*>(this->key)[i] ^= reinterpret_cast<const uint64_t*>(key)[i];
			}
		}
		if (iv)
		{
			for (int32_t i = 0; i < 4; ++i)
			{
				reinterpret_cast<uint64_t*>(this->iv)[i] ^= reinterpret_cast<const uint64_t*>(iv)[i];
			}
		}
		uint32_t offset = sizeof(header);
		while (offset < size)
		{
			TArchiveEntry entry;

			LARGE_INTEGER m;
			m.QuadPart = offset;
			SetFilePointerEx(file, m, nullptr, FILE_BEGIN);
			ReadFile(file, &entry, sizeof(entry), &dwRead, nullptr);

			offset = entry.offset + entry.size;
			FileListEntry listentry;
			listentry.offset = entry.offset;
			listentry.size = entry.size;
			listentry.decompressed = entry.decompressed;
			listentry.hash = entry.hash;
			listentry.name = entry.name;
			files.emplace(std::map<uint32_t, FileListEntry>::value_type(listentry.name, listentry));
		}
		return ERROR_OK;
	}

	void Archive::unload()
	{
		files.clear();
		memset(filename, 0, sizeof(filename));
		memset(&header, 0, sizeof(header));
		memset(key, 0, sizeof(key));
		memset(iv, 0, sizeof(iv));

		if (file != INVALID_HANDLE_VALUE)
		{
			CloseHandle(file);
			file = INVALID_HANDLE_VALUE;
		}
	}
}

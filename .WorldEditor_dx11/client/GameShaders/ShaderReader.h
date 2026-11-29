#pragma once

#include <vector>
#include <fstream>
#include <string>
#include <cstring>
#include <stdexcept>
#include <sys/stat.h>
#include <io.h>
#include <direct.h>
#include <string.h>

#include "../EterBase/Debug.h"
#include "../eterBase/Utils.h"

#include <d3dcompiler.h>
#pragma comment(lib, "d3dcompiler.lib")

namespace DX
{
	inline bool FileExists(const std::string& filename)
	{
		return _access(filename.c_str(), 0) == 0;
	}

	inline std::string GetExeDirectory()
	{
		std::string exePath;
		GetExcutedFileName(exePath);
		const size_t pos = exePath.find_last_of("\\/");
		if (pos != std::string::npos)
			return exePath.substr(0, pos + 1);
		return "";
	}

	inline std::string GetShaderBaseName(const std::string& cacheFilename)
	{
		std::string name = cacheFilename;
		const size_t dot = name.find_last_of('.');
		if (dot != std::string::npos)
			name = name.substr(0, dot);
		return name;
	}

	inline std::string FindShaderSource(const std::string& shaderName, const char* subfolder)
	{
		const std::string exeDir = GetExeDirectory();
		const std::string rel = std::string("GameShaders/") + subfolder + "/" + shaderName + ".hlsl";
		const char* prefixes[] = {
			"",
			"../srcs/client/",
			"../../srcs/client/",
			"../../../srcs/client/",
		};

		for (size_t i = 0; i < sizeof(prefixes) / sizeof(prefixes[0]); ++i)
		{
			const std::string path = exeDir + prefixes[i] + rel;
			if (FileExists(path))
				return path;
		}

		return std::string();
	}

	inline bool IsFileNewerThan(const std::string& path, const std::string& otherPath)
	{
		struct _stat srcStat;
		struct _stat cacheStat;
		if (_stat(path.c_str(), &srcStat) != 0)
			return false;
		if (_stat(otherPath.c_str(), &cacheStat) != 0)
			return true;
		return srcStat.st_mtime > cacheStat.st_mtime;
	}

	inline std::vector<unsigned char> ReadBinaryFile(const std::string& filename)
	{
		std::ifstream inFile(filename, std::ios::binary);
		if (!inFile)
			throw std::runtime_error("Failed to open file: " + filename);

		inFile.seekg(0, std::ios::end);
		const std::streamsize size = inFile.tellg();
		inFile.seekg(0, std::ios::beg);

		if (size <= 0)
			throw std::runtime_error("File is empty or invalid: " + filename);

		std::vector<unsigned char> buffer((size_t)size);
		if (!inFile.read(reinterpret_cast<char*>(buffer.data()), size))
			throw std::runtime_error("Error reading from file: " + filename);

		return buffer;
	}

	inline void WriteBinaryFile(const std::string& filename, const void* data, size_t size)
	{
		const size_t slash = filename.find_last_of("\\/");
		if (slash != std::string::npos)
		{
			const std::string dir = filename.substr(0, slash);
			_mkdir(dir.c_str());
		}

		std::ofstream outFile(filename, std::ios::binary | std::ios::trunc);
		if (!outFile)
			throw std::runtime_error("Failed to write file: " + filename);

		if (!outFile.write(reinterpret_cast<const char*>(data), (std::streamsize)size))
			throw std::runtime_error("Failed to write file: " + filename);
	}

	inline void GetDX11CompileTarget(const std::string& shaderName, const char*& entryPoint, const char*& profile)
	{
		entryPoint = "main";
		profile = "ps_5_0";

		const size_t len = shaderName.size();
		if (len >= 3 && _stricmp(shaderName.c_str() + len - 3, "_vs") == 0)
		{
			profile = "vs_5_0";
			return;
		}
		if (len >= 3 && _stricmp(shaderName.c_str() + len - 3, "_ps") == 0)
		{
			profile = "ps_5_0";
			return;
		}
		if (len >= 3 && _stricmp(shaderName.c_str() + len - 3, "_cs") == 0)
		{
			entryPoint = "CSMain";
			profile = "cs_5_0";
		}
	}

	inline std::vector<unsigned char> CompileShaderFromSource(
		const std::string& sourcePath,
		const char* entryPoint,
		const char* profile)
	{
		const std::vector<unsigned char> src = ReadBinaryFile(sourcePath);

		ID3DBlob* code = NULL;
		ID3DBlob* errors = NULL;
		const UINT flags = D3DCOMPILE_OPTIMIZATION_LEVEL3;
		const HRESULT hr = D3DCompile(
			src.data(),
			src.size(),
			sourcePath.c_str(),
			NULL,
			NULL,
			entryPoint,
			profile,
			flags,
			0,
			&code,
			&errors);

		if (FAILED(hr) || !code)
		{
			std::string msg = "HLSL DX11 compile failed: " + sourcePath;
			if (errors)
			{
				msg += "\n";
				msg += (const char*)errors->GetBufferPointer();
				errors->Release();
			}
			throw std::runtime_error(msg);
		}

		if (errors)
			errors->Release();

		std::vector<unsigned char> buffer(code->GetBufferSize());
		memcpy(buffer.data(), code->GetBufferPointer(), code->GetBufferSize());
		code->Release();
		return buffer;
	}

	inline std::vector<unsigned char> LoadOrCompileShaderCache(
		const std::string& cacheFolder,
		const std::string& cacheFilename,
		const char* sourceSubfolder,
		const char* entryPoint,
		const char* profile)
	{
		const std::string cachePath = cacheFolder + "/" + cacheFilename;
		const std::string shaderName = GetShaderBaseName(cacheFilename);
		const std::string sourcePath = FindShaderSource(shaderName, sourceSubfolder);

		if (!sourcePath.empty() && (!FileExists(cachePath) || IsFileNewerThan(sourcePath, cachePath)))
		{
			Tracenf("ShaderReader: compiling %s from %s", cacheFilename.c_str(), sourcePath.c_str());
			const std::vector<unsigned char> compiled = CompileShaderFromSource(sourcePath, entryPoint, profile);
			WriteBinaryFile(cachePath, compiled.data(), compiled.size());
			Tracenf("ShaderReader: wrote %s (%u bytes)", cachePath.c_str(), (unsigned)compiled.size());
			return compiled;
		}

		return ReadBinaryFile(cachePath);
	}
}

class ShaderReader
{
public:
	~ShaderReader() = default;

	explicit ShaderReader(const std::string& Root)
		: Folder(Root)
	{
		if (!DX::FileExists(Folder))
			_mkdir(Folder.c_str());
	}

	inline std::vector<unsigned char> ReadDX11(const std::string& shaderName)
	{
		const char* entryPoint = "main";
		const char* profile = "ps_5_0";
		DX::GetDX11CompileTarget(shaderName, entryPoint, profile);
		return DX::LoadOrCompileShaderCache(Folder, shaderName + ".cso", "DX11", entryPoint, profile);
	}

	inline std::vector<unsigned char> ReadDX11VS(const std::string& shaderName)
	{
		return DX::LoadOrCompileShaderCache(Folder, shaderName + ".cso", "DX11", "main", "vs_5_0");
	}

	inline std::vector<unsigned char> ReadDX11PS(const std::string& shaderName)
	{
		return DX::LoadOrCompileShaderCache(Folder, shaderName + ".cso", "DX11", "main", "ps_5_0");
	}

	inline std::vector<unsigned char> ReadDX11CS(const std::string& shaderName)
	{
		return DX::LoadOrCompileShaderCache(Folder, shaderName + ".cso", "DX11", "CSMain", "cs_5_0");
	}

protected:
	std::string Folder;
};

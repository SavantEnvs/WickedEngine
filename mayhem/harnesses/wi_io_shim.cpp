// Plain file-I/O stand-ins for the four wi::helper / wi::backlog functions that wiConfig.cpp and
// wiLocalization.cpp call. The real ones live in wiHelper.cpp / wiBacklog.cpp, which pull in the
// whole renderer (wiRenderer, wiImage, wiGUI, a GPU device); these do exactly the same file reads
// and writes without that. They mock the environment (the filesystem and the log), not the parsers.
#include "wiHelper.h"
#include "wiBacklog.h"

#include <cstdio>
#include <sys/stat.h>

namespace wi::helper
{
	template <typename V>
	static bool read_all(const std::string& fileName, V& data, size_t max_read, size_t offset)
	{
		FILE* f = fopen(fileName.c_str(), "rb");
		if (f == nullptr)
			return false;
		fseek(f, 0, SEEK_END);
		long len = ftell(f);
		if (len < 0 || (size_t)len < offset)
		{
			fclose(f);
			return false;
		}
		size_t n = (size_t)len - offset;
		if (n > max_read)
			n = max_read;
		fseek(f, (long)offset, SEEK_SET);
		data.resize(n);
		size_t got = n ? fread(data.data(), 1, n, f) : 0;
		fclose(f);
		return got == n;
	}
	bool FileRead(const std::string& fileName, wi::vector<uint8_t>& data, size_t max_read, size_t offset)
	{
		return read_all(fileName, data, max_read, offset);
	}
#if WI_VECTOR_TYPE
	bool FileRead(const std::string& fileName, std::vector<uint8_t>& data, size_t max_read, size_t offset)
	{
		return read_all(fileName, data, max_read, offset);
	}
#endif
	bool FileWrite(const std::string& fileName, const uint8_t* data, size_t size)
	{
		FILE* f = fopen(fileName.c_str(), "wb");
		if (f == nullptr)
			return false;
		size_t put = size ? fwrite(data, 1, size, f) : 0;
		fclose(f);
		return put == size;
	}
	bool FileExists(const std::string& fileName)
	{
		struct stat st;
		return stat(fileName.c_str(), &st) == 0;
	}
}

namespace wi::backlog
{
	void post(const char* input, LogLevel level) { (void)input; (void)level; }
	void post(const std::string& input, LogLevel level) { (void)input; (void)level; }
}

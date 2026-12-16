// Per-process scratch file in $TMPDIR (fallback /tmp), reused for every input.
#pragma once
#include <cstdio>
#include <cstdlib>
#include <string>
#include <unistd.h>

static std::string make_scratch(const char* suffix)
{
	const char* dir = getenv("TMPDIR");
	if (dir == nullptr || *dir == 0)
		dir = "/tmp";
	std::string path = std::string(dir) + "/wifuzzXXXXXX" + suffix;
	std::string tmpl = path;
	int fd = mkstemps(&tmpl[0], (int)std::string(suffix).size());
	if (fd < 0)
		abort();
	close(fd);
	return tmpl;
}

static bool write_scratch(const std::string& path, const uint8_t* data, size_t size)
{
	FILE* f = fopen(path.c_str(), "wb");
	if (f == nullptr)
		return false;
	bool ok = (size == 0) || fwrite(data, 1, size, f) == size;
	fclose(f);
	return ok;
}

// wi::config::File: the engine's .ini parser (Editor/app config.ini, project and theme files) and
// every Section getter (GetBool/GetInt/GetUint/GetFloat/GetText/Get*Array/GetCount), then Commit()
// which re-serializes the parsed lines back to disk.
#include "wiConfig.h"
#include "scratch.h"

#include <stdexcept>

static std::string g_in;
static std::string g_out;

template <typename S>
static void query_all(S& section)
{
	wi::vector<std::string> keys;
	for (auto& kv : section)
		keys.push_back(kv.first);
	for (auto& k : keys)
	{
		const char* name = k.c_str();
		(void)section.Has(name);
		(void)section.GetText(name);
		(void)section.GetCount(name);
		(void)section.GetTextArray(name);
		// wiConfig's numeric getters use std::stoi/stoul/stof; a non-numeric value makes them
		// throw (upstream builds with -fno-exceptions, where that is std::terminate). The harness
		// builds wiConfig.cpp with exceptions so one throwing getter doesn't end every input;
		// memory and UB defects in the parser and getters still halt.
		try { (void)section.GetBool(name); } catch (const std::logic_error&) {}
		try { (void)section.GetInt(name); } catch (const std::logic_error&) {}
		try { (void)section.GetUint(name); } catch (const std::logic_error&) {}
		try { (void)section.GetFloat(name); } catch (const std::logic_error&) {}
		try { (void)section.GetIntArray(name); } catch (const std::logic_error&) {}
		try { (void)section.GetFloatArray(name); } catch (const std::logic_error&) {}
	}
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
	if (g_in.empty())
	{
		g_in = make_scratch(".ini");
		g_out = make_scratch(".ini");
	}
	if (!write_scratch(g_in, data, size))
		return 0;

	wi::config::File file;
	if (!file.Open(g_in.c_str()))
		return 0;
	query_all(static_cast<wi::config::Section&>(file));
	for (auto& it : file)
	{
		(void)file.HasSection(it.first.c_str());
		query_all(it.second);
	}
	(void)file.GetSortedSections();

	// Commit writes back to the opened file name: re-open the parsed state against a scratch copy.
	write_scratch(g_out, data, size);
	wi::config::File out;
	if (out.Open(g_out.c_str()))
		out.Commit();
	return 0;
}

// wi::Localization::Import: the engine's localization XML loader (pugixml + recursive section/entry
// import), then Export which re-serializes the imported tree.
#include "wiLocalization.h"
#include "scratch.h"

static std::string g_in;
static std::string g_out;

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
	if (g_in.empty())
	{
		g_in = make_scratch(".xml");
		g_out = make_scratch(".xml");
	}
	if (!write_scratch(g_in, data, size))
		return 0;

	wi::Localization loc;
	if (!loc.Import(g_in))
		return 0;
	for (auto& e : loc.entries)
		(void)loc.Get(std::hash<std::string>{}(e.id_text));
	for (auto& it : loc.sections)
		(void)loc.CheckSection(it.first);
	loc.Export(g_out);
	return 0;
}

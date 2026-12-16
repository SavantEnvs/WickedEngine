// Known-answer checks for the parsers the fuzz targets drive (built with normal flags by
// build.sh, run by test.sh). Each check prints "PASS <name>" or "FAIL <name>"; test.sh counts them.
#include "wiConfig.h"
#include "wiLocalization.h"
#include "scratch.h"
#include "Utility/dds.h"
#include "Utility/h264.h"
#include "wiResourceManager.h"
#include "wiVideo.h"
#include "null_device.h"

extern "C" {
#include "lua.h"
#include "lualib.h"
#include "lauxlib.h"
}

#include <cmath>
#include <cstring>
#include <stdexcept>

static int failures = 0;
static void check(const char* name, bool ok)
{
	printf("%s %s\n", ok ? "PASS" : "FAIL", name);
	if (!ok)
		failures++;
}

static void test_config()
{
	const char* ini =
		"# comment line\n"
		"width = 1920\n"
		"vsync = true\n"
		"scale = 1.5\n"
		"title = Wicked Editor   \n"
		"[graphics]\n"
		"shadows = 4096\n"
		"ids = 1, 2, 3\n"
		"weights = 0.5, 0.25\n"
		"names = a, bb, ccc\n"
		"empty =\n";
	std::string path = make_scratch(".ini");
	write_scratch(path, (const uint8_t*)ini, strlen(ini));
	wi::config::File f;
	check("config_open", f.Open(path.c_str()));
	check("config_int", f.GetInt("width") == 1920);
	check("config_uint", f.GetUint("width") == 1920u);
	check("config_bool", f.GetBool("vsync"));
	check("config_float", std::fabs(f.GetFloat("scale") - 1.5f) < 1e-6f);
	check("config_text_trailing_ws", f.GetText("title") == "Wicked Editor");
	check("config_missing", !f.Has("nope") && f.GetInt("nope") == 0);
	check("config_has_section", f.HasSection("graphics"));
	wi::config::Section& g = f.GetSection("graphics");
	check("config_section_int", g.GetInt("shadows") == 4096);
	wi::vector<int> ids = g.GetIntArray("ids");
	check("config_int_array", ids.size() == 3 && ids[0] == 1 && ids[1] == 2 && ids[2] == 3);
	wi::vector<float> w = g.GetFloatArray("weights");
	check("config_float_array", w.size() == 2 && w[0] == 0.5f && w[1] == 0.25f);
	wi::vector<std::string> names = g.GetTextArray("names");
	check("config_text_array", names.size() == 3 && names[2] == "ccc");
	check("config_count", g.GetCount("names") == 3);
	check("config_empty_int", g.Has("empty") && g.GetInt("empty") == 0 && !g.GetBool("empty"));

	// Commit round trip: change a value, write, re-read.
	f.Set("width", 1280);
	g.Set("newkey", "hello");
	f.Commit();
	wi::config::File r;
	check("config_commit_reopen", r.Open(path.c_str()));
	check("config_commit_value", r.GetInt("width") == 1280 && r.GetSection("graphics").GetText("newkey") == "hello");
	check("config_commit_keeps", r.GetSection("graphics").GetInt("shadows") == 4096);
	unlink(path.c_str());
}

static void test_localization()
{
	const char* xml =
		"<?xml version=\"1.0\"?>\n"
		"<section name=\"Main\" hint=\"main menu\">\n"
		"  <entry id=\"0\">Start</entry>\n"
		"  <entry id=\"7\" hint=\"exit\">Quit</entry>\n"
		"  <section name=\"Options\"><entry id=\"1\">Volume</entry></section>\n"
		"</section>\n";
	std::string in = make_scratch(".xml");
	std::string out = make_scratch(".xml");
	write_scratch(in, (const uint8_t*)xml, strlen(xml));
	wi::Localization loc;
	check("loc_import", loc.Import(in));
	const wi::Localization* main = loc.CheckSection("Main");
	check("loc_section", main != nullptr && main->section_hint == "main menu");
	check("loc_entry", main != nullptr && main->Get(0) != nullptr && strcmp(main->Get(0), "Start") == 0);
	check("loc_entry_id7", main != nullptr && main->Get(7) != nullptr && strcmp(main->Get(7), "Quit") == 0);
	const wi::Localization* opt = main ? main->CheckSection("Options") : nullptr;
	check("loc_nested", opt != nullptr && opt->Get(1) != nullptr && strcmp(opt->Get(1), "Volume") == 0);
	check("loc_missing", main != nullptr && main->Get(99) == nullptr);
	check("loc_export", loc.Export(out));
	wi::Localization again;
	check("loc_roundtrip", again.Import(out) && again.CheckSection("Main") &&
		strcmp(again.CheckSection("Main")->Get(7), "Quit") == 0);
	const char* bad = "<section><entry id=\"1\">x</section>";
	write_scratch(in, (const uint8_t*)bad, strlen(bad));
	wi::Localization broken;
	check("loc_reject_malformed", !broken.Import(in));
	unlink(in.c_str());
	unlink(out.c_str());
}

static std::string lua_eval(const char* src)
{
	lua_State* L = luaL_newstate();
	luaL_openlibs(L);
	std::string r;
	if (luaL_loadstring(L, src) != LUA_OK || lua_pcall(L, 0, 1, 0) != LUA_OK)
		r = std::string("ERR:") + (lua_tostring(L, -1) ? lua_tostring(L, -1) : "?");
	else
		r = lua_tostring(L, -1) ? lua_tostring(L, -1) : "nil";
	lua_close(L);
	return r;
}

static void test_lua()
{
	check("lua_arith", lua_eval("return tostring(6*7)") == "42");
	check("lua_string", lua_eval("return string.format('%s-%d', ('abc'):upper(), #'hello')") == "ABC-5");
	check("lua_table_sort", lua_eval("local t={5,3,9,1}; table.sort(t); return table.concat(t, ',')") == "1,3,5,9");
	check("lua_closure", lua_eval("local function c() local n=0 return function() n=n+1 return n end end local f=c(); f(); f(); return tostring(f())") == "3");
	check("lua_gsub", lua_eval("return (string.gsub('hello world', 'o', '0'))") == "hell0 w0rld");
	check("lua_coroutine", lua_eval("local co=coroutine.wrap(function(a) local b=coroutine.yield(a+1) return b*2 end); local x=co(1); return tostring(x)..','..tostring(co(10))") == "2,20");
	std::string err = lua_eval("local t = nil; return t.x");
	check("lua_runtime_error", err.rfind("ERR:", 0) == 0 && err.find("attempt to index") != std::string::npos);
	check("lua_syntax_error", lua_eval("return +").rfind("ERR:", 0) == 0);
}

static void put32(unsigned char* p, unsigned v)
{
	p[0] = v & 0xff; p[1] = (v >> 8) & 0xff; p[2] = (v >> 16) & 0xff; p[3] = (v >> 24) & 0xff;
}

// A hand-built legacy (non-DX10) DDS header: 64x32 DXT1, 3 mips. Offsets are file offsets
// (4-byte magic + DDS_HEADER fields), per the DDS file format.
static void test_dds()
{
	unsigned char f[128 + 1344] = {};
	std::memcpy(f, "DDS ", 4);
	put32(f + 4, 124);          // dwSize
	put32(f + 8, 0x1 | 0x2 | 0x4 | 0x1000 | 0x20000); // CAPS|HEIGHT|WIDTH|PIXELFORMAT|MIPMAPCOUNT
	put32(f + 12, 32);          // dwHeight
	put32(f + 16, 64);          // dwWidth
	put32(f + 28, 3);           // dwMipMapCount
	put32(f + 76, 32);          // ddspf.dwSize
	put32(f + 80, 0x4);         // ddspf.dwFlags = DDPF_FOURCC
	std::memcpy(f + 84, "DXT1", 4);
	dds::Header h = dds::read_header(f, sizeof(f));
	check("dds_valid", h.is_valid() && !h.is_dx10());
	check("dds_dims", h.width() == 64 && h.height() == 32 && h.depth() == 1 && h.mip_levels() == 3 && h.array_size() == 1);
	check("dds_format_bc1", h.format() == dds::DXGI_FORMAT_BC1_UNORM && h.block_size() == 4 && h.bits_per_element() == 64);
	// BC1: 8 bytes per 4x4 block -> mip0 16x8 blocks, mip1 8x4, mip2 4x2
	check("dds_layout", h.data_offset() == 128 && h.mip_size(0) == 1024 && h.mip_size(1) == 256 && h.mip_size(2) == 64 &&
		h.mip_offset(2) == 128 + 1024 + 256 && h.row_pitch(0) == 128 && h.slice_pitch(1) == 256 && h.data_size() == 1344);
	// The same file through the engine's loader (wiResourceManager.cpp LoadResourceDirectly, DDS branch).
	{
		wi::Resource r = wi::resourcemanager::Load("selftest.dds", wi::resourcemanager::Flags::STREAMING, f, sizeof(f));
		const wi::graphics::TextureDesc& d = r.GetTexture().desc;
		check("dds_resourcemanager_load", r.IsValid() && r.GetTexture().IsValid() && d.width == 64 && d.height == 32 &&
			d.mip_levels == 3 && d.format == wi::graphics::Format::BC1_UNORM && r.GetTextureFullMipCount() == 3);
	}
	f[0] = 'X';
	check("dds_bad_magic", !dds::read_header(f, sizeof(f)).is_valid());
	check("dds_truncated", !dds::read_header("DDS ", 4).is_valid());
}

// A hand-assembled Annex-B stream: start code + SPS NAL (baseline, level 3.0, 320x240, 1 ref frame,
// frame_mbs_only) + start code + an AUD NAL, bit-packed per Rec. ITU-T H.264 7.3.2.1.1.
static void test_h264()
{
	const unsigned char stream[] = {
		0x00, 0x00, 0x00, 0x01, 0x67, 0x42, 0x00, 0x1e, 0xf4, 0x0a, 0x0f, 0xc8,
		0x00, 0x00, 0x01, 0x09, 0xf0,
	};
	h264::Bitstream bs;
	bs.init(stream, sizeof(stream));
	bool found = h264::find_next_nal(&bs);
	h264::NALHeader nal = {};
	bool hdr = found && h264::read_nal_header(&nal, &bs);
	check("h264_sps_nal", hdr && nal.type == h264::NAL_UNIT_TYPE_SPS && nal.idc == 3 && bs.byte_offset() == 5);
	h264::SPS sps = {};
	h264::read_sps(&sps, &bs);
	check("h264_sps_profile", sps.profile_idc == 66 && sps.level_idc == 30 && sps.seq_parameter_set_id == 0);
	check("h264_sps_size", (sps.pic_width_in_mbs_minus1 + 1) * 16 == 320 && (2 - sps.frame_mbs_only_flag) * (sps.pic_height_in_map_units_minus1 + 1) * 16 == 240);
	check("h264_sps_refs", sps.num_ref_frames == 1 && sps.frame_mbs_only_flag == 1 && sps.direct_8x8_inference_flag == 1 && sps.pic_order_cnt_type == 0);
	found = h264::find_next_nal(&bs);
	hdr = found && h264::read_nal_header(&nal, &bs);
	check("h264_second_nal_aud", hdr && nal.type == h264::NAL_UNIT_TYPE_AUD && nal.idc == 0);
	check("h264_no_more_nal", !h264::find_next_nal(&bs));
	// The same stream through the engine's raw-H.264 loader (wiVideo.cpp CreateVideoH264RAW).
	wi::video::Video video;
	wi::video::CreateVideoH264RAW(stream, sizeof(stream), &video);
	check("h264_createvideo_raw", video.sps_count == 1 && video.width == 320 && video.height == 240 &&
		video.padded_width == 320 && video.num_dpb_slots == 2);
}

int main()
{
	static wi::graphics::NullDevice device;
	wi::graphics::GetDevice() = &device;
	test_config();
	test_localization();
	test_lua();
	test_dds();
	test_h264();
	printf("SELFTEST failures=%d\n", failures);
	return failures ? 1 : 0;
}

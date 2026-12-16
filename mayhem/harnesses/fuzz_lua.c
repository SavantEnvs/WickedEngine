/* WickedEngine's vendored Lua 5.4 (WickedEngine/LUA): the lexer, parser, code generator and VM run a
 * fuzzed script as text through the public C API (luaL_loadbufferx, mode "t", then lua_pcall) — the
 * same load-and-call that wi::lua::RunText does, without the renderer-bound engine bindings.
 * Only the side-effect-free standard libraries are opened (no io/os/package/debug), and the
 * chunk-loading base functions are removed so a script cannot load files or precompiled bytecode
 * (Lua documents bytecode as unsafe on untrusted input).
 * State kept across inputs: none — a fresh lua_State per input.
 * Bounds: a memory cap in the allocator and an instruction-count hook (deterministic, not a timer)
 * turn `while true do end` / `string.rep('x', 1e12)` into ordinary Lua errors. */
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "lua.h"
#include "lualib.h"
#include "lauxlib.h"

#define MEM_LIMIT (64u * 1024u * 1024u)
#define INSN_LIMIT 2000000

typedef struct { size_t used; } mem_t;

static void* limited_alloc(void* ud, void* ptr, size_t osize, size_t nsize)
{
	mem_t* m = (mem_t*)ud;
	if (ptr == NULL)
		osize = 0;
	if (nsize == 0)
	{
		free(ptr);
		m->used -= osize;
		return NULL;
	}
	if (nsize > osize && m->used + (nsize - osize) > MEM_LIMIT)
		return NULL;
	void* p = realloc(ptr, nsize);
	if (p != NULL)
		m->used = m->used - osize + nsize;
	return p;
}

static int insn_count;
static void count_hook(lua_State* L, lua_Debug* ar)
{
	(void)ar;
	insn_count += 1000;
	if (insn_count > INSN_LIMIT)
		luaL_error(L, "instruction limit");
}

static const luaL_Reg libs[] = {
	{LUA_GNAME, luaopen_base},
	{LUA_COLIBNAME, luaopen_coroutine},
	{LUA_TABLIBNAME, luaopen_table},
	{LUA_STRLIBNAME, luaopen_string},
	{LUA_MATHLIBNAME, luaopen_math},
	{LUA_UTF8LIBNAME, luaopen_utf8},
	{NULL, NULL},
};

int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
	mem_t m = {0};
	lua_State* L = lua_newstate(limited_alloc, &m);
	if (L == NULL)
		return 0;
	for (const luaL_Reg* lib = libs; lib->func; lib++)
	{
		luaL_requiref(L, lib->name, lib->func, 1);
		lua_pop(L, 1);
	}
	static const char* removed[] = {"dofile", "loadfile", "load", NULL};
	for (const char** n = removed; *n; n++)
	{
		lua_pushnil(L);
		lua_setglobal(L, *n);
	}
	insn_count = 0;
	lua_sethook(L, count_hook, LUA_MASKCOUNT, 1000);
	if (luaL_loadbufferx(L, (const char*)data, size, "=fuzz", "t") == LUA_OK)
		(void)lua_pcall(L, 0, 0, 0);
	lua_close(L);
	return 0;
}

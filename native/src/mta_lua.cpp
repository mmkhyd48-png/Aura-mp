#include "aura/mta_session.hpp"
extern "C" {
#include <lua.h>
#include <lauxlib.h>
}
#include <cstdlib>
#include <cstring>

namespace aura {
namespace {
// One fresh VM per explicitly approved startup script. No standard libraries,
// package loader, native modules, filesystem, sockets or bytecode.
struct Startup {
    const MtaTransport::Bytes& source;
    const std::string& name;
    const std::string& nickname;
    std::size_t allocated = 0;
    int callbacks[16]{};
    unsigned count = 0, messages = 0;
    char player_handle{}, resource_handle{};
    char chat[16][257]{};
    bool dispatching = false;
};

void* allocate(void* context, void* block, std::size_t previous, std::size_t size) {
    auto& vm = *static_cast<Startup*>(context);
    if (!block) previous = 0; // Lua uses the old size as a type tag on allocation.
    if (!size) {
        std::free(block);
        vm.allocated -= previous;
        return nullptr;
    }
    const auto retained = vm.allocated - previous;
    if (size > 1024 * 1024 - retained) return nullptr;
    auto result = std::realloc(block, size);
    if (result) vm.allocated = retained + size;
    return result;
}

Startup& startup(lua_State* state) {
    void* data = nullptr;
    lua_getallocf(state, &data);
    return *static_cast<Startup*>(data);
}

int output_chat(lua_State* state) {
    auto& vm = startup(state);
    std::size_t length = 0;
    const auto text = luaL_checklstring(state, 1, &length);
    if (vm.messages >= 16 || length > 256 || std::memchr(text, 0, length))
        return luaL_error(state, "chat limit");
    std::memcpy(vm.chat[vm.messages++], text, length);
    lua_pushboolean(state, 1);
    return 1;
}

int register_start(lua_State* state) {
    auto& vm = startup(state);
    std::size_t length = 0;
    const char* event = luaL_checklstring(state, 1, &length);
    constexpr char start[] = "onClientResourceStart";
    if (vm.dispatching || vm.count >= 16 || length != sizeof(start)-1 ||
        std::memcmp(event, start, length) || lua_touserdata(state, 2) != &vm)
        return luaL_error(state, "unsupported event or element");
    luaL_checktype(state, 3, LUA_TFUNCTION);
    lua_pushvalue(state, 3);
    vm.callbacks[vm.count++] = luaL_ref(state, LUA_REGISTRYINDEX);
    lua_pushboolean(state, 1);
    return 1;
}

int execute(lua_State* state) {
    auto& vm = startup(state);
    lua_pushlightuserdata(state, &vm);
    lua_setglobal(state, "resourceRoot");
    lua_pushlightuserdata(state, &vm.player_handle);
    lua_setglobal(state, "localPlayer");
    lua_register(state, "outputChatBox", output_chat);
    lua_register(state, "addEventHandler", register_start);
    lua_register(state, "getPlayerName", [](lua_State* s) {
        auto& ctx = startup(s);
        if (lua_touserdata(s, 1) != &ctx.player_handle) return luaL_error(s, "unknown player");
        lua_pushlstring(s, ctx.nickname.data(), ctx.nickname.size());
        return 1;
    });
    lua_register(state, "getResourceName", [](lua_State* s) {
        auto& ctx = startup(s);
        if (lua_touserdata(s, 1) != &ctx.resource_handle) return luaL_error(s, "unknown resource");
        lua_pushlstring(s, ctx.name.data(), ctx.name.size());
        return 1;
    });
    if (luaL_loadbufferx(state, reinterpret_cast<const char*>(vm.source.data()),
                         vm.source.size(), "client", "t") != LUA_OK) return lua_error(state);
    lua_call(state, 0, 0);
    vm.dispatching = true;
    for (unsigned i = 0; i < vm.count; ++i) {
        lua_pushlightuserdata(state, &vm);
        lua_setglobal(state, "source");
        lua_rawgeti(state, LUA_REGISTRYINDEX, vm.callbacks[i]);
        lua_pushlightuserdata(state, &vm.resource_handle);
        lua_call(state, 1, 0);
    }
    return 0;
}
}

MtaScriptResult MtaClientSession::run_client_script(std::size_t index) {
    const auto bytes = resource(index);
    if (!bytes || !resources_[index].client_script || script_started_[index] ||
        bytes->size() > 64 * 1024) return {MtaScriptStatus::denied, {}};
    script_started_[index] = true;
    Startup vm{*bytes, resources_[index].name, nickname_};
    auto state = lua_newstate(allocate, &vm);
    if (!state) return {MtaScriptStatus::failed, {}};
    lua_sethook(state, [](lua_State* s, lua_Debug*) { luaL_error(s, "instruction limit"); },
                LUA_MASKCOUNT, 50000);
    lua_pushcfunction(state, execute);
    const int status = lua_pcall(state, 0, 0, 0);
    lua_close(state);
    if (status != LUA_OK) return {MtaScriptStatus::failed, {}};
    MtaScriptResult result{MtaScriptStatus::completed, {}};
    for (unsigned i = 0; i < vm.messages; ++i) result.chat.emplace_back(vm.chat[i]);
    return result;
}
}

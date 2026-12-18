#include "stdafx.h"
#include "lua_script.h"
#include "sol_bindings.h"
#include <cstdio>
#include <cstring>

namespace {
int failures = 0;
void check(bool passed, const char* message) {
    if (!passed) { ++failures; std::fprintf(stderr, "FAIL: %s\n", message); }
}
struct Owner { int value = 42; };

void exercise() {
    CLuaScript script;
    check(script.Init() != FALSE, "initialize production Lua wrapper");
    lua_State* state = script.GetLuaState();
    if (!state) return;
    const char* source = R"(
        calls = 0
        function accept(owner)
            calls = calls + 1
            return owner == nil and -1 or owner.value
        end
        function add(left, owner) return left + owner.value end
        function explode(owner) error('expected callback failure') end
        function count() return calls end
    )";
    check(script.LoadFromBuffer("object-call-regression", source,
          static_cast<UINT32>(std::strlen(source))) != FALSE, "load callback fixture");
    Owner owner;
    // Preserve caller stack content across failed argument marshalling. Before
    // the summon fix the first non-null unregistered object could exit Lua's
    // process through panic, rather than return a failure from CallFunction.
    lua_pushinteger(state, 9876);
    const int top = lua_gettop(state);
    int result = 123;
    for (const char* type : {"CNpc", "", static_cast<const char*>(nullptr)}) {
        check(!script.CallFunction("accept", "o:d", static_cast<void*>(&owner), type, &result),
              "reject missing, empty and null object type without panic");
        check(result == 123 && lua_gettop(state) == top && lua_tointeger(state, -1) == 9876,
              "failed marshalling preserves stack and output");
    }
    check(script.CallFunction("count", ":d", &result) && result == 0,
          "rejected objects never enter the Lua callback");
    check(script.CallFunction("accept", "o:d", static_cast<void*>(nullptr),
          static_cast<const char*>(nullptr), &result) && result == -1,
          "null objects still marshal as nil without a registered type");

    sol::state_view lua(state);
    cqyh::lua::usertype<Owner>(state, lua.globals(), "Owner", "Owner", "value", &Owner::value);
    check(script.CallFunction("accept", "o:d", static_cast<void*>(&owner), "Owner", &result)
          && result == 42, "registered objects retain typed property access");
    check(script.CallFunction("add", "do:d", 8, static_cast<void*>(&owner), "Owner", &result)
          && result == 50, "typed objects work after other variadic arguments");
    check(!script.CallFunction("explode", "o", static_cast<void*>(&owner), "Owner"),
          "callback exceptions remain protected by lua_pcall");
    check(lua_gettop(state) == top && lua_tointeger(state, -1) == 9876,
          "protected callback failure restores caller stack");
    lua.registry()["cqyh.object_pushers"]["CNpc"] = 12;
    check(!script.CallFunction("accept", "o", static_cast<void*>(&owner), "CNpc"),
          "non-callable object registrations fail safely");
    for (int i = 0; i < 32; ++i) {
        check(!script.CallFunction("accept", "do", i, static_cast<void*>(&owner), "Missing"),
              "repeated partial argument failures return normally");
        check(lua_gettop(state) == top, "partial argument failures retain no stack entries");
    }
    check(script.CallFunction("accept", "o:d", static_cast<void*>(&owner), "Owner", &result)
          && result == 42, "valid callbacks recover after repeated argument failures");

    CLuaScript separate;
    check(separate.Init() && separate.LoadFromBuffer("separate-state", source,
          static_cast<UINT32>(std::strlen(source))), "initialize independent Lua state");
    check(!separate.CallFunction("accept", "o", static_cast<void*>(&owner), "Owner"),
          "type registration never leaks into another Lua state");
    lua_pop(state, 1);
}
}
int main() {
    CLog::GetInstance().Init("test_lua_object_calls", lltAll, lotNone, FALSE, FALSE, FALSE);
    exercise();
    std::printf("Lua object-call regression: %d failures\n", failures);
    return failures ? 1 : 0;
}

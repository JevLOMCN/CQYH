#include "stdafx.h"
#include "sol_bindings.h"
#include "mail_template_data.h"
#include "script/sol_common.h"
#include <cstdio>
#include <cstring>

int main()
{
    sol::state lua;
    lua.open_libraries(sol::lib::base);
    cqyh::lua::initialize(lua);
    sol_ms_data_manager_open(lua);
    MAIL_TEMPLATE_DATA fixture{};
    std::strcpy(fixture.m_szMailSubject, "Guild war");
    std::strcpy(fixture.m_szMailContent, "Victory");
    lua["mail"] = &fixture;
    const char* check = R"(
        assert(mail.m_szMailSubject == 'Guild war')
        assert(mail.m_szMailContent == 'Victory')
        local manager = CDataManager_MAIL_TEMPLATE_DATA_:GetInstance()
        assert(manager ~= nil)
        assert(manager:GetData(-12345) == nil)
    )";
    // Separate MS scripts load this package repeatedly in independent states.
    for (int i = 0; i < 2; ++i) {
        sol_ms_data_manager_open(lua);
        if (luaL_dostring(lua, check)) {
            std::fprintf(stderr, "%s\n", lua_tostring(lua, -1));
            return 1;
        }
    }
    return 0;
}

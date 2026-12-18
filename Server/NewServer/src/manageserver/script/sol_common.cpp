#include "stdafx.h"
#include "sol_bindings.h"
#include "stdlib.h"
#include "mail_template_data.h"

int sol_common_open(lua_State* L)
{
    sol::state_view lua(L);
    sol::table globals = lua.globals();
    return 1;
}

// MS guild scripts use mail templates; GS gameplay data belongs to gameworld.
int sol_ms_data_manager_open(lua_State* L)
{
    sol::state_view lua(L);
    sol::table globals = lua.globals();
    auto mail = cqyh::lua::usertype<MAIL_TEMPLATE_DATA>(L, globals,
        "MAIL_TEMPLATE_DATA", "MAIL_TEMPLATE_DATA");
    mail["m_szMailSubject"] = cqyh::lua::string_property(&MAIL_TEMPLATE_DATA::m_szMailSubject);
    mail["m_szMailContent"] = cqyh::lua::string_property(&MAIL_TEMPLATE_DATA::m_szMailContent);
    using MailDataManager = CDataManager<MAIL_TEMPLATE_DATA>;
    auto manager = cqyh::lua::usertype<MailDataManager>(L, globals,
        "CDataManager_MAIL_TEMPLATE_DATA_", "CDataManager_MAIL_TEMPLATE_DATA_");
    manager.set_function("GetInstance", []() -> decltype(auto) { return MailDataManager::GetInstance(); });
    manager.set_function("GetData", [](MailDataManager* self, INT32 id) { return self->GetData(id); });
    return 1;
}

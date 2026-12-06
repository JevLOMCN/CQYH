# CQYH Studio

Desktop server manager for the CQYH (Chuan Yong) server. It is the MIR4 "Topaz Studio" shell
re-pointed at this server: start / stop the server processes, watch their logs, browse and query
the game database, and see accounts and roles. It is built by the normal CMake solution (target
`cqyhstudio`, solution folder **Tools**).

## Stack

- C++/CLI (`/clr`) on .NET Framework 4.8, x64, C++17 (the server's C++23 / `/EHsc` / `/MP` defaults
  are not usable with `/clr`, so `CMakeLists.txt` here does not use `cqyh_add_tool`).
- WPF UI. XAML is **not** compiled in: the `Xaml` folder is copied next to the exe after the build and
  parsed at runtime, so UI edits need no rebuild (F5 in the app reloads it).
- MySQL access goes through the same `cqyh::mysql` client the servers use, so
  `-DCQYH_USE_LEGACY_MYSQL51=ON` (needed for MySQL 5.7) applies here too.
- Settings live in `CQYHStudio.config.json` next to the exe. `ServersPath` is auto-detected by walking up
  from the exe to `NewServer\bin`.

## Build

Needs the Visual Studio "C++/CLI support for v143 build tools" component.

```
cmake --preset vs2022            # regenerates build/vs2022/CQYHServer.sln
cmake --build --preset vs2022-release --target cqyhstudio
```

The exe lands in `build/vs2022/NewServer/tools/cqyhstudio/<config>/CQYHStudio.exe`.
`-DCQYH_BUILD_STUDIO=OFF` skips it.

## Pages

| Page | What it does |
| --- | --- |
| Dashboard | Servers running vs expected, accounts / roles / guilds / yuanbao totals, roles per server group, roles created in the last 7 days |
| Servers | Start / stop / restart each server (or all), 3 s status poll, per-server log tail, "Open Config" opens the server's `globalconfig\*.lua` |
| Client | Launches the game client (`MMOGame.exe`): architecture (Win64 / Win32), configuration (Release / Debug / Shipping), renderer (DX11 / DX9), window mode, resolution, `-log`, `-sdot`, `-novsync`, `-nosplash`, the server to connect to (`-ip=area,group,ip,port,ip,port,name`) and extra arguments. Shows the exact command line; Launch, Stop, Copy command, Open folder, Open logs. The client folder is set under Settings |
| Accounts | `user` + `role` tables: search, sort, characters of the selected account, ban / unban (freezes its characters through the `gm` table), delete account. Passwords are never read. Double-click a character to jump to it on the Characters page |
| Characters | Every character with class, level, sex, guild, account, times and ban state; search / sort / show deleted. Double-click (or Enter) opens the character window |
| Run Script | Run SQL against a chosen schema |
| Database | Schema / table browser with inline cell editing, DDL, indexes |
| Settings | Servers path, client path, MySQL connection, game schema, XAML root |

## Servers

Start order (same as `start_servers_d.bat`): guardserver (from `_GUARD`, `cmd` argument), nameserver,
dbserver, manageserver, datalogserver, gameserver, loginserver, balanceserver, gateserver. gmserver,
mgateserver and mobileserver are optional (checkbox). Each is launched with `NewServer\bin` as the working
directory, from `<name>\<name>64_d.exe` (Debug, the default) or `<name>\<name>64.exe` (Release), chosen with the Debug / Release drop-down on the Servers page. Logs are read from
`NewServer\bin\log\<yyyy_MM_dd>\<prefix>_*.log`.

## Layout

| File | Purpose |
| --- | --- |
| `Program.cpp` | STA entry point, creates the WPF `Application` |
| `MainWindow.h/.cpp` | Shell, navigation, Servers / Database / Settings pages |
| `ClientPanel.h/.cpp` | Client page: builds the command line and launches / stops the game client |
| `ServerControl.h/.cpp` | Server definitions, WMI status, start / stop, log and config lookup |
| `ServerDashboard.h/.cpp` | Dashboard page |
| `PlayerAdmin.h/.cpp` | Accounts and Characters pages, ban dialog, character window |
| `CharacterData.h/.cpp` | Decodes `role.RoleData` (zlib, `role_db_def_v_3.h`) into the character window tables; item / skill / quest / map names come from `commonconfig\setting\*.txt` |
| `DbBrowser`, `DbBridge`, `MySqlClient` | Worker-thread database access over libmysql |
| `ToolConfig`, `StudioSettings.h` | JSON settings (rapidjson in `third_party/`) |
| `StudioLog` | Log file + crash handlers (`logs\CQYHStudio.log` beside the exe) |
| `Xaml/` | Theme, shell and one `UserControl` per page |

## Character window

Double-click a character (or select it and press Enter) on the Characters page. It decodes the `RoleData` blob and shows
Overview (class, level, exp, map and position, guild, times, HP/MP, PK, quest and skill counts), Equipment, Bag, Storage,
Other items (hero / resource / recovery containers and the weapon-upgrade slot), Skills (learned and hotbar), Quests
(accepted with progress, completed) and Currencies. Only RoleData version 3 is understood; anything else is reported
instead of guessed. The window is read-only.

Not carried over from the MIR4 tool: game-data / codex browser, stage maps, character editor, items & mail
(all tied to MIR4's JSON tables and stored procedures). CQYH keeps player state in packed blobs
(`role.BaseData` / `RoleData`), so character editing would need a blob codec first.
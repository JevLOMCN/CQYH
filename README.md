<div align="center">

# Legend Eternal (CQYH)
### Unreal Engine 3 Client & Server Source Code

**The 2016 Shanda Games release · 传奇永恒**

[![Repository](https://img.shields.io/badge/source-GitHub-181717?logo=github)](https://github.com/JevLOMCN/CQYH)
[![Engine](https://img.shields.io/badge/engine-Unreal%20Engine%203-blue)](https://www.unrealengine.com/)
[![Client](https://img.shields.io/badge/client-C%2B%2B%20%2B%20UnrealScript-informational)](#building-the-client)
[![Server](https://img.shields.io/badge/server-C%2B%2B23-informational)](#building-the-server)

<p>
  <a href="https://eternalmir.co.uk">
    <img src="https://eternalmir.co.uk/images/Logo/logo-transparent.png"
         alt="Legend Eternal" width="340">
  </a>
</p>

**A preserved release of the original Legend Eternal client and server source,**
organised into a single repository and updated so the codebase can be explored
and built with modern development tools.

[Project website](https://eternalmir.co.uk) ·
[Discord community](https://discord.gg/KahjsD7fhn) ·
[LOMCN development forum](https://www.lomcn.net/forum/forums/mir-3d-emulation.812/)

</div>

---

## About this repository

This repository contains the **2016 Shanda Games Legend Eternal (传奇永恒 / CQYH) source code**:
the Unreal Engine 3 game client and the C++ server implementation.

The project brings the client and server code together in one place, with a
cleaned-up repository layout, updated Visual Studio projects, modern build
scripts and supporting documentation. The aim is to make the original codebase
easier for developers and the Mir community to inspect, understand, compile and
work with.

### What's included

| Component | Contents |
|---|---|
| **Client** | Unreal Engine 3 engine and game source, UnrealScript, editor and development tools |
| **Server** | C++ server source, runtime configuration layout, tools and tests |
| **Common** | Protocol definitions, messages and shared data structures |
| **Documentation** | Original release notes, design documents, setup guidance and database documentation |
| **Build tooling** | Updated Visual Studio 2022 projects, CMake configuration and PowerShell build/verification scripts |

### Modernised development environment

- Client solution ported from the original Visual Studio 2010-era setup to **Visual Studio 2022**.
- Client engine and game build verified for **Win32 and Win64**, in **Debug and Release** configurations.
- UnrealScript compilation integrated into the modern Visual Studio workflow.
- Server and development tools consolidated into a **CMake / Visual Studio 2022** solution using **C++23**.
- Build, startup, editor and map-validation scripts included to make common development checks repeatable.

> [!IMPORTANT]
> **The client source is in this repository, but the large client asset archive is hosted separately.**
> You must download and extract `Client Assets.7z` before you can build or run the client.
> Follow the [client asset instructions](#client-assets) carefully: the archive contains
> older copies of some files, so extracting with overwrite enabled can undo the modernised source.

## Project goals: changes from the original source

This repository started as the unmodified 2016 release. These are the changes made to it, and the ones planned.

**Policy: no custom content.** The aim is to bring this source up to the **latest retail client and server behaviour** (currently v1.05), not to add our own features, classes, balance changes or content. A faithful, up-to-date base gives everyone the same starting point: fork it and make your own changes there, whether that is a custom private server, new content or a different ruleset. Contributions that bring the code or data closer to retail are welcome; custom additions belong in your fork.

**English localisation.** The code, comments and player-visible text are being translated from Chinese to English. Translation is data-only: no gameplay or protocol values change.

- **Done:** client and server C++ strings and comments; UnrealScript strings; item, armour, rune and scene tables (client and server copies, kept in sync); Lua script messages; the login screen and in-game UI text baked into the Scaleform movies.
- **Left in Chinese on purpose:** GM and chat command names (they are parsed by the game), the censored-word lists (data), and test fixtures.
- **Still to do:** the GM tool UI (`tools/gmtool`), and any text that is an image rather than a string (for example the login screen buttons and the announcement banner).
- **UI patches live in the asset archive, not in git.** The Scaleform text patches are applied in place to the `.upk` packages under `MMOGame/Content`, which are not tracked here. Names in the tables must stay unique (the server rejects duplicate item names), and the client and server copies of each table must match.

| Status | Goal | Details |
|---|---|---|
| ✅ Done | **Modern build environment** | Client moved from Visual Studio 2010 to Visual Studio 2022 (Win32/Win64, Debug/Release). Server rebuilt with CMake and C++23. Database moved from MySQL 5 to MySQL 8 (modern schema and matching data in [`Database/mysql-modern`](Database/mysql-modern/README.md)). See [Modernised development environment](#modernised-development-environment). |
| ✅ Done | **Backport the 1.05 client assets** | The 2016 source client was brought up to the latest retail client (v1.05) content: all 7 classes (adding Lancer and Sorcerer) at character select and in game, the 1.05 maps (106 new scenes), gear, skill and item data tables, mounts, and the encoded 1.05 asset packages (decoded and installed). Merged from the `1.05-backport` branch. |
| 🚧 In progress | **Port the client from Unreal Engine 3 to Unreal Engine 5** | Move the game client off UE3 to UE5, keeping the existing server and protocol. |
| 🚧 In progress | **1.05 gameplay systems** | 1.05 ships data and UI for systems the 2016 code does not implement (Legend Power, Couture, Dragon Soul, Physique, Mingwu/Wushuang, equipment v2, consign and others). Their tables and assets are in place; the client and server code is still to be written. Progress and order of work are tracked in [`ROADMAP.md`](ROADMAP.md). |

## Start here

1. **Clone this repository.**
2. If you intend to build or run the client, download
   [`Client Assets.7z`](https://mirfiles.co.uk/resources/mir2/users/Jev/Legend%20Eternal/Organised/Client%20Assets.7z)
   and follow the [asset installation instructions](#client-assets).
3. Install the tools listed under [Build dependencies](#build-dependencies).
4. Choose the component you want to work on:
   - [Build the client](#building-the-client)
   - [Build the server](#building-the-server)
5. Use the guides in [`Documentation/`](Documentation) for database setup,
   runtime configuration and the original project notes.

You can browse the source without downloading the assets. The separate asset
archive is only required for a working client build and runtime.

## Table of contents

- [About this repository](#about-this-repository)
- [What's included](#whats-included)
- [Modernised development environment](#modernised-development-environment)
- [Project goals: changes from the original source](#project-goals-changes-from-the-original-source)
- [Start here](#start-here)
- [Client assets](#client-assets)
- [Repository layout](#repository-layout)
- [Important repository notes](#important-repository-notes)
- [Build dependencies](#build-dependencies)
- [Building the client](#building-the-client)
  - [Map lighting, navigation and editor verification](#map-lighting-navigation-and-editor-verification)
  - [In-game console and debugging](#in-game-console-and-debugging)
  - [Archived prebuilt map editor](#archived-prebuilt-map-editor)
- [Building the server](#building-the-server)
  - [Server manager (CQYH Studio)](#server-manager-cqyh-studio)
- [Documentation guide](#documentation-guide)
- [Links and community](#links-and-community)
- [Acknowledgements](#acknowledgements)
- [Other projects](#other-projects)

---

## Client assets

This repository contains the client **source code only**. The game assets and prebuilt binaries the client needs are in a single archive:

**[`Client Assets.7z`](https://mirfiles.co.uk/resources/mir2/users/Jev/Legend%20Eternal/Organised/Client%20Assets.7z)**

It contains the cooked game content (`.upk`, `.udk`, `.pak`, `.bik` videos, the `CookedPC` and `Content` folders), prebuilt third-party libraries (for example the Scaleform GFx `.lib` files), executables and DLLs, compiled UnrealScript packages (`.u`), the Mac binaries and the QA build tools.

**How to use it:**

1. Clone this repository first. The repository already contains the Visual Studio 2022 upgrade of the client source.
2. Download `Client Assets.7z` and extract it with [7-Zip](https://www.7-zip.org/).
3. Extract it **into the `Client` folder of this repository**, so the folders merge: the archive uses the same relative paths as the repository (`client\UE3\MMOGame\CookedPC\...`, `client\UE3\Development\External\...` and so on).
4. **Do not overwrite existing files.** The archive is the original, un-upgraded release, so some of its files exist in the repository in a newer, Visual Studio 2022 version. Overwriting them silently reverts the upgrade. When 7-Zip asks, choose **Skip** (*Do not overwrite*), or in the extract dialog set **Overwrite mode** to **Skip existing files**. Only the files that are missing from the repository (the assets) should be added.
5. There is nothing else to configure: the extracted files are already ignored by `Client/.gitignore` (see the "Client assets" block at the end of that file), so git will not pick them up.

> **Already extracted over the top and overwrote files?** The assets are ignored by git, so only the tracked source files were changed. In GitHub Desktop use *Changes → right-click → Discard changes* (or run `git restore .` inside `Client`) to put the upgraded versions back. Your extracted assets stay in place.

Without the assets you can read and edit the source, but you cannot build or run the client.

The same folder also hosts the other files from this release: packaged client builds, packaged server builds and tool installers. The setup and compile notes, database files and design documents are in this repository, in the [`Documentation`](Documentation) folder.

## Repository layout

`Client` and `Server` are independent: neither needs the other to compile. Both compile against the shared `Common` folder, so each one carries its own copy.

**`*GitIgnored*`** marks files and folders that come from [`Client Assets.7z`](#client-assets-required-to-build-and-run-the-client) (33.8 GB, 114,298 files). They sit in the normal places in the tree so everything builds, but `Client/.gitignore` stops git from committing them. `(partly GitIgnored)` means the folder itself is committed and only the prebuilt files inside it are ignored.

```text
Client/
├── client/                              The UE3-based game client
│   ├── UE3/
│   │   ├── Development/                 (partly GitIgnored)
│   │   │   ├── Src/                     C++ and UnrealScript source (UE3.sln, MMOGame.sln)
│   │   │   ├── External/                Bundled third-party libraries
│   │   │   │                            *GitIgnored*: prebuilt .lib/.dll files (Scaleform GFx, 4.5 GB)
│   │   │   ├── Tools/                   UnrealBuildTool and engine tools
│   │   │   ├── Flash/                   Flash / Scaleform UI source (*GitIgnored*: .swf/.fla)
│   │   │   └── Documentation/           *GitIgnored*: UnrealEngine3.chm (over 100 MB)
│   │   ├── Engine/                      Config, shaders, localization
│   │   │   └── Content/                 *GitIgnored*: engine content packages (.upk)
│   │   ├── MMOGame/                     Game config and localization
│   │   │   ├── CookedPC/                *GitIgnored*: cooked game packages (10.6 GB)
│   │   │   ├── Content/                 *GitIgnored*: game content (33.6 GB)
│   │   │   ├── Movies/                  *GitIgnored*: .bik videos (2.6 GB)
│   │   │   ├── Flash/                   *GitIgnored*: UI .swf/.fla files (1.5 GB)
│   │   │   └── Script*/                 *GitIgnored*: compiled UnrealScript packages (.u)
│   │   ├── Binaries/, BinariesRelease/  (partly GitIgnored) runtime support files
│   │   │   ├── Win32/, Win64/           *GitIgnored*: prebuilt .exe/.dll files
│   │   │   └── Mac/                     *GitIgnored*: Mac binaries
│   │   ├── Install/                     *GitIgnored*: redistributable installers (.exe/.cab)
│   │   └── Launcher*/, SDO/             Launcher and SDO login (*GitIgnored*: .exe/.dll)
│   ├── DevTools/                        DevLauncher, ReplayView
│   ├── PatchTools/                      FixClient, FileUpdate
│   ├── OtherTools/                      dump_analyze (crash dump analyser)
│   ├── PackageTool/                     Packaging scripts (*GitIgnored*: bundled .exe/.dll)
│   ├── ClientBuildServer/               Cook and packaging scripts (*GitIgnored*: bundled .exe/.dll)
│   └── SDOTest/, AODBenchmarkLaunch/    Small test and benchmark projects
├── Common/                              Shared protocol and data definitions (define, message, fusion)
├── _AutoBuild/                          Build-server scripts and packaging toolchain
│   ├── aod_pack/                        (partly GitIgnored) toolchain; bundled .exe/.dll are *GitIgnored*
│   └── edition/_CQ_S1/client_qa_build/  *GitIgnored*: UE3 dev/editor binaries (1.3 GB)
├── DevLauncher.exe                      *GitIgnored*: prebuilt tools
├── dump_analyze.exe                     *GitIgnored*
└── MsgBox.exe                           *GitIgnored*

Server/
├── CMakeLists.txt             Server build: CMake, C++23 (see Server/BUILD.md)
├── cmake/                     Shared CMake modules (compiler flags, third-party libs, asio)
├── NewServer/
│   ├── src/                   Server source (CMake): gameserver, gateserver, loginserver,
│   │                          dbserver, gmserver, manageserver, nameserver, balanceserver, ...
│   ├── bin/                   Runtime layout: commonconfig (game scripts and data tables),
│   │                          start/stop scripts, configs
│   ├── 3rd/                   Third-party libraries (MySQL, Lua, sol2, zlib, oasdk, ...)
│   ├── inc/, lib/             Shared headers and libraries
│   ├── tools/                 gmtool, maintaintool, guardserver, certserver, cqyhstudio (server manager) and other tools (CMake, built from the same solution)
│   └── test/                  Test programs (asio_net: transport integration test)
├── Common/                    Shared protocol and data definitions (newest version)
└── Common1/                   Alternative "new protocol" variant (not used by the build)
```

### Important repository notes

- **Keep the folder layout.** Project files reach `Common` with paths such as `..\..\..\Common`, so `client` / `NewServer` and `Common` must stay side by side inside `Client` and `Server`.
- **Two `Common` copies.** `Client/Common` and `Server/Common` are separate; a change in one does not carry to the other.
- **Compiled server executables are not included.** Packaged server builds are in the [Organised folder](https://mirfiles.co.uk/resources/mir2/users/Jev/Legend%20Eternal/Organised/) under `Server Builds`.
- **Two things need `Client` and `Server` side by side.** The server tool `gen_msg` writes `ServerEnum.uc` and `MMOBT*.ini` into the client folder, and the client cook scripts in `ClientBuildServer` copy `NewServer\bin\commonconfig`. They do not work with the two apart.

### Build dependencies

Visual Studio and the DirectX SDK come from Microsoft. Everything else is hosted in the [Organised files folder](https://mirfiles.co.uk/resources/mir2/users/Jev/Legend%20Eternal/Organised/):

| Needed for | Dependency | Download |
|---|---|---|
| Server build | Visual Studio 2022 (CMake 3.25+ is bundled) Windows SDK: 10.0 Platform Toolset: v143 | Microsoft (not hosted) |
| Client build | Visual Studio 2022 Windows SDK: 10.0 Platform Toolset: v143 (workloads: Desktop development with C++, .NET desktop development with the .NET Framework 4.8 targeting pack), DirectX SDK (June 2010) | Microsoft (not hosted) |
| Database / server C API | MySQL 26.10.0 (x64); the shared C API client is bundled in `Server/NewServer/3rd` | [Official MySQL downloads](https://dev.mysql.com/downloads/mysql/) and [server setup notes](Server/BUILD.md#mysql) |
| Database tool | Navicat for MySQL 12.1 (64-bit) | [`Navicat Install.7z`](https://mirfiles.co.uk/resources/mir2/users/Jev/Legend%20Eternal/Organised/Navicat%20Install.7z) |
| Client troubleshooting | DirectX repair tool (blank-screen and DirectX errors on old clients) | [`DirectX 4.2 Repair Tool.7z`](https://mirfiles.co.uk/resources/mir2/users/Jev/Legend%20Eternal/Organised/DirectX%204.2%20Repair%20Tool.7z) |
| Dev environment | Python 2.7.8, Perforce P4V, XAMPP 1.8.3 | [`Dev Tools Install.7z`](https://mirfiles.co.uk/resources/mir2/users/Jev/Legend%20Eternal/Organised/Dev%20Tools%20Install.7z) |
| Setup and compile notes | Build, database and runtime guides, SQL files, design documents | [`Documentation/`](Documentation) folder in this repository |

- **MySQL:** use the [modern schema and matching data](Database/mysql-modern/README.md) with the rebuilt server. The archived MySQL 5.1/5.5 installers and original database dumps belong to the historical release.
- **Navicat** is commercial software and needs a valid licence; the official version is on the [Navicat website](https://www.navicat.com/en/products#navicat). Any MySQL client works if you prefer another.
- **Legacy client problems:** if the DirectX SDK installer fails, uninstall the Microsoft Visual C++ redistributables (2005 to 2022), reinstall the SDK, then run the DirectX repair tool. The details are in the [`Documentation`](Documentation) folder.
- Packaged client builds, packaged server builds and the rest of the release are in the same folder.

## Building the client

Everything in `Client` opens and builds from Visual Studio 2022; Visual Studio 2010 is no longer required.

**Build order: engine first, then the client scripts.**

To build the engine/game and matching scripts in all four Windows configurations, run `powershell -ExecutionPolicy Bypass -File Client\Build-Client.ps1` from the repository root. To select one, add `-Platform Win64 -Configuration Release`. Logs are saved in `Client\client\UE3\Development\Intermediate\BuildLogs`. The first build restores the pinned `Microsoft.Office.Interop.Excel` NuGet package; Office is not required to compile, but Excel is still required to use the editor's Excel import/export features. `EmbedInteropTypes=False` is preserved.

For **Shipping** builds (`MMO_ENCRYPT_FILE_CONTENT == 1`), keep the in-tree `.ini` files decrypted for `Build-Client.ps1` and the editor, and use `Client\Build-Shipping.ps1` instead:
- `powershell -ExecutionPolicy Bypass -File Client\Build-Shipping.ps1 -Platform Win32 -OutputDir "C:\dist\CQYH"` — builds Release + compiles scripts against the plaintext tree, builds the `Shipping` binary, stages `Engine`, `MMOGame`, and `Binaries\<Platform>` into `-OutputDir` (default `Client\Shipping`), and runs `Client\client\UE3\Development\Build\EncryptShippingConfigs.ps1` to encrypt the staged `.ini` files with `encry.exe`.
- Add `-SkipScripts` to skip the Release/script-compile pass, or `-SkipStage` to build the `Shipping` executable without staging. You can also run `EncryptShippingConfigs.ps1 -OutputDir "<staged UE3 root>"` standalone on an existing staging folder.

Modern builds prepare copies of legacy libraries under `Development\Intermediate\LegacyLibraries`, leaving the downloaded originals intact. These copies normalize the old compiler-version directives. Win32 Debug Scaleform's incompatible vendor debug records are omitted from the prepared copies to avoid LNK1318; engine and game debug symbols are retained. Linker scratch files are written under `Development\Intermediate\LinkArtifacts`.

Builds also prepare wxWidgets 3.2.12 using `Client\Build-WxWidgets.ps1` for the selected architectures and configurations. The first build needs Git and network access to fetch the pinned upstream source and its submodules; the UE3 integration patch is applied locally and the resulting DLLs are copied to the matching `Binaries` directory. Subsequent builds reuse the checkout under `Development\Intermediate\wxWidgets-3.2.12`. Run this script before invoking `Targets\Build.bat` or building the Windows target in Visual Studio directly. The older wxWidgets files remain available for historical prebuilt binaries. Modern engine/game builds default to `/fp:precise`: a controlled Win32 Release comparison with identical map, scripts, and shader cache showed incorrect red lightmap rendering with `/fp:fast`, and normal colors with `/fp:precise`. `UE3_FP_MODE=fast` is available for controlled comparisons, not the supported default.

The supplied login maps report `bMapNeedsLightingFullyRebuilt=True` and `bPathsRebuilt=False` until their map data is rebuilt. Lighting/path warnings describe map data; the floating-point fix does not rebuild it. Follow the map-build step below after importing these assets or changing their lights, geometry, or navigation.

Run `powershell -ExecutionPolicy Bypass -File Client\Test-ClientStartup.ps1` to check all four builds sequentially without desktop automation. It checks login-level completion, a responsive game window for ten seconds, and shutdown separately. Logs and `results.json` are saved under `Development\Intermediate\StartupTests`. The default test windows start minimized; `-Visible` leaves them visible. These checks do not verify server authentication or gameplay.

1. Open `UE3.sln` and build the engine (`MMOGame Win32` for a 32-bit client). This also produces `UnrealBuildTool` on the way and writes the game executable to `UE3\Binaries\Win32`.
2. Then open `MMOGame.sln` and build it to compile the UnrealScript (`.uc` to `.u` packages in `UE3\MMOGame\Script`). It cannot run before step 1 because it needs the game executable; if none is found it stops with a message saying so.
3. The cooked game content comes from [Client Assets](#client-assets-required-to-build-and-run-the-client), not from a build.

- **`UE3.sln`** (in `client\UE3\Development\Src`) builds the engine and game executables. Its projects use toolset v143 and Windows SDK 10.0 and hand the actual compile to `UnrealBuildTool`, which now finds Visual Studio 2022 itself (via `vswhere` and `vcvarsall.bat`) instead of requiring Visual Studio 2010. `UnrealBuildTool` is built from source automatically the first time it is needed (`Targets\Build.bat`), so there is no separate step for it. Build the target you need, for example `MMOGame Win32` (output: `UE3\Binaries\Win32\MMOGame-Win32-<Configuration>.exe`).
- **`MMOGame.sln`** is the UnrealScript project. The old `.ucproj` needed a Visual Studio 2010 extension, so it was replaced by `MMOGameScript.vcxproj`: it lists the `.uc` sources and its Build runs the UE3 script compiler (`MMOGame.exe make -auto -unattended -AllowScriptWarnings -NOPAUSEONSUCCESS -full -DEMOMODE`) using the first `MMOGame.com` / `MMOGame.exe` it finds in `UE3\Binaries\Win32` or `Win64`. Visual Studio has no UnrealScript syntax highlighting; use an editor with an UnrealScript extension for that.
- The C# projects target .NET Framework 4.8, because Visual Studio 2022 does not ship the 3.5 and 4.0 targeting packs.
- The DirectX SDK (June 2010) is still required: `UnrealBuildTool` reads it through the `DXSDK_DIR` environment variable.
- Environment variables: set `UE3_VS_INSTALL_DIR` to pick a specific Visual Studio installation, or `UE3_USE_VS2010=1` to fall back to the original Visual Studio 2010 toolchain.
- **Status:** the engine and game compile and link in Win32 and Win64, both Debug and Release, with the v143 toolset (also supported when hosted by a newer Visual Studio). Normal DX9 game startup and source-editor login-map loading have been verified in all four configurations, with responsive windows and clean shutdown. Server authentication and gameplay are separate checks.
- **Build `MMOGame Win32` or `MMOGame Win64` explicitly.** In `UE3.sln`, *Build Solution* is set to build `MMOGame Win32` and what it needs. `UDKGame` (Win32/Win64/Mac), `UDKGameDLL` and `MultiBuild` are still listed but not built: there is no Mac or UDK content here, and they only produce errors.
- **Matching script packages are required.** The supplied `ScriptDevRelease` and `ScriptFinalRelease` packages can contain native layouts that differ from this source (for example, decal fields declared as strings instead of material references). Use the generated `MMOGame\Script` packages with a normal launch. `Build-Client.ps1` now builds them automatically and retries the native build once if header regeneration requires it. The NPC display-name property stays private to UnrealScript while explicitly allowing the existing native access. Generated headers remain build output; do not commit incidental encoding/comment-only rewrites.
- **Script warnings:** development compilation uses `-AllowScriptWarnings` so the known missing optional `Globals.uci` and localization warnings do not prevent a successful manifest. Actual errors still fail. Without that explicit option, the original warnings-as-errors policy remains in effect.
- **The Debug exe needs `MMOGame-Win32-Debug.exe.config`** next to it (the editor refuses to start without it: `MissingExeConfigFileError`). The prebuilt editor bundle includes one.
- The `MMOGame.exe` built from this source with the Release configuration also needs the thread-safe-statics switch off (`/Zc:threadSafeInit-`, already set in the build tools), otherwise start-up deadlocks in `FReimportManager::Instance()`.
- **Third-party libraries are Visual Studio 2010 builds**, so a few things are done at build/link time rather than by rebuilding them:
  - FBX import is left out of Visual Studio 2017+ builds (the bundled FBX SDK rejects newer compilers).
  - `Core\Src\ModernMSVCShims.cpp` and `UnrealEd\Src\WxImageShims.cpp` redirect a few runtime functions the old libraries import (`__iob_func`, `std::_Container_base12`, the `wxImage` move operations) to equivalents.
  - The linker rejects objects built with different `_MSC_VER` values, so the `/FAILIFMISMATCH:_MSC_VER=1600` marker inside some prebuilt `.lib` files (`recastd`, `squishd`, `FxSDKd`/`FxCGd`/`FxAnalysisd`, `nvTriStripD`, `NxTetraDebug`, `ConvexDecompositionDEBUG`) was changed to `1900`. The build now applies this change automatically to copies of the Client Assets libraries under `Development\Intermediate\LegacyLibraries`.
  - Debug and Release library variants for Win32 and Win64 are handled automatically; Shipping remains outside the verified build matrix.

<details>
<summary><strong>Advanced: map lighting, navigation and editor verification</strong></summary>

### Map lighting, navigation and editor verification

1. Run `powershell -ExecutionPolicy Bypass -File Client\Build-Client.ps1` to build all four configurations and their matching scripts.
2. Build `Client\client\UE3\Development\Tools\UnrealLightmass\UnrealLightmass.sln` with `Release|Win64` in Visual Studio. The supplied executable under `Binaries\Win64` can actually be 32-bit, which runs out of address space on large maps; the map-build helper checks the executable's architecture before starting.
3. Close any running editor and SwarmAgent, then run `powershell -ExecutionPolicy Bypass -File Client\Build-MapData.ps1`. This uses the Win64 Debug editor to rebuild the shared display levels, `Login_n_MS`, and `Login_n`, in that order. Use `-Configuration Release` to select the Release editor. The `-RebuildMapData` editor option performs a production-quality geometry, navigation, and lighting build locally, without Perforce. It checks the build flags before saving. Original maps, sibling streaming levels, and build logs are backed up under `Development\Intermediate\MapRebuild\<timestamp>`. Lightmass uses four local workers by default; adjust with `-LocalProcessorCount`.
4. Run `powershell -ExecutionPolicy Bypass -File Client\Test-EditorStartup.ps1 -Visible` to check source-map loading, responsiveness, and shutdown in Win32/Win64 Debug/Release. Results are under `Development\Intermediate\EditorStartupTests`. To check one configuration, add `-Platform Win64 -Configuration Debug`.
5. Run `powershell -ExecutionPolicy Bypass -File Client\Test-ClientStartup.ps1` to check normal game startup. To inspect the map build state, use the game console commands `getall WorldInfo bMapNeedsLightingFullyRebuilt` and `getall WorldInfo bPathsRebuilt`. Rebuilt levels should have the lighting flag `False`; the persistent world's path flag should be `True`. Navigation is built for the world, so individual streaming levels' stored path flags are not independent build-validity checks.

For another map, pass its path relative to `MMOGame\Content`, for example `powershell -ExecutionPolicy Bypass -File Client\Build-MapData.ps1 -Configuration Release -Map Maps/_MMOMaps/Mir2/MirPb02/Mir_Pb02.udk`. Large production-quality bakes can take longer than the default 30-minute timeout; increase `-TimeoutSeconds` if needed.

For a targeted repair of an already-built world, pass `-LightingLevel Mir_Pb02,Mir_Pb02_08x08y01z` together with a single `-Map`. This rebuilds lighting only for the named loaded levels, retains the surrounding levels as shadow casters, and still checks the entire world before saving. It does not rebuild geometry or paths.

For a manual lighting bake in the editor, open Swarm Agent, set `Settings > ShowDeveloperMenu` to `True`, then change `DeveloperSettings > LocalJobsDefaultProcessorCount`. The value applies when a new Lightmass worker starts. `Build-MapData.ps1` sets this option from its `-LocalProcessorCount` argument for scripted builds.

After saving, the helper reopens each map with DX9 rendering and verifies that lighting is still valid. Saved WorldInfo flags alone are insufficient: missing baked light-interaction metadata can invalidate a map on reload.

The map build updates source `.udk` assets shared by all four executables; it is not needed after every C++ compile. Packaged/seek-free clients also need those rebuilt assets cooked into their packaged content. Do not copy uncooked maps over `CookedPC`. Downloaded map assets are gitignored, so keep the rebuilt maps with your client assets. Supplied meshes can still produce UV overlap/wrapping warnings; rebuilding lighting does not repair mesh UVs. The source base Lightmass defaults must remain readable: otherwise generated `MMOLightmass.ini` loses required settings and the lighting build asserts. A failed bake is not a successful rebuild; do not clear flags or hide the warnings to bypass it.

When comparing lighting against gameplay footage, match the HDR setting as well as the map, camera, and day state. This client enables its HDR tone mapper through `RenderHDR`; higher quality presets can turn it on. Use `scale set RenderHDR true` or `scale set RenderHDR false` in the game console for an A/B check, with `-nowrite` on a diagnostic launch to avoid saving settings. HDR and the lighting-build warning are separate checks.

The HDR shader now uses the map's authored luminance controls directly. The previous adaptation calculation read an unbound previous-frame texture and an unset frame-time constant, producing incorrect exposure. The fix retains the existing tone curve and legacy parameter order, and guards black-point/zero-divisor cases. It does not require changing `/fp:precise`, gamma, light intensities, map exposure values, or rebaking maps. Rebuild the client and refresh source-client shaders with `RecompileShaders Changed`; packaged/seek-free clients need the changed shaders recooked into their shader caches. A lighting bake does not update a packaged shader cache.

Run `powershell -ExecutionPolicy Bypass -File Client\Test-HDRToneMapping.ps1` to compile the production HDR shader functions and check their results on a hidden DX9 device. This needs Visual Studio C++ tools and the June 2010 DirectX SDK; it does not launch the game or present a window. Results are under `Development\Intermediate\HDRToneMappingTests`. For an in-game exposure readback, add `-TraceHDR` to a non-shipping client launch with HDR enabled; it logs the authored controls and the actual GPU luminance texture during the first 1,800 HDR frames.

To open the source editor manually, run the chosen executable from its `Binaries\Win32` or `Binaries\Win64` directory with `editor "<absolute source-map path>" -dx9 -NoGADWarning`. Use `MMOGame-Win32-Debug.exe` / `MMOGame-Win64-Debug.exe` for Debug, or `MMOGame.exe` for Release.

To check the wxWidgets engine-tick scheduling without launching the editor, run `powershell -ExecutionPolicy Bypass -File Client\Test-EditorEventLoop.ps1`. This compiles the production scheduling methods into a separate harness with a stub engine tick and no visible windows. It checks initialization, nested yields and modal loops, GUI-lock ownership, slow tasks, tick re-entry, and cyclic docking-command forwarding; it does not load maps, managed panes, or a rendering backend. Logs are under `Development\Intermediate\EditorEventLoopTests`.

To verify English localization and error-dialog handling, run `powershell -ExecutionPolicy Bypass -File Client\Test-EditorDialogs.ps1`. This defaults to Win64 Release; select other builds with `-Platform` and `-Configuration`. It opens the editor without `-unattended`, leaves the actual Load Errors window open for three seconds, checks its OK and close paths, exercises all five modal choice buttons, and checks clean shutdown. Internal timers enqueue native Windows button and close messages so the normal wxWidgets message loop must deliver them; the check does not emulate physical mouse movement. The default `-Renderer NullRHI` bypasses Direct3D rendering to isolate dialog handling; it does not validate rendered viewports. Use `-Renderer DX9` for a separate graphics check on a stable system. It uses `-nowrite` to preserve configuration files; logs and results are under `Development\Intermediate\EditorDialogTests`.

The bundled English engine localization files use legacy encoded UTF-16, which source builds now recognize when loading text. Keep those asset files intact; the game localization directory supplies the additional custom editor labels.

For a rendering diagnostic, launch `Binaries\Win64\MMOGame.exe editor -nullrhi -NoGADWarning -nowrite`; this disables viewport rendering, though managed editor panes can still use graphics acceleration.

To capture thread scheduling around an editor stall, run `powershell -ExecutionPolicy Bypass -File Client\Capture-EditorStall.ps1 -StartupCapture -Seconds 60` from an administrator PowerShell. After it reports that recording has started, open the editor normally without administrator rights. The script does not launch or stop the editor, and saves the trace automatically under `Development\Intermediate\EditorStall`. It requires the Windows Performance Toolkit and leaves an existing kernel recording alone if it cannot start its own.

The source editor uses wxWidgets 3.2.12 with UE3's window callbacks and event-loop integration. Its compatibility changes include managed editor compilation, toolbar ownership and shutdown, and skipping save prompts on unattended exit. Lighting export uses UE3 object construction for its temporary render texture, and successful full lighting builds update the rebuilt streaming levels' validity flags. Unattended verification exits without saving incidental changes; the map-build command explicitly validates and saves its output.

Verified on 2026-11-02: all four editors loaded the rebuilt source login map, remained responsive, and exited with code 0. A normal game launch reported `bMapNeedsLightingFullyRebuilt=False` and `bPathsRebuilt=True` for `login_n`, `Login_n_MS`, `halfshowlevel`, and `pawnshowlevel_handbook`. Evidence is recorded in `Development\Intermediate\MapRebuild\verification.json`.


</details>

<details>
<summary><strong>Reference: in-game console and debugging commands</strong></summary>

### In-game console and debugging

**Opening the console.** The client has a one-line typing console. Press the key bound to `TypeKey=Tilde` (`[Engine.Console]` in `MMOGame\Config\DefaultInput.ini` / the generated `MMOInput.ini`). A prompt appears at the bottom of the screen; type a command and press Enter.

| Keyboard | Key to press |
|---|---|
| US | `` ` `` / `~` (top left, under Esc) |
| UK | `'` / `@` (the key to the left of `#`). The `#` / `~` key is a different key code (`Quote`) and does **nothing** |

The engine matches the key by its Windows key code, not by the character printed on it, so other layouts may differ. To use a different key, change `TypeKey=` in `MMOInput.ini` (generated and gitignored, so local only) or in `DefaultInput.ini` to share it. For example `TypeKey=Quote` selects the UK `#` key. Exit the game before editing, because the engine rewrites `MMOInput.ini` on exit.

The commands below come from the client source (`MMOGame\Classes\MMOPlayerController.uc`, `Engine\Src`) and are for development builds such as `MMOGame.exe`. Most `Test*` and `Debug*` helpers are the original developers' test hooks; they may talk to the server or assume a particular map.

**Diagnostics and rendering**

| Command | What it does |
|---|---|
| `DisWarn` | Toggle the on-screen map warnings (`LIGHTING NEEDS TO BE REBUILT`, `PATHS NEED TO BE REBUILT`) |
| `stat fps` | Frame-rate counter |
| `scale set RenderHDR true` / `false` | Turn the HDR tone mapper on or off, to compare brightness (add `-nowrite` to the launch so it is not saved) |
| `RecompileShaders Changed` | Recompile the shaders that changed (needed after editing `.usf` files in a source client) |
| `getall <Class> <Property>` | Print a property on every instance, e.g. `getall WorldInfo bMapNeedsLightingFullyRebuilt` or `bPathsRebuilt` |
| `ToggleLightEnvironment`, `ToggleWaterTess`, `ShowPostPPName` | Rendering debug toggles |
| `ShowGridFlag`, `ShowNavMeshDistance`, `DrawNpcInfo`, `DebugShowPos`, `ShowState` | Overlay information about the pathfinding grid, NPCs, position and state |

**Maps, scenes and movement**

| Command | What it does |
|---|---|
| `LoadMap <name>` / `LoadLevel <name>` | Load a map or streaming level by name |
| `KismetRemoteEvent <name>` | Fire a Kismet remote event in the current map |
| `TeleportInMap <x> <y> <z>` | Move the player inside the current map |
| `SetMoveSpeed <n>`, `ChangeMoveMode <n>`, `SetTimeRate <n>` | Player speed, movement mode and time dilation |
| `StartRain` / `StopRain`, `StartSnow` / `StopSnow`, `StartStorm` / `StopStorm`, `StartLightning` / `StopLightning`, `EnableWeather <true/false>` | Weather effects |

**UI, camera and gameplay tests**

| Command | What it does |
|---|---|
| `ShowUI <name>`, `ShowAllUI`, `TestShowPanelEx <panel> <true/false>` | Show UI panels |
| `CamFov`, `CamLookAtOffset`, `CamPitchOffset`, `CamYawOffset`, `CamMode <mode>` (and the matching `ShowCam...`) | Adjust and inspect the camera |
| `TestAcceptQuest <id>`, `TestCompleteQuest <id>`, `TestAbandonQuest <id>`, `TestPopupQuest <id> <accept> <share> <srcId>` | Quest dialog tests |
| `TestMount <id>`, `ShowShop <templateId>`, `HideHelmet <true/false>` | Mount, shop and appearance tests |
| `Login <account>`, `LoginCreateRole <name> <classId> <sex>` | Log in or create a character from the console |

The engine also provides the standard Unreal commands (`show`, `stat`, `viewmode`, `getall`, `set`, and so on). To list everything the source defines, search the sources for `exec function` and for `ParseCommand`.

**Launch switches that help with lighting and HDR** (add them to the client command line):

| Switch | What it does |
|---|---|
| `-TraceLightingInvalidation` | Log the first lights and primitives whose static lighting is not cached (the cause of the `LIGHTING NEEDS TO BE REBUILT` banner) |
| `-TraceHDR` | Log the HDR exposure controls and GPU luminance for the first 1,800 HDR frames |
| `-nowrite` | Do not save changed settings on exit |


</details>

<details>
<summary><strong>Legacy: archived prebuilt map editor</strong></summary>

### Archived prebuilt map editor

The archived release includes the **prebuilt 2025 "Win32 - Modified and Compiled" map editor**, intended to run against the full client tree. Use the source-build workflow above for current builds; the following steps preserve the historical bundle setup. It is not an editor built from this source: that is what the release's `Map Editor Tool Description` describes. The steps below are the setup of a contributor who runs it successfully (`MMOGame.exe editor -log -NoGADWarning -dx9 -LANGUAGE=ENG`). The editor binaries are build output and are not in git.

1. Put [Client Assets](#client-assets-required-to-build-and-run-the-client) in place, and also the **retail client** (`Client 1.0.0.2 104129`): its `MMOGame\Config` data tables and `CookedPC` extras are missing from Client Assets.
2. Extract the **`Win32 - Modified and Compiled`** folder from the release's `Map Editor Tool Description`. It holds 43 files: `MMOGame.exe`, `MMOGame-Win32-Debug.exe`, the custom wxWidgets 2.8.9 DLLs and build leftovers. Overlay it onto `Client\client\UE3\Binaries\Win32` with `Client\Setup-PrebuiltEditor.ps1 -BundleDir "<path to that folder>"` (it copies only `.exe`, `.dll`, `.config` and backs up what it replaces).
3. Use the genuine `UE3ShaderCompileWorker.exe` (56 KB, 2015). The 274 KB 2020 file in Client Assets is a different program: it prints a `cmd` banner and exits. Pass it with `-ShaderWorker`.
4. In `MMOGame\Config\DefaultEditorUserSettings.ini` and `MMOEditorUserSettings.ini` set source control to `Disabled=True` and `AutoAddNewFiles=False`.
5. Install, or check for, the official runtimes: Visual C++ 2010 SP1 x86, DirectX End-User Runtimes (June 2010) and .NET Framework 4.x. A missing `mss32.dll` (Bink, delay-loaded) does not matter in editor mode.
6. Run `Client\Launch_Editor_DX9.bat` (use DX9 first; `Launch_Editor_DX11.bat` is the second stage). Open `Content\Maps\testgrid.udk` first, then `Content\Maps\_MMOMaps\Mir2\MirDg09\MirDg09.udk`.
7. **Do not save.** Do not use Save All, ESMAP/ESSCENE, any Build command, cooking or commandlets. Answer *No* to every "save modified packages" prompt. Consider blocking the exe's outbound network access in the firewall for the first launch: the binary talks to historical login/P4/web endpoints.

**Client source patch.** The release also says to replace `ScaleformEngine.cpp` in the client source and recompile. That patch is already applied here (`Development\Src\GFxUI\Src\ScaleformEngine.cpp`). It is included in the source-built editor; use the source-editor verification command above for current build checks.

**Historical prebuilt-editor and initial source-build problems**
- Earlier source builds failed during startup on `FX_Warrior_SE_Alondra.upk` and data-table initialization. Those observations predate the matching-script, configuration, and modern-runtime fixes described above; they are not the current editor verification result.
- **`MMO*.ini` are generated files.** The engine rewrites them as `[IniVersion]`-only stubs (about 37 bytes) when it decides they are stale, and keeps the stubs if the start fails. After any failed start restore them (the complete copies are in the first import commit `f1411e9a`). The complete set a working editor needs includes `DrawSilhouettes` in `MMOSystemSettingsHD.ini`.
- When the prebuilt editor is run from a git working copy it still stopped in `FSystemSettings::LoadFromIni` with `Couldn't find system setting DrawSilhouettes in Ini section SystemSettingsEditor`, even with the contributor's `MMO*.ini` copied in and matching file timestamps. The contributor's own tree does not show this, so some difference between the two trees has not been found yet.
- Do not commit regenerated `*Classes.h` files (see the build notes above).

</details>

## Building the server

The servers **and the tools** build with CMake (x64, C++23) from one solution, **`Server\build\vs2022\CQYHServer.sln`**. Build everything from that solution. The old makefiles, the old per-project `.vcxproj` files and the per-tool `.sln` files (`gmtool.sln`, `guardserver.sln`, ...) are gone or stale and no longer work, because the libraries they referenced were removed.

1. Double-click **`Server\GenerateSolution.bat`** (add your Qt path as an argument if you want `gmtool` / `maintaintool`, for example `GenerateSolution.bat C:/Qt/5.15.2/msvc2019_64`). It finds the CMake bundled with Visual Studio 2022, runs `cmake --preset vs2022`, and opens the generated `Server\build\vs2022\CQYHServer.sln`. Re-run it to refresh the solution. The first configure downloads asio.
2. Open `CQYHServer.sln` in Visual Studio 2022 and build the Debug or Release configuration. (Or use `File > Open > Folder...` on `Server` and pick the `vs2022` preset.)
3. The executables are written to `NewServer\bin\<project>\` as `<name>64.exe` / `<name>64_d.exe`.

The solution groups the projects into folders: `Servers`, `Tools`, `Tests` and `Dependencies` (`Libraries` for baselib, fusion, net and gameworld; `ThirdParty` for Lua and zlib).

- The tools (`guardserver`, `exportdb`, `certserver`, `pak`, ...) are in the `Tools` folder. `gmtool` and `maintaintool` need Qt5: they are listed but excluded from the build until you configure with `-DCMAKE_PREFIX_PATH=<your Qt5 install>`. `encrypt` and `PosLog` need the MFC component of Visual Studio.
- **`Server\build\` is not committed.** It is generated output and contains absolute paths from the machine that made it (repository location, Qt install), so it is git-ignored. After cloning, run `Server\GenerateSolution.bat` once to create `CQYHServer.sln`. Add a source file to the matching `CMakeLists.txt` and re-run that command; do not edit the generated `.sln` or `.vcxproj` files, because they are overwritten.
- **Building `gmtool` / `maintaintool` (Qt 5.15.2, MSVC 2019 64-bit):** install Qt and point CMake at it, for example `cmake --preset vs2022 -DCMAKE_PREFIX_PATH="C:/Qt/5.15.2/msvc2019_64"` (use your own install path). Without it you get `Cannot open include file: 'QtCore/qglobal.h'`.
- **`gmtool` needs its config folder next to the exe.** It reads `./config/gmtool_config.lua` from its working directory, and the build does not copy it. Copy `Server\NewServer\tools\gmtool\bin\bin\config` into the folder holding `gmtool64_d.exe` / `gmtool64.exe` (and run it from there), then edit the server names and IPs in `gmtool_config.lua`. Without it the tool logs `GM configuration: cannot open configuration file`.
The client-facing network layer (gateserver, balanceserver, mgateserver) uses asio. `ctest --preset vs2022-debug` runs its integration test. Options, what is not covered (asimov, bteditor) and the GBK source-encoding note are in [`Server/BUILD.md`](Server/BUILD.md).

### Server manager (CQYH Studio)

`Server\NewServer\tools\cqyhstudio` is a desktop server manager (WPF, C++/CLI on .NET Framework 4.8), built from the same solution as the `cqyhstudio` project in the `Tools` folder. It is adapted from the MIR4 "Topaz Studio" and works with the CQYH servers and the `cqyh_*` databases only.

- **Dashboard:** servers running, accounts, characters, online players (from the dbserver login log) and guilds, a character count per class, and characters created in the last 7 days.
- **Servers:** start, stop or restart each server or all of them in the `start_servers_d.bat` order (guardserver, nameserver, dbserver, manageserver, datalogserver, gameserver, loginserver, balanceserver, gateserver; gmserver, mgateserver and mobileserver are an optional checkbox). Shows status, PID, uptime and memory, tails each server's log from `NewServer\bin\log\` (the log of the running process), and opens its `globalconfig\*.lua`. Servers can start hidden, in their own console windows, or as tabs of one Windows Terminal window.
- **Accounts:** `user` browser with search and sorting, each account's characters, **Delete account**, and **Ban / Unban** with a duration and reason. A ban freezes the account's existing characters through the `gm` table and takes effect after the manageserver restarts; it does not kick online players. Passwords are never read or written. Double-click a character to open it on the Characters tab.
- **Characters:** every character with class, sex, level, guild, account and last login. Double-click one for a detail window decoded from `role.RoleData`: overview, currencies, skills, hotbar, equipment, bag, storage, other containers, and accepted / completed quests. Items show their item ID and per-item **Unique ID**.
- **Game Data:** browser for the server's game tables (`NewServer\bin\commonconfig` and `commonconfig\setting`): items, equipment, skills, quests, achievements, maps, monsters and NPCs, mounts, wings, titles, drops, shops and every other table. Search across all columns, double-click a row to see every field, edit values and save them back to the table file (a `.bak` is made first, and the file's encoding is kept). NPC rows also show what they sell, their drops and their AI script, which can be edited. **Copy GM command** copies the in-game command that gives the item, spawns the NPC, teaches the skill and so on. Item, mount and wing icons are shown when exported to `%LOCALAPPDATA%\CQYHStudio\icons` by the `iconexport` helper.
- **Run Script / Database:** run SQL, browse tables, edit cells inline. Only schemas starting with `cqyh` (`cqyh_name`, `cqyh_log`) are shown.
- **Settings:** servers path (auto-detected as `NewServer\bin`), MySQL connection (default `root` / `1111`, `cqyh_name`).

Build it with the rest of the solution (`CQYHStudio.exe` ends up in `Server\build\vs2022\NewServer\tools\cqyhstudio\<config>\`), or on its own with `cmake --build --preset vs2022-release --target cqyhstudio`. It needs the **C++/CLI support** component of Visual Studio, and `-DCQYH_BUILD_STUDIO=OFF` leaves it out. It uses the same MySQL client as the servers, so keep `-DCQYH_USE_LEGACY_MYSQL51=ON` for MySQL 5.7. The XAML is loaded from the `Xaml` folder next to the exe at run time (F5 reloads it). The icon exporter (`cqyhstudio\iconexport`, .NET 8, not part of the CMake build) is run once against a client export: `dotnet bin\Release\net8.0-windows\iconexport.dll "<client export>" "%LOCALAPPDATA%\CQYHStudio\icons"`. There is no 3D preview yet. More detail is in [`Server/NewServer/tools/cqyhstudio/README.md`](Server/NewServer/tools/cqyhstudio/README.md).
---

## Documentation guide

The original release notes and design documents are in [`Documentation`](Documentation). Most are Chinese or machine-translated. These are the useful ones:

| File / folder | What it covers |
|---|---|
| [`Network Architecture.md`](Documentation/Network%20Architecture.md) | Server topology and the login / enter-game sequence as diagrams that render on GitHub (the originals are Visio `.vsd` files). |
| `Explanation of Frontend and Backend Files.txt` | The `Common` (old protocol) vs `Common1` (new protocol) split, the old-client / new-server mismatch, and the client compile tips (`GlobalMapInfo.cpp`, Shipping manifests). |
| `Server-side - Runtime Environment.txt` | Running the server: `certserver` service, `server.reg`, `commonconfig.lua` / `dbconfig.lua` / `mmconfig.lua` / `nameserver.ini`, and the `guard_d.bat` commands (`start ar`, `start a`, `close`, `stop`). |
| `Description of the Compilation Environment.txt` | Original toolchain (VS2013 server, VS2010 client, DirectX SDK June 2010) and the DirectX install fix. The repository now builds with Visual Studio 2022; see the sections above. |
| `Tool Instructions - Map Editor.txt` | The prebuilt map editor and `DevLauncher.exe`; see also the editor section above. |
| `Supplementary Notes.txt` | The seller's other files (SVN set, MySQL 5.1 and certserver package, a server virtual machine). |
| `Database file/`, `Database Description/` | SQL dumps (with data, and raw tables only), field descriptions and connection notes. For the rebuilt server use the [modern schema](Database/mysql-modern/README.md). |
| `Manifest Files/` | The four `PCLaunch` `.manifest` files needed for Shipping builds (copy into `client\UE3\Development\Src\Launch\Resources`). |
| `NewServer/`, `Server/` | Server architecture (Balance, Login, Gate, Center, DB and Game servers), login and hop flows, build and deploy guides, coding standard, logging and movement/skill sync design. |
| `Chuan Yongzhen Duan Doc/` | Notes from a developer who got the source building: known merge problems (`Common` vs `Common1`), a change log, game flow write-ups (login, create role, enter game, shop), skill logic, config field translations and team packet captures. |
| `Client/` | UI texture optimisation material (PSD, Flash, slicing samples). |
| `kismet_bin_fmt.xlsx`, `GameObjects.vsd`, `google_cppguide.xml` | Kismet binary format, game object diagram and the Google C++ style guide. |

---
## Links and community

### Project Resources
- 🌐 [Legend Eternal Database](https://eternalmir.co.uk/) - by [DontReallyMind](https://www.lomcn.net/forum/members/dontreallymind.4351/)
- <img src="https://cdn.prod.website-files.com/6257adef93867e50d84d30e2/66e3d80db9971f10a9757c99_Symbol.svg" alt="Discord" width="20"/> [Discord](https://discord.gg/KahjsD7fhn)

### Official Resources

- 🌐 [Shanda Games - Legend Eternal Website](https://cq.web.sdo.com/)

### LOMCN Community

- 💬 [Development Section](https://www.lomcn.net/forum/forums/mir-3d-emulation.812/)
- 📚 [Tutorials](https://www.lomcn.net/forum/forums/mir-3d-tutorials.852/)
- 📦 [Releases](https://www.lomcn.net/forum/forums/mir-3d-releases.853/)
- 🐞 [Bug Reports](https://www.lomcn.net/forum/forums/mir-3d-bug-reports.813/)
- 🛠️ [Updates](https://www.lomcn.net/forum/forums/mir-3d-updates.814/)
- 📖 [Wiki](https://www.lomcn.net/wiki/index.php/Mir3DEmu/)

---

## Acknowledgements

- [DontReallyMind](https://www.lomcn.net/forum/members/dontreallymind.4351/)
- [CraZyEriK](https://www.lomcn.net/forum/members/crazyerik.9944/)
- [Armifer (ElAmO)](https://www.lomcn.net/forum/members/elamo.10165/)
- [Damian (CodePwr)](https://www.lomcn.net/forum/members/damian.1126/)
- [Jev](https://www.lomcn.net/forum/members/jev.29880/)
- [mir2pion](https://www.lomcn.net/forum/members/mir2pion.19657/)
- [Xander](https://www.lomcn.net/forum/members/xander.2473/)
- [Chriz](https://www.lomcn.net/forum/members/chriz.86/)

---

## Other projects

<div align="center">
  <img src="https://www.lomcn.net/forum/data/assets/logo/favicon2019_Xf.png" width="32" alt="LOMCN">
</div>

<table align="center" width="100%">

  <tr>
    <td width="48" align="center" valign="top">
      <a href="https://github.com/JevLOMCN/mir1/">
        <img src="https://raw.githubusercontent.com/JevLOMCN/mir4/main/Tools/icons/mir1.png" width="32" height="32">
      </a>
    </td>
    <td>
      <b>Mir 1</b> •
      <a href="https://github.com/JevLOMCN/mir1/">Project</a> •
      <a href="https://github.com/Suprcode/Carbon.Database">Database</a><br>
      Remake of ActozSoft's 1997 <i>The Legend Of Mir 1</i>
    </td>
  </tr>

  <tr>
    <td width="48" align="center" valign="top">
      <a href="https://github.com/Suprcode/Crystal">
        <img src="https://raw.githubusercontent.com/JevLOMCN/mir4/main/Tools/icons/mir2.png" width="32" height="32">
      </a>
    </td>
    <td>
      <b>Mir 2</b> •
      <a href="https://github.com/Suprcode/Crystal">Project</a> •
      <a href="https://github.com/Suprcode/Crystal.Database">Database</a> •
      <a href="https://github.com/Suprcode/Crystal.MapEditor">Map Editor</a><br>
      Remake of ActozSoft / Wemade Entertainment's 1999 <i>The Legend Of Mir 2</i>
    </td>
  </tr>

  <tr>
    <td width="48" align="center" valign="top">
      <a href="https://github.com/Suprcode/Zircon">
        <img src="https://raw.githubusercontent.com/JevLOMCN/mir4/main/Tools/icons/mir3.png" width="32" height="32">
      </a>
    </td>
    <td>
      <b>Mir 3</b> •
      <a href="https://github.com/Suprcode/Zircon">Project</a> •
      <a href="https://mirfiles.com/resources/mir3/zircon/Database.7z">Database</a> •
      <a href="https://www.lomcn.net/forum/threads/map-editor.109317/">Map Editor</a><br>
      Remake of Wemade Entertainment's 2003 <i>The Legend Of Mir 3</i>
    </td>
  </tr>

  <tr>
    <td width="48" align="center" valign="top">
      <a href="https://www.lomcn.net/forum/forums/woool-development-project-onyx.857/">
        <img src="https://raw.githubusercontent.com/JevLOMCN/mir4/main/Tools/icons/woool.png" width="32" height="32">
      </a>
    </td>
    <td>
      <b>WoOOL</b> •
      <a href="https://www.lomcn.net/forum/forums/woool-development-project-onyx.857/">Project</a> •
      <a href="https://www.lomcn.net/forum/threads/nmp-viewer-editor.114580">Map Editor</a><br>
      Remake of Shanda Games' (Shengqu Games) 2003 <i>The World Of Legend</i>
    </td>
  </tr>

  <tr>
    <td width="48" align="center" valign="top">
      <a href="https://github.com/mir-ethernity/mir-eternal">
        <img src="https://raw.githubusercontent.com/JevLOMCN/mir4/main/Tools/icons/mir3d.png" width="32" height="32">
      </a>
    </td>
    <td>
      <b>Mir 3D</b> •
      <a href="https://github.com/JevLOMCN/CQYH">Project</a><br> •
      Remake of Shanda Games' 2016 <i>Legend Eternal</i>
    </td>
  </tr>

  <tr>
    <td width="48" align="center" valign="top">
      <a href="https://github.com/JevLOMCN/mir4">
        <img src="https://raw.githubusercontent.com/JevLOMCN/mir4/main/Tools/icons/mir4.png" width="32" height="32">
      </a>
    </td>
    <td>
      <b>Mir 4</b> •
      <a href="https://github.com/JevLOMCN/mir4">Project</a><br>
      Remake of Wemade Entertainment's 2021 <i>Mir 4</i>
    </td>
  </tr>

  <tr>
    <td width="48" align="center" valign="top">
      <a href="https://mirfiles.co.uk/resources/mir2/users/Jev/Mir%205/Leaks/">
        <img src="https://raw.githubusercontent.com/JevLOMCN/mir4/main/Tools/icons/mir5.png" width="32" height="32">
      </a>
    </td>
    <td>
      <b>Mir 5</b> •
      <a href="https://github.com/JevLOMCN/DarkSteel">Project</a> •
      <a href="https://mirfiles.co.uk/resources/mir2/users/Jev/Mir%205/Leaks/">Leaked Files</a> •
      <a href="https://mirfiles.co.uk/resources/mir2/users/Jev/Mir%205/Leaks/Mir5%20Alpha%202.mkv">Gameplay Video (24m)</a><br>
      Remake of Wemade Entertainment's unreleased <i>Mir 5</i>
    </td>
  </tr>

</table>

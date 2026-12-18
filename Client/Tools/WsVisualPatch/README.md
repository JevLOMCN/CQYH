# 无双 1.05 妖师预览独立补丁

2026-11-29 新增 `SorcererAutomaticSkills=1`：补齐实际 WS `InitPlayerClassX` 只接受职业 0～5 的遗漏，为职业 6 创建原生通用自动技能对象。沿用原内挂勾选表、状态、耗蓝/冷却、命令队列及骑乘/手动优先保护。只合并新开关；不要用最小 INI 覆盖线上配置。`SorcererAutoSkillTests` 及既有回归通过，实际 GUI 自动施法待用户验收；部署及服务端铭文修复见 `Server/Tools/SorcererSync/AUTO_RUNE_FIX.md`。

2026-11-29 当前技能功能：`NativeManualSkillPriority=1` 启用原生／脚本两种入口的自动优先、手动等待、异步练功来源识别及实际下马后回放。持续攻击的替换请求不会每帧积压。服务端配套即时下马保留正常上马读条；完整实现、最终部署哈希及验证边界见 `Documentation/WS_MANUAL_SKILL_PRIORITY.md`。以下历史候选段落仅记录各阶段，不能据此判断当前部署状态。

构建：在本目录执行 `powershell -ExecutionPolicy Bypass -File .\Build.ps1`。需要 VS2022 Community x64 C++ 工具链。构建会运行隔离测试，不启动游戏。2026-11-27 已通过 39 项分支、标志位及启用/拒绝策略检查。

静态库是外部构建依赖，默认读取现有 `D:\TLCY\天龙传永\ImGui\Detours\x64\detours.lib`；可通过 `-DetoursLibrary` 指定相同哈希的本地库，不依赖被全局 gitignore 排除的 vendor 二进制文件。工具会先校验库哈希。

发布候选为 `build/ws_105_visual_patch.dll` 与 `build/ws_105_visual_patch.ini`，由保留原 dll1.dll 的 libogg 加载器在 loader lock 外调用导出 `WsVisualPatchStart`。复制到客户端 Binaries/Win64；由父任务统一部署。此工程未修改外部客户端。INI 缺失或 Enabled 不等于 1 时拒绝启用。改为 Enabled=0 并正常重启客户端可停用。

补丁仅处理职业 6 的创建与外观预览，绑定 Avatar_Player_14/15，对创建动画函数中职业 6 的局部分支使用 SO- 前缀，并刷新外观页 SelectModel 待机。没有写全局职业值，没有网络/插件玩法，未替换 dll1.dll、Shipping 或 UnrealScript 包。动画/模型方法来自用户提供的 SorcererCreatePatch.cpp，所有地址已对照当前 Shipping 指令核对。

目标仅限 SHA256 `148c90fd0ab21c001f043a1fad9ecc493ad28f6c44fc1eae76374f86cb7744bb` 的 MMOGame-Win64-Shipping.exe，PE AMD64、TimeDateStamp 0x65098c6b、SizeOfImage 0x35cb000。启动同时验证文件哈希、内存指令签名和 WA- 常量。已有未知跳转/不同版本会拒绝，日志位于同目录 ws_105_visual_patch.log。创建、外观及局部分支三处挂钩在同一 Detours 事务提交，覆盖冲突及事务失败会拒绝；模块成功后固定到进程退出。此处不能用未实际启动的测试宣称游戏内动画已修复：最终需管理员登录器正常进入创建角色，选择男女妖师并切换外观/角色列表，观察日志与模型动画。

静态证据：TargetProfile.h 保存目标指令签名；D:/1.05/client-sorcerer-patch/binary-source-map.json 保存 PE 映射与哈希。RVA 0xF844BD 是 7 字节 LEA，前面五次 DEC 的默认分支中 EDX=1 只对应原职业 6；独立 34 字节 thunk 保持标志位并返回原函数。隔离测试验证职业 -1..9，仅 6 使用 SO-，其余 WA-，并验证 WA 常量没有变化。测试还验证真实 DLL 在缺省禁用及错误进程中拒绝安装。

依赖：Microsoft Detours 4.0.1 头文件和 x64 静态库来自用户现有 D:/TLCY/天龙传永/ImGui/Detours；本地库 SHA256 `8fe9c4c0d11f4c04d60c985d692292031e0e8f53c8de050ace204d8284c40a2a`。MIT 许可证随 vendor/Detours/LICENSE.md 保留，核对来源 https://github.com/microsoft/Detours/blob/v4.0.1/LICENSE.md 。另链接 Windows SDK bcrypt 系统库用于校验 SHA256。

发布实测修订：原 dll1.dll 已占用 SelectPreview，现默认禁用并略过此可选签名检查，保留原选角/时装挂接，不覆盖或链接未知 JMP。其余必需检查仍严格；已有角色列表预览继续由原 dll1 负责。修订候选 SHA256 5FEC68976C85E43275C94F7793F90F873A1FFE1BB73C2BA0B05D3D78D65F153B，39 项隔离检查通过。

新增可选妖师普通技能选择器修复：`[VisualPatch] SorcererNormalAttack=1`。缺省0，不随预览补丁自动启用。唯一sidecar复用既有Detours事务，不引入第二加载器、技能对象或.u替换。先调用实际原主攻击getter，任何原非空结果原样保留；仅原null且真实owner职业6，从原MySkillManager查找已学3200，再调用原ability的mana/usability检查，成功才返回已有ability。没有写职业、改技能表、自动学习、扣蓝绕过、直接发攻击包或服务端判定修改。切场景读取失败返回原null，诊断有界。

额外4函数前导签名和整Shipping SHA256/PE共同检查；其他DLL已占用选择器或签名不符则明确拒绝该可选hook，保留既有视觉/MP功能。发布须保留当前INI中的SorcererMpGlobe、HudDiagnostics、PacketDiagnostics等选项，只合并新开关；不要以build最小INI覆盖用户现配置。2026-11-27候选109项纯策略/原结果保留/职业隔离/未学拒绝/mana拒绝/thunk及foreign-host拒绝测试通过，未启动游戏。Shift调用路径尚需对应静态证据和用户正常游戏验收，未证实前仅stage不启用。

当前普通攻击候选唯一挂接Mir2Attack::GetPrimaryAbility RVA0x11C2810；原低层0x11C30C0不可覆盖class6未初始化AttackClassX的提前退出，因此不挂接低层、不叠两层。owner严格复用InitPlayerClassX的Facade main-player getter0x10F8D30(global0x3056FD0)，绝不把上层self+0x9C误当actor。候选SHA256 0B0DF48C35FD2C028E2A542B8A590659963990D2A23719562CF9D474A107000D已冻结，109项测试通过。Shift入口实际xref仍由独立审计补齐后启用，当前默认不开新flag。

无输入空挥修订：旧全局getter会在ClearDesireAbility/reset查询中填能力，现fallback必须位于真实NativeOnLeftMouseKey按下作用域且caller恰为RVA11A60AB；release/reset/导航/idle查询不补值。使用typed引擎输入，不读取OS Shift，原命令负责Shift/免Shift/目标验证。最终candidate AE7AF0B164DBC54432C34A649C4C8004C33162B87951A2759FCFB2B91CE41DB7、122项隔离测试（含AMD64 tailcall ReturnAddress验证）通过，待用户退出后由根统一发布。

用户验证旧press-only版仍无法停止，未通过。当前paired-release修订仅给同一次真实press的匹配release返回同一当前已学ability以执行原生取消，释放不因已耗MP而失败；reset/idle仍不补。135项隔离测试通过，待根统一实机发布验证，不能声称已完全恢复。见compat-audit-20261127/ws-normal-paired-release-fix.md。

统一候选BB41D1D4119A989CCC8336FFC6B0363E2F1ADE425B6B8EB29362833B9707DFA0，3356项隔离检查通过。独立开关SorcererAttributePanel开启严格数值schema late修复+原listener/formatted日志，HitDiagnostics开启有界97/lookup/effect只读标量诊断，SorcererHandbook开启精确token→local1024且真实array7/旧六保持/rows48准入后才揭示的完整图鉴候选；不再使用被撤回的单branch22方案。完整风险和实机验收见compat-audit-20261127/ws-unified-sidecar-candidate.md。所有新功能默认0，仅根统一发布并精准合并INI；不要用build最小INI覆盖live。

## 2026-12-02 偶发初始化87与妖师蓝球/属性缺失

用户现场客户端PID19784加载sidecar返回87，整笔安装中止，未走到MP globe/attribute启用；此前PID9320成功。已确认本次故障是补丁初始化失败，旧日志缺阶段，尚不能把线程退出竞态认定为唯一根因。新增PatchThread.h核验线程归属并跳过失效快照及已终止线程；真实权限/更新错误继续拒绝安装。新增open/update/commit失败阶段日志。PatchThreadTests覆盖实际存活/终止/消失线程，完整Build.ps1既有隔离测试通过。候选B24AB685B280EEA7FC3D7DF26F5F3CDAAAB7CFE3E1B86B90F31499C00BB11D96，仅DLL，保留用户INI。发布D:/1.05/releases/Client-Sorcerer-Display-Fix-20261202；未替换正在运行客户端，GUI=false，待用户重启验收。不改服务端/角色数据/Shipping。

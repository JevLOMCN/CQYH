## 2026-12-13 v133 幻翼待打开回调已替换本地，仅客户端更新

用户明确反馈v129幻翼面板仍打不开；不能把v129功能位修正视为面板已通过。现已备份替换本地登录器，136项累计安装文件SHA一致；GS **20004**、Gate **14796**、Manage **12916** 均保持v129原PID、READY，**本次未重启服务端**。分支codex/ws-sync-105/HEAD 79246293e保留，本轮未执行Git提交、未动远程或直接编辑玩家数据。交接compat-audit-20261213/v133-wing-pending-open/CURRENT_RUNTIME_HANDOFF.json；4项维护输入备份同步D:/login-dotnet8；Client/Patches/WS-20261213-WingPendingV133保留源码/组件快照。

新版日志已证明完整状态收到且open持续1，仍连续发296；真正漏支是相同snapshot的去重提前return，漏掉已发请求的待打开完成。原生C95640在发296后置primary+1C=1；已注册的1AA回调经secondary+8读取同字节，正常Widget打开/刷新后自行清除。补丁对真实签名完整回复，在stateChanged或实际pending时只投一次既有原生1AA；无pending/无变化继续幂等。新增三处真实机器字节守卫及pending/nativeOpenQueued队列日志，未直接开窗、未手写pending、未造请求/拥有记录，不依赖未追明的RoleVariable事件中间桥。

登录器40件内置文件只有Native改变，Runtime及其他39件内容保持，包括Config/UI PAK、所有已有玩法协议和v129优秀洗炼。仅必要生产Native/Main构建、ZIP内容和安装完整性、服务READY检查；没有新WS/GUI/业务测试。用户重新登录首次不换图，从F10、顶部菜单或Ctrl+W验收；不能先写画面已修复。

用户最新明确：Root专注幻翼，**无双之力由子任务实装**。items_events_finish主导WP/战技/明悟/升级/保存和协议，v96_integrate负责古往今NPC/2006→2008解锁任务/材料配方及来源。已找到当前wushuang/mingwu/wushuang_skill_upgrade表和真实406/407/408消费者，仍在独立实装，尚未部署；不把UI哨兵1000或学习点58当玩法规则。


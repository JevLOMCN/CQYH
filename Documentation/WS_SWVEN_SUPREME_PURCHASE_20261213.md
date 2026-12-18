# 新版玛法至尊购买（v62 候选）

本轮修复确认按钮已发送的真实新版 C2S 622 四字节请求缺少适配；不是首次点击应直接扣款，也不是寄售 614/615 请求。Shipping `MMOUIMonthlyCard::ConfirmRechargeMonthly`（RVA EA4000）在用户确认后调用 CF7370，构造 `{622, CardType, count}`，经 CA5120 发送。实际日志曾明确记录 `unsupported new C2S opcode=622 bytes=4`。

新增 `SwvenPrivilegeCodec` 将 `{622,10,1}` 投影为真实旧请求 `{613,7,1}`；现有 Gate 解为 Native511/sub613 进入 `OnWsPrivilege`。不新增 Native 购买 hook、不使用私有912、不修改 Gate。其他类型传无效类型，由 GS 显式拒绝；count 必须为1。

默认与控制台价格为288元宝，钱包实际扣款28800；价格仍由服务端可调配置决定。7天购买和续期保留已有至尊7的保存格式、权益、开始时间、签到位。正常扣款、SetTitleExpiry(147)、特权同步、钱包657同步和正常保存后给实际截止时间回执；不足及配置错误明确反馈且不扣款。

客户端 `monthlyCard` 仅 TypeEnum9 至尊 Enable=1；其他tiers保留行但隐藏。单价UI288、`monthly_card` CardType10成本28800/7天原已一致。默认菜单仅一个 MonthlyCard；help内 RechargeMonthly 是帮助映射，未作为假定重复购买入口删除。实际所有菜单入口仍待GUI验收。

独立交付目录：`D:/1.05/compat-audit-20261213/v62-privilege`。完整哈希与产物见 `PRIVILEGE_CANDIDATE_MANIFEST.json`，配置逐成员证据见 `CONFIG_CANDIDATE_MANIFEST.json`。运行时对象固定 SHA256 F019C0B03BE14653EF3090AE513C34B8405918F0739A1F6C8CE41A718FD3E013；handler对象固定1AE5426369E6EDBE3E6CC9476CC0F3EFAB68B7E3A85F9DB7E7376F72317F158F。根任务统一链接/部署，本子任务未操作正式玩家或远程。

已通过：实际生产 Buy 提取43项、Gate实际解码26项、实际Codec65547项、控制台13项探针、官方控制台xUnit21项。Console Release构建与win-x64自包含单EXE发布通过。`probe-buy.py` 只建立自己的临时账号角色，经过实际C# Codec后联机Gate验证不足、购买、续期、正常保存重进；在本交付时尚未执行，需统一v62部署并price=288/days=7后运行。该协议探针不等于新版GUI验收。

仍未修复的独立显示问题：原生面板 EA4CF3 固定 start+30天格式化日期，续期也不按真实expire展示。不能改start欺骗签到，也不能简单改30为7（控制台可调days且续期不变start）。title147 已自然同步，但 Gate 将剩余秒整除60为分钟，不能无损重建绝对截止epoch。v63独立到期显示候选继续定位；v62真实7天权益/称号及成功回执成立，不据此宣称面板日期已修复。

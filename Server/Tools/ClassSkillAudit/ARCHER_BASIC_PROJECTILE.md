# 基础射击弹道修复（2026-11-30）

分支codex/ws-sync-105，HEAD3e246654。用户实际画面反馈：箭矢沿角色朝向飞走，目标仍有打击和伤害。

根因：此前简化射击链时，2041三变体及2059只在OnExCast1生成真实目标子弹，OnCast为空。旧版真实WS证据archer-projectile-before-20261130.json显示2041的95目标数1，正式96目标数0，仍有97伤害。客户端AbilityProcessor::OnRecvCast在正式目标数0时调用PushBullet(TargetActor=NULL)，其Actor目标型弹道退回朝向射线。原生DoEffect先清子弹列表，再执行OnCast，早先额外阶段列表不能自动留到正式发射。

修正仅四行各三字段：OnCast=101（现有锁定目标检查79→CreateBullet5），OnExCast1=0，ExCastTime1=0，避免两阶段重复伤害。保留准备时间、速度、武器/箭消耗、命中、防御、原伤害修饰器及其他职业。没有改客户端文件。候选生成器stage_archer_basic_projectile.py；repo和独立runtime配置均落盘，MDF18553原记录未动。

正常保存停服部署archer-basic-projectile-candidate，READY GS11808/Gate14020。部署清单位于审计根archer-basic-projectile-candidate-deployment.json，保留装备新槽兼容二进制。原首轮初级2059未学习而返回1284的证据保留，补正常学习后复验。

最终真实WS证据：archer-projectile-final-r0/r1/r2-20261130.json。2041无铭文/伏虎/清心与2059全部正式96恰好一个正确目标，97各一次实际负伤害（-20/-28/-22/-8），无业务错误，连接正常退出。飞行延时以原生距离/速度回包为准，0时客户端保留原0.15秒默认飞行逻辑。测试使用自建角色1201..1203及自建怪，未修改真实玩家。

gui_verified=false：未用画面宣称观察到箭矢命中；用户可直接登录确认画面，客户端无本次新增文件或重启要求。战士仍有边界补验，不因本修复把战士标为全部通过。

后续战士多列扫描二进制正常部署后，当前实例GS21492/Gate17048，GS038A602E030382C462A3387C2CCD04F5580C43A09084E4CE2F6244771D248937；基础射击runtime spell SHA256为1CFD4D53D33401D9AFF091B28AA628F21335AAAE70FA152EBC26DE48AE9CE8C0保持。汇总archer-basic-projectile-acceptance-20261130.json再次核对四行repo/runtime字段一致。已同步安装skill的弹道阶段/多列扫描经验，官方quick_validate通过。

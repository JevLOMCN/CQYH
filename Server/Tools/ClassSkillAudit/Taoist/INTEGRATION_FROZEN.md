# 道士集成冻结确认

已响应协调记录16:00冻结请求。下列源和全部公共接入补丁从本确认起保持不变，直到协调记录明确解除冻结；独立数据生成器、探针与文档可继续。未获得共享构建、部署或WS窗口。

- D:\1.05\1.05CQYH\CQYH\Server\NewServer\inc\gameworld\taoist_skills.h SHA256 91cf0feff78ec040f9cf26fdaff665c0f80984ef88eb8d6cfa4f205000508c78
- D:\1.05\1.05CQYH\CQYH\Server\NewServer\src\gameworld\object\taoist_skills.cpp SHA256 7ca0fd405fdf196ac6fcd19918edd9766dc158b19710f5b4e3291da8bf6e2d24
- D:\1.05\1.05CQYH\CQYH\Server\Tools\ClassSkillAudit\Taoist\PUBLIC_INTEGRATION.patch SHA256 c38e2e06ab963d14f0dc216769e8c81f0ac1ca2569f9cc43b9aadeeeb07e1108
- D:\1.05\1.05CQYH\CQYH\Server\Tools\ClassSkillAudit\Taoist\PUBLIC_MOON_INTEGRATION.patch SHA256 fe2f5f4bebb832f9cf282917aa7d5778771a4611b1aebaa12d03af9c277a0786
- D:\1.05\1.05CQYH\CQYH\Server\Tools\ClassSkillAudit\Taoist\PUBLIC_SHIELD_INTEGRATION.patch SHA256 71028104b13af72a7ed89e8d49ed0767e24894e698a90ee6c7d4f0d4cc545091
- D:\1.05\1.05CQYH\CQYH\Server\Tools\ClassSkillAudit\Taoist\PUBLIC_STRENGTHEN_INTEGRATION.patch SHA256 6345c391d68606115ffdb3db2426c2926bdc3e2e911c902f99e1288082b23a74
- D:\1.05\1.05CQYH\CQYH\Server\Tools\ClassSkillAudit\Taoist\PUBLIC_SWITCH_INTEGRATION.patch SHA256 6a1dbdc5571615c5677d0ae25f1a705edfa37d3fc3fd7f20c04c9a8d6d4a33c5

首批仅PUBLIC_INTEGRATION.patch接3019及CMake；core含3019/3020/3021/3028/30280，按最新runtime重生成。其他补丁分批审阅：SHIELD、MOON、STRENGTHEN、SWITCH；共享头和伤害钩子只合一次，Moon伤害后效果依赖STRENGTHEN中的AfterDamage钩子。

边界：幻灵换位/灵体外观未完，月灵寿命/额外HP及部分强化参数为明确重建，余毒量公式未恢复；其他根/铭文仍有TAOIST逐项待办。全部未部署、未WS验收，gui_verified=false。来源基线已变，不能覆盖旧完整MDF。

用户现已明确“移交道士，直接集成验收”，协调文件已记录本聊天独占公共集成与运行服窗口。以上为集成前身份快照；道士源与自有补丁冻结解除，可为真实验收继续修正，法师源冻结保持。后续实际部署身份以新的deployment/evidence清单为准。

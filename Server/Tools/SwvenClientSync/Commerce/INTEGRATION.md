# 主任务接入点

不直接写入Runtime，待v27紧急旧功能发布完成后统一接入本模块。

`SwvenGameplayCodec.TryDown`在Fixed表查找前：

```csharp
if (SwvenCommerceCodec.TryDown(b, out result, out reason)) return true;
```

`TryUpWire`验证当前帧边界、解XOR得到clear后，在公共switch前：

```csharp
if (SwvenCommerceCodec.TryUpClear(clear, out result, out meaning)) {
    for (int i=4;i<result.Length;i++) result[i]^=129;
    return true;
}
```

Gate主路由908按变长帧交`DecodeCommerceInbound`；908由此模块构造，不要添加到当前Shipping上行原始长度表冒充原生包。根任务已经加入ClientPacketSize(908)=0，仍需实际检查Decode路由及Commerce开关打开。

新增3项MS_SQL枚举后，必须重编manageserver.cpp，否则该对象仍用旧msqlTotal，SQL新分支无法注册。GS item_bag必须重编以包含inline渠道0x41/0x42；保留root v25的ws_privilege_runtime及现有F12/礼包对象。全量链接由root独占构建窗口执行。

用户已确认珍宝阁=P键商城。NPC9677商店组缺口独立记录，不增加没有权威售价的其他专用商店。

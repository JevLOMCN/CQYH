# 新客户端排行榜接入

1. 将同目录 `SwvenRankingCodec.cs` 加入 `D:\login-dotnet8\SwvenAdapter\Runtime`（项目默认包含源码）。
2. 在 `SwvenGameplayCodec.TryDown` 的 `if(Fixed.TryGetValue...` 之前插入：

```cs
if(SwvenRankingCodec.TryDown(b,out result,out reason))return true;
```

3. 在 `SwvenGameplayCodec.TryUpWire` 解完 `clear` 的 XOR129 后、原 `ushort target=op` 前插入：

```cs
if(SwvenRankingCodec.TryUpClear(clear,out var ranking,out meaning)){
    result=ranking;for(int i=4;i<result.Length;i++)result[i]^=129;return true;
}
```

4. Gate `ClientPacketSize` 为入站私有904注册固定10字节，原路进入 `rank_codec::Decode`。在 `OwnedLoginBridge` 下行 `length=opcode switch{...}` 加 `905=>70`，这是当前已确认私有身份帧的真实边界；旧604/513大小及压缩后端表不改。现有 `rank_codec::Encode` 已处理WS envelope850子消息905；其经过commerce不支持分支后必须继续调用rank codec，不能丢弃未知commerce子消息。
5. 构建MS `message_handler_client.cpp`，此文件只在 `DoQueryRanklist` 加入 `ranklist/ws_current_rank_query.inc`。无公共协议结构体/Role ABI改动。Gate `ws_rank_protocol.h` 与公共 `ws_rank_policy.h` 改动需重新编译实际引用对象。根任务统一构建/链接/部署，子任务不碰服务生命周期。

原生513的70字节在偏移66新增真实GuildID：新排名查询直接从当前有效行会对象产生，经过私有905投影；旧身份消息只能补0表示原消息未提供，不能伪造行会ID。新排行数据不从参考服或第三方抓包复制玩家记录。

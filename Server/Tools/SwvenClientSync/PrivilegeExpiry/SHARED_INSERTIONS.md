# v63 独立精确到期显示候选

不覆盖v62对象、Config、共享Native或Runtime。将本目录两个header/一个C#helper复制到相应构建include路径后，由root整合以下短调用。新增752已经root确认本服未占用。

## GS（后续单独重编handler）

在 `ws_privilege_handler.cpp` include `PrivilegeExpirySnapshot.h`。`DoPrivilegeSync` 保留现有 ExpireIfNeeded、Describe、322内容与发送顺序。把最终直接return SendToUser改为：

```cpp
 const BOOL sent=m_poNotifier->SendToUser(role->GetSessionID(),reinterpret_cast<PACKET_BUFFER*>(p),size);
 if(!sent)return FALSE;
 const auto& s=role->GetWsPrivilege().State();
 const auto expiry=privilege_expiry::Encode(role->GetObjID(),now,s.Current(),s.Start(),s.Expire(),s.PreviousExpire());
 privilege_expiry::View checked;
 if(!privilege_expiry::Parse(expiry,checked))return FALSE;
 return DoWsAppearance(role,752,reinterpret_cast<const char*>(expiry.data()),UINT32(expiry.size()),FALSE);
```

这只发送事实快照，不变更start、expire或签到状态；购买/续期/在线到期沿既有Sync调用。初次登录至尊会在rsPlaying Tick发Sync，新无权益角色不需要额外购买态。

## Gate

`ws_appearance_protocol.cpp` include同一 `PrivilegeExpirySnapshot.h`，在 `EncodeAppearanceCarrier` target743分支前追加：

```cpp
 else if(target==752){privilege_expiry::View value;valid=privilege_expiry::Parse(body,value);}
```

仍为原生511/907/752→WS907/752，固定body24字节，拒绝非法role、type、reserved、时间。不要把它加到新客户端普通消息长度表；Runtime消费后使用现有signed12安全下行。

## Runtime

新增 `CanonicalPrivilegeExpiryEnvelope.cs`。在 `OwnedLoginBridge` 下行的 canonicalScene/CanonicalEliteEnvelope 分支之前插入：

```csharp
 }else if(canonicalScene&&CanonicalPrivilegeExpiryEnvelope.TryEncode(decoded,selectedRole,selectionEpoch,out var privilegeExpiryEnvelope)){
  await destination.WriteAsync(codec.SignFrame(12,privilegeExpiryEnvelope),lifetime.Token);
```

不改变322→325或任何F10异步/其他既有分支。OWNPRIV1的role/epoch由已接受selection生成，body内role必须与其相同。

## Native

添加 `OwnedPrivilegeExpiry.h`、`PrivilegeExpirySnapshot.h`，include前者。仅在现有signed12签名已验证解出clear后、其它envelope分发旁调用：

```cpp
 if(owned_privilege_expiry::Handle(image,self,clear,output))return 1; // 按宿主原有handled返回值
```

在真正own游戏线程上既有场景消息入口调用 `owned_privilege_expiry::Refresh(image)`；函数一秒最多一次，缓存反射字段及活体UI后不重复扫描GObjects。未找到UI时保留权威值，后续入口再尝试。不要加全局计时器或ProcessEvent hook。在现有 `owned_scene_bridge::OnSavedReturn(image)` 清空Session前调用 `owned_privilege_expiry::Retire(image)`，恢复仍存活且仍持有本组件文字的实例。失败不得阻止原有返回流程，写诊断即可。

UI必须唯一且为精确MMOUIMonthlyCard/vtable1E96840、所属movie别名一致。反射 `UI_TEXT_EXPIRATIONDATE` 必须为StrProperty/offset1A8/size16/dim1。每次写前验证活体/身份/内存与原文，使用实证82150分配、821E0释放；Native重入更新只使用EA4BF0真实方法。原文备份，过期或换角恢复，销毁对象不写。不能在网络工作线程调用。宿主可沿原有异常隔离包装Handle/Refresh/Retire。

## 验证与未验收范围

build-checks.cmd 已通过322项body/字面格式检查及完整Native header编译。真实formatter路径：EA4BF0→6BA20/4AB90→E0510→12E4F0（与_vsnwprintf_s五参数ABI一致），无百分号字面串正常忽略额外日期整型参数；不改原生GFx data。Native Update调用只在文字变更一次发生。

此候选尚未合入/联机/GUI验收。实际反射offset、localization原文、男女/角色切换/新UI实例/到期/不同配置days需在本地真实新客户端确认；遇不一致应拒绝投影并保留原有UI，不能声称到期显示已修好。此时服务端真实expire与v62成功回执仍有效。

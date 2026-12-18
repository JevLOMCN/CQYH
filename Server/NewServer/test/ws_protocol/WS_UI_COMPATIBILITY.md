# WS HUD compatibility scope

This change only translates proven packet layouts. It does not replace the WS
UI resources or change the native seven-class model. The requested dragon-guard,
talent, wing and fashion compatibility remains in scope for subsequent native
implementation; this first leaf change only covers the proven basic HUD packets.

## Implemented leaf codec

| Direction | Native | WS | Validated layout |
|---|---:|---:|---|
| S2C | 181 | 185 | frozen: layout matches but role-variable IDs unproven |
| S2C | 182 | 186 | fixed 514 bytes, 128 client uint32 settings |
| S2C | 183 | 187 | frozen: namespace/index/referID semantics unproven |
| S2C | 99 | 100 | 7 bytes: slot, spell, rune, level; active slot remap |
| C2S | 38 | 39 | 5 bytes: slot, spell; active slot remap |
| C2S | 98 | 137 | upload -> multiple native 7-byte variable updates |
| C2S | 30 | 31 | focus target, uint32 object ID |
| C2S | 32 | 33 | toggle skill, ushort spell ID |
| C2S | 33 | 34 | cast16B: spell, serial, target, ushort X/Y/Z |

Cast byte5 is not read by the reference C# handler. It is set to zero when
constructing native `byRotateToTarget`, instead of introducing behavior from an
unspecified byte. Spell IDs must be nonzero and exact packet sizes are checked.

Both181 and183 are now deliberately Unsupported after shape validation. The
reference `角色变量.cs` is an activity-specific enum (187/213/216/218/220/232,
692/693/694/803/849/850,706..708,865), not a definition that proves parity with
native Lua variables. A future allowlist must establish meaning, not just ID.

137 has a normal four-byte variable packet header. The reference byte-array
reader seeks offset 2, reads the ushort length, then reads `length-4` bytes.
Each body record is exactly one byte index and a little-endian uint32. Reject
empty/truncated/misaligned uploads, duplicate indices, indices >=128 and more
than128 records before emitting any mutation. Never interpret WS98 as native98:
WS98 is a warehouse-lock request with a different layout and purpose.

Reference `玩家实例.CQYH会员.cs` reserves client slots121 and122 for membership;
these are cleared on186 output and skipped on137 input. An upload containing
only reserved slots is Unsupported. Client indices0..120 and123..127 otherwise
retain their exact stored bytes; no reference plugin business values are
injected. The reference's200+ extension values are never emitted in186.

Native active slots5..16 map to WS8..19. The reference accepts movable skills
only in WS8..31. Slots20..31 require additional native state/persistence; this
patch intentionally returns Unsupported there. Native passive2..4 must not be
blindly copied into WS slots: the reference assigns special skills to WS4..7.
`UiActiveSlotToWs/Native` expose the proven mapping for the initial packet19.

## Why these packets matter

Reference `地图类/玩家实例.cs` login sends spellbook18, skill positions19,
role variables185 and client settings186. The original WS Gate adapter dropped
181/182/183 and all UI inbound messages. Native client source
`MMOClientVariableManager::SyncClientVariables` explicitly applies UI config,
restores key bindings and refreshes action-bar item positions from this block.
Without186, restoring these server-side values never occurs. The persisted
variable bytes are preserved; a later client version may interpret individual
indices differently, so this is not proof that all settings have identical
semantics across client builds. Real UI testing remains necessary.

## Local UI versus server business

Native `MMOUIMenuBar.uc::InitOnce` loads `GamePlayDataManager.MenuInfoList` and
`RightMenuInfoList` from local config. C++ `ClickMenuChild` opens the configured
PanelName/TabName locally. `PlayerLevelChange` checks RequireLevel and system
activation. Accordingly, an absent menu or a basic panel that never opens is
not automatically solved by a server request ACK. Check the WS local menu
configuration, valid panel names, current level, activation state and the
login clientOptions separately. Do not indiscriminately set every option bit.

The source1.05 `MMOUISkillBar.uc` declares12 displayed action slots. The WS
reference holds32 skill positions, including24 movable skill positions.
Adding rows is a client/UI capability and server slot-state task; this leaf
module does not claim to add the missing rows by sending a zero-filled list.

## Explicit remaining gaps

* Native27 is SYNC_SPIRIT; WS27 is wing-list data. Same ID is not compatibility.
  Native WING_INFO293/13B has real level, ownership mask and equipped ID state;
  C2G_WING_OP198/10B calls the real upgrade/item-cost/attribute implementation.
  Role variables2046/2047 persist level/ownership. The reference WS27 list and
  clone-panel configuration require real owned-ID and action mappings before
  advertising full compatibility.
* Reference dragon-guard323 and talent360/361 are supplied by its extensions.
  No synthetic success packets or empty inventories are emitted here.
* Fashion, full24 active skill positions, cooldown updates and subsystem action
  requests still need individual source-to-source comparisons. Opening a panel
  does not prove its operations work. Existing mounts are untouched.
* `CRole` and transformed-role slots are fixed arrays `[qssSlotCount]`, while
  per-spell `CSpellSet::m_nEquipSlot` is an integer. The latter does not make
  extension safe: range checks, `satBindSlot` bit masks, sync and restoration
  also depend on qssSlotCount. Extending WS20..31 needs a persistence and skill
  binding migration review, without reusing unproven client-variable indices.
* HP/MP, appearance, initial spellbook and movement are owned by the main codec
  and other changes, not this leaf module.

## Validation

Standalone `test_ws_ui_protocol.cpp` builds with VS2022 C++20 `/W4 /WX` and
checks field bytes, signed-value bit preservation, all12 active-slot roundtrips,
128-entry upload boundary, malformed lengths, duplicate/out-of-range indices,
and rejection of warehouse-lock/spirit ID collisions. No deployment or service
restart was performed by this subtask.

Reference files are under `D:/TLCY/天龙传永/天龙游戏服务器/游戏服务器/游戏服务器`:
`网络类/同步客户变量.cs`, `同步角色变量.cs`, `同步补充变量.cs`,
`角色装备技能.cs`, `角色拖动技能.cs`, `上传游戏设置.cs`, `游戏封包.cs`;
`地图类/玩家实例.cs::玩家更改设置/玩家拖动技能/快捷栏位描述`.
Native wire sizes come from `Server/Common/message/external_message_size.cpp`
and packed definitions in `g2c_message.h/c2g_message.h`; active slots from
`Server/Common/define/spell_def.h`.

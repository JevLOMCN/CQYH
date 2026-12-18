# Ordinary attack: real request and result chain

The WS client uses its existing skill system for ordinary attacks. This adapter
does not add skills, select targets, calculate damage, or bypass PK/range/state
checks. A missing response chain can leave the client waiting even when native
CastSpell accepted a request.

## Shipping producer evidence

Current executable `MMOGame-Win64-Shipping.exe` at
`D:/WSCY/CQYH_无双/CQYH_无双/Binaries/Win64`:

* Wide log string `Send_RequestUseAbility_Ex` binds procedure
  `0x140D593A0..0x140D595EE` through its RIP reference0x140D5941F.
* `0x140D59503` loads0x22, and0x140D59508 writes it into the packet header:
  decimal34. Spell ID is written at+2, serial at+4, rotate byte at+5, target at+6,
  and three ushort coordinates at+10/+12/+14. Send call0x140D595D1 uses16 bytes.
* This confirms the existing WS34 -> native33 route. WS32 is the reference's
  reserved safe-zone notification, not a force-attack packet.

Source corroboration: client `message_handler_Combat.cpp::Send_RequestUseAbility_Ex`,
`Mir2Attack.cpp::AttackClassGeneric::GetPrimaryAbility` and
reference `网络类/角色释放技能.cs`, `客户网络.cs::处理封包(角色释放技能)`.
The source is corroboration, not a substitute for the Shipping producer above.

Native `CCliMessageHandler::OnCastSpellEx` looks up the actual learned spell,
handles cancellation/cache rules, finds the real target and calls
`CRole::CastSpell`. All validation remains there. The compatibility layer is
only the packet boundary.

## Missing outbound lifecycle

| Native | WS | Bytes and meaning |
|---:|---:|---|
|92|93|10 precast: caster, spell, level, rune|
|93|94|25 prepare: target/XYZ, speed factors, serial|
|94|95|16+8*n extended cast: count and real target results|
|95|96|15+8*n normal cast: count and real target results|
|96|97|28 hit effect: actual signed damage, parry, stiff time, flags|
|97|98|13 interruption|
|98|99|5 actual cast-over: spell, serial|

The reference `服务器编号表.cs` names all seven messages. Its concrete producers
`开始释放技能`, `触发技能扩展`, `触发技能正常`, `触发命中特效`,
`技能释放中断`, `技能释放完成` and `命中详情.命中描述` establish fields and
target record order. Native packed definitions are in `g2c_message.h`, and real
packet producers in `gameworld/message/spell_handler.cpp`.

Cast-over99 matters for repeating ordinary attacks: the client combat handler
calls `Mir2Attack::SendUseAbility` and `OnMainRoleEndAbility` on this message.
The adapter only forwards a real native cast-over; it never synthesizes one.

## Result flag semantics

Native `SPELL_FLAG_BITS` defines critical at bit0 and normal at bit5. Reference
`技能命中反馈` defines critical at bit10 and normal as0. Thus a body-wide copy
would mislabel critical as blood and normal as recoil. The leaf maps these two
named meanings and retains the shared block/dodge/parry/miss/immune/death/empty
effect bits. It does not invent WS-only blood/recoil/shield bits. Unknown native
bits fail Unsupported. Delay, stiff time, damage signs and magnitudes stay exact.

This flag mapping is established from the supplied native/reference definitions;
real Shipping damage presentation remains a runtime verification item. Damage
authority and permission checks are unaffected.

## Native ordinary-attack ownership

Live `commonconfig/script/create_role/main.lua` teaches and equips normal attacks
using the existing `qssNormalAtk` slot. Examples: warrior1030, mage2530,
rogue1530, lancer1200, sorcerer3200. The adapter does not alter the seven-class
creation script or fake a missing skillbook entry. Verify each tested role's real
spellbook18 rather than assuming a previously created role has the current defaults.

## Integration and checks

Add `ws_combat_protocol.cpp` to Gate's sources and delegate outbound unsupported
messages to `EncodeCombatOutbound`. It includes the existing Result type and has
no transport or SQL dependencies. Do not route client packet32 into this module.

`test_ws_combat_protocol.cpp` builds and runs independently with VS2022 C++20
`/W4 /WX`. It checks fixed sizes,0/1/255-target boundaries, count/length agreement,
named flag mapping and unknown-bit rejection, unchanged target/delay bytes and
signed damage preservation. Runtime tests still need a temporary owned account,
real learned ordinary attack, accepted/rejected target validation, and observed
94/96/97/99 messages. A codec test alone does not prove client animations or combat.


## Live owned-account regression (2026-11-27)

`server-runtime-ws/probe_ws_combat.py --run` uses the actual account ticket flow,
creates a random dedicated account/role, derives the normal attack from real
WS19 slot0 and verifies ownership against WS18. It queries real visible NPCs via
C2S19 and moves using PHX-tested cells. Run17 encodes Y,X (walk18 is X,Y); this
is a producer layout, not an interchangeable coordinate pair. Cleanup restricts
SQL operations to that exact random account and role. It does not edit actual
players, statistics, faction relationships, spawn monsters or use GM commands.

First live tests verified repeated real94/96/99 completion for warrior1030 and
mage2530. Both tests originally remained outside melee range, with96 target count0,
so those results prove cast completion but **do not prove damage**. Real97 damage
and actual target HP decrease are separate required assertions; the probe reports
failure until both are seen. GUI input, forced-attack hotkey and animations also
remain separate acceptance checks.

At actual one-cell adjacency to9618, two real attacks each produced
94/95/97/96/99. The97 signed parameter was-1: native
`spell_bullet.cpp` assigns `m_nParam1=m_nTargetHpChangeValue`, so this is a
negative HP delta, not an invalid damage sign. A final78 after a five-second
window was15/15; that alone does not distinguish regeneration from no loss.
The regression now records all target78 values in the window, rather than
asserting only the final value. Animal tests do not replace the requested
real hostile-monster HP-change acceptance test.

## Verified hostile-monster result

The final owned-role52 test followed the118-cell PHX-checked normal movement route
from village spawn to a real819 enemy (object268468077). WS19 slot0 and WS18
confirmed owned spell1030. At one-cell adjacency, serial41 and42 each produced
real94 ->95 ->97 ->96 ->99. Each97 carried HP delta-1; **each target78 sequence
was14/15 then15/15**. Thus actual damage and subsequent natural regeneration
are both observed, and the second attack successfully completed. No9 error
was received. The dedicated random account and exact role were removed, without
touching role31. The probe returned success. Evidence is
`D:/1.05/compat-audit-20261127/ws-combat-live-success.json`.

The previous final-HP-only failures are superseded by this event-sequence test;
they were not evidence of a damage protocol defect. All live services and combat
checks remained in their normal mode. GUI Shift input, targeting affordance and
attack animations remain a separate actual-client acceptance step.

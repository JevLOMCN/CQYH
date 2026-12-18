# v69 privilege UI — exact shared changes

In `SwvenGameplayCodec.cs` FixedDown dictionary, immediately after title equip:

```csharp
[213]=new(215,7,"title added"),[214]=new(216,4,"title removed"),
```

Shipping native title manager B0E4D0 registers exactly D7/D8 (215/216), while its captured native framing profile has 215=7B and 216=4B. Legacy Gate ws_protocol.cpp emits canonical213=7B `{op,title:u8,remainingMinutes:i32}` /214=4B `{op,title:u8,reason:u8}`. Full sync24→25 is already present. No extra duration conversion belongs in Runtime: Gate already converted seconds to minutes. Current TryDown drops213/214 entirely.

In `SwvenPrivilegeCodec.cs`, replace only this expression:

```csharp
// Before
clear[2]==10?7:0
// After: current Supreme10 and classic Supreme7 both mean the same stored tier7.
clear[2] is 7 or 10?7:0
```

Classic UI TypeEnum6 produces CardType7 through the same verified CF7370 sender. The classic presentation candidate retains only that Supreme row, price288 and Enable1. Main/fast/green retain only TypeEnum9/CardType10. Other tiers still map0 for normal GS rejection; no arbitrary tier accepted, no pricing or entitlement state changed.

`item_bag.1410104.branch.txt` contains the complete replacement block for the one `if(giftId==1410104)` branch. It is also already applied to the repository source; merge that block with root's v67 helper include, do not replace the CPP from a snapshot. No item_bag object was compiled by this agent.

Resource handoff: use only final `RESOURCE_CANDIDATE_MANIFEST.json`; an earlier no-placeholder Localization candidate was withdrawn because the actual AS3 formatter uses split("%s"). Final locale retains its placeholder, and the matching four-byte AS3 resource patch suppresses the stale numeric argument.

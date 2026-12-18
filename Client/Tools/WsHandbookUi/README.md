# Sorcerer local handbook candidate

This candidate concerns the codex window's Rune Skill introduction category,
not the learned-spell or equipment-rune unlock UI. Actual client handbook.txt
contains48 htRune_Sorcerer rows; actual DefaultGame.ini already lists the seventh
ProfessionalHandBookRune token. Current MMOGame.u EHANDBOOK_TYPE lacks that token.
Do not reuse AirBlue22, Total25, or overwrite another profession.

The independent policy maps only exact EHANDBOOK_TYPE Sorcerer tokens to a
local map key1024. The current actual native row loader140C9FDFE and professional
array loader14111B2CC both call11119BE0(Facade,FString*,wchar_t*namespace,intdefault),
so install before resource initialization and let both load their genuine data
through original code. All other tokens must call the original unchanged.

GetMaxHandbookCount140C9D800 and AddHandbookData use dynamic keyed maps. The
native panel classifies a type through membership in the profession array
(140F01B70 ->1410FB470), so a new type can stay local. The native detail route
140F0BF30 ->140F0C0BF scans this array but needs its six-item bound extended to7.
No server discovery bitset or protocol is enlarged. This is an introduction
category; activation, learned skills, items and purchase checks are unaffected.

Required simultaneous, hash/context-gated runtime changes by the existing
single sidecar maintainer:

* Hook exact enum lookup11119BE0 using this header's namespace/token policy.
* NOP six-byte JE atRVA F02D14, old0F843E010000. This only removes r13==6 skip
  in existing seven-iteration local name generation; no loop labels change.
* Change exact bound byte atRVA F0C11C from06 to07, context83FE067CB1.
* Add/verify Chinese localization MMOGame.UMMOUIHandbook.ClassTypeName22 as
  妖师铭文. The22 here is a name-index from16+profession6, not the dataMap key.

Validation must show runtime professional array first6 unchanged, index6=1024,
GetMaxHandbookCount1024==48, actual clicked seventh row rendering its original
Sorcerer text/icons and previous six categories unchanged. If lookup was
installed after table loading, restart normally; do not fabricate rows or
rewrite map internals. The six-byte branch-only candidate is rejected: it
could show a label without the correct data mapping.

Evidence underD:/1.05/compat-audit-20261127: shipping-handbook-row-type-parser.asm,
shipping-handbook-type-array-build.asm, shipping-handbook-count.asm,
shipping-handbook-category-classify.asm, shipping-handbook-update-info.asm,
shipping-handbook-refresh-types.asm. Actual enum dump is
D:/1.05/ws-client-ui/hud-enums/actual-handbook-enums.json. Stage plan/localization
append is D:/1.05/ws-client-ui/handbook/sorcerer-stage. No official client package
or live sidecar is modified by these files. Pure policy tests pass VS2022 /W4 /WX;
GUI acceptance and runtime type/count validation remain required.

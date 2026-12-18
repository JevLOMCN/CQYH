# Retained monthlyCard Index3 is not a positional index

Read-only follow-up to the frozen v69 resources; no input was changed.

- Native C3D7A0 obtains an iterator for the offer TMap at C3D93A/C3D948, visits allocated elements using their0x4C stride at C3D997..C3D9AB, and advances with C08950 at C3E850. It compares iterator bounds, not a hardcoded required offer count.
- Each GFx array element is written by A746E0 with an independent counter r12d, initially0 and incremented once per accepted row at C3E7D3..C3E7EA. Keeping the original table keyIndex3 does not cause an array hole or a required third entry.
- The exact C3C4F0 function was decoded starting at that RVA, rather than using the earlier heuristic function-boundary finder. It traverses the same TMap, copies the row, compares its TypeEnum field against the requested type at C3C56D (`cmp [rbp-0x35],esi`), and returns the corresponding Cost at C3C5C6. It does not use that type or Index3 as an array position.
- Actual AS3 method835/UCSelectedMonthlyCard iterates list_monthlyCard.dataProvider.length, compares each element.cardType with its argument, records the found loop index and assigns selectedIndex to that actual index. Relevant multinames:790=list_monthlyCard,753=dataProvider,114=length,1574=cardType,246=selectedIndex. This remains valid with one Supreme data item.

Evidence from frozen v69: panel-data-native.txt, offer-lookup-native.txt (the latter's heuristic starts too early; use the explicit C3C4F0 addresses above), and ABC_METHODS.json method835. The complete dynamic render path is structurally compatible with a single retained offer. GUI rendering remains user validation.

# Wallet compatibility: verified currencies only

`EncodeMoneyOutbound` in `ws_money_protocol.*` adapts native144/145. It does
not change GS money, grant money, spend money, alter shop prices, or modify SQL.
Only native0 bound gold -> WS0 silver and native1 gold -> WS1 gold are enabled.
The supplied native `Common/define/money_def.h` and reference `游戏货币.cs`
provide the identities; native2 arena coins vs reference2 prestige demonstrates
why sharing an index is not adequate evidence. Unknown change types, including2,
are Unsupported. No unknown wallet is initialized to a fabricated zero.

## Actual Shipping formats

Current WS Shipping149 dispatcher0x140D39AE0 copies30B and calls0x141136BB0.
That consumer reads int32 type@2, int64 current balance@6, and int32 daily-earned,
daily-used, weekly-earned, weekly-used at14/18/22/26. The reference C# declaration
uses narrower byte/uint fields and an opaque final long; it cannot substitute for
the actual consumer widths. Native145 has the same30B layout: only the header
changes to149 for known currency identities. Values beyond uint32 remain exact.

Current WS148 dispatcher0x140D399A0 reads the policy byte@4 and computes
`(ushort_length-5)/48` at0x140D39AA6..0x140D39ABF. It calls0x141138340,
which clamps count to20, loops only that count (no requirement for20 rows), and
reads48B records from+5: balance int64, balance-limit int64, then eight int32
values: daily-earned, daily-earned-limit, daily-used, daily-used-limit,
weekly-earned, weekly-earned-limit, weekly-used, weekly-used-limit.
The byte@4 controls chained payment with inverted boolean exactly as the native
source `Parse_g2c_sync_money`: `SetChainPay(!byUseMoneytype01Only)`.

Native144 producer `DoSyncMoney` has14-element column arrays, not interleaved
rows: two int64 arrays and eight int32 arrays plus trailing policy byte,675B.
The adapter transposes **only the first two proven currencies** into a101B148
packet and preserves every balance, limit, statistic and policy value. Other
client currencies retain their pre-existing state; their business is not claimed
supported. `DoMoneyChange` supplies current balances, not deltas.

Disassembly saved under `D:/1.05/compat-audit-20261127/`:
`shipping-money148.asm`, `shipping-money148-inner.asm`,
`shipping-money149.asm`, `shipping-money149-inner.asm`.

## Validation and boundary

Independent `test_ws_money_protocol.cpp` passes VS2022 C++20 `/W4 /WX`.
It tests64-bit values above32 bits, true zero balances, exact upper native
MAX_MONEY, over-limit/negative balance rejection, both currency identities,
unknown/conflicting types, malformed lengths, every column-to-row offset,
large genuine limits and both payment policies. `MAX_MONEY` is the native
1,000,000,000,000 bound; the adapter does not truncate/clamp balances.

Parent integration must delegate native144/145 through this leaf and include
it in Gate/CMake. No runtime service or user wallet was modified by these tests.
Real initial balances, purchase deductions, inventory changes and GUI display
remain an integration acceptance step; an encoder test is not a completed sale.

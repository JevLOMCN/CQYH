# Current Shipping role-detail cache format

Actual WS34 dispatcher140D7A260 computes record count as(size-12)/7,
passes role ID@4, field@8 (native fatigue, not a count), and records@12 to
140E62850. The latter is decisive: at140E6287B it starts r8=record+2;
140E62880 reads byte ID;140E62884 reads int32 fromr8+1;140E62888 steps7.
**Each record therefore is two header/padding bytes, ID, int32 value.**
The earlier candidate incorrectly produced ID/value/two trailing zeros. Its
synthetic test and the first typed-native test failed to model actual consumer
reads. Those results did not establish GUI correctness and are superseded.

The fixed leaf uses actual native sizeof(ATTR_DATA)==7 and header==12, reads
native ID/value through the real typed structure, emits two zero bytes followed
by ID/value, and only transfers the previously established shared attribute
semantics. It preserves role ID and fatigue and rejects duplicate IDs/bad
length. Its test now simulates the actual client consumer's +2/+3 reads and
asserts the nonzero attack and HP values enter the intended cache indices.

Initial14 is a different header layout: its records start at+4, so main codec's
absolute ID+6/value+7 is already the same +2/+3 relative record layout. Do not
apply the role-detail header offset to initial14 or alter attribute identities.

Actual response evidence: D:/1.05/compat-audit-20261127/
shipping-role-detail34.asm and shipping-detail-record-consumer.asm.
Real C2S20 is22B, role ID then four cache CRCs; native query checks the real role
and produces its genuine attributes. The bridge does not grant attributes or
edit a player save. Parent handles shared routing/build/deployment and GUI
acceptance; no GUI-success claim is made by this module test alone.

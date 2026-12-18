# F12Full

Latest local version: v18. See Documentation/WS_SWVEN_F12_FULL_20261211.md.

The source snapshot covers helper translation and focused checks; production GS/Gate changes remain in their normal source directories. ACCEPTANCE.json explicitly records implemented and pending behavior. Do not call the full panel finished or GUI-verified.

The native fixed128 settings wire ABI is retained. Database variable blocks accept old512/current1024 settings and an optional checked32-byte protection tail. A downgrade must keep this loader compatibility.

Current 256-setting upload/snapshot, 26-byte battle, 386-byte filter, pause, privilege state and two20-byte damage-protection rows are connected. The 66-byte four-row extension and remaining automatic services are not inferred from lengths alone. User UI names/units are pending.

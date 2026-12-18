# v78 exact integration

New independent files (copy staged files, same filenames):

- Runtime/CanonicalDropEnvelope.cs
- Native/DropSnapshot.h
- Native/OwnedDropBridge.h

In `OwnedLoginBridge.cs`, insert this branch immediately BEFORE existing `canonicalScene&&SwvenGameplayCodec.TryDown(...)`:

```csharp
}else if(canonicalScene&&opcode==150){
 if(CanonicalDropEnvelope.TryEncode(decoded,selectedRole,selectionEpoch,out var dropEnvelope)){
  await destination.WriteAsync(codec.SignFrame(12,dropEnvelope),lifetime.Token);
  if(savedScene.Add((ushort)(opcode|0x8000)))log("Authoritative new drop150 sent through own signed12 envelope; native post-decode body, no simulated drop.");
 }else log("Rejected malformed own drop150 boundary; later downstream frames remain active.");
```

This consumes malformed150 without falling into the known-wrong raw152 remap, without throwing, disconnecting or changing other packets. Do not re-send151 or synthesize snapshots.

`SwvenGameplayCodec.cs` case150 should be changed to fail closed so no other caller can accidentally emit the broken ordinary152:

```csharp
case 150:
    reason="drop150 requires authenticated own signed12 envelope";return false;
```

In `RoleDispatchTrace.cpp`, add include `OwnedDropBridge.h` after `OwnedPrivilegeExpiry.h`. In `TraceSceneBegin`, after decoding and obtaining image, insert BEFORE other envelope handlers:

```cpp
if(decoded&&owned_drop_bridge::Handle(image,self,envelope,output)){
    SecureZeroMemory(envelope.data(),envelope.size());return 0;
}
```

No change to Native152 handler, writable slot, original decoder, code page,153 parser, F12 settings or GS/Gate drop generation. The new helper only recognizes authenticated OWN DROP magic supplied by the already-verified signed12 path. All old canonical source fields and owner rows survive byte-for-byte at offset+8. Native helper calls `void __fastcall CD5FF0(const unsigned char* packet, int size)` only once, with packet RCX and size EDX, matching CD6251's verified tail call. Its own native152 cipher header remains zero and is never passed to CD5460. No proprietary cipher key is inferred or replaced.

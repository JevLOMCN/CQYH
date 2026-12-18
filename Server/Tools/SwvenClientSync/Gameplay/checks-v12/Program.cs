using System.Buffers.Binary;
int checks=0;void Check(bool b){checks++;if(!b)throw new Exception("Check "+checks);}
void Validate(byte[] b){int op=BinaryPrimitives.ReadUInt16LittleEndian(b);int len=SwvenGameplayProfile.Sizes[op];Check(len==-1?BinaryPrimitives.ReadUInt16LittleEndian(b.AsSpan(2))==b.Length:len==b.Length);}
foreach(var rule in SwvenGameplayCodec.Fixed){var b=new byte[rule.Value.Length];BinaryPrimitives.WriteUInt16LittleEndian(b,rule.Key);if(rule.Key==78)b[2]=1;if(rule.Key==77)b[2]=16;
 Check(SwvenGameplayCodec.TryDown(b,out var mapped,out _));Validate(mapped);Check(BinaryPrimitives.ReadUInt16LittleEndian(mapped)==rule.Value.Target);
 bool truncated=false;try{SwvenGameplayCodec.TryDown(b[..^1],out _,out _);}catch(InvalidDataException){truncated=true;}Check(truncated);
}
int actual=0,quarantined=0;
foreach(var file in Directory.GetFiles(args[0],"*.private.bin")){
 var b=File.ReadAllBytes(file);if(SwvenGameplayCodec.TryDown(b,out var converted,out _)){Validate(converted);actual++;}else quarantined++;
}
var ap=new byte[20];ap[0]=60;ap[3]=1;ap[16]=100;Check(SwvenGameplayCodec.TryDown(ap,out var appearance,out _));Check(appearance.Length==36&&appearance[3]==1&&appearance[16]==100&&appearance[20..].All(x=>x==0));
var npc=new byte[16];npc[0]=65;npc[2]=1;npc[6]=0xff;npc[7]=0x7f;npc[10]=3;npc[11]=40;BinaryPrimitives.WriteUInt32LittleEndian(npc.AsSpan(12),123456);
Check(SwvenGameplayCodec.TryDown(npc,out var native,out _));Check(native.Length==32&&BinaryPrimitives.ReadUInt32LittleEndian(native.AsSpan(6))==1&&BinaryPrimitives.ReadUInt32LittleEndian(native.AsSpan(10))==32767&&native[14]==3&&native[15]==40&&BinaryPrimitives.ReadUInt32LittleEndian(native.AsSpan(16))==123456);
var itemSource=new byte[38];itemSource[0]=15;itemSource[1]=1;itemSource[9]=42;itemSource[13]=1;itemSource[14]=7;BinaryPrimitives.WriteUInt32LittleEndian(itemSource.AsSpan(26),0x80000);
var item=SwvenGameplayCodec.Item19(itemSource,out var used);Check(used==38&&item.Length==42&&item[0]==19&&item[9]==42&&item[14]==7&&BinaryPrimitives.ReadUInt32LittleEndian(item.AsSpan(30))==0x80000);
for(int i=0;i<itemSource.Length;i++){bool rejected=false;try{SwvenGameplayCodec.Item19(itemSource.AsSpan(0,i),out _);}catch(InvalidDataException){rejected=true;}Check(rejected);}
var delta=new byte[42];delta[0]=128;BinaryPrimitives.WriteUInt16LittleEndian(delta.AsSpan(2),42);itemSource.CopyTo(delta,4);Check(SwvenGameplayCodec.TryDown(delta,out var changed,out _));Validate(changed);Check(changed.Length==46&&changed[4]==19);
var bag=new byte[86];bag[0]=17;BinaryPrimitives.WriteUInt16LittleEndian(bag.AsSpan(2),86);itemSource.CopyTo(bag,10);itemSource.CopyTo(bag,48);bool duplicate=false;try{SwvenGameplayCodec.TryDown(bag,out _,out _);}catch(InvalidDataException){duplicate=true;}Check(duplicate);
Check(SwvenGameplayCodec.ClientLength(34)==20&&SwvenGameplayCodec.ClientLength(67)==2&&SwvenGameplayCodec.ClientLength(999)==0);
Console.WriteLine($"PASS {checks} checks; actual backend snapshots converted={actual}, explicitly unsupported={quarantined}. No game/remote/player data accessed.");
// Re-read the retained entire upstream without TCP/write-size inference or resync.
var upstream=File.ReadAllBytes(@"D:\1.05\compat-audit-20261211\scene-gameplay\c2s.private.bin");int pos=0,routed=0,skipped=0;
while(pos<upstream.Length){ushort op=BinaryPrimitives.ReadUInt16LittleEndian(upstream.AsSpan(pos));int length=SwvenGameplayCodec.ClientLength(op);Check(length!=0);
 if(length==-1){length=BinaryPrimitives.ReadUInt16LittleEndian(upstream.AsSpan(pos+2));Check(length>=4);}
 Check(pos+length<=upstream.Length);var source=upstream.AsSpan(pos,length);if(SwvenGameplayCodec.TryUpWire(source,out var toBackend,out _)){
  routed++;ushort target=BinaryPrimitives.ReadUInt16LittleEndian(toBackend);if(op==34)Check(target==34&&toBackend.Length==16&&toBackend.AsSpan().SequenceEqual(source[..16]));
  if(op==118)Check(target==117&&toBackend.Length==6&&toBackend.AsSpan(2).SequenceEqual(source[2..]));
  if(op==120)Check(target==119&&toBackend.Length==6&&toBackend.AsSpan(2).SequenceEqual(source[2..]));
  if(op==138)Check(target==137&&toBackend.Length<=644&&(toBackend.Length-4)%5==0);
 }else skipped++;
 pos+=length;
}
Check(pos==62239&&routed+skipped==5129);Array.Clear(upstream);
Console.WriteLine($"UPSTREAM PASS {checks} total checks; {routed} routed, {skipped} explicitly skipped; 5129 frames/62239 bytes, resync=0. No account payload logged.");
// Ordinary shop data must retain every source price, row and requirement.
var shopRows=new byte[260];shopRows[0]=1;shopRows[68]=42;shopRows[76]=200;shopRows[130]=2;shopRows[198]=43;
byte[] compressed;using(var mem=new MemoryStream()){using(var z=new System.IO.Compression.ZLibStream(mem,System.IO.Compression.CompressionLevel.Optimal,true))z.Write(shopRows);compressed=mem.ToArray();}
var shopFrame=new byte[12+compressed.Length];BinaryPrimitives.WriteUInt16LittleEndian(shopFrame,142);BinaryPrimitives.WriteUInt16LittleEndian(shopFrame.AsSpan(2),checked((ushort)shopFrame.Length));BinaryPrimitives.WriteUInt32LittleEndian(shopFrame.AsSpan(4),SwvenGameplayCodec.CatalogCrc(shopRows));BinaryPrimitives.WriteUInt32LittleEndian(shopFrame.AsSpan(8),2);compressed.CopyTo(shopFrame,12);
Check(SwvenGameplayCodec.TryDown(shopFrame,out var shop,out _));Validate(shop);
using(var zip=new System.IO.Compression.ZLibStream(new MemoryStream(shop[12..]),System.IO.Compression.CompressionMode.Decompress)){
 var rows=new byte[278];zip.ReadExactly(rows);Check(zip.ReadByte()==-1);Check(rows.AsSpan(0,130).SequenceEqual(shopRows.AsSpan(0,130)));Check(rows.AsSpan(139,130).SequenceEqual(shopRows.AsSpan(130,130)));Check(rows.AsSpan(130,9).IndexOfAnyExcept((byte)0)<0&&rows.AsSpan(269,9).IndexOfAnyExcept((byte)0)<0);Check(BinaryPrimitives.ReadUInt32LittleEndian(shop.AsSpan(4))==SwvenGameplayCodec.CatalogCrc(rows));}
var mounts=new byte[]{28,0,18,0,1,0,2,0,3,0,4,0,5,0,7,0,21,0};Check(SwvenGameplayCodec.TryDown(mounts,out var mountOut,out _));Validate(mountOut);Check(mountOut.Length==20&&mountOut[14]==0&&mountOut[15]==0&&mountOut[16]==7&&mountOut[18]==21);
Console.WriteLine($"FINAL PASS {checks} checks including shop139 CRC/prices/requirements, mount layout and full upstream framing.");

// Reproduced session: known281 must not quarantine the following real logout request.
Check(SwvenGameplayCodec.ClientLength(281)==2&&SwvenGameplayCodec.ClientLength(185)==2&&SwvenGameplayCodec.ClientLength(247)==2&&SwvenGameplayCodec.ClientLength(637)==10);
var logout=new byte[]{185,0};Check(SwvenGameplayCodec.TryUpWire(logout,out var oldLogout,out _)&&oldLogout.SequenceEqual(new byte[]{183,0}));
Check(!SwvenGameplayCodec.TryUpWire(new byte[]{25,1},out _,out _));
foreach(var pair in new[]{(114,113,14),(115,114,10),(116,115,6),(33,33,4),(73,72,8),(75,74,5)}){
 var w=new byte[pair.Item3];BinaryPrimitives.WriteUInt16LittleEndian(w,checked((ushort)pair.Item1));for(int i=2;i<w.Length;i++)w[i]=(byte)(i*7);
 Check(SwvenGameplayCodec.TryUpWire(w,out var converted,out _));Check(BinaryPrimitives.ReadUInt16LittleEndian(converted)==pair.Item2&&converted.AsSpan(2).SequenceEqual(w.AsSpan(2)));
}
foreach(var op in new[]{179,541}){
 var text=System.Text.Encoding.UTF8.GetBytes("任务已完成\0测试员\0");var b=new byte[20+text.Length];BinaryPrimitives.WriteUInt16LittleEndian(b,checked((ushort)op));BinaryPrimitives.WriteUInt16LittleEndian(b.AsSpan(2),checked((ushort)b.Length));text.CopyTo(b,20);
 Check(SwvenGameplayCodec.TryDown(b,out var c,out _));Validate(c);Check(c.AsSpan(4).SequenceEqual(b.AsSpan(4)));
 b[^1]=1;bool bad=false;try{SwvenGameplayCodec.TryDown(b,out _,out _);}catch(InvalidDataException){bad=true;}Check(bad);
}
Console.WriteLine($"EXTENSIONS PASS {checks} checks; task ACKs, logout sequence, exact native boundaries and UTF8 chat; GUI pending.");

using System.Buffers.Binary;
int checks=0;void Yes(bool x,string why){checks++;if(!x)throw new Exception(why);}
void Put(byte[] b,int at,uint n,int len=4){for(int i=0;i<len;i++)b[at+i]=(byte)(n>>(8*i));}
void Bad(byte[] b,bool up){bool failed=false;try {failed=!(up?SwvenCommerceCodec.TryUpClear(b,out _,out _):SwvenCommerceCodec.TryDown(b,out _,out _));}catch(InvalidDataException){failed=true;}Yes(failed,"Malformed accepted");}
foreach(ushort op in new ushort[]{599,600,601,602,603,614,615,617,618,619,620,621}){
 int size=op==599||op==602||op==603||op>=620?2:op==600||op==614||op==615?6:op==601?42:op==617?9:op==618?10:14;
 byte[] b=new byte[size];Put(b,0,op,2);if(op==601){Put(b,2,21001);Put(b,6,2);}
 Yes(SwvenCommerceCodec.TryUpClear(b,out byte[] r,out _),"Missing operation");
 Yes(r.Length==(op>=614?size+4:size),"Request fields truncated");if(op>=614){Yes(BinaryPrimitives.ReadUInt16LittleEndian(r)==908,"No server envelope");Yes(BinaryPrimitives.ReadUInt16LittleEndian(r.AsSpan(4))==op,"Wrong operation");}
 Bad(b[..^1],true);Bad(b.Concat(new byte[1]).ToArray(),true);
}
byte[] mall=new byte[12+67];Put(mall,0,658,2);Put(mall,2,(uint)mall.Length,2);Put(mall,8,1);Put(mall,12,21001);Put(mall,16,100);mall[20]=2;mall[21]=3;mall[22]=64;Put(mall,23,200);Put(mall,27,150);mall[43]=8;
Yes(SwvenCommerceCodec.TryDown(mall,out var catalog,out _),"Catalogue missing");Yes(catalog.Length==292,"Native catalogue stride");Yes(BinaryPrimitives.ReadUInt32LittleEndian(catalog.AsSpan(36))==100,"Quantity");Yes(catalog[41]==2&&catalog[42]==3&&catalog[43]==64,"Page flag seven-class mask");Yes(BinaryPrimitives.ReadUInt32LittleEndian(catalog.AsSpan(44))==150&&BinaryPrimitives.ReadUInt32LittleEndian(catalog.AsSpan(48))==200,"Price swapped");
Bad(mall[..^1],false);byte[] log=new byte[24];Put(log,0,660,2);Put(log,2,24,2);Put(log,4,1);Yes(SwvenCommerceCodec.TryDown(log,out _,out _),"Real history not routed");Bad(log[..^1],false);
byte[] feed=new byte[48];Put(feed,0,661,2);Put(feed,2,48,2);Put(feed,4,1);Yes(SwvenCommerceCodec.TryDown(feed,out var sale,out _)&&sale.Length==48,"Sale feed layout");Bad(feed[..^1],false);feed[4]=2;Bad(feed,false);
foreach(byte kind in new byte[]{1,2,3,4}){byte[] empty=new byte[6];Put(empty,0,677,2);Put(empty,2,6,2);empty[4]=kind;Yes(SwvenCommerceCodec.TryDown(empty,out var r,out _),"Empty consign list");Yes(r.Length==(kind is 2 or 4?5:7),"Captured empty list layout");}
byte[] retired=new byte[68];Put(retired,0,676,2);Yes(!SwvenCommerceCodec.TryDown(retired,out var suppressed,out _)&&suppressed.Length==0,"Retired external account never emits empty native frame");
byte[] item=new byte[34];item[0]=15;Put(item,1,1234);Put(item,9,21001);Put(item,15,10);Put(item,19,100);
foreach(byte kind in new byte[]{1,2,3,4}){
 byte[] b=new byte[6+36+34];Put(b,0,677,2);Put(b,2,(uint)b.Length,2);b[4]=kind;b[5]=1;Put(b,6,555);Put(b,14,1001);Put(b,18,1002);Put(b,22,1710000000);Put(b,30,1710000010);Put(b,34,150);item.CopyTo(b,42);
 bool orders=kind is 2 or 4;Yes(SwvenCommerceCodec.TryDown(b,out var r,out _),"Consign reply missing");Yes(BinaryPrimitives.ReadUInt16LittleEndian(r)==(orders?675:674),"Native consign target");
 int prefix=orders?5:7;Yes(r.Length==prefix+(orders?28:24)+38,"Item19/row stride");
 if(!orders){Yes(r[4]==(kind==3?2:0),"Wrong tab");Yes(BinaryPrimitives.ReadUInt32LittleEndian(r.AsSpan(prefix+20))==150,"Unit price at wrong field");}
 else{Yes(BinaryPrimitives.ReadUInt32LittleEndian(r.AsSpan(prefix+8))==1002&&BinaryPrimitives.ReadUInt32LittleEndian(r.AsSpan(prefix+12))==1001,"History buyer seller");Yes(BinaryPrimitives.ReadUInt32LittleEndian(r.AsSpan(prefix+24))==10,"History quantity");}
 Bad(b[..^1],false);b[5]=2;Bad(b,false);
}
Console.WriteLine($"Commerce projection {checks} checks passed; no game/WS transaction executed");

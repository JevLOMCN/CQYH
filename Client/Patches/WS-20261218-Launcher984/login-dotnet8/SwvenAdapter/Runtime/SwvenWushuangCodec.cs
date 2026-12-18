using System.Buffers.Binary;
// Same Shipping consumers CD3FD0/CD4030/CD43F0 and producers CD3EC0..CD3FAB.
static class SwvenWushuangCodec {
 static ushort U16(ReadOnlySpan<byte> b,int p=0)=>BinaryPrimitives.ReadUInt16LittleEndian(b[p..]);
 static uint U32(ReadOnlySpan<byte> b,int p)=>BinaryPrimitives.ReadUInt32LittleEndian(b[p..]);
 static bool Parent(uint v)=>v is >=1 and <=5;
 static bool Mingwu(uint v)=>v is 1001 or 1002 or 1003 or 2001 or 2002 or 2003 or 3001 or 3002 or 3003 or 3004 or 4001 or 4002 or 4003 or 5001 or 5002 or 5003 or 5004;
 internal static bool Up(ReadOnlySpan<byte> b){
  if(b.Length<2)return false;ushort op=U16(b);
  if(op is 307 or 309)return b.Length==6&&Parent(U32(b,2));
  if(b.Length!=10)return false;
  return op switch {306=>Parent(U32(b,2))&&U32(b,6)<=1,
   308=>Parent(U32(b,2))&&(U32(b,6)<=1||U32(b,6)==uint.MaxValue),
   310=>Mingwu(U32(b,2))&&U32(b,6)<=65535,_=>false};
 }
 static bool Skill(ReadOnlySpan<byte> row,HashSet<uint> ids,ref int active){
  uint id=U16(row),level=U16(row,2),flag=U16(row,4);
  if(!Parent(id)||!ids.Add(id)||level is <1 or >30||flag>1||U32(row,6)>100000000)return false;
  active+=(int)flag;if(active>1)return false;var seen=new HashSet<uint>();
  for(int i=10;i<58;i+=8){uint m=U16(row,i),ml=U16(row,i+2),spell=U32(row,i+4);
   if(m==0){if(ml!=0||spell!=0)return false;continue;}
   if(!Mingwu(m)||m/1000!=id||!seen.Add(m)||ml!=level||spell>65535)return false;
  }return true;
 }
 internal static bool Down(ushort target,ReadOnlySpan<byte> b){
  if(b.Length<2||U16(b)!=target)return false;
  if(target==78)return b.Length==7&&b[2] is >=103 and <=105&&U32(b,3)<=3600000;
  if(target==406)return b.Length==6&&U32(b,2)<=1000000;
  var ids=new HashSet<uint>();int active=0;
  if(target==407)return b.Length==60&&Skill(b[2..],ids,ref active);
  if(target!=408||b.Length<42||U16(b,2)!=b.Length||b[4]>2||b[5]>5||b[4]+b[5]>8||U32(b,6)>5||b.Length!=42+58*U32(b,6))return false;
  for(int at=42;at<b.Length;at+=58)if(!Skill(b.Slice(at,58),ids,ref active))return false;
  var placed=new HashSet<uint>();for(int i=0;i<8;i++){
   uint id=U32(b,10+i*4);if(i>=b[4]+b[5]){if(id!=uint.MaxValue)return false;}
   else if(id!=uint.MaxValue&&(!ids.Contains(id)||!placed.Add(id)))return false;
  }return true;
 }
}

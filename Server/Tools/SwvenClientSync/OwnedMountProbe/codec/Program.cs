using System.Text.Json;
var data=Convert.FromHexString(args[1]);byte[] mapped=[];string meaning="";bool accepted;
try{
 if(args[0]=="up"){
  for(int i=4;i<data.Length;i++)data[i]^=129;
  accepted=SwvenGameplayCodec.TryUpWire(data,out mapped,out meaning);
  if(accepted)for(int i=4;i<mapped.Length;i++)mapped[i]^=129;
 }else if(args[0]=="down"){
  accepted=SwvenGameplayCodec.TryDown(data,out mapped,out meaning,sixMountSoulSlots:true);
 }else if(args[0]=="expiry"){
  accepted=CanonicalPrivilegeExpiryEnvelope.TryEncode(data,uint.Parse(args[2]),ulong.Parse(args[3]),out mapped);
 }else throw new InvalidDataException("Unknown probe operation");
 Console.WriteLine(JsonSerializer.Serialize(new{accepted,hex=Convert.ToHexString(mapped),meaning}));
}catch(InvalidDataException ex){Console.WriteLine(JsonSerializer.Serialize(new{accepted=false,error=ex.Message}));}

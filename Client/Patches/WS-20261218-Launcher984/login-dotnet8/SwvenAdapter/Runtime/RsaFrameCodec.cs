using System.Numerics;
using System.Security.Cryptography;
using System.Buffers.Binary;

// Compatibility with the observed wire protocol: private RSA1024 operation
// over PKCS#1 type1 blocks. This is NOT RSA.SignData (which hashes its input).
// Account authentication remains the existing one-use ticket backend.
sealed class RsaFrameCodec : IDisposable {
 readonly RSA rsa=RSA.Create(1024);
 readonly BigInteger modulus,privateExponent;
 public RsaFrameCodec(){var p=rsa.ExportParameters(true);modulus=new BigInteger(p.Modulus!,true,true);privateExponent=new BigInteger(p.D!,true,true);CryptographicOperations.ZeroMemory(p.D!);if(p.P is not null)CryptographicOperations.ZeroMemory(p.P);if(p.Q is not null)CryptographicOperations.ZeroMemory(p.Q);if(p.DP is not null)CryptographicOperations.ZeroMemory(p.DP);if(p.DQ is not null)CryptographicOperations.ZeroMemory(p.DQ);if(p.InverseQ is not null)CryptographicOperations.ZeroMemory(p.InverseQ);}
 public byte[] PublicDer=>rsa.ExportRSAPublicKey();
 public byte[] SignFrame(ushort opcode,ReadOnlySpan<byte> payload){
  if(payload.Length<1||payload.Length>59787)throw new ArgumentOutOfRangeException(nameof(payload));
  int blocks=(payload.Length+116)/117;var output=new byte[4+blocks*128];
  BinaryPrimitives.WriteUInt16LittleEndian(output,opcode);BinaryPrimitives.WriteUInt16LittleEndian(output.AsSpan(2),checked((ushort)output.Length));
  for(int block=0;block<blocks;block++){
   int count=Math.Min(117,payload.Length-block*117);byte[] encoded=new byte[128];encoded[1]=1;encoded.AsSpan(2,125-count).Fill(0xff);encoded[127-count]=0;payload.Slice(block*117,count).CopyTo(encoded.AsSpan(128-count));
   var signed=BigInteger.ModPow(new BigInteger(encoded,true,true),privateExponent,modulus).ToByteArray(true,true);
   signed.CopyTo(output.AsSpan(4+block*128+128-signed.Length));
  }
  for(int i=4;i<output.Length;i++)output[i]^=129;
  return output;
 }
 public byte[] DecryptClientFrame(ReadOnlySpan<byte> frame){
  if(frame.Length<132||(frame.Length-4)%128!=0)throw new InvalidDataException("RSA client frame boundary");
  // C2S1001 was observed plaintext at transport level, unlike S2C signed blocks.
  using var output=new MemoryStream();
  for(int i=4;i<frame.Length;i+=128){var block=frame.Slice(i,128).ToArray();byte[] plain;
   try{plain=rsa.Decrypt(block,RSAEncryptionPadding.Pkcs1);}catch(CryptographicException){plain=rsa.Decrypt(block,RSAEncryptionPadding.OaepSHA1);}
   output.Write(plain);
  }
  return output.ToArray();
 }
 public void VerifySelf(){
  var p=rsa.ExportParameters(false);var e=new BigInteger(p.Exponent!,true,true);
  foreach(int size in new[]{1,116,117,118,349,1359}){
   var payload=Enumerable.Range(0,size).Select(x=>(byte)(x*17)).ToArray();var frame=SignFrame(1004,payload);using var decoded=new MemoryStream();
   for(int at=4;at<frame.Length;at+=128){var block=frame.AsSpan(at,128).ToArray();for(int i=0;i<block.Length;i++)block[i]^=129;var raw=BigInteger.ModPow(new BigInteger(block,true,true),e,modulus).ToByteArray(true,true);var em=new byte[128];raw.CopyTo(em,128-raw.Length);
    if(em[0]!=0||em[1]!=1)throw new InvalidDataException("PKCS type1 prefix");int end=2;while(end<128&&em[end]==255)end++;if(end<10||end==128||em[end]!=0)throw new InvalidDataException("PKCS padding");decoded.Write(em.AsSpan(end+1));
   }
   if(!decoded.ToArray().AsSpan().SequenceEqual(payload))throw new InvalidDataException("RSA round trip");
  }
 }
 public void Dispose()=>rsa.Dispose();
}

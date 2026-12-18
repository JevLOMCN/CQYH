using System.Runtime.InteropServices;
using System.Security.Cryptography;
using System.Text;
using System.Text.Json;
using System.Text.RegularExpressions;

// Only launcher-created swp test accounts. Windows CurrentUser DPAPI prevents
// plaintext diagnostic passwords in files/logs; no tickets/RSA private keys saved.
static class OwnedFixtureSession {
 public sealed record Credentials(string Account,string Password);
 [StructLayout(LayoutKind.Sequential)]struct Blob {public int Size;public nint Data;}
 [DllImport("crypt32",SetLastError=true,CharSet=CharSet.Unicode)]static extern bool CryptProtectData(ref Blob source,string description,nint entropy,nint reserved,nint prompt,uint flags,out Blob result);
 [DllImport("crypt32",SetLastError=true)]static extern bool CryptUnprotectData(ref Blob source,nint description,nint entropy,nint reserved,nint prompt,uint flags,out Blob result);
 [DllImport("kernel32")]static extern nint LocalFree(nint memory);
 static byte[] Transform(byte[] value,bool protect){
  var source=new Blob{Size=value.Length,Data=Marshal.AllocHGlobal(value.Length)};Blob result=default;
  try{Marshal.Copy(value,0,source.Data,value.Length);
   bool ok=protect?CryptProtectData(ref source,"CQYH owned local diagnostic account",0,0,0,1,out result):CryptUnprotectData(ref source,0,0,0,0,1,out result);
   if(!ok)throw new System.ComponentModel.Win32Exception(Marshal.GetLastWin32Error());
   if(result.Size<1||result.Size>16384)throw new InvalidDataException("Protected diagnostic account boundary");
   byte[] output=new byte[result.Size];Marshal.Copy(result.Data,output,0,output.Length);return output;
  }finally{if(source.Data!=0){for(int i=0;i<source.Size;i++)Marshal.WriteByte(source.Data,i,0);Marshal.FreeHGlobal(source.Data);}if(result.Data!=0)LocalFree(result.Data);}
 }
 static void Validate(Credentials c){if(!Regex.IsMatch(c.Account,"^swp[0-9a-f]{8}$")||!Regex.IsMatch(c.Password,"^[0-9A-F]{16}$"))throw new InvalidDataException("Only this launcher's own bounded test accounts may resume");}
 public static void Save(string file,Credentials credentials){Validate(credentials);byte[] clear=JsonSerializer.SerializeToUtf8Bytes(credentials);try{File.WriteAllBytes(file,Transform(clear,true));}finally{CryptographicOperations.ZeroMemory(clear);}}
 public static Credentials Load(string file){var protectedBytes=File.ReadAllBytes(file);if(protectedBytes.Length>16384)throw new InvalidDataException("Protected account file too large");byte[] clear=Transform(protectedBytes,false);try{var c=JsonSerializer.Deserialize<Credentials>(clear)??throw new InvalidDataException("Protected own account missing");Validate(c);return c;}finally{CryptographicOperations.ZeroMemory(clear);}}
}

using System.Diagnostics;
using System.Runtime.InteropServices;
using System.Text.Json;
using System.Security.Cryptography;

static class OwnedCodeDump {
 [DllImport("kernel32",SetLastError=true)] static extern bool ReadProcessMemory(nint process,nint address,byte[] buffer,nuint count,out nuint read);
 [StructLayout(LayoutKind.Sequential)]struct Region{public nint Base,Allocation;public uint AllocationProtect,Alignment;public nuint Size;public uint State,Protect,Type,Padding;}
 [DllImport("kernel32",SetLastError=true)]static extern nuint VirtualQueryEx(nint process,nint address,out Region region,nuint size);
 public static async Task PublicKeyLocations(string output,bool privateRegions=false){
    var pid=int.Parse(File.ReadAllText(Path.Combine(output,"owned-client.pid")));using var process=Process.GetProcessById(pid);
    var expected=Path.Combine(OwnedClientDirectory.Read(output),"Binaries","Win64","MMOGame-Win64-Shipping.exe");
    if(!string.Equals(process.MainModule?.FileName,expected,StringComparison.OrdinalIgnoreCase))throw new InvalidOperationException("Owned target path mismatch");
    using(var input=File.OpenRead(expected))if(Convert.ToHexString(SHA256.HashData(input))!="084CECE9319D45D5DCD9702C79D7C78DC922C0ADE300C965ED1B32B5D058D26E")throw new InvalidDataException("Version mismatch");
    using var pub=JsonDocument.Parse(File.ReadAllText(Path.Combine(AppContext.BaseDirectory,"original-network-public.json")));
    string hex=pub.RootElement.GetProperty("n_hex").GetString()!;if(hex.Length!=256)throw new InvalidDataException("Public modulus length");
    var patterns=new Dictionary<string,byte[]>{{"public-N-big-endian",Convert.FromHexString(hex)},{"public-N-little-endian",Convert.FromHexString(hex).Reverse().ToArray()},{"public-N-hex-lower",System.Text.Encoding.ASCII.GetBytes(hex)},{"public-N-hex-upper",System.Text.Encoding.ASCII.GetBytes(hex.ToUpperInvariant())}};
    var matches=new List<object>();int unavailablePages=0;long scanned=0;
    // Only mapped MODULE images, never heaps or arbitrary player object graphs.
    // Buffers stay temporary; only addresses of this already-known public value
    // are retained. No general memory dump, strings, credentials or private key.
    foreach(ProcessModule module in process.Modules){
      if(module.ModuleName is not ("MMOGame-Win64-Shipping.exe" or "MirG.dll"))continue;
      for(int rva=0;rva<module.ModuleMemorySize;rva+=4096){
        int size=Math.Min(4096+255,module.ModuleMemorySize-rva);byte[] bytes=new byte[size];
        if(!ReadProcessMemory(process.Handle,module.BaseAddress+rva,bytes,(nuint)size,out var read)||read!=(nuint)size){unavailablePages++;continue;}
        scanned+=Math.Min(4096,size);
        foreach(var pattern in patterns){int found=bytes.AsSpan().IndexOf(pattern.Value);if(found>=0&&found<4096)matches.Add(new{module=module.ModuleName,rva=(rva+found).ToString("X"),encoding=pattern.Key});}
      }
    }
    if(privateRegions){
      // Search ONLY exact previously-known PUBLIC values in bounded readable
      // private regions. Do not retain raw pages or inspect other data/keys.
      ulong address=0;long privateScanned=0;
      while(address<0x7fffffffffffUL&&privateScanned<1024L*1024*1024&&matches.Count<256){
        if(VirtualQueryEx(process.Handle,(nint)address,out var region,(nuint)Marshal.SizeOf<Region>())==0||region.Size==0)break;
        ulong next=(ulong)region.Base.ToInt64()+(ulong)region.Size;if(next<=address)break;address=next;
        if(region.State!=0x1000||region.Type!=0x20000||region.Size>16*1024*1024||(region.Protect&0x104)!=4)continue;
        for(nuint offset=0;offset<region.Size;offset+=262144){
          int size=(int)Math.Min((ulong)(262144+255),(ulong)(region.Size-offset));var bytes=new byte[size];
          if(!ReadProcessMemory(process.Handle,region.Base+(nint)offset,bytes,(nuint)size,out var read)||read!=(nuint)size){unavailablePages++;continue;}
          privateScanned+=Math.Min(size,262144);scanned+=Math.Min(size,262144);
          foreach(var pattern in patterns){int at=0;while(at<size){int found=bytes.AsSpan(at).IndexOf(pattern.Value);if(found<0)break;found+=at;if(found>=262144)break;matches.Add(new{region="private-readable",address=(region.Base+(nint)offset+found).ToInt64().ToString("X"),encoding=pattern.Key});at=found+pattern.Value.Length;}}
        }
      }
    }
    await File.WriteAllTextAsync(Path.Combine(output,privateRegions?"public-key-known-value-locations.json":"public-key-module-locations.json"),JsonSerializer.Serialize(new{pid,readonly_access=true,known_public_value_only=true,privateRegions,scanned,unavailablePages,matches},new JsonSerializerOptions{WriteIndented=true}));
 }
 public static async Task RoleBoundary(string output){
  var pid=int.Parse(File.ReadAllText(Path.Combine(output,"owned-client.pid")));using var process=Process.GetProcessById(pid);
  string expected=Path.Combine(OwnedClientDirectory.Read(output),"Binaries","Win64","MMOGame-Win64-Shipping.exe");
  if(!string.Equals(process.MainModule?.FileName,expected,StringComparison.OrdinalIgnoreCase))throw new InvalidDataException("Owned path mismatch");
  using(var file=File.OpenRead(expected))if(Convert.ToHexString(SHA256.HashData(file))!="084CECE9319D45D5DCD9702C79D7C78DC922C0ADE300C965ED1B32B5D058D26E")throw new InvalidDataException("Exact build required");
  var module=process.MainModule!;var image=module.BaseAddress;var rows=new List<object>();
  foreach(var entry in new[]{("role-list-vm",0x3a6a9dc,1024),("role-create-vm",0x346e22d,1024),("shared-vm-helper",0x3d97b18,512),("create-stack-helper",0x347d016,128)}){
   if(entry.Item2<0||entry.Item2+entry.Item3>module.ModuleMemorySize)throw new InvalidDataException("Code range outside image");
   if(VirtualQueryEx(process.Handle,image+entry.Item2,out var region,(nuint)Marshal.SizeOf<Region>())==0||region.State!=0x1000||(region.Protect&0x100)!=0||(region.Protect&0xf0)==0){rows.Add(new{entry.Item1,unavailable="Not a readable executable region; skipped"});continue;}
   var code=new byte[entry.Item3];Read(process,image+entry.Item2,code);
   var file=entry.Item1+".bounded.bin";await File.WriteAllBytesAsync(Path.Combine(output,file),code);
   rows.Add(new{entry.Item1,rva=entry.Item2,bytes=code.Length,file,sha256=Convert.ToHexString(SHA256.HashData(code))});
  }
  await File.WriteAllTextAsync(Path.Combine(output,"bounded-role-code.json"),JsonSerializer.Serialize(new{pid,read_only=true,rows},new JsonSerializerOptions{WriteIndented=true}));
 }
 public static async Task ProtocolState(string output){
    var pid=int.Parse(File.ReadAllText(Path.Combine(output,"owned-client.pid")));
    using var process=Process.GetProcessById(pid);
    var expected=Path.Combine(OwnedClientDirectory.Read(output),"Binaries","Win64","MMOGame-Win64-Shipping.exe");
    if(!string.Equals(process.MainModule?.FileName,expected,StringComparison.OrdinalIgnoreCase))throw new InvalidOperationException("Owned target path mismatch");
    using(var input=File.OpenRead(expected))if(Convert.ToHexString(SHA256.HashData(input))!="084CECE9319D45D5DCD9702C79D7C78DC922C0ADE300C965ED1B32B5D058D26E")throw new InvalidDataException("Version mismatch");
    // Exact static destination of this version's login-ack zlib output.
    // Read protocol lengths only, no credentials, role objects or key material.
    byte[] table=new byte[4092];Read(process,process.MainModule!.BaseAddress+0x25677d0,table);
    var entries=new Dictionary<int,int>();foreach(int op in new[]{12,17,40,65,695,696,732,1002,1004,1005,1012})entries[op]=BitConverter.ToInt32(table,op*4);
    var imports=new List<object>();
    foreach(var item in new[]{("RSA_size",0x47df8b8),("RSA_public_decrypt",0x47df8c0),("d2i_RSAPublicKey",0x47df8c8)}){
      byte[] pointer=new byte[8];Read(process,process.MainModule.BaseAddress+item.Item2,pointer);long address=BitConverter.ToInt64(pointer);string? owner=null;long? rva=null;
      foreach(ProcessModule module in process.Modules){long start=module.BaseAddress.ToInt64();if(address>=start&&address<start+module.ModuleMemorySize){owner=module.ModuleName;rva=address-start;break;}}
      byte[] code=new byte[16];string? head=null;if(owner is not null){Read(process,(nint)address,code);head=Convert.ToHexString(code);}
      imports.Add(new{name=item.Item1,module=owner,rva=rva?.ToString("X"),code_prefix=head});
    }
    var handlers=new List<object>();
    foreach(int op in new[]{1002,1004,1005,1012}){
      byte[] pointer=new byte[8];Read(process,process.MainModule.BaseAddress+0x315dcd0+0x400+op*8,pointer);long address=BitConverter.ToInt64(pointer);string? owner=null;long? rva=null;
      foreach(ProcessModule module in process.Modules){long start=module.BaseAddress.ToInt64();if(address>=start&&address<start+module.ModuleMemorySize){owner=module.ModuleName;rva=address-start;break;}}
      handlers.Add(new{opcode=op,module=owner,rva=rva?.ToString("X")});
    }
    var report=new{pid,scope="readonly negotiated sizes and public crypto/dispatch code addresses",sha256=Convert.ToHexString(SHA256.HashData(table)),zero=table.All(x=>x==0),entries,imports,handlers};
    await File.WriteAllTextAsync(Path.Combine(output,"negotiated-profile-state.json"),JsonSerializer.Serialize(report,new JsonSerializerOptions{WriteIndented=true}));
 }
 public static async Task Run(string output){
    var pid=int.Parse(File.ReadAllText(Path.Combine(output,"owned-client.pid")));
    using var process=Process.GetProcessById(pid);
    var expected=Path.Combine(OwnedClientDirectory.Read(output),"Binaries","Win64","MMOGame-Win64-Shipping.exe");
    if(!string.Equals(process.MainModule?.FileName,expected,StringComparison.OrdinalIgnoreCase))throw new InvalidOperationException("Owned target path mismatch");
    var rows=new List<object>();
    foreach(ProcessModule module in process.Modules){
      if(module.ModuleName is not ("MMOGame-Win64-Shipping.exe" or "MirG.dll"))continue;
      byte[] headers=new byte[4096];Read(process,module.BaseAddress,headers);
      int pe=BitConverter.ToInt32(headers,60), count=BitConverter.ToUInt16(headers,pe+6),section=pe+24+BitConverter.ToUInt16(headers,pe+20);
      var sections=new List<object>();
      for(int i=0;i<count;i++){
        int at=section+40*i;string name=System.Text.Encoding.ASCII.GetString(headers,at,8).TrimEnd('\0');
        int size=BitConverter.ToInt32(headers,at+8),rva=BitConverter.ToInt32(headers,at+12);
        if(name is not (".text" or ".rdata" or ".pdata"))continue;
        if(size<1||size>128*1024*1024)throw new InvalidDataException("Section range");
        byte[] bytes=new byte[size];Read(process,module.BaseAddress+rva,bytes);
        string file=module.ModuleName+name+".bin";
        await File.WriteAllBytesAsync(Path.Combine(output,file),bytes);
        sections.Add(new{name,rva,size,file,sha256=Convert.ToHexString(SHA256.HashData(bytes))});
      }
      rows.Add(new{module=module.ModuleName,base_address=module.BaseAddress.ToInt64().ToString("X"),sections});
    }
    await File.WriteAllTextAsync(Path.Combine(output,"owned-code-dump.json"),JsonSerializer.Serialize(new{pid,readonly_code_sections_only=true,rows},new JsonSerializerOptions{WriteIndented=true}));
    // New-version enter-scene thunk resolves this interface, retaining buf/size
    // in RDX/R8. Export CODE POINTERS only, never object fields/keys/player data.
    using(var input=File.OpenRead(expected))if(Convert.ToHexString(SHA256.HashData(input))!="084CECE9319D45D5DCD9702C79D7C78DC922C0ADE300C965ED1B32B5D058D26E")throw new InvalidDataException("Version mismatch for interface lookup");
    var main=process.MainModule!;byte[] pointer=new byte[8];Read(process,main.BaseAddress+0x30ddcb0,pointer);nint instance=(nint)BitConverter.ToInt64(pointer);
    if(instance!=0){Read(process,instance,pointer);nint vtable=(nint)BitConverter.ToInt64(pointer);byte[] methods=new byte[16*8];Read(process,vtable,methods);var entries=new List<object>();
      for(int i=0;i<16;i++){long address=BitConverter.ToInt64(methods,i*8);string? moduleName=null;long? rva=null;
       foreach(ProcessModule module in process.Modules)if(address>=module.BaseAddress.ToInt64()&&address<module.BaseAddress.ToInt64()+module.ModuleMemorySize){moduleName=module.ModuleName;rva=address-module.BaseAddress.ToInt64();break;}
       entries.Add(new{slot=i,module=moduleName,rva=rva?.ToString("X")});
      }
      await File.WriteAllTextAsync(Path.Combine(output,"enter-scene-interface-methods.json"),JsonSerializer.Serialize(entries,new JsonSerializerOptions{WriteIndented=true}));
      byte[] interfaceFields=new byte[512];Read(process,instance,interfaceFields);var callbacks=new List<object>();
      // Inspect the NETWORK INTERFACE only. Retain code addresses, never byte
      // buffers/keys/strings, and never walk any player/role object graph.
      for(int offset=8;offset<interfaceFields.Length;offset+=8){long candidate=BitConverter.ToInt64(interfaceFields,offset);
       foreach(ProcessModule module in process.Modules){long mb=module.BaseAddress.ToInt64();if(candidate>=mb&&candidate<mb+module.ModuleMemorySize){callbacks.Add(new{field_offset=offset,kind="module-pointer",module=module.ModuleName,rva=(candidate-mb).ToString("X")});break;}}
       if(candidate<0x10000||candidate>0x7fffffffffff)continue;
       try{byte[] first=new byte[8];Read(process,(nint)candidate,first);long vt=BitConverter.ToInt64(first);ProcessModule? owner=null;
        foreach(ProcessModule module in process.Modules){long mb=module.BaseAddress.ToInt64();if(vt>=mb&&vt<mb+module.ModuleMemorySize){owner=module;break;}}
        if(owner is null)continue;
        byte[] callbackSlots=new byte[16*8];Read(process,(nint)vt,callbackSlots);var methodsOut=new List<object>();
        for(int j=0;j<16;j++){long method=BitConverter.ToInt64(callbackSlots,j*8);foreach(ProcessModule module in process.Modules){long mb=module.BaseAddress.ToInt64();if(method>=mb&&method<mb+module.ModuleMemorySize){methodsOut.Add(new{slot=j,module=module.ModuleName,rva=(method-mb).ToString("X")});break;}}}
        if(methodsOut.Count>=2)callbacks.Add(new{field_offset=offset,kind="callback-vtable",methods=methodsOut});
       }catch(System.ComponentModel.Win32Exception){}
      }
      await File.WriteAllTextAsync(Path.Combine(output,"network-interface-code-pointers.json"),JsonSerializer.Serialize(callbacks,new JsonSerializerOptions{WriteIndented=true}));
    }
 }
 static void Read(Process process,nint address,byte[] bytes){if(!ReadProcessMemory(process.Handle,address,bytes,(nuint)bytes.Length,out var read)||read!=(nuint)bytes.Length)throw new System.ComponentModel.Win32Exception(Marshal.GetLastWin32Error());}
}


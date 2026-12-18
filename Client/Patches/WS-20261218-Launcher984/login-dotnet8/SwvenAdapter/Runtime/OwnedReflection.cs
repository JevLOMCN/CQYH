using System.Diagnostics;
using System.Runtime.InteropServices;
using System.Security.Cryptography;
using System.Text;
using System.Text.Json;

// Bounded read-only UE3 metadata inspection for this exact owned client.
// Retains names/offsets/array counts only, never inventory/account contents.
static partial class OwnedReflection {
 [DllImport("kernel32",SetLastError=true)]static extern bool ReadProcessMemory(nint p,nint a,byte[] b,nuint n,out nuint read);
 public static void Run(string output,bool captureOwnRoles=false){
  int pid=int.Parse(File.ReadAllText(Path.Combine(output,"owned-client.pid")));using var process=Process.GetProcessById(pid);
  string expected=Path.Combine(OwnedClientDirectory.Read(output),"Binaries","Win64","MMOGame-Win64-Shipping.exe");
  if(!string.Equals(process.MainModule?.FileName,expected,StringComparison.OrdinalIgnoreCase))throw new InvalidOperationException("Owned target mismatch");
  using(var file=File.OpenRead(expected))if(Convert.ToHexString(SHA256.HashData(file))!="084CECE9319D45D5DCD9702C79D7C78DC922C0ADE300C965ED1B32B5D058D26E")throw new InvalidDataException("Version mismatch");
  byte[] Read(long address,int n){var b=new byte[n];if(address<0x10000||!ReadProcessMemory(process.Handle,(nint)address,b,(nuint)n,out var read)||read!=(nuint)n)throw new InvalidDataException("Unreadable metadata range");return b;}
  long image=process.MainModule!.BaseAddress.ToInt64();var gn=Read(image+0x2659bb0,16);long names=BitConverter.ToInt64(gn);int nameCount=BitConverter.ToInt32(gn,8),nameCap=BitConverter.ToInt32(gn,12);
  if(nameCount<1||nameCount>4000000||nameCap<nameCount||nameCap>4000000)throw new InvalidDataException("GNames bounds");
  var namePointers=Read(names,nameCount*8);var cache=new Dictionary<int,string>();
  string Name(int index){if(index<0||index>=nameCount)return "<invalid>";if(cache.TryGetValue(index,out var value))return value;long entry=BitConverter.ToInt64(namePointers,index*8);if(entry<0x10000)return "<null>";
   var b=Read(entry,256);bool wide=(BitConverter.ToInt32(b,8)&1)!=0;int end=20;if(wide){while(end+1<b.Length&&(b[end]!=0||b[end+1]!=0))end+=2;value=Encoding.Unicode.GetString(b,20,end-20);}else{while(end<b.Length&&b[end]!=0)end++;value=Encoding.UTF8.GetString(b,20,end-20);}cache[index]=value;return value;
  }
  if(Name(0)!="None")throw new InvalidDataException("GNames None identity");
  var go=Read(image+0x26d9cd8,16);long objects=BitConverter.ToInt64(go);int count=BitConverter.ToInt32(go,8),capacity=BitConverter.ToInt32(go,12);
  if(count<100||count>2000000||capacity<count||capacity>2000000)throw new InvalidDataException("GObjects bounds");
  var pointers=Read(objects,count*8);var paths=new Dictionary<long,string>();
  string ObjectName(byte[] b){var name=Name(BitConverter.ToInt32(b,0x48));int number=BitConverter.ToInt32(b,0x4c);return number>0?name+"_"+(number-1):name;}
  string PathName(long address){if(paths.TryGetValue(address,out var found))return found;var seen=new HashSet<long>();var parts=new List<string>();long at=address;while(at!=0&&seen.Add(at)&&parts.Count<32){var h=Read(at,0x60);parts.Add(ObjectName(h));at=BitConverter.ToInt64(h,0x40);}parts.Reverse();return paths[address]=string.Join('.',parts);}
  var wanted=new HashSet<string>(StringComparer.OrdinalIgnoreCase){"RoleInfo","AvatarInfo","RoleId","MainHand","OffHand","EquipList","MapName","CurMapID","RoleList","DeletingRoleList","AvatarInfoList","ActiveGameState","GetCurrentGameState","Default__MMOUIManager","MMOPlayerController","gs","ReturnValue","RoleName","dwRoleID","nSceneID","nSceneTempID","bySex","byCareer","byLevel","byLayer","dwPosX","dwPosY","dwPosZ","wDir","WeaponEffectIndex","WeaponUpgradePoint","nOverTime","nBeginTime","nSaveTime","nFaceType","nHairColor","nSkinColor","nHairType","byRequireChangeRoleName","nWingID","nShowType","nShowTypeNotSelect","arrCouturePart"};
  // Static scene metadata only: do not read inventories, names or attribute
  // values. These definitions bind a future normal-loading adapter to this build.
  wanted.UnionWith(new[]{"Pawn","PawnServerId","ServerID","ServerHeroID","ActorAttributes","HeroAttributes","LevelAttributes","LevelAttribute","ClassType","GenderType","PkValue","PkMode","Level","MaxLevel","CurrentExp","MaxExp","CurrentExp_HI","MaxExp_HI","HP","MP","MaxHP","MaxMP","bDead","IsGreyName","PlayerStartPosition","SetActorLevel","SetHP","SetMP","SetPkValue","RefreshAnim","EnterGame","OnEnterScene","OnLeaveScene","GetCollisionHeight","TeleportToScene","SendRequest_FinishLoading","NativePostSeamlessTravel","StartLongJump"});
  wanted.UnionWith(new[]{"AttributeList","TargetLocation","NotifyServerWhenFinish","SameScene","NeedToNotifyServer","inLoc","inRot","WorldInfo","Game","MainController","curPlayer","Controller","bNeedCommitPosition","LevelLoaded","IsLongJumping","NotifyServerAfterLongJump","LongJumpTargetLocation","JumpInSameScene","NextMap","StopMove","PlayTeleportEnterEffect","Location","Rotation","Physics","CollisionComponent","CylinderComponent","CollisionHeight"}); // Definition only; no live player attribute contents.
  var rows=new List<object>();var controllerInstances=new List<(long address,string path)>();var arrayOffsets=new Dictionary<string,int>();var roleOffsets=new Dictionary<string,int>(StringComparer.OrdinalIgnoreCase);var avatarOffsets=new Dictionary<string,int>(StringComparer.OrdinalIgnoreCase);bool role128=false,avatar56=false;int indexVerified=0,unreadable=0;
  for(int i=0;i<count;i++){
   long address=BitConverter.ToInt64(pointers,i*8);if(address<0x10000)continue;
   try{var h=Read(address,0x60);if(BitConverter.ToInt32(h,0x38)!=i)continue;indexVerified++;string name=Name(BitConverter.ToInt32(h,0x48));
    if(!wanted.Contains(name)&&!name.StartsWith("MMOPlayerController"))continue;
    string path=PathName(address);long klass=BitConverter.ToInt64(h,0x50);string className=Name(BitConverter.ToInt32(Read(klass,0x60),0x48));
    if(className=="MMOPlayerController"&&!name.StartsWith("Default__"))controllerInstances.Add((address,path));
    if(!path.StartsWith("MMOGame.MMOPlayerController.")&&!path.StartsWith("MMOGame.MMOUIManager.")&&!path.StartsWith("MMOGame.MMOActor.")&&!path.StartsWith("MMOGame.ActorAttribute.")&&!path.StartsWith("MMOGame.MMOGame.")&&!path.StartsWith("MMOGame.MMOPlayer.")&&!path.StartsWith("Engine.Actor.")&&!path.StartsWith("Engine.WorldInfo.")&&!path.StartsWith("Engine.Pawn.")&&path!="Engine.Controller.Pawn"&&!name.StartsWith("Default__MMOUIManager")&&className!="MMOPlayerController")continue;
    var record=new Dictionary<string,object?>{{"path",path},{"class",className},{"address",address.ToString("X")},{"object_index",i}};
    if(className.EndsWith("Property")){var p=Read(address,0xa0);int offset=BitConverter.ToInt32(p,0x9c);record["offset"]=offset;record["element_size"]=BitConverter.ToInt32(p,0x7c);record["array_dim"]=BitConverter.ToInt32(p,0x78);
     // Only the requested UProperty metadata tail, never receiver/gameplay data.
     if(className is "BoolProperty" or "ArrayProperty"){
      try {record["metadata_tail_a0_df"]=Convert.ToHexString(Read(address+0xa0,0x40));}catch(InvalidDataException){}
     }

     if(path is "MMOGame.MMOPlayerController.RoleList" or "MMOGame.MMOPlayerController.DeletingRoleList" or "MMOGame.MMOPlayerController.AvatarInfoList")arrayOffsets[name]=offset;
     const string rolePrefix="MMOGame.MMOPlayerController.RoleInfo.";if(path.StartsWith(rolePrefix,StringComparison.OrdinalIgnoreCase)&&!path[rolePrefix.Length..].Contains('.'))roleOffsets[path[rolePrefix.Length..]]=offset;
     const string avatarPrefix="MMOGame.MMOPlayerController.AvatarInfo.";if(path.StartsWith(avatarPrefix,StringComparison.OrdinalIgnoreCase))avatarOffsets[path[avatarPrefix.Length..]]=offset;
    }
    if(className=="ScriptStruct"){int structSize=BitConverter.ToInt32(Read(address,0x9c),0x98);record["properties_size"]=structSize;if(path=="MMOGame.MMOPlayerController.RoleInfo"&&structSize==128)role128=true;if(path=="MMOGame.MMOPlayerController.AvatarInfo"&&structSize==56)avatar56=true;}
    if(className=="Function"){var f=Read(address,0x108);record["function_flags"]=BitConverter.ToUInt32(f,0xe0);record["params_size"]=BitConverter.ToUInt16(f,0xf2);record["return_offset"]=BitConverter.ToUInt16(f,0xf4);long native=BitConverter.ToInt64(f,0x100);record["native_rva"]=native>=image&&native<image+process.MainModule.ModuleMemorySize?(native-image).ToString("X"):null;}
    rows.Add(record);
   }catch(InvalidDataException){unreadable++;}
  }
  var instances=new List<object>();foreach(var instance in controllerInstances){var arrays=new Dictionary<string,object>();foreach(var field in arrayOffsets){if(field.Value<0||field.Value>0x10000)continue;var a=Read(instance.address+field.Value,16);arrays[field.Key]=new{count=BitConverter.ToInt32(a,8),capacity=BitConverter.ToInt32(a,12)};}instances.Add(new{instance.path,address=instance.address.ToString("X"),arrays});}
  int currentState=BitConverter.ToInt32(Read(image+0x326c980,4));
  var roleSnapshots=new List<object>();
  if(captureOwnRoles&&role128&&roleOffsets.GetValueOrDefault("RoleName",-1)==0&&roleOffsets.GetValueOrDefault("dwRoleID",-1)==16){
   foreach(var instance in controllerInstances)foreach(string list in new[]{"RoleList","DeletingRoleList"}){
    if(!arrayOffsets.TryGetValue(list,out int offset))continue;var a=Read(instance.address+offset,16);int n=BitConverter.ToInt32(a,8),cap=BitConverter.ToInt32(a,12);long data=BitConverter.ToInt64(a);
    if(n<1||n>9||cap<n||cap>1024||data<0x10000)continue;var records=Read(data,n*128);
    for(int i=0;i<n;i++){var b=records.AsSpan(i*128,128).ToArray();var values=new Dictionary<string,object>();foreach(var field in roleOffsets)if(field.Key!="RoleName"&&field.Key!="arrCouturePart"&&field.Value>=16&&field.Value<=108)values[field.Key]=BitConverter.ToUInt32(b,field.Value);
     int chars=BitConverter.ToInt32(b,8),stringCap=BitConverter.ToInt32(b,12);long text=BitConverter.ToInt64(b);if(chars>0&&chars<=128&&stringCap>=chars&&stringCap<=1024&&text>=0x10000){string roleName=Encoding.Unicode.GetString(Read(text,chars*2)).TrimEnd('\0');values["RoleName_private_local_only"]=roleName;}
     roleSnapshots.Add(new{instance=instance.path,list,index=i,values});
    }
   }
  }
  var avatarSnapshots=new List<object>();
  if(captureOwnRoles&&avatar56&&avatarOffsets.GetValueOrDefault("RoleId",-1)==0&&avatarOffsets.GetValueOrDefault("MainHand",-1)==4&&avatarOffsets.GetValueOrDefault("OffHand",-1)==8&&avatarOffsets.GetValueOrDefault("EquipList",-1)==12&&arrayOffsets.TryGetValue("AvatarInfoList",out int avatarAt))foreach(var instance in controllerInstances){
   var a=Read(instance.address+avatarAt,16);int n=BitConverter.ToInt32(a,8),cap=BitConverter.ToInt32(a,12);long data=BitConverter.ToInt64(a);if(n<1||n>9||cap<n||cap>1024||data<0x10000)continue;var records=Read(data,n*56);
   for(int i=0;i<n;i++){int at=i*56;avatarSnapshots.Add(new{roleId=BitConverter.ToUInt32(records,at),mainHand=BitConverter.ToInt32(records,at+4),offHand=BitConverter.ToInt32(records,at+8),equipList=Enumerable.Range(0,11).Select(j=>BitConverter.ToInt32(records,at+12+j*4)).ToArray()});}
  }
  File.WriteAllText(System.IO.Path.Combine(output,"reflection-metadata.json"),JsonSerializer.Serialize(new{pid,read_only=true,names_none=Name(0),nameCount,count,capacity,indexVerified,unreadable,currentState,rows,instances,roleSnapshots,avatarSnapshots},new JsonSerializerOptions{WriteIndented=true}));
 }
}

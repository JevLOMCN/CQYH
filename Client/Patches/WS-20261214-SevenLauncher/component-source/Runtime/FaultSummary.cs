using System;
using System.IO;
using System.Linq;
using System.Text;

using System.Collections.Generic;

internal static class FaultSummary {
 static void Must(bool ok) {if(!ok)throw new InvalidDataException();}
 static uint U(BinaryReader r,long p) { Must(p>=0 && p<=r.BaseStream.Length-4);r.BaseStream.Position=p;return r.ReadUInt32(); }
 static ulong Q(BinaryReader r,long p) {Must(p>=0 && p<=r.BaseStream.Length-8);r.BaseStream.Position=p;return r.ReadUInt64();}
 static string? Parse(string f,int owner,DateTime began,uint ui) {
  using(var r=new BinaryReader(new FileStream(f,FileMode.Open,FileAccess.Read,FileShare.ReadWrite|FileShare.Delete))){
   Must(U(r,0)==0x504d444d);
   long count=U(r,8), start=U(r,12);Must(count<=256);
   var time=new DateTime(1970,1,1,0,0,0,DateTimeKind.Utc).AddSeconds(U(r,20)).ToLocalTime();
   long e=0,m=0,p=0;
   for(long i=0;i<count;i++){
    long a=start+12*i; uint type=U(r,a),len=U(r,a+4),addr=U(r,a+8);
    if(type==6 && len>=32)e=addr;
    if(type==4 && len>=4)m=addr;
    if(type==15 && len>=12)p=addr;
   }
   Must(e!=0 && m!=0 && p!=0 && (U(r,p+4)&1)!=0);
   uint pid=U(r,p+8),tid=U(r,e),code=U(r,e+8);
   if(pid!=owner || time<began.AddSeconds(-1) || time>DateTime.Now.AddSeconds(2))return null;
   ulong fault=Q(r,e+24);long n=U(r,m);Must(n<=4096);
   string result="未匹配模块";
   for(long i=0;i<n;i++){
    long a=m+4+108*i;ulong b=Q(r,a);
    if(fault<b || fault-b>=U(r,a+8))continue;
    long pos=U(r,a+20);uint sz=U(r,pos);Must(sz>0 && sz<=4096 && sz%2==0 && pos+4+sz<=r.BaseStream.Length);
    string name=Path.GetFileName(Encoding.Unicode.GetString(r.ReadBytes((int)sz)));
    if(!System.Text.RegularExpressions.Regex.IsMatch(name,@"^(MMOGame(-Win(32|64)-Shipping)?\.exe|KERNELBASE\.dll|ntdll\.dll|d3d(9|11)\.dll|dxgi\.dll|kernel32\.dll|user32\.dll|nvwgf2umx\.dll|atidxx64\.dll)$",System.Text.RegularExpressions.RegexOptions.IgnoreCase))name="其他模块";
    result=String.Format("{0}+0x{1:X} 版本标记={2:X8}",name,fault-b,U(r,a+16));
    if(code==0xc0000005 && fault-b==0x11c106 && U(r,a+16)==0x6a3bfbca &&
       name.Equals("MMOGame-Win64-Shipping.exe",StringComparison.OrdinalIgnoreCase) && U(r,e+160)>=240){
       long ctx=U(r,e+164);
       if(ctx>0 && ctx<=r.BaseStream.Length-240) {
         ulong index=Q(r,ctx+224);
         if(index==Q(r,ctx+168) && index<256 && Q(r,ctx+200)==13)
           result+=$" arrayIndex={index} nextToken=13";
       }
    }
    break;
   }
   return $"{time:O} exception=0x{code:X8} tid={tid} ui={tid==ui} {result}";
  }
 }
 public static string? Find(string root,int owner,DateTime began,uint ui){
  try{
   foreach(var f in new DirectoryInfo(root).EnumerateFiles("MMO-*.dmp")
     .Where(f=>(f.Attributes&FileAttributes.ReparsePoint)==0 && f.LastWriteTime>=began.AddSeconds(-1))
     .OrderByDescending(f=>f.LastWriteTimeUtc).Take(8)){
     try{var info=Parse(f.FullName,owner,began,ui);if(info!=null)return info;}catch{}
   }
  }catch{}
  return null;
 }
}

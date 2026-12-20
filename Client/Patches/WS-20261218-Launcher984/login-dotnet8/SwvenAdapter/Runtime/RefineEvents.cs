using System.Globalization;
using System.Text;
using Wushuang.Launcher.Core;
using Offer=RefineSession.Offer;
internal sealed class RefineEvents {
 internal readonly string Name="Launch_CQ_"+Guid.NewGuid().ToString("N")+".log";
 readonly byte[] table=BundledSwvenTables.Load();
 readonly byte[] buffer=new byte[16384];
 readonly StringBuilder fragment=new(96);
 readonly object gate=new();
 Offer? armed;
 FileStream? file;
 bool shown,opened,discard;
 DateTime since;
 internal string PathName=>Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.MyDocuments),"My Games",OwnedSwvenStartup.StartupUserProfile.FolderName,"MMOGame","Logs",Name);
 void Reset(){armed=null;shown=opened=discard=false;fragment.Clear();file?.Dispose();file=null;}
 internal void Arm(Offer? value){
    lock(gate){
      Reset();if(value==null)return;
      try{
         file=new FileStream(PathName,FileMode.Open,FileAccess.Read,FileShare.ReadWrite|FileShare.Delete,1,FileOptions.SequentialScan);
         file.Seek(0,SeekOrigin.End);
         since=DateTime.Now;armed=value;
      }catch(Exception e)when(e is IOException or UnauthorizedAccessException){Reset();}
    }
 }
 internal Offer? Poll(Offer? active){
   lock(gate){
     if(armed==null)return null;
     if(!ReferenceEquals(active,armed)||file==null){Reset();return null;}
     long count=file.Length-file.Position;
     if(count<0||count>262144){Reset();return null;}
     bool yes=false;
     while(count>0){
       int n=file.Read(buffer,0,(int)Math.Min(buffer.Length,count));
       if(n==0)break;
       count-=n;
       for(int i=0;i<n;i++){
         char c=(char)table[1280+buffer[i]];
         if(c=='\r')continue;
         if(c!='\n'){if(fragment.Length<88)fragment.Append(c);else discard=true;continue;}
         if(!discard&&fragment.Length>35&&fragment[0]=='['){
            string line=fragment.ToString();
            const string prefix="] DevGFxUI: CQREF1.";
            if(line.AsSpan(20).StartsWith(prefix,StringComparison.Ordinal)&&
                DateTime.TryParseExact(line.AsSpan(1,19),"yyyy.MM.dd-HH.mm.ss",CultureInfo.InvariantCulture,DateTimeStyles.None,out var when)
                &&when>=since.AddSeconds(-1)&&when<=DateTime.Now.AddSeconds(1)){
               switch(line[(20+prefix.Length)..]){
                case "SHOW":shown=true;opened=yes=false;break;
                case "OPEN":opened=shown;yes=false;break;
                case "NO":opened=yes=false;break;
                case "YES":if(opened)yes=(DateTime.Now-when).TotalSeconds<5;opened=false;break;
               }
            }
         }
         fragment.Clear();discard=false;
       }
     }
     if(!yes)return null;
     var result=armed;Reset();return result;
   }
 }
 internal async Task Run(Func<Offer?> current,Func<Offer,Task<bool>> accept,CancellationToken token){
    try{
     using var timer=new PeriodicTimer(TimeSpan.FromMilliseconds(75));
     while(await timer.WaitForNextTickAsync(token)){
       Offer? v;
       try{v=Poll(current());}
       catch(IOException){lock(gate)Reset();continue;}
       if(v!=null)await accept(v);
     }
    }catch(OperationCanceledException)when(token.IsCancellationRequested){}
    finally{lock(gate)Reset();}
 }
}

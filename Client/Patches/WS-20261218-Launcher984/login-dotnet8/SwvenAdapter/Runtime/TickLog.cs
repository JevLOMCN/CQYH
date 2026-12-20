// WatchV7
using System.Globalization;
using System.Text;

// Read only active UE3 logs opened during this launch. Retain no log text in reports.
internal sealed class TickLog(string root, DateTime start, string? sessionName=null)
{
    static readonly byte[] decode = Table();
    static byte[] Table()
    {
        uint seed=897502;
        var a=Enumerable.Range(0,256).Select(i=>(byte)i).ToArray();
        for(int i=0;i<256;i++) {
            seed=unchecked(seed*214013+2531011);
            int j=(int)(seed>>16)&255;
            (a[i],a[j])=(a[j],a[i]);
        }
        var inv=new byte[256];
        for(int i=0;i<256;i++) inv[a[i]]=(byte)i;
        return inv;
    }

    readonly byte[] buf=new byte[32768];
    readonly byte[] line=new byte[512];
    int used;
    long offset;
    string? selected, header;
    bool encoded, done,ambiguous;
    DateTime first,last;
    int count,swaps,recvErrors;
    int rankShows,rankPages,slowMessages,slowRanks,recvFaults;
    int lastMessage=-1,lastFaultMessage=-1;
    double worstMs,lastSlowMs;
    string? lastSlowKind,worstKind;
    DateTime? worstAt;
    static readonly string[] KnownSlow={"g2c_sync_game_data_begin","g2c_sync_spell_book","m2c_sync_real_money","m2c_query_ranklist","g2c_item_swap","g2c_sync_item_bag","g2c_char_appear","g2c_char_cast_spell","g2c_char_precast_spell","g2c_char_spell_effect","g2c_sync_npc_data","m2c_sync_role_info"};
    DateTime? lastRankShow,lastSlow;
    int resourceShows;
    DateTime? firstShow,lastShow,firstSwapError;
    public bool SwapFault => recvErrors>0;
    bool swap;
    long lastSeen=-1;
    public int Alerts {get;private set;}
    public bool Active {get;private set;}
    public object Snapshot => new {ambiguous,attached=selected!=null,active=Active,alerts=Alerts,
        tickCount=count,firstLocal=count==0?(DateTime?)null:first,lastLocal=count==0?(DateTime?)null:last,
        rankShows,rankPages,slowMessages,slowRanks,worstMs,worstKind,worstAt,lastSlowKind,lastSlowMs,lastMessage,lastFaultMessage,recvFaults,lastRankShow,lastSlow,swaps,swapErrors=recvErrors,resourceShows,firstShow,lastShow,firstSwapError};
    public void Feed(string text,long now)
    {
        if(text.Length<22 || text[0]!='[' || text[20]!=']')return;
        // Keep only numeric dispatch ids and counts. Do not export log content.
        int at=text.IndexOf("MessageHandler::OnRecv,msgid(",StringComparison.Ordinal);
        if(at>=0){
            var id=text.AsSpan(at+"MessageHandler::OnRecv,msgid(".Length);
            int close=id.IndexOf(')');
            if(close>0 && close<=4 && int.TryParse(id[..close],out int parsed) && parsed is >=0 and <=1023){
                lastMessage=parsed;
                if(parsed==662)rankPages++;
            }
        }
        if(text.Contains("[TRY] - Protected for __OnRecv",StringComparison.Ordinal)){
            recvFaults++;lastFaultMessage=lastMessage;
        }
        bool rank=text.Contains("MyPanel::UCShow: true",StringComparison.Ordinal) && text.EndsWith("UIComponent RankList]",StringComparison.Ordinal);
        bool slow=text.Contains("ProcessMsgTimeTooLong",StringComparison.Ordinal);
        if((rank||slow) && text.Length>=20 && DateTime.TryParseExact(text.AsSpan(1,19),"yyyy.MM.dd-HH.mm.ss",CultureInfo.InvariantCulture,DateTimeStyles.None,out var when)){
            if(rank){rankShows++;lastRankShow=when;}
            if(slow){
                slowMessages++;lastSlow=when;
                if(text.Contains("name:m2c_query_ranklist ",StringComparison.Ordinal))slowRanks++;
                int sep=text.LastIndexOf("costTime:",StringComparison.Ordinal);
                if(sep>=0 && double.TryParse(text.AsSpan(sep+9),NumberStyles.Float,CultureInfo.InvariantCulture,out var seconds) && seconds>=0 && seconds<3600)
                    {
                    lastSlowMs=Math.Round(seconds*1000,2);
                    lastSlowKind=KnownSlow.FirstOrDefault(n=>text.Contains("name:"+n+" ",StringComparison.Ordinal))??"other";
                    if(lastSlowMs>worstMs){worstMs=lastSlowMs;worstKind=lastSlowKind;worstAt=when;}
                }
            }
        }
        bool show=text.Contains("MyPanel::UCShow: true") && text.EndsWith("UIComponent MaterialPanel]",StringComparison.Ordinal);
        bool fault=swap && text.Contains("[TRY] - Protected for __OnRecv");
        if((show || fault) && DateTime.TryParseExact(text.AsSpan(1,19),"yyyy.MM.dd-HH.mm.ss",CultureInfo.InvariantCulture,
              DateTimeStyles.None,out var time)){
            if(show){resourceShows++;firstShow??=time;lastShow=time;}
            if(fault){recvErrors++;firstSwapError??=time;}
        }
        swap=text.EndsWith("]:g2c_item_swap",StringComparison.Ordinal);
        if(swap)swaps++;
        if(!text.EndsWith("[TRY] - Protected for EngineTick",StringComparison.Ordinal) ||
           !DateTime.TryParseExact(text.AsSpan(1,19),"yyyy.MM.dd-HH.mm.ss",CultureInfo.InvariantCulture,
                DateTimeStyles.None,out var stamp))return;
        if(count==0 || stamp<last || (stamp-last).TotalSeconds>2) {
            count=0; first=stamp; Active=false;
        }
        lastSeen=now;last=stamp;count++;
        if(!Active && count>=30 && (last-first).TotalSeconds>=2){Active=true;Alerts++;}
    }

    static FileStream Open(string f)=>new(f,FileMode.Open,FileAccess.Read,FileShare.ReadWrite|FileShare.Delete);
    string? Header(FileStream stream,out bool coded)
    {
        coded=false;
        if(stream.ReadAtLeast(buf.AsSpan(0,37),37,false)!=37)return null;
        coded=buf[0]!=(byte)'L';
        if(coded)for(int i=0;i<37;i++)buf[i]=decode[buf[i]];
        return Encoding.ASCII.GetString(buf,0,37);
    }
    public void Poll(long now,DateTime? wall=null)
    {
        if(done)return;
        if(selected==null){
            if((wall??DateTime.Now)-start>TimeSpan.FromMinutes(3)){done=true;return;}
            // With an explicit -LOG, wait for that one file. Never borrow a concurrent game's log.
            IEnumerable<string> candidates;
            if(sessionName!=null){
                if(!System.Text.RegularExpressions.Regex.IsMatch(sessionName,@"\ALaunch_CQ_[0-9a-f]{32}\.log\z")){
                    done=true;return;
                }
                var path=Path.Combine(root,sessionName);
                if(!File.Exists(path))return;
                candidates=new[]{path};
            }else candidates=Directory.EnumerateFiles(root,"Launch*.log");
            foreach(var path in candidates){
                if(sessionName==null){
                    var name=Path.GetFileNameWithoutExtension(path);
                    if(name!="Launch" && !(name.StartsWith("Launch_") && int.TryParse(name.AsSpan(7),out _)))continue;
                }
                try {
                    using var f=Open(path);
                    var h=Header(f,out var coded);
                    if(h==null || !h.StartsWith("Log: Log file open, ") ||
                       !DateTime.TryParseExact(h.AsSpan(20),"MM/dd/yy HH:mm:ss",CultureInfo.InvariantCulture,DateTimeStyles.None,out var date) ||
                       date<start.AddSeconds(-1) || date>start.AddMinutes(3))continue;
                    if(selected!=null){ambiguous=true;selected=null;done=true;return;}
                    selected=path;header=h;encoded=coded;
                }catch(IOException){}
            }
            if(selected==null)return;
        }
        using var stream=Open(selected);
        if(stream.Length<offset || Header(stream,out _)!=header){done=true;selected=null;Active=false;return;}
        stream.Position=offset;
        for(int block=0;block<16;block++){
            int n=stream.Read(buf);
            if(n==0)break;
            offset+=n;
            for(int i=0;i<n;i++){
                byte b=encoded?decode[buf[i]]:buf[i];
                if(b==10){
                    if(used>0 && used<line.Length && line[0]=='[')
                        Feed(Encoding.ASCII.GetString(line,0,used).TrimEnd('\r'),now);
                    used=0;
                }else if(used<line.Length)line[used++]=b;
            }
        }
        if(now-lastSeen>8000)Active=false;
    }
}

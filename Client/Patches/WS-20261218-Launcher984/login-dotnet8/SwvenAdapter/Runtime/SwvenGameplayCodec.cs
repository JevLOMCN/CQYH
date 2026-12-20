using System.Buffers.Binary;
using System.Text;
using System.IO.Compression;

// Exact legacy-WS -> owned swven translation. No data is taken from other
// players' captures; they establish layouts only. Unlisted layouts stay explicit.
static class SwvenGameplayCodec
{
    public sealed record Rule(ushort Target,int Length,string Meaning);
    public static readonly IReadOnlyDictionary<ushort,Rule> Fixed = new Dictionary<ushort,Rule> {
        [663]=new(663,10,"Sabac occupying guild"),
        [284]=new(287,3,"Sabac battle state"),
        [197]=new(199,10,"role team"),
        [250]=new(253,38,"shield added"),[251]=new(254,6,"shield removed"),
        [517]=new(517,6,"team leave"),[519]=new(519,10,"team member removed"),
        [520]=new(520,40,"team invitation"),[521]=new(521,52,"team settings"),
        [522]=new(522,51,"team member info"),[523]=new(523,7,"team member state"),
        [526]=new(526,43,"team query reply"),
        [530]=new(530,39,"social profile"),[533]=new(533,39,"friend added"),
        [534]=new(534,6,"friend removed"),[535]=new(535,38,"follower added"),
        [536]=new(536,38,"follower removed"),[538]=new(538,6,"enemy added"),
        [539]=new(539,6,"enemy removed"),
        [916]=new(400,20,"authoritative TopGrade five-attribute preview"),
        [42]=new(43,10,"return-selection notification"),
        [584]=new(584,27,"guild created"),
        [589]=new(589,6,"guild application accepted"),
        [591]=new(591,6,"guild application reviewed"),
        [597]=new(597,2,"guild disbanded"),
        [602]=new(602,3,"guild left"),
        [604]=new(604,10,"guild donation receipt"),
        [605]=new(605,10,"guild treasury update"),
        [611]=new(611,3,"guild application notification"),
        [623]=new(623,27,"joined guild notification"),
        [134]=new(135,2,"repair feedback"),
        [137]=new(138,4,"container capacity change"),
        [164]=new(166,6,"quest accepted"),
        [165]=new(167,10,"quest abandoned"),
        [166]=new(168,6,"quest completed"),
        [168]=new(170,10,"next circle quest"),
        [169]=new(171,18,"reward quest counters"),
        [171]=new(173,10,"shared quest"),
        [174]=new(176,6,"quest failed"),
        [176]=new(178,5,"kill quest completed"),
        [177]=new(179,4,"kill quest reset"),
        [178]=new(180,7,"reputation changed"),
        [253]=new(256,3,"soul inserted"),
        [254]=new(257,3,"soul removed"),
        [255]=new(258,6,"actual refined runes"),
        [256]=new(259,2,"weapon submitted"),
        [257]=new(260,2,"weapon returned"),
        [258]=new(261,3,"weapon upgrade result"),
        [261]=new(263,7,"authoritative item composition result"),
        [288]=new(291,5,"ordinary daily check-in state"),
        [289]=new(292,3,"ordinary daily check-in success"),
        [279]=new(282,4,"authoritative logout timer"),
        [293]=new(296,14,"gamble result"),
        [309]=new(312,10,"role makeover"),
        [317]=new(320,3,"selected mount"),
        [330]=new(333,6,"completed quest deleted"),
        [1001]=new(1001,14,"gateway error"),[514]=new(514,14,"social error"),[361]=new(364,18,"talent slot update"),
        [9]=new(9,14,"error"), [22]=new(23,338,"reputation"), [23]=new(24,6,"stall state"),
        [25]=new(26,8,"master"),[26]=new(27,6,"guild"),[33]=new(34,6,"game data end"),
        [38]=new(39,6,"server frame"),[105]=new(106,8,"combat stance"),[110]=new(111,7,"PK mode"),[40]=new(41,2,"leave scene"),
        [44]=new(45,15,"authoritative position"),[45]=new(46,6,"ping echo"),
        [46]=new(47,12,"walk"),[47]=new(48,12,"run"),[48]=new(49,13,"stop"),
        [49]=new(50,17,"passive movement"),[50]=new(51,10,"rotate"),
        [55]=new(56,7,"death"),[56]=new(57,7,"revive"),[59]=new(60,12,"mine"),[62]=new(63,7,"despawn"),
        [72]=new(73,7,"pet level"),[73]=new(74,7,"npc transform state"),[74]=new(75,7,"level"),
        [77]=new(78,7,"shared attribute"),[78]=new(79,14,"HP"),[79]=new(80,6,"MP"),
        [80]=new(81,10,"PK value"),[81]=new(82,13,"PK result"),[82]=new(83,7,"grey name"),
        [83]=new(84,7,"title equip"),
        [213]=new(215,7,"title added"),[214]=new(216,4,"title removed"),[86]=new(87,10,"power"),
        [89]=new(90,9,"learn skill"),[90]=new(91,4,"remove skill"),
        [93]=new(94,10,"precast"),[94]=new(95,25,"prepare"),[97]=new(98,28,"hit result"),
        [98]=new(99,13,"interrupt"),[99]=new(100,5,"cast over"),
        [100]=new(101,7,"skill slot"),[101]=new(102,6,"rune"),[102]=new(103,3,"unlock skill slot"),
        [104]=new(105,10,"HP delta"),[109]=new(110,10,"cooldown"),
        [116]=new(117,21,"new aura"),[117]=new(118,10,"remove aura"),
        [118]=new(119,21,"aura update"),[119]=new(120,22,"aura effect"),
        [123]=new(124,30,"missile"),[124]=new(125,18,"missile movement"),
        [125]=new(126,5,"skill level"),[126]=new(127,6,"skill points"),
        [129]=new(130,6,"item swap"),[136]=new(137,10,"money pickup"),[130]=new(131,4,"item delete"),
        [138]=new(139,13,"equipment appearance"),[143]=new(144,8,"durability"),
        [144]=new(146,7,"activate mount"),[145]=new(147,7,"riding"),[146]=new(148,6,"dismount"),
        [70]=new(71,11,"doodad remaining open count"),
        [152]=new(154,19,"doodad appear"),[154]=new(156,12,"doodad begin"),[155]=new(157,11,"doodad end"),
        [149]=new(151,30,"wallet delta"),[657]=new(657,6,"yuanbao"),[1010]=new(1010,14,"gateway heartbeat")
    };
    static ushort U16(ReadOnlySpan<byte> b,int o=0)=>BinaryPrimitives.ReadUInt16LittleEndian(b[o..]);
    static uint U32(ReadOnlySpan<byte> b,int o)=>BinaryPrimitives.ReadUInt32LittleEndian(b[o..]);
    static void P16(byte[] b,int o,ushort v)=>BinaryPrimitives.WriteUInt16LittleEndian(b.AsSpan(o),v);
    static void P32(byte[] b,int o,uint v)=>BinaryPrimitives.WriteUInt32LittleEndian(b.AsSpan(o),v);
    static void Require(bool valid,string message){if(!valid)throw new InvalidDataException(message);}
    static byte[] Remap(ReadOnlySpan<byte> b,ushort op){var r=b.ToArray();P16(r,0,op);return r;}
    // Shipping reads 52 handbook bitsets after the legacy completion data.
    // The backend owns 24; represent the remaining categories as unearned.
    static byte[] AchievementHandbookWidth(ReadOnlySpan<byte> b,ushort op){
        var r=new byte[b.Length+(52-24)*32];b.CopyTo(r);P16(r,0,op);P16(r,2,checked((ushort)r.Length));return r;
    }
    static void Variable(ReadOnlySpan<byte> b,int minimum){Require(b.Length>=minimum&&b.Length<=65535&&U16(b,2)==b.Length,"Variable frame boundary");}
    static bool Shared(byte id)=>(id>=2&&id<=64)||(id>=66&&id<=70)||(id>=77&&id<=88)||(id>=100&&id<=102)||(id>=106&&id<=108); // Exact native/common fields and audited equipment/talent wire IDs; excludes WP/109..114.
    // Gate uses Item15 even inside 192-byte guild rows. The game reads Item19.
    internal static byte[] GuildStorage(ReadOnlySpan<byte> b){
        var op=U16(b);
        static void Row(ReadOnlySpan<byte> from,Span<byte> to){
            var item=Item19(from,out var used);
            Require(used<=192&&item.Length<=192,"Guild storage item size");
            to.Clear();item.CopyTo(to);
        }
        switch(op){
        case 612: Require(b.Length==5&&b[2] is >=1 and <=7&&U16(b,3)<=4095,"Guild rights");break;
        case 613:{
            Variable(b,8);
            int count=U16(b,5);
            Require(b[4]<6&&count<=56&&b.Length==8+count*194,"Guild storage page");
            var frame=b.ToArray();ulong seen=0;
            for(int i=0;i<count;i++){
                int at=8+i*194;byte slot=b[at];Require(slot<56&&(seen&(1UL<<slot))==0,"Guild storage duplicate slot");
                seen|=1UL<<slot;
                Row(b.Slice(at+1,192),frame.AsSpan(at+1,192));
            }
            return frame;
        }
        case 614:case 619:{
            if(op==614)Variable(b,5);
            int offset=op==614?5:2,count=op==614?b[4]:1;
            Require(b.Length==offset+count*201,"Guild storage history size");
            var frame=b.ToArray();
            for(int i=0;i<count;i++){
                int at=offset+i*201+9;
                Row(b.Slice(at,192),frame.AsSpan(at,192));
            }
            return frame;
        }
        case 615:{
            Variable(b,8);Require(b[4]<6&&b[5]<56&&U16(b,6)==b.Length-8,"Guild deposit");
            var item=Item19(b[8..],out int used);
            Require(used==b.Length-8&&item.Length<=192,"Guild deposit item size");
            var frame=new byte[8+item.Length];b[..8].CopyTo(frame);item.CopyTo(frame,8);
            P16(frame,2,(ushort)frame.Length);P16(frame,6,(ushort)item.Length);return frame;
        }
        case 616:Require(b.Length==4&&b[2]<6&&b[3]<56,"Guild withdrawal");break;
        case 617:Require(b.Length==6&&b[2]<6&&b[3]<56&&b[4]<6&&b[5]<56,"Guild move");break;
        default:throw new InvalidDataException("Unknown guild storage frame");
        }
        return b.ToArray();
    }
    // Four records. Current Shipping consumes three equipment IDs followed by one extra DWORD.
    internal static byte[] Statue(ReadOnlySpan<byte> b){
        Require(b.Length==226&&U16(b)==665,"Guild statue boundary");
        var frame=new byte[242];P16(frame,0,665);
        for(int i=0;i<4;i++){
            var row=b.Slice(2+56*i,56);
            if(U32(row,0)==0)continue;
            int length=row.Slice(4,32).IndexOf((byte)0);
            Require(U32(row,0)<0x10000000&&length>0&&row[36]<7&&row[37] is 1 or 2,"Guild statue identity");
            _=new UTF8Encoding(false,true).GetCharCount(row.Slice(4,length));
            row.CopyTo(frame.AsSpan(2+60*i));
        }
        return frame;
    }
    public static bool TryDown(ReadOnlySpan<byte> b,out byte[] result,out string reason,byte? actualClass=null,bool sixMountSoulSlots=false,Action<byte,byte,uint>? observeItem=null){
        result=[];reason="layout not yet adapted";if(b.Length<2)throw new InvalidDataException("Missing opcode");var op=U16(b);
        if(op is 612 or 613 or 614 or 615 or 616 or 617 or 619){
            try{result=GuildStorage(b);reason="guild storage";return true;}
            catch(InvalidDataException){result=[];reason="rejected invalid guild storage frame";return false;}
        }
        if(op==665){
            try{result=Statue(b);reason="Sabac statue";return true;}
            catch(Exception ex) when(ex is InvalidDataException or DecoderFallbackException){result=[];reason="invalid statue";return false;}
        }
        if(SwvenInscriptionCodec.TryDown(b,out result,out reason))return true;
        if(SwvenDragonCodec.TryDown(b,out result,out reason))return true;
        if(op==537)return SwvenChatCodec.TryDown(b,out result,out reason);
        if(SwvenCombatCodec.TryDown(b,out result,out reason))return true;
        if(SwvenRankingCodec.TryDown(b,out result,out reason))return true;
        if(SwvenMailCodec.TryDown(b,out result,out reason))return true;
        if(SwvenCommerceCodec.TryDown(b,out result,out reason))return true;
        if(Fixed.TryGetValue(op,out var rule)) {
            Require(b.Length==rule.Length,"Fixed source boundary "+op);
            if(op==916){Require(b.Slice(2,8).IndexOfAnyExcept((byte)0)<0,"TopGrade reserved prefix");Require(U16(b,10)!=0||U16(b,12)!=0||U16(b,14)!=0||U16(b,16)!=0||U16(b,18)!=0,"Empty paid TopGrade preview");}
            if(op==77&&!Shared(b[2])){reason="attribute semantics differ";return false;}
            // The complete frame is already consumed. Isolate just this snapshot
            // if the region broadcast carries inconsistent HP values.
            if(op==78 && (U32(b,2)==0 || U32(b,6)>U32(b,10) || U32(b,10)>int.MaxValue)){
                reason="HP fields";return false;
            }
            if(op==79)Require(U32(b,2)<=int.MaxValue,"MP fields");
            if(op==288)Require(b[2]<=28&&b[3]<=1&&b[4]<=1,"Ordinary daily check-in state");
            if(op==289)Require(b[2]==1,"Ordinary daily check-in increment");
            if(op==261)Require(b[2]<=2&&U32(b,3)<=int.MaxValue&&(b[2]==0||U32(b,3)>0),"Actual compose result fields");
            if(op==602)Require(b[2] is 1 or 2,"Guild leave type");
            if(op is 584 or 623){int end=b[2..].IndexOf((byte)0);Require(end>0,"Joined guild name terminator");_=new UTF8Encoding(false,true).GetCharCount(b.Slice(2,end));}
            result=Remap(b,rule.Target);
            if(op is 144 or 145)result[6]=SwvenMountProjection.ToClient(result[6]);
            if(op==317)result[2]=SwvenMountProjection.ToClient(result[2]);
            reason=rule.Meaning;return true;
        }
        switch(op){
        case 585:
            Variable(b,10);
            Require(b[8]<=2&&b[9]<=12&&U32(b,4)>=b[9]&&b.Length==10+b[9]*229,"Guild page total and rows");
            result=b.ToArray();break;
        case 587:
            Require(b.Length==231&&U32(b,2)!=0,"Guild search result");
            result=b.ToArray();break;
        case 590:
            Variable(b,6);
            Require(b.Length==6+U16(b,4)*42,"Guild applicants record count");
            for(int at=6;at<b.Length;at+=42){
                Require(U32(b,at)!=0&&b[at+37]<7,"Guild applicant identity and class");
                Require(b.Slice(at+4,32).IndexOf((byte)0)>0,"Guild applicant name");
            }
            result=b.ToArray();break;
        case 360:
            Require((b.Length==82||b.Length==94)&&U32(b,2)!=0,"Talent snapshot boundary");
            if(actualClass is null||actualClass>6){reason="talent snapshot requires actual backend class";return false;}
            result=new byte[94];b.CopyTo(result);P16(result,0,363);P16(result,6,actualClass.Value);
            if(b.Length==82)P32(result,90,0x7fffffffu);break; // Actual seven rows retained; old six-row backend remains compatible.
        case 179:case 541:
            Variable(b,23);int first=b[20..].IndexOf((byte)0);Require(first>=1,"Chat message terminator");
            int nameAt=21+first;Require(nameAt<b.Length&&b[^1]==0&&b[nameAt..^1].IndexOf((byte)0)<0,"Chat speaker terminator");
            _=new UTF8Encoding(false,true).GetString(b.Slice(20,first));_=new UTF8Encoding(false,true).GetString(b[nameAt..^1]);
            result=Remap(b,op==179?(ushort)181:(ushort)541);break;
        case 24: Variable(b,6);Require(b.Length==6+b[5]*5,"Title rows");result=Remap(b,25);break;
        case 29:
            Variable(b,2388);Require(b.Length==2388&&U32(b,4)<512&&U32(b,4)==U32(b,8),"Achievement snapshot");
            result=AchievementHandbookWidth(b,30);break;
        case 218:
            Require(b.Length==10&&U32(b,2) is >0 and <512&&U32(b,6) is >0 and <=65535,"Achievement completion date");
            result=Remap(b,221);break;
        case 219:
            Variable(b,2392);Require(b.Length==2392&&U32(b,4)!=0&&U32(b,8)<512&&U32(b,8)==U32(b,12),"Achievement comparison");
            result=AchievementHandbookWidth(b,222);break;
        case 220:
            Require(b.Length==6&&U32(b,2) is >0 and <512,"Achievement reward");
            result=Remap(b,223);break;
        case 221:
            Require(b.Length==10&&U32(b,2)<128,"Achievement counter");
            result=Remap(b,224);break;
        case 222:
            Require(b.Length==10&&U32(b,2) is >0 and <24&&U32(b,6)<256,"Handbook activation");
            result=Remap(b,225);break;
        case 28:
            result=SwvenMountProjection.Snapshot(b,sixMountSoulSlots);break;
        case 142:result=ShopCatalog(b);break;
        case 150:
            reason="drop150 requires authenticated own signed12 envelope";return false;
        case 151:
            Variable(b,9);Require((b.Length-9)%22==0&&U32(b,5)==(b.Length-9)/22,"Drop rows");result=Remap(b,153);break;
        case 63: Variable(b,4);Require((b.Length-4)%4==0,"Despawn ID list");result=Remap(b,64);break;
        case 153: Variable(b,4);Require((b.Length-4)%17==0,"Doodad rows");result=Remap(b,155);break;
        case 135:
            Variable(b,8);var picked=Item19(b[8..],out var itemBytes);Require(itemBytes==b.Length-8,"Pickup item boundary");
            result=new byte[8+picked.Length];b[..8].CopyTo(result);picked.CopyTo(result,8);P16(result,0,136);P16(result,2,checked((ushort)result.Length));break;
        case 18: Variable(b,12);Require((b.Length-12)%6==0,"Skill book rows");result=Remap(b,19);break;
        case 19: Variable(b,4);Require((b.Length-4)%4==0&&b.Length<=4+52*4,"Skill slot rows");result=Remap(b,20);break;
        case 20: Variable(b,1581);Require(b.Length==1581+b[776]*64,"Quest count and record boundary");result=Remap(b,21);break;
        case 95:case 96:
            Variable(b,op==95?16:15);int prefix=op==95?16:15;
            Require(b.Length==prefix+b[prefix-1]*8,"Cast result target count");result=Remap(b,(ushort)(op+1));break;
        case 108: Variable(b,4);Require((b.Length-4)%28==0,"Cooldown rows");result=Remap(b,109);break;
        case 120: Variable(b,4);Require((b.Length-4)%15==0,"Aura rows");result=Remap(b,121);break;
        case 148: Variable(b,5);Require((b.Length-5)%48==0&&(b.Length-5)/48<=20,"Wallet rows");result=Remap(b,150);break;
        case 167: Variable(b,7);Require(b[^1]==0,"NPC dialogue terminator");result=Remap(b,169);break;
        case 75:
            Require(b.Length==46&&b[34..].IndexOfAnyExcept((byte)0)<0,"Experience extension has no native source");
            result=new byte[54];b[..34].CopyTo(result);P16(result,0,76);break;
        case 259: // WS has three reward slots, Shipping has four.
            Require(b.Length==31,"Decomposition result");
            result=new byte[39];P16(result,0,262);
            b.Slice(2,17).CopyTo(result.AsSpan(2));
            b.Slice(19,12).CopyTo(result.AsSpan(23));
            reason="Equipment decomposition result";return true;
        case 186:
            Require(b.Length==514,"Legacy client settings words");result=new byte[1026];b.CopyTo(result);P16(result,0,188);break;
        case 900:
            Require(b.Length==1026,"Owned full client settings words256");
            result=Remap(b,188);break;
        case 322:
            Variable(b,24);Require(b[4]==0&&b[5]<=7&&b[14]<=7&&b[23]<=7&&b.Length==24+5*b[23],"Server privilege snapshot");
            result=Remap(b,325);
            // Backend7 is the existing Supreme entitlement; Shipping uses CardType10 (TypeEnum9). Keep stored expiry/claim bits intact.
            if(result[5]==7)result[5]=10;if(result[14]==7)result[14]=10;for(int at=24;at<result.Length;at+=5)if(result[at]==7)result[at]=10;break;
        case 370:
            Require(b.Length==6&&U32(b,2)<=1,"Authoritative auto battle state");
            // Native CCB4EF tests this DWORD as result==0, not enabled state. Legacy370 is emitted only after successful configuration or pause/resume. Preserve backend authorization; never manufacture ACK from a client request.
            result=new byte[6];P16(result,0,373);break;
        case 187:
            Require(b.Length==13,"Variable delta boundary");result=Remap(b,189);break;
        case 76:
            Require(b.Length==6,"Extra experience boundary");result=new byte[10];P16(result,0,77);P32(result,2,U32(b,2));break;
        case 57:
            Require(b.Length==55,"Revive options boundary");
            for(int i=0;i<5;i++)Require(b[10+i*9]==i,"Revive option type/order");
            // Shipping B689E0 reads signed wait at +2 and clamps negative values itself.
            result=Remap(b,58);break;
        case 60:
            Require(b.Length==20&&U32(b,3)!=0&&b[16]<=100,"Appear fields");
            result=new byte[36];b.CopyTo(result);P16(result,0,61);
            result[17]=SwvenMountProjection.ToClient(result[17]);break;
        case 65:case 66:
            Require(b.Length==(op==65?16:58)&&U32(b,2)!=0,"NPC fields");
            result=new byte[op==65?32:74];P16(result,0,(ushort)(op+1));
            P32(result,6,U32(b,2));P32(result,10,U16(b,6));result[14]=b[10];result[15]=b[11];P32(result,16,U32(b,12));
            if(op==66)b[16..].CopyTo(result.AsSpan(32));break;
        case 67:
            Require(b.Length==93&&(U32(b,2)>>28)==2&&b[70]<=6&&b[71] is 1 or 2&&b[72]>0&&
                U32(b,85) is >0 and <=int.MaxValue&&U32(b,89)<=int.MaxValue,"Hero appearance fields");
            int heroNameEnd=b.Slice(6,32).IndexOf((byte)0),heroOwnerEnd=b.Slice(38,32).IndexOf((byte)0);
            Require(heroNameEnd>0&&heroOwnerEnd>0,"Hero appearance name terminators");
            _=new UTF8Encoding(false,true).GetString(b.Slice(6,heroNameEnd));
            _=new UTF8Encoding(false,true).GetString(b.Slice(38,heroOwnerEnd));
            result=Remap(b,68);break;
        case 215:
            Require(b.Length==11,"Trade state boundary");
            result=Remap(b,217);break;
        case 216:{
            Variable(b,10);
            Require(b[8]<6&&b[9]<=1,"Trade item slot");
            if(b[9]==0){
                Require(b.Length==10,"Trade removal boundary");
                result=Remap(b,218);
            }else{
                var tradeItem=Item19(b[10..],out int consumed);
                Require(consumed==b.Length-10&&tradeItem.Length<=ushort.MaxValue-10,"Trade item boundary");
                result=new byte[10+tradeItem.Length];
                b[..10].CopyTo(result);P16(result,0,218);P16(result,2,(ushort)result.Length);
                tradeItem.CopyTo(result,10);
            }
            break;
        }
        case 217:
            Require(b.Length==10,"Trade money boundary");
            result=Remap(b,219);break;
        case 68:
            Variable(b,5);Require(b.Length==5+4*b[4],"Shield list count");
            result=Remap(b,69);break;
        case 516:{
            Variable(b,55);int members=b[49];
            // Variable() has consumed a complete length-delimited packet. Never forward
            // a partial roster, and keep subsequent packets on their original boundaries.
            if(members is <1 or >20 || b.Length!=55+39*members){
                reason="invalid team roster count";return false;
            }
            result=new byte[55+43*members];b[..55].CopyTo(result);P16(result,2,(ushort)result.Length);
            for(int i=0;i<members;i++)b.Slice(55+39*i,39).CopyTo(result.AsSpan(55+43*i));
            break;
        }
        case 518:
            Require(b.Length==45,"Team member added");
            result=new byte[49];b.CopyTo(result);break;
        case 531:{
            Variable(b,6);int friends=b[5];
            Require(b.Length==6+82*friends,"Friend roster count");
            result=new byte[6+83*friends];b[..6].CopyTo(result);P16(result,2,(ushort)result.Length);
            // The client info record is 81 bytes. Group and mutual follow it.
            for(int i=0;i<friends;i++){
                int src=6+82*i,dst=6+83*i;
                b.Slice(src,80).CopyTo(result.AsSpan(dst));
                b.Slice(src+80,2).CopyTo(result.AsSpan(dst+81));
            }
            break;
        }
        case 532:
            Require(b.Length==82,"Friend info change");
            result=new byte[83];b.CopyTo(result);break;
        case 64:
            Require(b.Length==133&&U32(b,2)!=0&&b[7]<=6&&b[8] is 1 or 2,"Role appearance fields");
            if((U32(b,2)&0xff000000u)==0x2e000000u){reason="phantom uses native hero appearance";return false;}
            if(b[50]!=0){reason="stall appearance extension not mapped";return false;}
            int end=b.Slice(84,32).IndexOf((byte)0);Require(end>0,"Role name terminator");
            _=new UTF8Encoding(false,true).GetString(b.Slice(84,end));
            // Shipping 65 preserves the legacy player record through guild ID.
            // 32 scene samples: class/sex 7/8, avatars 20, HP/MP 32, name 84.
            // Do not substitute the old UE layout or import another realm's extension.
            result=new byte[145];
            b[..122].CopyTo(result);
            P16(result,0,65);
            break;
        case 17:case 128:case 35:
            Variable(b,op==17?10:op==35?41:4);int start=op==17?10:op==35?41:4;
            using(var output=new MemoryStream()){
                if(op==17)observeItem?.Invoke(0,0,0);
                output.Write(b[..start]);int at=start,count=0,mainHigh=-1,resourceHigh=-1;var guids=new HashSet<ulong>();var slots=new HashSet<ushort>();
                while(at<b.Length){var item=Item19(b[at..],out int used);TooltipTotals.Paint(item);var guid=BinaryPrimitives.ReadUInt64LittleEndian(item.AsSpan(1));
                    Require(guids.Add(guid)&&slots.Add((ushort)(item[13]*256+item[14])),"Duplicate item GUID/slot in snapshot");
                    if(item[13]==1)mainHigh=Math.Max(mainHigh,(int)item[14]);
                    if(item[13]==7)resourceHigh=Math.Max(resourceHigh,(int)item[14]);
                    if(op is 17 or 128)observeItem?.Invoke(item[13],item[14],U32(item,9));
                    output.Write(item);at+=used;count++;Require(count<=512,"Item count limit");}
                if(op==128)Require(count==1,"Item delta count");if(op==35)Require(count==b[40],"Equipment item count");
                result=output.ToArray();P16(result,0,(ushort)(op==17?18:op==35?36:129));P16(result,2,checked((ushort)result.Length));
                if(op==17)GuiTransitionMonitor.InventoryFrame(17,result,mainHigh,resourceHigh);
            }break;
        default:return false;
        }
        reason="audited conversion";return true;
    }
    internal static uint CatalogCrc(ReadOnlySpan<byte> bytes){
        uint crc=0xffffffffu;foreach(byte b in bytes){crc^=b;for(int bit=0;bit<8;bit++)crc=(crc>>1)^((crc&1)!=0?0xedb88320u:0u);}return ~crc;
    }
    // Current CFE020 allocates count*139 before inflating (old Gate emits130).
    // The first130 fields preserve the authoritative prices/requirements. The
    // new9 bytes control extra quota/count/confirmation features absent from
    // this native backend; they stay disabled instead of copying another realm.
    internal static byte[] ShopCatalog(ReadOnlySpan<byte> b){
        Variable(b,13);uint count=U32(b,8);Require(count>0&&count<=10000,"Shop count");
        var rows=new byte[checked((int)count*130)];using(var z=new ZLibStream(new MemoryStream(b[12..].ToArray()),CompressionMode.Decompress)){
            z.ReadExactly(rows);Require(z.ReadByte()==-1,"Shop inflated row boundary");
        }
        uint original=CatalogCrc(rows);Require(U32(b,4)==original||(original==0&&U32(b,4)==1),"Shop source CRC");
        var converted=new byte[checked((int)count*139)];for(int i=0;i<count;i++)rows.AsSpan(i*130,130).CopyTo(converted.AsSpan(i*139));
        using var stream=new MemoryStream();stream.Write(new byte[12]);using(var z=new ZLibStream(stream,CompressionLevel.Optimal,true))z.Write(converted);
        Require(stream.Length<=65535,"Shop compressed size");var result=stream.ToArray();P16(result,0,143);P16(result,2,checked((ushort)result.Length));
        uint crc=CatalogCrc(converted);P32(result,4,crc==0?1:crc);P32(result,8,count);return result;
    }
    // Current B3B4A0 reader: version19 inserts one DWORD after rune header24.
    // Legacy15 flags/tails emitted by Gate use the same bounded common fields.
    // Current B3B5D8 adds random attribute5 when the second flags word bit0 is set.
    internal static byte[] Item19(ReadOnlySpan<byte> b,out int used){
        Require(b.Length>=34&&b[0]==15,"Legacy item15 header");
        Require(BinaryPrimitives.ReadUInt64LittleEndian(b[1..])!=0&&U32(b,9)!=0&&b[13]<9,"Item identity/container");
        uint flags=U32(b,26),extra=U32(b,30);Require((extra&~1u)==0&&(flags&~0x49f81fu)==0,"Unsupported item extension flags");
        int at=34,available=b.Length;void Take(int n){Require(n>=0&&at<=available-n,"Truncated item tail");at+=n;}
        if((flags&1)!=0)Take(1);for(int i=0;i<4;i++)if((flags&(2u<<i))!=0)Take(2);if((extra&1)!=0)Take(2);
        int groups=U16(b,24)>>8;Require((U16(b,24)&0xff)<8,"Rune active index");
        for(int g=0;g<8;g++)if((groups&(1<<g))!=0){int begin=at;Take(6);uint mask=U16(b,begin);Require((mask&~63u)==0,"Rune mask");for(int i=0;i<6;i++)if((mask&(1u<<i))!=0)Take(2);}
        if((flags&0x800)!=0)Take(1);if((flags&0x1000)!=0)Take(11);if((flags&0x2000)!=0)Take(4);
        for(int i=0;i<3;i++)if((flags&(0x4000u<<i))!=0)Take(4);if((flags&0x80000)!=0)Take(4);
        if((flags&0x400000)!=0){Take(3);Require(b[at-3]<=60,"Holy level");}
        used=at;byte[] result=new byte[at+4];b[..26].CopyTo(result);result[0]=19;b.Slice(26,at-26).CopyTo(result.AsSpan(30));return result;
    }
    // Core senders verified against the Dec08 zero-resync upstream sequence.
    // New34 appends four bytes; the old Gate has no field for that extension.
    public static int ClientLength(ushort op)=>op==1002?40:op is >=1003 and <=1007?6:SwvenGameplayUpstreamProfile.Lengths.TryGetValue(op,out var n)?n:0;
    public static bool TryUpWire(ReadOnlySpan<byte> wire,out byte[] result,out string meaning){
        result=[];meaning="business mapping pending";if(wire.Length<2)return false;
        var op=U16(wire);int expected=ClientLength(op);
        Require(expected==-1?wire.Length>=4&&U16(wire,2)==wire.Length:expected>0&&wire.Length==expected,"Upstream exact frame boundary");
        byte[] clear=wire.ToArray();for(int i=4;i<clear.Length;i++)clear[i]^=129;
        GuiTransitionMonitor.FromClient(op,clear);
        if(SwvenChatCodec.IsUp(op)){
            bool accepted=SwvenChatCodec.TryUpClear(clear,out result,out meaning);
            if(accepted)for(int i=4;i<result.Length;i++)result[i]^=129;
            return accepted;
        }
        // Appearance returns the fully masked private906 frame; never mask twice.
        if(SwvenAppearanceCodec.TryUp(clear,out result)){meaning="authoritative appearance command";return true;}
        if(SwvenRankingCodec.TryUpClear(clear,out var ranking,out meaning)){result=ranking;for(int i=4;i<result.Length;i++)result[i]^=129;return true;}
        if(SwvenMailCodec.TryUpClear(clear,out result,out meaning)){for(int i=4;i<result.Length;i++)result[i]^=129;return true;}
        // Commerce returns clear legacy/private908 bytes; retain the old wire XOR once.
        if(SwvenCommerceCodec.TryUpClear(clear,out result,out meaning)){for(int i=4;i<result.Length;i++)result[i]^=129;return true;}
        if(SwvenPrivilegeCodec.TryUpClear(clear,out result,out meaning)){for(int i=4;i<result.Length;i++)result[i]^=129;return true;}
        if(SwvenDragonCodec.TryUpClear(clear,out result,out meaning)){for(int i=4;i<result.Length;i++)result[i]^=129;return true;}
        ushort target=op;int keep=clear.Length;
        switch(op){
        // Shipping inserts one request before the legacy trade range.
        // Keep each player decision separate, including lock, unlock and confirm.
        case 148:case 149:
            Require(clear.Length==6&&U32(clear,2)!=0,"Trade partner");
            target=(ushort)(op-1);break;
        case 150:
            Require(clear.Length==6&&U32(clear,2)<=int.MaxValue,"Trade money");
            target=149;break;
        case 151:
            Require(clear.Length==6&&clear[2]<6&&clear[3]<=1,"Trade slot");
            target=150;break;
        case 152:case 153:case 154:case 155:
            Require(clear.Length==2,"Trade decision");target=(ushort)(op-1);break;
        case 520:
            // A complete lookup with no target cannot be routed. Do not send it to Gate.
            Require(clear.Length==6,"Team lookup boundary");
            if(U32(clear,2)==0){meaning="empty team lookup";return false;}
            break;
        case 516:case 517:case 523:case 527:case 528:case 183:
            Require(clear.Length==6&&U32(clear,2)!=0,"Social target");
            if(op==183)target=181;
            break;
        case 519:Require(clear.Length==44&&U32(clear,8)!=0,"Team leader");break;
        case 521:Require(clear.Length==7&&U32(clear,2)!=0&&clear[6] is >=1 and <=3,"Team invitation");break;
        case 240:
            Require(clear.Length==8&&U32(clear,2)!=0&&clear[6]<=1&&clear[7]<=1,"Team answer");
            target=238;break;
        case 522:case 589:{
            Require(clear.Length==38,"Friend or shield request");
            // Prefer the selected player's stable ID; never forward stale name padding.
            if(U32(clear,2)!=0)clear.AsSpan(6).Clear();
            else {
                int nameBytes=clear.AsSpan(6).IndexOf((byte)0);
                Require(nameBytes is >0 and <25,"Social name boundary");
                _=new UTF8Encoding(false,true).GetCharCount(clear.AsSpan(6,nameBytes));
            }
            if(op==589)target=588;
            break;
        }
        case 524:Require(clear.Length==7&&U32(clear,2)!=0,"Friend group");break;
        case 525:Require(clear.Length==40,"Social profile");break;
        case 343: {
            Require(clear.Length==11,"TopGrade refine boundary");
            int first=BinaryPrimitives.ReadInt32LittleEndian(clear.AsSpan(3)),second=BinaryPrimitives.ReadInt32LittleEndian(clear.AsSpan(7));
            Require(first is >=-1 and <=4&&second is >=-1 and <=4&&(first<0||first!=second),"TopGrade lock indices");
            target=914;break;
        }
        case 304:Require(clear.Length==3,"TopGrade apply boundary");target=915;break;
        case 374:
            // Native minimap confirmation: 6 bytes carrying a desired boolean state.
            uint luckyMode=U32(clear,2);
            if(luckyMode>1){meaning="invalid Hongyun mode";return false;}
            target=119;P32(clear,2,luckyMode==1?900085u:900084u);break;
        case 24:
            Require(clear.Length==3,"Revive request boundary");
            // Shipping has a separate type-0 callback. This backend has no pending
            // revive transaction or cancel handler: drop locally without an ACK.
            if(clear[2]==0||clear[2]>4){meaning="revive cancellation or unsupported option has no backend mapping";return false;}
            break;
        case 10:case 11:case 12:case 14:case 16:case 17:case 18:case 19:case 20:case 21:case 23:
        case 25:case 30:case 31:case 32:case 38:case 39:case 40:
        case 44:case 45:case 48:case 49:case 51:case 58:case 65:
            break;
        case 581:
            // Gate maps the same request to c2m_guild_activity. Only the
            // authoritative manager can decide rights, costs and cooldowns.
            if(clear.Length!=6 || U32(clear,2) is <1 or >4){
                meaning="unknown guild activity";return false;
            }
            break;
        case 553:
            if(clear.Length!=7||clear[2]>2){meaning="unsupported guild page selector";return false;}
            clear[2]|=0x80; // Ask Manage for the actual realm-wide guild total.
            break;
        case 555:Require(clear.Length==31,"Guild search query");break;
        case 556:Require(clear.Length==31,"Guild application query");break;
        case 557:Require(clear.Length==2,"Guild applicants query");break;
        case 558:
            Require(clear.Length==7&&clear[2] is 1 or 2&&U32(clear,3)!=0,"Guild application review");
            break;
        case 515:case 1002:case 1003:case 1004:case 1005:case 1006:case 1007:break;
        // Native sender sites retain the exact container/slot/count fields.
        case 33:case 41:case 46:case 47:case 50:case 52:case 57:break;
        // Shop single/all/special repair retain their actual container and slot.
        case 53:case 54:case 55:break;
        // Portable repair inserts a new preceding request in this client.
        case 94:target=93;break;
        case 69:target=68;break;case 70:target=69;break;
        case 72:
            Require(clear.Length==6&&clear[2]==1&&clear[4]==1&&clear[3]!=clear[5],"Rune inheritance bag positions");target=71;break;
        case 73:case 77:
            Require(clear.Length==8&&SwvenInscriptionCodec.Position(clear[2],clear[3])&&U32(clear,4) is >0 and <=int.MaxValue,"Advanced/replacement rune request");target=(ushort)(op-1);break;
        case 74:case 78:
            Require(clear.Length==4&&SwvenInscriptionCodec.Position(clear[2],clear[3]),"Rune confirmation position");target=(ushort)(op-1);break;
        case 75:case 76:
            Require(clear.Length==5&&SwvenInscriptionCodec.Position(clear[2],clear[3])&&(op==75?clear[4]==1:clear[4]<=1),"Rune preset unlock/select");target=(ushort)(op-1);break;
        case 80:target=79;break;case 81:target=80;break;case 84:target=83;break;
        case 95:target=94;break;case 96:target=95;break;case 97:target=96;break;
        case 22:
            Require(clear.Length==6&&U32(clear,2)>0&&U32(clear,2)<=int.MaxValue,"Portal link request boundary");
            // Same new/legacy client link schema. Gate resolves map/link to the
            // real native origin; distance, level and destination stay authoritative.
            target=22;break;
        case 259:case 260:case 261:
            Require(clear.Length==(op==260?6:10),"Current talent request boundary");
            if(U32(clear,2)>6||(op==261&&U32(clear,6)>2)){meaning="talent slot unavailable on backend";return false;}
            target=(ushort)(op-2);break;
        case 116:Require(clear.Length==6,"Abandon quest request");target=115;break;
        case 117:Require(clear.Length==6,"Doodad interaction request");target=116;break;
        case 185:Require(clear.Length==2,"Normal logout request");target=183;break;
        case 34:Require(clear.Length==20,"Current skill request20 boundary");keep=16;break;
        case 71:Require(clear.Length==8,"Rune request boundary");target=70;break;
        case 87:Require(clear.Length==9,"Item lock request extension");target=86;keep=5;break;
        case 88:
            if(!ComposeRequest.Parse(clear,out uint formula,out _,out _,out _)){
                meaning="invalid compose request";return false;
            }
            result=new byte[6];P16(result,0,87);P32(result,2,formula);
            result[4]^=129;result[5]^=129;
            meaning="one authoritative compose transaction";return true;
        // Seven-class client quest link: quest ID and tracker selector. Accept extended selectors for configured routes only.
        // Gate 236 takes only the ID. GS checks ownership, destination and token.
        case 238:
            if(clear.Length!=10 || U32(clear,2) is 0 or >int.MaxValue || (U32(clear,6)!=0 && U32(clear,2) is not (1444 or 1445 or 1449 or 1450 or 1452 or 1454 or 1456 or 1460 or 1461 or 1481 or 1486 or 1502 or 1510 or 1512 or 1513 or 1525 or 1526 or 1527 or 1533 or 1560 or 1561 or 1562 or 1564 or 1565 or 1567 or 1601 or 1602 or 1604 or 1641 or 1643 or 1645 or 1647 or 1648 or 1649 or 1650 or 1652 or 1653 or 1654 or 1655 or 1656 or 1667 or 1668 or 1680 or 1681 or 1682 or 1683 or 1684 or 1687 or 1720 or 1722 or 1723 or 1725 or 1726 or 1800 or 1803 or 1804 or 1805 or 1806 or 1807 or 1899 or 1901 or 1902 or 1903 or 1904 or 1905 or 1906 or 1907 or 1908 or 1909 or 1910 or 1911 or 1912 or 1913 or 1914 or 1915 or 1916 or 1917 or 1918 or 1919 or 1920 or 1921 or 1922 or 1923 or 1924 or 1925 or 1926 or 1927 or 1928 or 1929 or 1930 or 1931 or 1932 or 1933 or 1934 or 1935 or 1936 or 1937 or 1938 or 1939 or 1940 or 1941 or 1942 or 1943 or 1944 or 1945 or 1946 or 1947 or 1948 or 1949 or 1950 or 1951 or 1952 or 1953 or 1954 or 2086 or 2087 or 2091 or 2095 or 2096 or 2097 or 2101 or 2102 or 2104 or 2105 or 2106 or 2107 or 2108 or 2116 or 2117 or 2118 or 2119 or 2120 or 2123 or 2124 or 2125 or 2126 or 2127 or 2129 or 2130 or 2133 or 2134 or 2135 or 2136 or 2137 or 2138 or 2140 or 2141 or 2142 or 2143 or 2144 or 2145 or 2146 or 2147 or 2148 or 2149 or 2150 or 2151 or 2152 or 2153 or 2154 or 2155 or 2156 or 2157 or 2158 or 2159 or 2160 or 2161 or 2162 or 2164 or 2165 or 2166 or 2167 or 2168 or 2169 or 2170 or 2171 or 2172 or 2173 or 2174 or 10000100 or 10000102)))
            {meaning="unsupported quest link selector";return false;}
            target=236;keep=6;break;
        case 114:Require(clear.Length==14,"Accept quest request");target=113;break;
        case 115:Require(clear.Length==10,"Complete quest request");target=114;break;
        case 118:Require(clear.Length==6,"NPC interaction request");target=117;break;
        case 124:Require(clear.Length==2,"Explore current grid");target=123;break;
        case 120:Require(clear.Length==6,"NPC option request");target=119;break;
        case 146:Require(clear.Length==3,"Title equip request");target=145;break;
        case 163:{
            // Current create-guild frame: size, UTF-8 name[25], optional announcement.
            if(clear.Length<29||clear.Length>130){meaning="invalid guild form length";return false;}
            int end=Array.IndexOf(clear,(byte)0,4,25);
            if(end<=4){meaning="invalid guild name";return false;}
            int last=Array.IndexOf(clear,(byte)0,29);
            if(last<0)last=clear.Length;
            if(last-29>100){meaning="invalid guild announcement";return false;}
            Array.Resize(ref clear,last+1);keep=clear.Length;
            Array.Clear(clear,end,29-end);
            P16(clear,2,(ushort)keep);
            target=161;break;
        }
        case 572:Require(clear.Length==5&&clear[2] is >=1 and <=7&&U16(clear,3)<=4095,"Guild storage permissions");break;
        case 573:Require(clear.Length==6&&clear[2]<6&&clear[3]<56&&clear[4]<6&&clear[5]<56,"Guild storage move");break;
        case 166:case 167:case 168:case 169:case 170:case 171:
            target=(ushort)(op-2);break;
        case 165:Require(clear.Length==6,"Guild donation request");target=163;break;
        case 174:Require(clear.Length==7,"Guild territory request");
            if(clear[2] is not (1 or 2)){meaning="unsupported guild territory type";return false;}
            target=172;break;
        case 157:case 159:
            Require(clear.Length==6&&U32(clear,2) is >0 and <512,"Achievement action");target=(ushort)(op-2);break;
        case 158:
            Require(clear.Length==6&&U32(clear,2)!=0,"Achievement comparison target");target=156;break;
        case 220: // Native CA6730, mounted book selection. The mount ID is one byte.
            if(!SwvenMountProjection.IsClientMount(clear[2])){meaning="unknown or retired mount ID";return false;}
            clear[2]=SwvenMountProjection.ToServer(clear[2]);target=218;break;
        case 221: // Native CA67F0, slot byte plus little-endian WORD mount ID.
            if(clear[2]>=6||U16(clear,3)>63||!SwvenMountProjection.IsClientMount(U16(clear,3))){meaning="invalid mount soul slot or ID";return false;}
            clear[3]=SwvenMountProjection.ToServer(clear[3]);target=219;break;
        //247 is a native2-byte query, not the legacy4-byte mount selection; unsupported.
        case 192:Require(clear.Length==3&&clear[2]<=2,"Pet mode request");target=190;break;
        case 193:Require(clear.Length==2,"Ordinary daily check-in request");target=191;break;
        case 103:Require(clear.Length==12,"Equipment inscription");target=102;break;
        case 211:Require(clear.Length==6,"Appearance change");target=209;break;
        case 200:Require(clear.Length==10&&U32(clear,2)<=11&&U32(clear,6)<=2,"Equipment remake type/recipe");target=198;break;
        case 218:
            Require(clear.Length==4&&clear[2]>=1&&clear[2]<=2&&clear[3]<28,"Current/previous monthly privilege claim");target=216;break;
        case 268:
            Require(clear.Length==20,"Two current damage protection rows");target=902;break;
        case 353:
            Require(clear.Length==66,"Four native basic potion protection rows");target=903;break;
        case 267:
            Require(clear.Length==26,"New bit-packed auto battle settings");target=900;break;
        case 269:
            Require(clear.Length==386,"New1536-group loot filter");target=901;break;
        case 271:
            Require(clear.Length==6&&U32(clear,2)<=1,"Auto battle pause/resume");target=269;break;
        case 138:
            Variable(clear,4);Require((clear.Length-4)%5==0,"Settings upload rows");
            using(var settings=new MemoryStream()){
                settings.Write(new byte[4]);var seen=new HashSet<byte>();
                for(int at=4;at<clear.Length;at+=5){Require(seen.Add(clear[at]),"Duplicate settings index");settings.Write(clear,at,5);}
                if(settings.Length==4){meaning="empty settings upload";return false;}
                result=settings.ToArray();P16(result,0,137);P16(result,2,checked((ushort)result.Length));
                for(int i=4;i<result.Length;i++)result[i]^=129;meaning="persist all 256 settings indices";return true;
            }
        default:return false;
        }
        result=clear.AsSpan(0,keep).ToArray();P16(result,0,target);
        for(int i=4;i<result.Length;i++)result[i]^=129;meaning=op==34?"skill prefix16; new extension retained in protocol evidence":"verified core request";return true;
    }
}

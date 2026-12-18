// Offline prototype. One policy per child process, single monitor thread.
enum Health { Normal, Slow, Stalled, Loop, Stabilizing, Unknown }
readonly record struct Decision(Health State, bool HoldRank, bool SaveIncident, bool Recovered);
sealed class HangPolicy
{
    bool hold, saved, loop;
    long healthySince=-1, previous=-1;
    int good;
    public Decision Observe(long now, bool? responsive, long stalledMs, bool engineActive)
    {
        if(previous>=0 && now<previous) throw new ArgumentOutOfRangeException(nameof(now));
        if(previous>=0 && now-previous>5000) ResetEvidence();
        previous=now;
        bool start=false;
        if(engineActive || (responsive==false && stalledMs>=500)) hold=true;
        if(engineActive || (responsive==false && stalledMs>=2000)){
            start=!saved;
            saved=true;
            loop|=engineActive;
        }
        if(engineActive || responsive!=true){
            ResetEvidence();
            var state=engineActive ? Health.Loop : responsive==null ? Health.Unknown :
                saved ? (loop?Health.Loop:Health.Stalled) : hold?Health.Slow:Health.Normal;
            return new(state,hold,start,false);
        }
        if(!hold)return new(Health.Normal,false,false,false);
        if(healthySince<0)healthySince=now;
        if(++good<3 || now-healthySince<850)return new(Health.Stabilizing,true,false,false);
        bool closed=saved;
        hold=saved=loop=false;
        ResetEvidence();
        return new(Health.Normal,false,false,closed);
    }
    void ResetEvidence(){healthySince=-1;good=0;}
}

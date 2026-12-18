using CqyhConsole.Core;
using Xunit;
public class SiegePlanTests
{
    [Fact] public void ScheduleRoundTripAndNoConcurrentReplacement(){
        var dir=Directory.CreateTempSubdirectory();
        try{
            var file=Path.Combine(dir.FullName,"ws-sabac-once.txt");
            var plan=new SiegePlan(234,1000,1600,0,0,0,0,0);
            plan.Save(file,950,null);
            Assert.Equal(plan,SiegePlan.Load(file));
            var later=plan with {Id=235,Start=1600,End=2200};
            Assert.Throws<IOException>(()=>later.Save(file,960,null));
            Assert.Throws<InvalidOperationException>(()=>later.Save(file,1100,plan));
            later.Save(file,1600,plan);
            Assert.Equal(later,SiegePlan.Load(file));
        }finally{dir.Delete(true);}
    }
    [Fact] public void CrossMidnightAndRewardValidation(){
        var start=SiegePlan.Epoch(new DateTime(2026,12,17,23,55,0,DateTimeKind.Local));
        var p=new SiegePlan(888,start,start+600,1,0,0,0,0);
        Assert.Equal(18,SiegePlan.Local(p.End).Day);
        var dir=Directory.CreateTempSubdirectory();
        try{
            var path=Path.Combine(dir.FullName,"plan");
            Assert.Throws<InvalidDataException>(()=>p.Save(path,start,null));
            Assert.Throws<InvalidDataException>(()=>(p with{Mode=0,End=start}).Save(path,start,null));
            Assert.Throws<InvalidDataException>(()=>(p with{Mode=0}).Save(path,p.End,null));
            var custom=p with{Leader=91195,LeaderCount=1};
            custom.Save(path,start,null);
            Assert.Equal(custom,SiegePlan.Load(path));
        }finally{dir.Delete(true);}
    }
}
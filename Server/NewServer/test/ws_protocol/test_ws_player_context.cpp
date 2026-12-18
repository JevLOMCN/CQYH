#include "ws_player_context.h"
#include <cassert>
int main(){
    cqyh::ws::PlayerContext c;
    assert(!c.Level(31));c.Observe(101,31,7);assert(c.Level(31)==7);
    assert(!c.Scene(101));c.EnterScene(101,142);assert(c.Scene(101)==142);
    c.EnterScene(999,142);assert(!c.Scene(999));
    c.LevelUp(31,8);assert(c.Level(31)==8);c.LevelUp(31,0);assert(c.Level(31)==8);
    c.Observe(102,31,9);assert(c.Level(31)==9);
    assert(!c.Scene(101)&&!c.Scene(102));c.EnterScene(102,143);assert(c.Scene(102)==143);
    c.Forget(101);assert(c.Level(31)==9); // Old disconnect cannot remove a new owner.
    c.Observe(102,32,2);assert(!c.Level(31)&&c.Level(32)==2);
    c.Forget(102);assert(!c.Level(32));c.Forget(102);
    c.Observe(0,31,1);c.Observe(103,0,1);c.Observe(104,0xffffffffu,1);c.Observe(105,31,0);
    assert(!c.Level(31)&&!c.Level(0)&&!c.Level(0xffffffffu));
    assert(!c.Refinement(999));
    c.Observe(201,41,35);c.Refinement(201)->Request(1,7);c.Refinement(201)->ready=true;c.Refinement(201)->runes={32011,32151};
    c.Observe(202,42,35);assert(!c.Refinement(202)->pending);
    c.Observe(203,41,35);assert(!c.Refinement(201)&&!c.Refinement(203)->pending);
    c.Forget(201);assert(c.Refinement(203));
    c.Forget(203);assert(!c.Refinement(203));
}

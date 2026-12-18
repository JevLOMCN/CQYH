#include "ws_pose_event.h"
#include <cassert>
#include <initializer_list>
#include <cstdio>
using cqyh::pose::Event;
int main(){
    for(int fps: {10,20,30,60}){
        for(int i=0;i<2;++i){
            Event e;
            e.Start(i,0,fps);
            int action=i?4000:4001;
            assert(e.Spell()==action);
            e.ClientReady(8001-action,0);
            assert(e.Poll(0,false)==Event::Wait);
            e.ClientReady(action,1);
            e.Effect(1,fps);
            assert(e.Poll(1,false)==Event::Wait);
            for(int n=2;n<5*fps;++n){
                e.Effect(n,fps);assert(e.Poll(n,true)==Event::Wait);
            }
            assert(e.Poll(5*fps,false)==Event::Play);
            e.Result(true,5*fps,fps);
            e.Effect(5*fps+1,fps);
            assert(e.Poll(6*fps,false)==Event::Play);
            e.Result(true,6*fps,fps);
            e.Effect(6*fps+1,fps);
            assert(e.Poll(7*fps,false)==Event::Confirm);
            e.Start(!i,10*fps,fps);
            e.Start(i,10*fps+1,fps);
            e.ClientReady(8001-action,10*fps+2);
            assert(e.Spell()==action && e.Poll(10*fps+2,false)==Event::Wait);
            assert(e.Poll(12*fps,false)==Event::Play);
            e.Result(false,12*fps,fps);
            assert(e.Poll(12*fps,false)==Event::Wait && e.Poll(13*fps,false)==Event::Play);
        }
    }
    puts("pose state tests PASS");
}

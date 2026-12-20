#include <cassert>
#include <cstdlib>
#include <cstdio>
#include <chrono>
#include <atomic>
#include <new>
#include "../../NewServer/inc/gameworld/ws_hunt_path.h"
using namespace cqyh::hunt;
static std::atomic<unsigned> calls{0};
void* operator new(std::size_t n) {
    ++calls;
    if(void* p=std::malloc(n))return p;
    throw std::bad_alloc();
}
void operator delete(void*p) noexcept {std::free(p);}
void operator delete(void*p,std::size_t) noexcept {std::free(p);}
int main(){
    static Search s;
    Cell p{};
    const auto flat=[](Cell&){return true;};
    assert(Inside(0,0,512,512)&&Inside(1023,1023,512,512));
    assert(!Inside(1024,1,512,512)&&!Inside(1,1024,512,512));
    assert(s.next({0,0,0},{1023,1023,0},512,512,flat,p)&&p.x==p.y&&p.x>0);
    if(p.x<1023)assert(s.next(p,{1023,1023,0},512,512,flat,p)&&p.x==1023&&p.y==1023);
    assert(!s.next({0,0,0},{1024,0,0},512,512,flat,p));
    assert(!s.next({0,0,0},{2,2,0},512,512,[](Cell& q){return q.x!=0&&q.y!=0;},p));
    auto maze=[](Cell& q){return q.x!=20||q.y==28;};
    p={10,10,0};int turns=0;
    while((p.x!=30||p.y!=10)&&turns++<30){
        Cell old=p;
        assert(s.next(old,{30,10,0},512,512,maze,p));
        while(old.x!=p.x||old.y!=p.y){
            old.x+=(p.x>old.x)-(p.x<old.x);old.y+=(p.y>old.y)-(p.y<old.y);
            assert(maze(old));
        }
    }
    assert(p.x==30&&p.y==10);
    // Barricade, one occupied guard tile, and a mob on the other side.
    assert(!OpenCell(1,15,false,false,false));
    assert(OpenCell(1,15,true,false,false));
    assert(!OpenCell(15,15,true,false,false));
    assert(OpenCell(1,15,false,false,true));
    assert(OpenCell(1,15,false,true,false));
    auto gate=[](Cell& q){
        if(q.x==20&&q.y>=10&&q.y<=20)return false;
        bool guard=q.x==20&&q.y==21;
        bool mob=q.x==25&&q.y==21;
        return OpenCell(guard||mob,15,false,false,mob);
    };
    Cell q{17,21,0};int detour=0;
    while((q.x!=25||q.y!=21)&&detour++<20){
        Cell turn{};
        assert(s.next(q,{25,21,0},512,512,gate,turn));
        while(q.x!=turn.x||q.y!=turn.y){
            q.x+=(turn.x>q.x)-(turn.x<q.x);q.y+=(turn.y>q.y)-(turn.y<q.y);
            assert(gate(q));
        }
    }
    assert(q.x==25&&q.y==21);
    RouteGuard guard{};
    Cell a{10,10,0},b{11,10,0},c{20,10,0};
    for(int f=0;f<32;f+=8)assert(!guard.retry(a,c,f,32,192));
    assert(guard.retry(a,c,32,32,192)&&guard.blocked(11,10,33));
    Cell alternative{};
    assert(s.next(a,c,512,512,[&](Cell& pos){return !guard.blocked(pos.x,pos.y,33);},alternative));
    assert(alternative.y!=a.y);
    assert(!guard.blocked(11,10,224));
    RouteGuard bounce{};
    for(int i=0;i<5;i++)assert(!bounce.retry(i%2?b:a,i%2?a:b,i*8,32,192));
    assert(bounce.retry(b,a,40,32,192));
    RouteGuard straight{};
    for(int i=0;i<250;++i)assert(!straight.retry({i,1,0},{i+4,1,0},i*8,32,192));
    auto start=std::chrono::steady_clock::now();
    unsigned before=calls.load();int pass=0;
    for(int i=0;i<50000;++i){
        int n=1+i%512;
        if(s.next({0,0,0},{n,n,0},512,512,flat,p)&&p.x==n&&p.y==n)++pass;
    }
    auto ms=std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now()-start).count();
    assert(pass==50000&&calls==before);
    std::printf("PASS routes=%d bytes=%zu new_calls=%u ms=%lld detour=%d\n",pass,sizeof(s),calls.load()-before,(long long)ms,turns);
}

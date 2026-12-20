#pragma once
#include <algorithm>
#include <cstdint>
#include <cstring>

namespace cqyh::hunt {
struct Cell { int x,y,z; };
// Only the chased monster may occupy the endpoint. Native movement still
// enforces collision, and a pickup needs an unoccupied destination.
inline bool OpenCell(unsigned count,unsigned capacity,bool shared,bool self,bool monsterGoal){
    return self||monsterGoal||(count<capacity&&(shared||!count));
}
// Local to one automated route. Remember failed first steps, not destinations:
// another approach to the same monster may still work.
struct RouteGuard {
    struct Block {int x{},y{},until{};};
    Block blocks[4]{};
    unsigned cursor{};
    Cell last{},prior{},attempt{};
    int since{},samples{};
    void reset(){samples=0;}
    bool blocked(int x,int y,int frame)const{
        for(const auto& b:blocks)if(frame<b.until&&x==b.x&&y==b.y)return true;
        return false;
    }
    bool retry(Cell from,Cell turn,int frame,int delay,int expiry){
        auto sign=[](int x){return (x>0)-(x<0);};
        Cell next{from.x+sign(turn.x-from.x),from.y+sign(turn.y-from.y),from.z};
        auto same=[](Cell a,Cell b){return a.x==b.x&&a.y==b.y;};
        bool stuck=samples&&same(last,from)&&same(next,attempt);
        bool loop=samples>=2&&same(prior,from)&&same(next,last);
        if(!stuck&&!loop)since=frame;
        prior=last;last=from;attempt=next;
        if(samples<2)++samples;
        if(frame-since<delay)return false;
        blocks[cursor++%4]={next.x,next.y,frame+expiry};
        reset();return true;
    }
};
inline bool Inside(int x,int y,int cx,int cy) {
    return x>=0 && y>=0 && x>=cx-512 && x<cx+512 && y>=cy-512 && y<cy+512;
}
// Reusable per simulation thread, never stored on a character. Open set uses
// indexed decrease-key, so reparenting cannot overflow a duplicate-entry heap.
class Search {
    static constexpr int capacity=4096, slots=8192;
    struct Node { Cell pos; int g,h,parent,index; };
    Node nodes[capacity];
    int heap[capacity], count, used;
    std::uint16_t table[slots];
    bool before(int a,int b) const {
        auto& x=nodes[a]; auto& y=nodes[b];
        return x.g+x.h==y.g+y.h ? x.h<y.h : x.g+x.h<y.g+y.h;
    }
    void put(int i,int id){heap[i]=id;nodes[id].index=i;}
    void raise(int i,int id) {
        while(i && before(id,heap[(i-1)/2])){put(i,heap[(i-1)/2]);i=(i-1)/2;}
        put(i,id);
    }
    int pop(){
        int result=heap[0], last=heap[--count], i=0;
        while(2*i+1<count){
            int child=2*i+1;
            if(child+1<count&&before(heap[child+1],heap[child]))++child;
            if(!before(heap[child],last))break;
            put(i,heap[child]);i=child;
        }
        if(count)put(i,last);
        nodes[result].index=-1;return result;
    }
    static int sign(int d){return (d>0)-(d<0);}
public:
    // Returns one straight segment. A partial route is usable only if it
    // improved distance before exhausting the budget. Never skip corners.
    template<class Ground>
    bool next(Cell start,Cell goal,int cx,int cy,Ground ground,Cell& out,int limit=1536){
        if(!Inside(start.x,start.y,cx,cy)||!Inside(goal.x,goal.y,cx,cy))return false;
        std::memset(table,0,sizeof(table));count=used=0;
        auto add=[&](Cell p,int cost,int parent){
            unsigned slot=(unsigned(p.x)*73856093u ^ unsigned(p.y)*19349663u)&(slots-1);
            while(table[slot]){
                int id=table[slot]-1;auto& n=nodes[id];
                if(n.pos.x==p.x&&n.pos.y==p.y){
                    if(n.index>=0&&cost<n.g){n.g=cost;n.parent=parent;n.pos=p;raise(n.index,id);}
                    return;
                }
                slot=(slot+1)&(slots-1);
            }
            if(used==capacity)return;
            int dx=std::abs(goal.x-p.x),dy=std::abs(goal.y-p.y);
            int id=used++;table[slot]=std::uint16_t(id+1);
            nodes[id]={p,cost,10*(std::max)(dx,dy)+4*(std::min)(dx,dy),parent,0};
            raise(count++,id);
        };
        add(start,0,-1);int best=0;
        while(count && limit-->0 && used<capacity){
            int id=pop();const auto& n=nodes[id];
            if(n.h<nodes[best].h)best=id;
            if(!n.h)break;
            constexpr int dx[]={1,0,-1,0,1,-1,-1,1},dy[]={0,1,0,-1,1,1,-1,-1};
            bool open[4]{};
            for(int i=0;i<8;++i){
                if(i>=4&&(!open[i-4]||!open[(i-3)%4]))continue;
                Cell p{n.pos.x+dx[i],n.pos.y+dy[i],n.pos.z};
                if(!Inside(p.x,p.y,cx,cy)||!ground(p))continue;
                if(i<4)open[i]=true;
                add(p,n.g+(i<4?10:14),id);
            }
        }
        if(!best||(!count&&nodes[best].h))return false;
        int sx=0,sy=0;
        while(best){
            auto p=nodes[best].pos;best=nodes[best].parent;
            auto prev=nodes[best].pos;
            int x=sign(p.x-prev.x),y=sign(p.y-prev.y);
            if(x!=sx||y!=sy)out=p;
            sx=x;sy=y;
        }
        return true;
    }
};
}

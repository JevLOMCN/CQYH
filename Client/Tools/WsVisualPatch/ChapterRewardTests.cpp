#include "ChapterRewardContract.h"
#include <cassert>
#include <iostream>
int main(){
    using namespace ws::chapter;
    std::array<unsigned char,NativeSize> original{};for(std::size_t i=0;i<original.size();++i)original[i]=static_cast<unsigned char>(i);
    std::array<unsigned char,ShadowSize> view{};
    unsigned checked=0;
    for(int force=0;force<64;++force){
        std::memcpy(original.data()+4,&force,4);const auto before=original;
        for(auto caller:Consumers){
            assert(Shadow(original.data(),original.size(),6,caller,force,view));
            assert(original==before);
            assert(!std::memcmp(view.data(),original.data(),0x110));
            assert(!std::memcmp(view.data()+0x130,original.data()+0x130,NativeSize-0x130));
            for(unsigned i=0;i<8;++i){std::int32_t id{},count{};
                std::memcpy(&id,view.data()+0x50+6*32+i*4,4);
                std::memcpy(&count,view.data()+0x110+6*32+i*4,4);
                assert(id==kSorcererRewards[force].ids[i]&&count==kSorcererRewards[force].counts[i]);++checked;}
        }
        for(int cls=-1;cls<=7;++cls)if(cls!=6)assert(!Shadow(original.data(),original.size(),cls,Consumers[0],force,view));
    }
    assert(!Shadow(nullptr,NativeSize,6,Consumers[0],30,view));
    assert(!Shadow(original.data(),NativeSize-1,6,Consumers[0],63,view));
    assert(!Shadow(original.data(),NativeSize,6,0,63,view));
    assert(!Shadow(original.data(),NativeSize,6,Consumers[0],64,view));
    assert(!Shadow(original.data(),NativeSize,6,Consumers[0],30,view));
    assert((kSorcererRewards[30].ids==std::array<std::int32_t,8>{391,401,1370001,1370201,80001,0,0,0}));
    std::cout<<checked<<" chapter reward pairs, overlapping schema, original six isolation and boundaries passed\n";
}

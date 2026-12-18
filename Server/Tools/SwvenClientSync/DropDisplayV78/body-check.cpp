#include "DropSnapshot.h"
#include <fstream>
#include <iterator>
#include <cassert>
#include <cstdio>
int main(){using namespace owned_drop_packet;std::ifstream file("fixtures/actual150.bin",std::ios::binary);std::vector<unsigned char> b((std::istreambuf_iterator<char>(file)),{}),out;int checks=0;
assert(Native(b,out));++checks;assert(out.size()==38&&U16(out,0)==152&&U16(out,2)==38);++checks;
assert(std::equal(b.begin()+4,b.end(),out.begin()+12));++checks;
for(size_t i=4;i<12;i++){assert(out[i]==0);++checks;}
assert(U32(out,12)==0x1001291e&&U32(out,16)==0x5000000e&&U16(out,20)==35920&&U16(out,22)==13296&&U16(out,24)==1348&&U32(out,26)==91127&&U32(out,30)==1&&U32(out,34)==0);++checks;
for(size_t n=0;n<b.size();++n){assert(!Native(Bytes(b).first(n),out)&&out.empty());++checks;}
for(unsigned owners=0;owners<100;++owners){auto v=b;v.resize(30+4*owners);v[2]=static_cast<unsigned char>(v.size());v[3]=static_cast<unsigned char>(v.size()>>8);std::memcpy(v.data()+26,&owners,4);for(unsigned i=0;i<owners;++i){unsigned id=i+1;std::memcpy(v.data()+30+i*4,&id,4);}assert(Native(v,out)&&std::equal(v.begin()+4,v.end(),out.begin()+12));++checks;}
printf("PASS %d actual packet native field/offset/owner preservation checks\n",checks);}

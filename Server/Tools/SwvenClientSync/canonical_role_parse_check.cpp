// Offline only: validates the actual own-backend creation record. No engine
// addresses are called; no running process or remote server is accessed.
#include "../../../Client/Tools/SwvenLoginTrace/OwnedCanonicalRoles.h"
#include <fstream>
#include <iostream>
#include <iterator>
int wmain(int argc,wchar_t** argv){
 if(argc!=2)return 2;std::ifstream input(argv[1],std::ios::binary);
 std::vector<unsigned char> p((std::istreambuf_iterator<char>(input)),{});
 if(p.size()!=96||owned_canonical_roles::U16(p,0)!=1005)return 3;
 owned_canonical_roles::ParsedRole role;std::string error;
 if(!owned_canonical_roles::Parse94(std::span<const unsigned char>(p).subspan(2),role,error,owned_canonical_roles::Kind::Create)){std::cerr<<error;return 4;}
 if(role.value.saveTime||role.value.deleteTime||role.value.upgrade||role.value.beginTime||role.value.level!=p[69]||role.name.empty()||role.name.size()>24)return 5;
 auto altered=p;altered[63]=7;
 if(owned_canonical_roles::Parse94(std::span<const unsigned char>(altered).subspan(2),role,error,owned_canonical_roles::Kind::Create))return 6;
 altered=p;std::fill(altered.begin()+6,altered.begin()+31,'A');
 if(owned_canonical_roles::Parse94(std::span<const unsigned char>(altered).subspan(2),role,error,owned_canonical_roles::Kind::Create))return 7;
 std::cout<<"PASS actual own create record: complete bounded name/real zero level; stale creation metadata ignored; invalid career/name rejected; no native calls.\n";return 0;
}

// Offline schema checks using this session's own real C++ begin packet.
// Does not instantiate Adapter, touch a process, or call engine addresses.
#include "../../../Client/Tools/SwvenLoginTrace/OwnedSceneEnvelope.h"
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
int wmain(int argc,wchar_t** argv){
 if(argc!=2)return 2;
 std::ifstream input(argv[1],std::ios::binary);
 std::vector<unsigned char> p((std::istreambuf_iterator<char>(input)),{});
 unsigned checks=0;auto check=[&](bool ok,const char* why){++checks;if(!ok)throw std::runtime_error(why);};
 try {
  owned_scene_begin::Begin b;std::string why;
  check(owned_scene_begin::Parse(p,b,why),"real own 176-byte begin rejected");
  check(b.role&&b.mapTemplate&&b.level<=b.maxLevel,"actual identity/level");
  const auto actualRole=b.role;std::vector<unsigned char> envelope(24+p.size());
  std::memcpy(envelope.data(),"OWNSCNE1",8);envelope[8]=12;envelope[10]=176;
  std::memcpy(envelope.data()+12,&actualRole,4);envelope[16]=1;
  std::memcpy(envelope.data()+24,p.data(),p.size());
  owned_scene_envelope::View view;
  check(owned_scene_envelope::Parse(envelope,actualRole,1,view)&&view.body.size()==176,"owned envelope");
  check(!owned_scene_envelope::Parse(envelope,actualRole+1,1,view),"wrong selected role accepted");
  check(!owned_scene_envelope::Parse(envelope,actualRole,2,view),"old selection epoch accepted");
  for(size_t n=0;n<envelope.size();++n)check(!owned_scene_envelope::Parse(std::span<const unsigned char>(envelope).first(n),actualRole,1,view),"truncated envelope accepted");
  auto badEnvelope=envelope;badEnvelope[0]^=1;check(!owned_scene_envelope::Parse(badEnvelope,actualRole,1,view),"wrong envelope version accepted");
  for(size_t n=0;n<p.size();++n)check(!owned_scene_begin::Parse(std::span<const unsigned char>(p).first(n),b,why),"truncated packet accepted");
  auto bad=p;bad.push_back(0);check(!owned_scene_begin::Parse(bad,b,why),"trailing byte accepted");
  for(auto at:{2,26,42,66,74,94,122,126,133,142,175}){
   bad=p;bad[at]=1;check(!owned_scene_begin::Parse(bad,b,why),"unknown extension accepted");
  }
  for(auto [at,value]:{std::pair{130,7},std::pair{131,0},std::pair{131,3},std::pair{140,7},std::pair{138,0},std::pair{139,0},std::pair{141,0}}){
   bad=p;bad[at]=static_cast<unsigned char>(value);check(!owned_scene_begin::Parse(bad,b,why),"invalid semantic field accepted");
  }
  bad=p;bad[132]=0;check(owned_scene_begin::Parse(bad,b,why)&&b.level==0,"real level zero must not be rewritten");
  bad=p;bad[10]=0x78;bad[14]=0x12;check(owned_scene_begin::Parse(bad,b,why)&&b.exp==owned_scene_begin::U64(bad,10),"64-bit experience lost");
  b.x=29680;b.y=16400;b.z=1624;auto foot=owned_scene_begin::Foot(b);
  check(std::abs(foot.x-37652.0234375f)<0.01f&&std::abs(foot.y-55120.390625f)<0.01f&&foot.z==6496.0f,"native log coordinate match");
  check(owned_scene_begin::Yaw(0)==57344&&owned_scene_begin::Yaw(1024)==0,"legacy direction conversion");
  std::cout<<"PASS "<<checks<<" own scene schema/bounds/coordinate checks; no engine calls; loading not verified.\n";
  return 0;
 }catch(const std::exception& ex){std::cerr<<ex.what()<<'\n';return 1;}
}

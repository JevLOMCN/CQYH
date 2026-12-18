#include "OwnedAssistFeature.h"
#include "OwnedReturnIdentityPolicy.h"
#pragma once
#include "OwnedCanonicalRoleBridge.h"
#include "OwnedSceneEnvelope.h"
#include "SceneBoundaryProvider.h"
#include "Attribute14BoundaryProvider.h"
#include "OwnedContainerSizes.h"
#include "OwnedSceneArrival.h"
#include <memory>

namespace owned_scene_bridge {
inline bool Enabled(){wchar_t v[2]{};return GetEnvironmentVariableW(L"CQYH_SWVEN_CANONICAL_SCENE_ADAPTER",v,2)&&v[0]==L'1';}
struct Session {
 DWORD thread=0;std::uint32_t role=0,currentMap=0;std::uint64_t epoch=0;
 std::vector<unsigned char> verifiedBody;
 std::unique_ptr<owned_scene_provider::Provider> provider;
 std::unique_ptr<owned_scene_begin::Adapter> adapter;
 std::unique_ptr<owned_attribute14_provider::Attestor> attributeAttestor;
};
inline Session session;
struct RetiredSelection {std::uint32_t role=0;std::uint64_t epoch=0,generation=0;void* controller=nullptr;void* pawn=nullptr;};
inline RetiredSelection retired;
inline void OnSavedReturn(unsigned char* image){
 retired.role=session.role;retired.epoch=session.epoch;retired.generation=owned_role_bridge::savedReturnGeneration;
 retired.controller=owned_scene_provider::Read<void*>(image,0x3089c00+0x81c);
 retired.pawn=owned_scene_provider::Read<void*>(retired.controller,584);session=Session{};
}
inline bool ListedRole(unsigned char* image,std::uint32_t role){
 auto* c=owned_scene_provider::Read<void*>(image,0x3089c00+0x81c);
 if(!owned_canonical_roles::Memory(c,0x7b8))return false;
 auto* data=owned_scene_provider::Read<unsigned char*>(c,0x7a8);
 int count=owned_scene_provider::Read<int>(c,0x7b0),cap=owned_scene_provider::Read<int>(c,0x7b4);
 if(count<1||count>9||cap<count||cap>1024||!owned_canonical_roles::Memory(data,size_t(count)*128))return false;
 for(int i=0;i<count;++i)if(owned_scene_provider::Read<unsigned>(data+i*128,16)==role)return true;
 return false;
}
inline bool Begin(void* self,const unsigned char* frame,int size,FILE* log,bool* arrived=nullptr){
 if(arrived)*arrived=false;
 if(!Enabled())return false;
 auto* image=reinterpret_cast<unsigned char*>(GetModuleHandleW(nullptr));
 std::vector<unsigned char> clear;
 if(self!=image+0x315dcd0||!owned_role_bridge::Decode(frame,size,clear)||clear.size()<24){
  fprintf(log,"Scene begin rejected: session/signature envelope\n");fflush(log);return true;
 }
 const auto role=owned_canonical_roles::U32(clear,12);
 const auto epoch=owned_scene_begin::U64(clear,16);
 owned_scene_envelope::View view;
 if(!ListedRole(image,role)){
  fprintf(log,"Scene begin rejected: role not in actual current controller RoleList\n");fflush(log);return true;
 }
 std::string envelopeWhy;
 if(!owned_scene_envelope::Parse(clear,role,epoch,view,&envelopeWhy)){
  fprintf(log,"Scene begin rejected: %s\n",envelopeWhy.c_str());fflush(log);return true;
 }
 if(session.thread&&session.thread!=GetCurrentThreadId()){
  fprintf(log,"Scene begin rejected: current message thread differs from accepted scene thread\n");fflush(log);return true;
 }
 if(session.epoch&&(session.epoch!=epoch||session.role!=role)){
  // A genuine return1009 must have completed before a new role's signed begin.
  // Require a fresh accepted-selection generation and native Selecting state.
  if(view.opcode!=12||epoch<=session.epoch||owned_scene_provider::Read<unsigned>(image,0x326c980)!=2){
   fprintf(log,"Scene begin rejected: selected role/epoch differs without native return-to-selection\n");fflush(log);return true;
  }
  session=Session{};
 }
 session.thread=GetCurrentThreadId();session.role=role;session.epoch=epoch;
 session.verifiedBody.assign(view.body.begin(),view.body.end());
 if(view.opcode==39||view.opcode==41){
  bool applied=false;
  if(session.provider&&session.adapter){
   auto boundary=session.provider->Make();
   if(view.opcode==39)applied=owned_scene_arrival::Arrival(image,view.body,role,session.currentMap,boundary,log);
   else if(session.provider->AuthoritativeDestinationKnown(owned_canonical_roles::U32(view.body,6))){
    applied=owned_scene_arrival::Change(image,view.body,boundary,log);
    if(applied)session.currentMap=owned_canonical_roles::U32(view.body,6);
   }
  }
  if(arrived)*arrived=view.opcode==39&&applied;
  fprintf(log,"Canonical scene operation=%u applied=%d; real backend acknowledgement only\n",unsigned(view.opcode),applied);fflush(log);
  SecureZeroMemory(clear.data(),clear.size());return true;
 }
 if(view.opcode==15){
  const auto state=owned_scene_provider::Read<unsigned>(image,0x326c980);
  bool applied=session.adapter&&(state==3||state==4)&&owned_container_sizes::Apply(image,view.body,log);
  fprintf(log,"Canonical container source: applied=%d state=%u\n",applied,state);fflush(log);
  SecureZeroMemory(clear.data(),clear.size());return true;
 }
 if(view.opcode==14){
  if(!session.adapter){fprintf(log,"Attribute14 rejected: no accepted real begin\n");fflush(log);return true;}
  if(!session.attributeAttestor)session.attributeAttestor=std::make_unique<owned_attribute14_provider::Attestor>(image,log);
  auto* facade=image+0x3089c00;auto* controller=owned_scene_provider::Read<void*>(facade,0x81c);
  auto* pawn=owned_scene_provider::Read<void*>(controller,0x248);auto* attrs=owned_scene_provider::Read<void*>(pawn,0x660);
  owned_attribute14::Boundary b;b.imageBase=reinterpret_cast<uintptr_t>(image);b.gameThreadId=session.thread;
  b.currentOwnedDiagnostic=[](){return Enabled()&&GetCurrentThreadId()==session.thread;};
  b.currentState=[&](){return owned_scene_provider::Read<unsigned>(image,0x326c980);};
  b.attestShipping=[&](auto){return owned_role_bridge::ModuleIdentity(image,"084cece9319d45d5dcd9702c79d7c78dc922c0ade300c965ed1b32b5d058d26e","c0c1e4921f7f7a2e5bfcc83c10d2749717bdc6126433cd9ef3061a2dd98b84c5");};
  b.attestCurrentMetadata=[](auto m){return session.attributeAttestor->Validate(m);};
  b.verifyRealBackendPayload=[](auto body){return body.size()==session.verifiedBody.size()&&!std::memcmp(body.data(),session.verifiedBody.data(),body.size());};
  b.attestLiveFacadePawnAttributes=[](auto f,auto p,auto a){return session.attributeAttestor->Objects(f,p,a);};
  b.attestNativeHelpers=[&](){return session.attributeAttestor->NativeHelpers(pawn);};
  auto r=owned_attribute14::Apply14(b,facade,pawn,attrs,view.body);
  fprintf(log,"Canonical attribute14: applied=%d notified=%u reason=%s\n",r.applied,r.notified,r.reason.c_str());fflush(log);
  SecureZeroMemory(clear.data(),clear.size());return true;
 }
 if(!session.provider){
  owned_scene_provider::Host h;h.messageThread=session.thread;h.log=log;
  h.ownedSession=[](){return Enabled()&&GetCurrentThreadId()==session.thread;};
  h.selectedRole=[](){return session.role;};h.selectedEpoch=[](){return session.epoch;};
  h.verifiedBackendBody=[](auto body,const auto& b,auto e){return e==session.epoch&&b.role==session.role&&body.size()==session.verifiedBody.size()&&std::memcmp(body.data(),session.verifiedBody.data(),body.size())==0;};
  h.realBackendNoHero=[](auto id){owned_scene_begin::Begin b;std::string why;return id==session.role&&owned_scene_begin::Parse(session.verifiedBody,b,why)&&b.role==id;};
  session.provider=std::make_unique<owned_scene_provider::Provider>(std::move(h));
  auto boundary=session.provider->Make();
  boundary.canRebindSavedRole=[](void* c,void* p,unsigned current,unsigned controller,unsigned selected,std::uint64_t epoch){
   return owned_return_identity::Permit(retired.generation&&retired.generation==owned_role_bridge::returnedListGeneration,
    c==retired.controller,p==retired.pawn,retired.epoch,epoch,retired.role,current,controller,selected);
  };
  session.adapter=std::make_unique<owned_scene_begin::Adapter>(std::move(boundary));
 }
 auto result=session.adapter->Apply(view.body);
 if(result.code!=owned_scene_begin::Code::Rejected)session.currentMap=result.source.mapTemplate;
 if(result.code==owned_scene_begin::Code::Applied){
  if(retired.generation)fprintf(log,"Saved-return selected identity rebound from verified role=%u to role=%u epoch=%llu; normal Begin commit\n",retired.role,role,static_cast<unsigned long long>(epoch));
  retired=RetiredSelection{};
 }
 if(result.code==owned_scene_begin::Code::Applied&&!owned_assist_feature::ApplyVerifiedBegin(image,view.opcode,view.body,session.thread,log))fprintf(log,"Canonical auto-battle feature initialization rejected; no guessed flags applied\n");
 fprintf(log,"Canonical scene begin: code=%d reason=%s map=%u center=%.2f/%.2f/%.2f; real loader completion still required\n",int(result.code),result.reason.c_str(),result.source.mapTemplate,result.clientCenter.x,result.clientCenter.y,result.clientCenter.z);fflush(log);
 SecureZeroMemory(clear.data(),clear.size());return true;
}
}

#include "HandbookSorcererPolicy.h"
#include <cassert>
#include <iostream>
using namespace ws_handbook;
int main(){
 for(auto token:{L"ht_Rune_Sorcerer",L"htRune_Sorcerer",L"E_ht_Rune_Sorcerer"})assert(ResolveSorcererRune(L"EHANDBOOK_TYPE",token)==1024);
 for(auto token:{L"ht_Rune_Spear",L"ht_Rune_Warrior",L"ht_Air_Blue",L"ht_Total",L"htRune_SorcererX",L"HTRUNE_SORCERER"})assert(!ResolveSorcererRune(L"EHANDBOOK_TYPE",token));
 assert(!ResolveSorcererRune(L"EPlayerClass",L"htRune_Sorcerer"));
 wchar_t text[]=L"ht_Rune_Sorcerer";FStringView s{text,17,17};assert(BoundedToken(s)&&*BoundedToken(s)==L"ht_Rune_Sorcerer");s.length=0;assert(!BoundedToken(s));s.length=129;assert(!BoundedToken(s));s.length=17;s.capacity=16;assert(!BoundedToken(s));
 std::int32_t types[7]={16,17,18,19,20,24,1024};assert(ReadyToReveal(types,7,8,48));
 assert(!ReadyToReveal(types,6,8,48)&&!ReadyToReveal(types,7,8,0)&&!ReadyToReveal(types,7,8,47)&&!ReadyToReveal(types,7,8,49));
 types[6]=22;assert(!ReadyToReveal(types,7,8,48));types[6]=1024;types[5]=21;assert(!ReadyToReveal(types,7,8,48));types[5]=24;
 assert(!ReadyToReveal(nullptr,7,8,48)&&!ReadyToReveal(types,7,6,48)&&!ReadyToReveal(types,7,129,48));
 std::cout<<"Exact namespace/token and bounded FString checks passed\n";
}

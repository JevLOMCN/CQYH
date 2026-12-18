#include <algorithm>
#include <cstdio>
using INT64=long long;
struct ExtraParam { int m_nX[4]; };
struct Bullet { INT64 x; INT64 GetX(){return x;} void SetX(INT64 value){x=value;} };
void ActualPlayerFormula(Bullet* bullet,const ExtraParam& p)
{
            const INT64 attack=std::max<INT64>(0,bullet->GetX()-p.m_nX[0]);
            bullet->SetX(p.m_nX[2]+(p.m_nX[1]>0?attack*p.m_nX[3]/p.m_nX[1]:0));
}
int main()
{
    const ExtraParam cases[]={
        {{30,16000,15,8000}},
        {{35,17000,17,8500}},
        {{40,19000,19,9500}},
        {{50,21000,25,10500}},
        {{30,16000,15,8000}},
        {{35,17000,17,8500}},
        {{40,19000,19,9500}},
        {{50,21000,25,10500}},
        {{30,16000,15,8000}},
        {{35,17000,17,8500}},
        {{40,19000,19,9500}},
        {{50,21000,25,10500}},
        {{35,18000,17,9000}},
        {{45,19500,22,9750}},
        {{55,21000,27,10500}},
        {{65,24000,32,12000}},
        {{35,18000,17,9000}},
        {{45,19500,22,9750}},
        {{55,21000,27,10500}},
        {{65,24000,32,12000}},
        {{35,18000,17,9000}},
        {{45,19500,22,9750}},
        {{55,21000,27,10500}},
        {{65,24000,32,12000}}
    };
    int checked=0,oldFailures=0;
    for(const auto& p:cases)for(INT64 base=0;base<=4096;++base)
    {
        Bullet b{p.m_nX[0]+base*p.m_nX[1]/10000};
        const INT64 expected=p.m_nX[2]+base*p.m_nX[3]/10000;
        ActualPlayerFormula(&b,p);
        if(b.x!=expected){std::printf("FAIL base=%lld expected=%lld actual=%lld\n",base,expected,b.x);return 1;}
        if(p.m_nX[2]!=expected)++oldFailures;
        ++checked;
    }
    if(oldFailures==0)return 2;
    std::printf("{\"success\":true,\"native_formula_cases\":%d,\"old_zero_random_failures\":%d,\"ws_verified\":false}\n",checked,oldFailures);
    return 0;
}

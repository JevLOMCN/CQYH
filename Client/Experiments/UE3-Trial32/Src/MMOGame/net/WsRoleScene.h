#pragma once
// Pure decoding of authenticated application payloads. No transport, engine offsets or external process access.
#include <string.h>
namespace CQWsRoleScene
{
using namespace ExternalMessage;
typedef unsigned char Octet;
inline UINT16 Read16(const Octet* p) { return UINT16(p[0] | (UINT16(p[1])<<8)); }
inline UINT32 Read32(const Octet* p) { return Read16(p) | (UINT32(Read16(p+2))<<16); }
inline bool Capacities(const void* data,UINT32 size,G2C_SYNC_CONTAINER_SIZES& out)
{
    const Octet* p=static_cast<const Octet*>(data);
    if(!p || (size!=sizeof(out) && size!=11) || Read16(p)!=g2c_sync_container_sizes ||
       p[3]>64 || p[4]>216 || p[9]>216) return false;
    // Native has eight bags. The extra WS bag has no native index.
    memcpy(&out,p,sizeof(out));
    return true;
}
inline bool Money(const void* data,UINT32 size,G2C_SYNC_MONEY& out)
{
    const Octet* p=static_cast<const Octet*>(data);
    if(!p || (size!=sizeof(out) && size!=963) || Read16(p)!=g2c_sync_money || p[size-1]>1) return false;
    if(size==sizeof(out)) { memcpy(&out,p,size); return true; }
    // Each server column has 20 entries. Only IDs 0..13 exist in this native UI.
    G2C_SYNC_MONEY v={}; v.wMsg=g2c_sync_money;
    p+=2;
#define CQ_COPY_MONEY_COLUMN(field) memcpy(v.field,p,sizeof(v.field)); p+=20*sizeof(v.field[0])
    CQ_COPY_MONEY_COLUMN(allMoneys);
    CQ_COPY_MONEY_COLUMN(allMoneysLimit);
    CQ_COPY_MONEY_COLUMN(anDailyEarned);
    CQ_COPY_MONEY_COLUMN(anDailyEarnedLimit);
    CQ_COPY_MONEY_COLUMN(anDailyUsed);
    CQ_COPY_MONEY_COLUMN(anDailyUsedLimit);
    CQ_COPY_MONEY_COLUMN(anWeeklyEarned);
    CQ_COPY_MONEY_COLUMN(anWeeklyEarnedLimit);
    CQ_COPY_MONEY_COLUMN(anWeeklyUsed);
    CQ_COPY_MONEY_COLUMN(anWeeklyUsedLimit);
#undef CQ_COPY_MONEY_COLUMN
    v.byUseMoneytype01Only=*p;
    out=v;
    return true;
}
inline bool Slots(const void* data,UINT32 size,G2C_SYNC_SPELL_SLOT& out)
{
    const Octet* p=static_cast<const Octet*>(data);
    if(!p || (size!=sizeof(out) && size!=118) || Read16(p)!=g2c_sync_spell_slot) return false;
    // First 17 slots have the same indices. Never overwrite the extra server row.
    memcpy(&out,p,sizeof(out));
    return true;
}
inline bool Role(const Octet* p, LOGIN_ROLE_DATA& out)
{
    LOGIN_ROLE_DATA v = {};
    if(!Read32(p) || p[61]>=clsPlayerTotal || p[62]<1 || p[62]>2 || !p[4] ||
       !memchr(p+4,0,sizeof(v.szRoleName))) return false;
    v.dwRoleID=Read32(p);
    memcpy(v.szRoleName,p+4,sizeof(v.szRoleName));
    v.byClass=p[61]; v.bySex=p[62]; v.byHairType=p[63]; v.byHairColor=p[64];
    v.byFaceType=p[65]; v.bySkinColor=p[66]; v.byLevel=p[67];
    v.nSceneTempID=Read32(p+68); v.byRefineFx=p[72];
    for(int j=0;j<3;++j) v.nAvatar[j]=Read32(p+73+4*j);
    v.dwSaveTime=Read32(p+85); v.dwDeleteTime=Read32(p+89);
    out=v;
    return true;
}
inline bool RoleList(const void* data,UINT32 size,T2C_SYNC_ROLE_LIST& out)
{
    const Octet* p=static_cast<const Octet*>(data);
    if(!p || size!=849 || Read16(p)!=1004 || p[2]>MAX_ROLE_PER_USER || p[2]>9) return false;
    T2C_SYNC_ROLE_LIST v={};
    v.wMsg=t2c_sync_role_list; v.byCount=p[2];
    for(unsigned i=0;i<v.byCount;++i)
    {
        if(!Role(p+3+94*i,v.RoleData[i])) return false;
        for(unsigned k=0;k<i;++k) if(v.RoleData[k].dwRoleID==v.RoleData[i].dwRoleID) return false;
    }
    out=v;
    return true;
}
inline bool Created(const void* data,UINT32 size,T2C_CREATE_ROLE_ACK& out)
{
    const Octet* p=static_cast<const Octet*>(data);
    T2C_CREATE_ROLE_ACK v={};
    if(!p || size!=96 || Read16(p)!=1005 || !Role(p+2,v.RoleData)) return false;
    v.wMsg=t2c_create_role_ack;
    out=v;
    return true;
}
inline bool Begin(const void* data,UINT32 size,UINT32 selected,G2C_SYNC_GAME_DATA_BEGIN& out)
{
    const Octet* p=static_cast<const Octet*>(data);
    if(!p || size!=176 || Read16(p)!=12 || !selected || Read32(p+34)!=selected ||
       !Read32(p+38) || p[130]>=clsPlayerTotal || p[131]<1 || p[131]>2 ||
       Read32(p+14) || Read32(p+22)) return false;
    G2C_SYNC_GAME_DATA_BEGIN v={};
    v.wMsg=g2c_sync_game_data_begin; v.dwRoleID=selected; v.dwSceneTempID=Read32(p+38);
    v.dwExp=Read32(p+10); v.dwMaxExp=Read32(p+18); v.dwExtraExp=Read32(p+62);
    v.dwPkValue=Read32(p+70); v.dwServerTime=Read32(p+90);
    v.wPosX=Read16(p+114); v.wPosY=Read16(p+116); v.wPosZ=Read16(p+118); v.wFaceDirection=Read16(p+120);
    v.wMaxLevel=Read16(p+124); v.byClass=p[130]; v.bySex=p[131]; v.byLevel=p[132]; v.byPkMode=p[140];
    // WS does not transmit hero, VIP, daily totals or movement state in 12.
    out=v;
    return true;
}
inline bool Attributes(const void* data,UINT32 size,INT32 (&values)[catTotal])
{
    const Octet* p=static_cast<const Octet*>(data);
    if(!p || size!=1413 || Read16(p)!=14 || Read16(p+2)!=size || Read16(p+4)!=0) return false;
    INT32 temp[catTotal]={};
    for(unsigned i=0;i<=200;++i)
    {
        const Octet* a=p+6+7*i;
        if(a[0]!=i || Read16(a+5)!=0) return false;
        if(i>=2 && i<=64 && i<catTotal) memcpy(&temp[i],a+1,4);
    }
    memcpy(values,temp,sizeof(temp));
    return true;
}

inline bool FullAttributes(const void* data,UINT32 size,INT32 (&out)[catTotal])
{
    if (size==1413) return Attributes(data,size,out);
    if (!data || size!=sizeof(G2C_SYNC_ATTR_LIST)+catTotal*sizeof(ATTR_DATA)) return false;
    const G2C_SYNC_ATTR_LIST* m=static_cast<const G2C_SYNC_ATTR_LIST*>(data);
    if (m->wMsg!=g2c_sync_attr_list || m->wSize!=size) return false;
    bool seen[catTotal]={};
    INT32 values[catTotal]={};
    for (UINT32 i=0;i<catTotal;++i)
    {
        const ATTR_DATA& row=m->astAttrData[i];
        const UINT32 id=row.byAttrID;
        if (id>=catTotal || seen[id]) return false;
        seen[id]=true;
        if (id>=catDefault) values[id]=row.nAttrValue;
    }
    memcpy(out,values,sizeof(values));
    return true;
}
}

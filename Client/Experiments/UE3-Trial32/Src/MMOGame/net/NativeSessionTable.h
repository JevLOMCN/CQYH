#pragma once
#include "t2c_message.h"
#include "ReceiveLength.h"
#include "zlib.h"
#include <string.h>

namespace CQNativeLogin {
using namespace ExternalMessage;
// The native gate negotiates max_message_count-1 entries. Index 1023
// is reserved. The receive worker owns this table for one connection.
struct SessionTable
{
    INT32 lengths[max_message_count];
    bool negotiated;

    void Reset(const INT32* defaults)
    {
        memcpy(lengths,defaults,sizeof(lengths));
        negotiated=false;
    }
    INT32 Remaining(const void* data,UINT32 have) const
    {
        // Local WS world also sends variable extension frames not listed by the native Gate.
        if(negotiated && data && have>=2)
        {
            const unsigned char* p=static_cast<const unsigned char*>(data);
            const UINT32 id=p[0]+256u*p[1];
            if((id==509 || id==511) && lengths[id]==0)
            {
                if(have>65535) return -1;
                if(have<4) return INT32(4-have);
                const UINT32 n=p[2]+256u*p[3];
                return n<6 || n<have ? -1 : INT32(n-have);
            }
        }
        return CQReceiveLength::Remaining(data,have,lengths);
    }
    static bool Envelope(const T2C_LOGIN_ACK* ack, UINT32 size)
    {
        return ack && size>sizeof(*ack) && size<=65535 &&
               ack->wMsg==t2c_login_ack && ack->wSize==size &&
               ack->szUserName[0]!=0 && memchr(ack->szUserName,0,sizeof(ack->szUserName));
    }
    bool CommitFrame(const void* data, UINT32 size)
    {
        if (Remaining(data,size)!=0) return false;
        const MESSAGE_HEADER* h=static_cast<const MESSAGE_HEADER*>(data);
        if(h->wMsg!=t2c_login_ack) return true;
        const T2C_LOGIN_ACK* ack=static_cast<const T2C_LOGIN_ACK*>(data);
        if(negotiated || !Envelope(ack,size)) return false;
        INT32 next[max_message_count]={};
        const UINT32 bytes=(max_message_count-1)*sizeof(INT32);
        z_stream z={};
        z.next_in=(Bytef*)ack->szMessageSize;
        z.avail_in=size-sizeof(*ack);
        z.next_out=(Bytef*)next;
        z.avail_out=sizeof(next);
        if(inflateInit(&z)!=Z_OK) return false;
        const int status=inflate(&z,Z_FINISH);
        const bool valid=status==Z_STREAM_END && z.total_out==bytes && z.avail_in==0;
        inflateEnd(&z);
        if(!valid) return false;
        for(UINT32 id=0;id<max_message_count;++id)
        {
            const INT32 n=next[id];
            if(n==lengths[id]) continue;
            // Shipping source and the current native Gate use these two
            // different record counts. Both consumers normalize them first.
            if(id==19 && lengths[id]==70 && n==118) continue;
            if(id==144 && lengths[id]==675 && n==963) continue;
            // Native has no dispatch handler for these extensions. Consume
            // the declared frame to keep the following packet aligned.
            if(lengths[id]==0 && ((id==295 && n==9) ||
                                  ((id==510 || id==850) && n==flex_message_size))) continue;
            return false;
        }
        memcpy(lengths,next,sizeof(next));
        negotiated=true;
        return true;
    }
};
}

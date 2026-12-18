#pragma once
#include "external_message_header.h"
namespace CQReceiveLength {
using namespace ExternalMessage;
// Negative = invalid, zero = complete, positive = exact number of bytes remaining.
inline INT32 Remaining(const void* data,UINT32 have,const INT32* sizes)
{
    if(!data || !sizes || have>65535) return -1;
    if(have<sizeof(MESSAGE_HEADER)) return INT32(sizeof(MESSAGE_HEADER)-have);
    const unsigned char* p=static_cast<const unsigned char*>(data);
    const UINT32 id=p[0]+256u*p[1];
    if(id>=max_message_count) return -1;
    INT32 size=sizes[id];
    if(size==flex_message_size)
    {
        if(have<sizeof(FLEX_MESSAGE_HEADER)) return INT32(sizeof(FLEX_MESSAGE_HEADER)-have);
        size=p[2]+256*p[3];
        if(size<INT32(sizeof(FLEX_MESSAGE_HEADER))) return -1;
    }
    return (size<INT32(sizeof(MESSAGE_HEADER)) || size>65535 || size<INT32(have)) ? -1 : size-INT32(have);
}
}

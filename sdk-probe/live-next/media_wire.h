#pragma once
#include "../drive-next/download.h"

namespace mf { namespace media {
constexpr std::uint64_t chunkBytes=2u*1024u*1024u;
constexpr const char* payload="media-payload";
constexpr std::uint64_t vaultChunkUnit=128u*1024u;
constexpr std::uint64_t vaultMacChunk=8*vaultChunkUnit;
constexpr std::uint64_t vaultRamp=36*vaultChunkUnit;
constexpr const char* vaultPayload="vault-payload";

// Each range ends at a MEGA MAC chunk boundary, except the final range.
inline std::uint64_t vaultRange(std::uint64_t offset,std::uint64_t total){
    if(offset>=total)return 0;
    const auto end=offset==0?vaultRamp+4*vaultMacChunk:offset+8*vaultMacChunk;
    return std::min(end,total)-offset;
}

struct Range {
    std::uint64_t start=0,end=0;
};
inline bool httpRange(const std::string& header,std::uint64_t size,Range& out)
{
    if(!size||header.compare(0,6,"bytes="))return false;
    const auto parts=drive::split(header.substr(6),'-');
    if(parts.size()!=2)return false;
    Range range;
    range.end=size-1;
    if(parts[0].empty()){
        std::uint64_t length=0;
        if(!drive::number(parts[1],0x7fffffffffffffffULL,length)||!length)return false;
        range.start=size-std::min(size,length);
    }else{
        if(!drive::number(parts[0],size-1,range.start))return false;
        if(!parts[1].empty()){
            std::uint64_t last=0;
            if(!drive::number(parts[1],0x7fffffffffffffffULL,last)||last<range.start)return false;
            range.end=std::min(last,size-1);
        }
    }
    out=range;
    return true;
}
inline bool chunk(std::uint64_t offset,std::uint64_t length,std::uint64_t total){
    return length&&length<=chunkBytes&&offset<total&&length<=total-offset;
}
}}

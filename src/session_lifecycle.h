#pragma once
#include <cstdint>
#include <string>

namespace mf { namespace lifecycle {
constexpr std::int64_t backgroundLimitMs=5*60*1000;
inline bool expired(std::int64_t started,std::int64_t now){
    return started>=0&&(now<started||now-started>=backgroundLimitMs);
}
inline bool screenOff(const std::string& state){return state=="off"||state=="lpm_off"||state=="lpm_on";}
inline bool touchLocked(const std::string& state){
    return state=="locked"||state=="silent-locked"||state=="locked-dim"||
           state=="locked-delay"||state=="silent-locked-dim";
}
}}

#pragma once
#include "account_wire.h"
#include "../backend/session_support.h"
namespace mf { namespace live {
// No credential is sent until the SDK confirms local logout and its cached
// login state has settled. The remote token remains usable for restoration.
// Caller exits immediately after this operation, regardless of the result.
template<class Backend,class IO> int saveSession(Backend& sdk,IO& io,session::SettleTime settle){
    auto token=sdk.session();
    if(!token.valid()||!account::token(token.get(),std::strlen(token.get()))){io.reply("SESSION-ERROR\n");return 6;}
    const auto suspended=sdk.perform(Operation::Suspend);
    if(!session::success(suspended)||!session::awaitState(sdk,false,settle)){io.reply("SESSION-ERROR\n");return 6;}
    std::string reply="SESSION ";const char* digits="0123456789abcdef";
    const auto n=std::strlen(token.get());reply.reserve(9+2*n);
    for(std::size_t i=0;i<n;++i){const auto c=static_cast<unsigned char>(token.get()[i]);reply+=digits[c>>4];reply+=digits[c&15];}
    reply+='\n';const bool sent=io.reply(reply);mf::wipe(&reply[0],reply.size());return sent?0:3;
}
}}

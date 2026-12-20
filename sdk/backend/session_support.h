#pragma once
#include "../auth/session.h"
#include <array>
#include <cstring>
#include <chrono>
#include <thread>

namespace mf { namespace session {
// Bounded, non-copyable input buffers. The SDK's internal copies are outside
// this guarantee. No input values are passed to the status reporter.
template<std::size_t N> class Input {
    std::array<char,N+1> data_{};
public:
    Input()=default;
    ~Input(){ clear(); }
    Input(const Input&)=delete;
    Input& operator=(const Input&)=delete;
    char* data(){ return data_.data(); }
    const char* get()const{return data_.data();}
    std::size_t capacity()const{return N;}
    void clear(){wipe(data_.data(),data_.size());}
};
struct BackendWithCache : Backend {
    virtual bool fresh()=0;
};
inline bool success(Result r){return r.completed&&r.code==ok;}
// The SDK publishes its cached login state separately from request completion.
// Poll only the local, mutex-protected state; do not repeat network requests.
using SettleTime=std::chrono::milliseconds;
inline bool awaitState(BackendWithCache& sdk,bool expected,SettleTime limit){
    const auto deadline=std::chrono::steady_clock::now()+limit;
    for(;;){
        if(sdk.loggedIn()==expected)return true;
        if(std::chrono::steady_clock::now()>=deadline)return false;
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }
}
} }

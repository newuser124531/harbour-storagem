#pragma once
#include "../auth-next/session.h"
#include <array>
#include <cstring>
#include <chrono>
#include <thread>

namespace mf { namespace trial {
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
struct Interface : Backend {
    // Reset destroys the previous SDK and creates a fresh cache directory.
    virtual bool fresh()=0;
    virtual bool rootPage()=0;
};
struct IO {
    virtual ~IO()=default;
    virtual bool read(const char* prompt,char* buffer,std::size_t max)=0;
    virtual void status(const char* label,int code=unknown)=0;
};
inline bool success(Result r){return r.completed&&r.code==ok;}
// The SDK publishes its cached login state separately from request completion.
// Poll only the local, mutex-protected state; do not repeat network requests.
using SettleTime=std::chrono::milliseconds;
inline bool awaitState(Interface& sdk,bool expected,SettleTime limit){
    const auto deadline=std::chrono::steady_clock::now()+limit;
    for(;;){
        if(sdk.loggedIn()==expected)return true;
        if(std::chrono::steady_clock::now()>=deadline)return false;
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }
}
inline bool revoke(Interface& sdk,IO& io,SettleTime settle){
    if(!sdk.loggedIn()){
        io.status("REMOTE LOGOUT NOT ATTEMPTED - REVIEW SESSIONS");return false;
    }
    auto r=sdk.perform(Operation::Revoke);
    bool done=r.completed&&(r.code==ok||r.code==invalidSession)&&awaitState(sdk,false,settle);
    io.status(done?"REMOTE LOGOUT PASS":"REMOTE LOGOUT UNCONFIRMED",r.completed?r.code:unknown);
    return done;
}
inline int run(Interface& sdk,IO& io,SettleTime settle=std::chrono::seconds(5)){
    // One account, one attempt, one optional MFA retry. No persistent token,
    // writes to cloud files, account deletion, or revocation of other sessions.
    if(!sdk.fresh()){io.status("INITIALISATION FAILED");return 3;}
    auto publicResult=sdk.perform(Operation::Public);
    if(!success(publicResult)||sdk.loggedIn()){
        io.status("STRICT PUBLIC REQUEST FAILED",publicResult.completed?publicResult.code:unknown);return 3;
    }
    io.status("STRICT PUBLIC REQUEST PASS");
    Input<320> email; Input<1024> password; Input<64> mfa;
    if(!io.read("Disposable account email (hidden): ",email.data(),email.capacity())||
       !io.read("Disposable account password (hidden): ",password.data(),password.capacity())){
        io.status("INPUT CANCELLED");return 2;
    }
    auto r=sdk.perform(Operation::Login,email.get(),password.get());
    if(r.completed&&r.code==mfaRequired&&!sdk.loggedIn()){
        io.status("MFA REQUIRED");
        if(io.read("Current MFA code (hidden): ",mfa.data(),mfa.capacity())){
            r=sdk.perform(Operation::Mfa,email.get(),password.get(),mfa.get());
        }else r={false,unknown};
    }
    password.clear();mfa.clear();email.clear();
    if(!success(r)){
        io.status("LOGIN REQUEST FAILED OR UNCONFIRMED",r.completed?r.code:unknown);
        if(sdk.loggedIn())revoke(sdk,io,settle);
        return 4;
    }
    io.status("LOGIN CALLBACK PASS - confirming SDK state");
    if(!awaitState(sdk,true,settle)){
        io.status("LOGIN STATE NOT CONFIRMED - REVIEW SESSIONS",r.code);
        if(sdk.loggedIn())revoke(sdk,io,settle);
        return 4;
    }
    io.status("LOGIN PASS");
    if(!sdk.rootPage()){
        io.status("READ-ONLY DRIVE FAILED");revoke(sdk,io,settle);return 5;
    }
    io.status("READ-ONLY DRIVE PASS");
    auto token=sdk.session();
    if(!token.valid()){
        io.status("SESSION EXPORT FAILED");revoke(sdk,io,settle);return 6;
    }
    io.status("VOLATILE SESSION EXPORT PASS");
    r=sdk.perform(Operation::Suspend);
    if(!success(r)||!awaitState(sdk,false,settle)){
        io.status("LOCAL LOGOUT NOT CONFIRMED",r.completed?r.code:unknown);revoke(sdk,io,settle);return 7;
    }
    io.status("LOCAL LOGOUT PASS");
    if(!sdk.fresh()){io.status("FRESH INSTANCE FAILED");return 8;}
    r=sdk.perform(Operation::Restore,token.get());
    if(!success(r)){
        io.status("RESTORE REQUEST FAILED OR UNCONFIRMED",r.completed?r.code:unknown);
        if(sdk.loggedIn())revoke(sdk,io,settle);
        return 8;
    }
    io.status("RESTORE CALLBACK PASS - confirming SDK state");
    if(!awaitState(sdk,true,settle)){
        io.status("RESTORE STATE NOT CONFIRMED - REVIEW SESSIONS",r.code);
        if(sdk.loggedIn())revoke(sdk,io,settle);
        return 8;
    }
    io.status("FRESH INSTANCE RESTORE PASS");
    if(!sdk.rootPage()){
        io.status("RESTORED DRIVE FAILED");revoke(sdk,io,settle);return 9;
    }
    io.status("RESTORED DRIVE PASS");
    if(!revoke(sdk,io,settle))return 10;
    // An independent SDK instance must reject the revoked token. No local
    // cache from the earlier instance may turn this into a false success.
    if(!sdk.fresh()){io.status("REVOCATION CHECK FAILED");return 11;}
    r=sdk.perform(Operation::Restore,token.get());
    if(!r.completed||r.code!=invalidSession||!awaitState(sdk,false,settle)){
        io.status("REVOKED TOKEN REJECTION UNCONFIRMED",r.completed?r.code:unknown);
        // A second successful restore is a failure even if the cached state
        // still says logged out. Allow it to settle before attempting cleanup.
        if(success(r))awaitState(sdk,true,settle);
        if(sdk.loggedIn())revoke(sdk,io,settle);
        return 11;
    }
    io.status("REVOKED TOKEN REJECTED PASS");
    return 0;
}
} }

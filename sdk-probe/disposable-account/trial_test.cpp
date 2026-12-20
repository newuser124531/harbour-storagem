#include "trial.h"
#include <cstdio>
#include <string>
#include <vector>
#include <stdexcept>
using namespace mf;
namespace {
#define CHECK(x) do { if(!(x))throw std::runtime_error(#x); } while(0)
struct Fake final:trial::Interface {
    bool logged=false,valid=false,requireMfa=true,failFetch=false,failRestore=false,failRevoke=false,failPublic=false,timeoutLogin=false,invalidExport=false,revocationIneffective=false;
    int generation=0,revocations=0,fetches=0,loginCalls=0,mfaCalls=0,restoreCalls=0;
    int delayReads=0,pendingReads=0;
    bool pendingState=false,stuckLogin=false,stuckRestore=false,stuckSuspend=false,stuckRevoke=false;
    void transition(bool next,bool stuck=false){
        if(stuck)return;
        if(delayReads){pendingState=next;pendingReads=delayReads;}
        else logged=next;
    }
    bool fresh()override{CHECK(!logged);++generation;return true;}
    bool loggedIn()override{if(pendingReads&&!--pendingReads)logged=pendingState;return logged;}
    bool rootPage()override{CHECK(logged);++fetches;return !failFetch;}
    SessionSecret session()override{CHECK(logged);if(invalidExport)return SessionSecret();auto* p=new char[8];std::memcpy(p,"fixture",8);return SessionSecret(p);}
    Result perform(Operation op,const char* a,const char* b,const char* c)override{
        switch(op){
        case Operation::Public:CHECK(generation==1&&!logged);return {true,failPublic?-3:ok};
        case Operation::Login:++loginCalls;CHECK(generation==1&&!logged&&a&&b);if(timeoutLogin)return {false,unknown};if(requireMfa)return {true,mfaRequired};valid=true;transition(true,stuckLogin);return {true,ok};
        case Operation::Mfa:++mfaCalls;CHECK(requireMfa&&!logged&&a&&b&&c);valid=true;transition(true,stuckLogin);return {true,ok};
        case Operation::Suspend:CHECK(logged&&valid);transition(false,stuckSuspend);return {true,ok};
        case Operation::Restore:++restoreCalls;CHECK(generation>=2&&!logged&&a&&!std::strcmp(a,"fixture"));if(!valid)return {true,invalidSession};if(failRestore)return {false,unknown};transition(true,stuckRestore);return {true,ok};
        case Operation::Revoke:++revocations;CHECK(logged&&valid);if(failRevoke)return {false,unknown};transition(false,stuckRevoke);if(!revocationIneffective)valid=false;return {true,ok};
        }
        return {false,unknown};
    }
};
struct FakeIO final:trial::IO {
    int reads=0,cancelAt=0;std::vector<std::string> reports;
    bool read(const char*,char* buffer,std::size_t max)override{++reads;if(reads==cancelAt)return false;CHECK(max>=8);std::memcpy(buffer,"fixture",8);return true;}
    void status(const char* label,int)override{reports.emplace_back(label);CHECK(reports.back().find("fixture")==std::string::npos);}
};
}
int main(){
    try{
        {Fake f;FakeIO io;CHECK(trial::run(f,io)==0);CHECK(f.generation==3&&f.fetches==2&&f.loginCalls==1&&f.mfaCalls==1&&f.restoreCalls==2&&f.revocations==1&&!f.valid&&!f.logged);}
        {Fake f;FakeIO io;f.requireMfa=false;CHECK(trial::run(f,io)==0&&io.reads==2&&f.mfaCalls==0);}
        {Fake f;FakeIO io;io.cancelAt=2;CHECK(trial::run(f,io)==2&&f.loginCalls==0);}
        {Fake f;FakeIO io;io.cancelAt=3;CHECK(trial::run(f,io)==4&&f.mfaCalls==0);}
        {Fake f;FakeIO io;f.failPublic=true;CHECK(trial::run(f,io)==3&&io.reads==0);}
        {Fake f;FakeIO io;f.timeoutLogin=true;CHECK(trial::run(f,io)==4&&f.loginCalls==1&&f.revocations==0);}
        {Fake f;FakeIO io;f.failFetch=true;CHECK(trial::run(f,io)==5&&f.revocations==1&&!f.valid);}
        {Fake f;FakeIO io;f.invalidExport=true;CHECK(trial::run(f,io)==6&&f.revocations==1&&!f.valid);}
        {Fake f;FakeIO io;f.failRestore=true;CHECK(trial::run(f,io)==8&&f.valid&&f.restoreCalls==1);}
        {Fake f;FakeIO io;f.failRevoke=true;CHECK(trial::run(f,io)==10&&f.valid&&f.revocations==1);}
        {Fake f;FakeIO io;f.revocationIneffective=true;CHECK(trial::run(f,io)==11&&f.revocations==2);}
        // Reproduce the SDK's completion-before-state-publication ordering.
        {Fake f;FakeIO io;f.requireMfa=false;f.delayReads=3;CHECK(trial::run(f,io)==0&&f.loginCalls==1&&f.fetches==2&&f.restoreCalls==2&&f.revocations==1);}
        {Fake f;FakeIO io;f.delayReads=3;CHECK(trial::run(f,io)==0&&f.mfaCalls==1&&f.revocations==1);}
        // API_OK with a state that never settles is not sufficient to proceed.
        {Fake f;FakeIO io;f.requireMfa=false;f.stuckLogin=true;CHECK(trial::run(f,io,trial::SettleTime(50))==4&&f.loginCalls==1&&f.fetches==0&&f.restoreCalls==0&&f.valid);}
        {Fake f;FakeIO io;f.stuckRestore=true;CHECK(trial::run(f,io,trial::SettleTime(50))==8&&f.restoreCalls==1&&f.fetches==1&&f.valid);}
        {Fake f;FakeIO io;f.stuckSuspend=true;CHECK(trial::run(f,io,trial::SettleTime(50))==7&&f.restoreCalls==0&&f.revocations==1&&!f.valid);}
        {Fake f;FakeIO io;f.stuckRevoke=true;CHECK(trial::run(f,io,trial::SettleTime(50))==10&&f.restoreCalls==1&&f.revocations==1);}
        {Fake f;FakeIO io;f.revocationIneffective=true;f.delayReads=3;CHECK(trial::run(f,io)==11&&f.restoreCalls==2&&f.revocations==2&&!f.logged);}
        std::puts("DISPOSABLE WORKFLOW: 18 synthetic scenarios PASS");return 0;
    }catch(const std::exception& e){std::fprintf(stderr,"FAIL: %s\n",e.what());return 1;}
}

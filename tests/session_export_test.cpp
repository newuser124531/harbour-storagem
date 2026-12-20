#include "../sdk-probe/live-next/session_export.h"
#include <cassert>
#include <iostream>
struct Backend : mf::trial::Interface {
    bool active=true,canSuspend=true,settles=true,validToken=true;
    unsigned suspensions=0;
    bool fresh()override{return true;}
    bool rootPage()override{return active;}
    bool loggedIn()override{return active;}
    mf::SessionSecret session()override{if(!validToken)return mf::SessionSecret();auto* token=new char[14];std::strcpy(token,"synthetic_123");return mf::SessionSecret(token);}
    mf::Result perform(mf::Operation op,const char* a=nullptr,const char* b=nullptr,const char* c=nullptr)override{
        (void)a;(void)b;(void)c;assert(op==mf::Operation::Suspend);++suspensions;if(!canSuspend)return {true,-1};if(settles)active=false;return {true,mf::ok};
    }
};
struct IO { std::string output; bool succeeds=true; bool reply(const std::string& s){output=s;return succeeds;} };
int main(){
    using mf::live::saveSession;const auto settle=std::chrono::milliseconds(1);
    {Backend b;IO io;assert(saveSession(b,io,settle)==0&&!b.active&&b.suspensions==1);std::string token;assert(mf::account::tokenFrame(io.output,token)&&token=="synthetic_123");}
    {Backend b;b.canSuspend=false;IO io;assert(saveSession(b,io,settle)==6&&b.active&&io.output=="SESSION-ERROR\n");}
    {Backend b;b.settles=false;IO io;assert(saveSession(b,io,settle)==6&&b.active&&io.output=="SESSION-ERROR\n");}
    {Backend b;b.validToken=false;IO io;assert(saveSession(b,io,settle)==6&&b.suspensions==0&&io.output=="SESSION-ERROR\n");}
    {Backend b;IO io;io.succeeds=false;assert(saveSession(b,io,settle)==3&&!b.active);}
    {std::string token;for(auto input:{"SESSION 00\n","SESSION 2f\n","SESSION 0a\n","SESSION 61\nextra","SESSION 1\n","SESSION 6G\n"})assert(!mf::account::tokenFrame(input,token));}
    {mf::account::Details info;info.email="fixture@example.invalid";info.identity="fixture";info.used=900;info.capacity=1000;info.plan=1;mf::account::Details out;assert(mf::account::decode(mf::account::encode(info),out)&&out.used==900&&out.capacity==1000&&out.plan==1);}
    std::cout<<"MEGAFISH SESSION EXPORT TESTS PASS\n";
}

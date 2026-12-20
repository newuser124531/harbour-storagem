#include "self_test.h"
#include "session.h"
#include <cstdio>
#include <cstdlib>
using namespace mf;
namespace {
struct Fake final : Backend {
    Result next{true, ok};
    bool logged = false, nextLogged = false;
    int calls = 0;
    Operation last = Operation::Public;
    Result perform(Operation op, const char*, const char*, const char*) override {
        ++calls; last=op; logged=nextLogged; return next;
    }
    bool loggedIn() override { return logged; }
    SessionSecret session() override { auto* p=new char[8]; std::memcpy(p,"fixture",8); return SessionSecret(p); }
};
#define CHECK(x) do { if (!(x)) { std::fprintf(stderr,"SELFTEST FAIL line %d\n",__LINE__); return 1; } } while(0)
}
int sessionSelfTest() {
    const char* email="synthetic@example.invalid"; const char* pass="fixture";
    { Fake f; Session s(f); CHECK(!s.mfa(email,pass,"000000") && f.calls==0);
      f.next={true,mfaRequired}; CHECK(!s.login(email,pass) && s.state()==State::Mfa);
      f.next={true,ok}; f.nextLogged=true; CHECK(s.mfa(email,pass,"000000") && f.last==Operation::Mfa);
      CHECK(!s.login(email,pass)); CHECK(!s.suspend()); CHECK(s.exportSession().valid());
      CHECK(!s.suspend()); CHECK(s.confirmPersisted());
      f.nextLogged=false; CHECK(s.suspend() && s.state()==State::Suspended && f.last==Operation::Suspend);
      f.nextLogged=true; CHECK(s.restore("fixture") && f.last==Operation::Restore);
      f.nextLogged=false; CHECK(s.revoke() && s.state()==State::SignedOut && f.last==Operation::Revoke); }
    { Fake f; Session s(f); f.next={false,unknown}; CHECK(!s.login(email,pass) && s.state()==State::Uncertain); CHECK(!s.login(email,pass) && f.calls==1); }
    { Fake f; Session s(f); f.nextLogged=true; CHECK(s.login(email,pass)); f.next={true,-3}; CHECK(!s.revoke() && s.state()==State::RevocationPending); f.next={true,invalidSession}; f.nextLogged=false; CHECK(s.revoke() && s.state()==State::SignedOut); }
    { Fake f; Session s(f); f.next={true,ok}; CHECK(!s.login(email,pass) && s.state()==State::Uncertain); }
    { Fake f; Session s(f); f.next={true,invalidSession}; CHECK(!s.restore("fixture") && s.state()==State::SignedOut); }
    { Fake f; Session s(f); f.nextLogged=true; CHECK(s.login(email,pass)); CHECK(!s.confirmPersisted()); CHECK(s.exportSession().valid()); CHECK(s.confirmPersisted()); f.next={false,unknown}; CHECK(!s.suspend() && s.state()==State::Uncertain); }
    { Fake f; Session s(f); CHECK(!s.login("",pass) && f.calls==0); CHECK(!s.restore(nullptr) && f.calls==0); }
    { Fake f; Session s(f); f.nextLogged=true; CHECK(s.login(email,pass)); f.next={false,unknown}; CHECK(!s.revoke() && s.state()==State::Uncertain); CHECK(!s.restore("fixture")); }
    std::puts("MEGAFISH AUTH SELFTEST PASS (synthetic backend only)"); return 0;
}

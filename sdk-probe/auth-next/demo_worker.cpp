// Public, fixed synthetic account only. No MEGA connection and no user data.
// Same Session controller as the real SDK adapter; bounded private pipe frames.
#include "session.h"
#include "../drive-next/demo_drive.h"
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <csignal>
#include <sys/prctl.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <unistd.h>
namespace {
constexpr char fixture[] = "MGF-DEMO-SESSION-V003";
constexpr char email[] = "demo@example.invalid";
constexpr char password[] = "public-fixture";
constexpr char code[] = "000000";
struct Demo final : mf::Backend {
    bool logged=false;
    mf::Result perform(mf::Operation op, const char* a, const char* b, const char* c) override {
        switch(op) {
            case mf::Operation::Login: return {true,mf::mfaRequired};
            case mf::Operation::Mfa:
                logged=a && b && c && !std::strcmp(a,email) && !std::strcmp(b,password) && !std::strcmp(c,code); return {true,logged?mf::ok:-2};
            case mf::Operation::Restore: logged=a && !std::strcmp(a,fixture); return {true,logged?mf::ok:mf::invalidSession};
            case mf::Operation::Suspend: case mf::Operation::Revoke: logged=false; return {true,mf::ok};
            default: return {true,-2};
        }
    }
    bool loggedIn() override { return logged; }
    mf::SessionSecret session() override { if (!logged) return mf::SessionSecret(); auto p=new char[sizeof fixture]; std::memcpy(p,fixture,sizeof fixture); return mf::SessionSecret(p); }
};
void send(const char* line) { if (std::puts(line)==EOF || std::fflush(stdout)==EOF) std::_Exit(5); }
int readFrame(char (&line)[96]) {
    size_t n=0;
    for (;;) {
        int ch=std::getchar();
        if (ch==EOF) return n==0 && std::feof(stdin) ? 0 : -1;
        if (ch=='\n') { line[n]=0; return n?1:-1; }
        if (ch<32 || ch>126 || n>=sizeof(line)-1) return -1;
        line[n++]=static_cast<char>(ch);
    }
}
int protocol() {
    Demo backend; mf::Session session(backend); mf::drive::DemoDrive drive; bool persisted=false; send("READY");
    char line[96]{};
    for (;;) {
        const int read=readFrame(line);
        if (read==0) return 0;
        if (read<0) return 2;
        if (!std::strcmp(line,"BEGIN") && session.state()==mf::State::SignedOut) {
            if (session.login(email,password) || session.state()!=mf::State::Mfa) return 3;
            send("MFA");
        } else if (!std::strcmp(line,"MFA") && session.state()==mf::State::Mfa) {
            if (!session.mfa(email,password,code)) return 3;
            auto token=session.exportSession(); if (!token.valid() || std::strcmp(token.get(),fixture)) return 3;
            send("TOKEN MGF-DEMO-SESSION-V003");
        } else if (!std::strcmp(line,"CONFIRM") && session.state()==mf::State::SignedIn) {
            if (!session.confirmPersisted()) return 3;
            persisted=true; send("ACTIVE");
        } else if (!std::strcmp(line,"RESTORE MGF-DEMO-SESSION-V003") && session.state()==mf::State::SignedOut) {
            if (!session.restore(fixture) || !session.exportSession().valid() || !session.confirmPersisted()) return 3;
            persisted=true; send("ACTIVE");
        } else if (!std::strncmp(line,"LIST ",5) && persisted && session.state()==mf::State::SignedIn) {
            std::string folder; std::size_t offset=0; mf::drive::Page page;
            if (!mf::drive::request(line,folder,offset)) return 2;
            const auto frame=drive.list(folder,offset,page)?mf::drive::encode(page):"DRIVE-ERROR\n";
            if (std::fwrite(frame.data(),1,frame.size(),stdout)!=frame.size() || std::fflush(stdout)==EOF) return 5;
        } else if (!std::strcmp(line,"REVOKE") && session.state()==mf::State::SignedIn) {
            if (!session.revoke()) return 3;
            send("REVOKED"); return 0;
        } else if (!std::strcmp(line,"SUSPEND") && session.state()==mf::State::SignedIn) {
            if (!session.suspend()) return 3;
            send("SUSPENDED"); return 0;
        } else return 2; // invalid frame, no raw input or error echo
    }
}
}
int main(int argc,char** argv) {
    if (argc!=2 || std::strcmp(argv[1],"--demo-session")) return 2;
    // Host tests may run as root in CI, but only when compiled with this macro.
#ifndef MEGAFISH_HOST_TEST
    if (!getuid() || !geteuid()) return 2;
#endif
    const pid_t parent=getppid();
    rlimit core{0,0};
    if (setrlimit(RLIMIT_CORE,&core) || prctl(PR_SET_DUMPABLE,0,0,0,0) ||
        prctl(PR_SET_NO_NEW_PRIVS,1,0,0,0) || prctl(PR_SET_PDEATHSIG,SIGKILL) || getppid()!=parent || parent==1) return 4;
    umask(077);
    return protocol();
}

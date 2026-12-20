// Development experiment only. Not an application credential entry point.
#include "live_backend.h"
#include "../auth-next/mega_backend.h"
#include "../drive-next/mega_drive.h"
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fcntl.h>
#include <linux/magic.h>
#include <sys/prctl.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <sys/vfs.h>
#include <termios.h>
#include <unistd.h>
#include <stdexcept>

namespace {
struct VolatileRoot {
    char path[128]={};
    bool created=false;
    bool create(){
        struct statfs fs{};struct stat st{};char runtime[64];
        int n=std::snprintf(runtime,sizeof(runtime),"/run/user/%lu",static_cast<unsigned long>(geteuid()));
        if(n<0||static_cast<std::size_t>(n)>=sizeof(runtime))return false;
        for(const char* parent:{static_cast<const char*>(runtime),"/dev/shm","/tmp"}){
            if(statfs(parent,&fs)||fs.f_type!=TMPFS_MAGIC||lstat(parent,&st)||!S_ISDIR(st.st_mode))continue;
            if(st.st_uid!=geteuid()&&!(st.st_uid==0&&(st.st_mode&S_ISVTX)))continue;
            n=std::snprintf(path,sizeof(path),"%s/megafish-trial-XXXXXXXX",parent);
            if(n<0||static_cast<std::size_t>(n)>=sizeof(path))continue;
            if(mkdtemp(path)){created=true;break;}
        }
        if(!created||statfs(path,&fs)||fs.f_type!=TMPFS_MAGIC||lstat(path,&st)||!S_ISDIR(st.st_mode)||st.st_uid!=geteuid()||(st.st_mode&0777)!=0700)return false;
        return !chdir(path)&&!setenv("HOME",path,1)&&!setenv("TMPDIR",path,1)&&!setenv("XDG_CACHE_HOME",path,1)&&!setenv("XDG_DATA_HOME",path,1)&&!setenv("XDG_CONFIG_HOME",path,1);
    }
    ~VolatileRoot(){if(created){const int left=chdir("/");(void)left;std::error_code ec;std::filesystem::remove_all(path,ec);}}
};
class Terminal final:public mf::trial::IO {
    int fd_;
public:
    explicit Terminal(int fd):fd_(fd){}
    bool read(const char* prompt,char* buffer,std::size_t max)override{
        if(!buffer||!max||max>1024)return false;
        mf::wipe(buffer,max+1);
        termios previous{};
        if(tcgetattr(fd_,&previous))return false;
        auto hidden=previous;
        hidden.c_lflag&=~static_cast<tcflag_t>(ECHO|ECHONL);
        hidden.c_lflag|=ICANON;
        if(tcsetattr(fd_,TCSAFLUSH,&hidden))return false;
        if(dprintf(fd_,"%s",prompt)<0){tcsetattr(fd_,TCSAFLUSH,&previous);return false;}
        // Read at most max+1 bytes; a full read without newline is rejected.
        // NULs and control characters cannot be passed to SDK C strings.
        ssize_t n=::read(fd_,buffer,max+1);
        const bool restored=tcsetattr(fd_,TCSAFLUSH,&previous)==0;
        dprintf(fd_,"\n");
        bool valid=restored&&n>1&&buffer[n-1]=='\n';
        if(valid){for(ssize_t i=0;i<n-1;++i)if(static_cast<unsigned char>(buffer[i])<32||buffer[i]==127)valid=false;}
        if(valid)buffer[n-1]='\0';else mf::wipe(buffer,max+1);
        return valid;
    }
    void status(const char* label,int code=mf::unknown)override{
        if(code==mf::unknown)dprintf(fd_,"MF_TRIAL %s\n",label);
        else dprintf(fd_,"MF_TRIAL %s (SDK code %d)\n",label,code);
    }
};
}
int main(int argc,char** argv){
    if(argc!=2||std::strcmp(argv[1],"--disposable-account")||getuid()==0||getuid()!=geteuid()||getgid()!=getegid()||!isatty(STDIN_FILENO)||!isatty(STDOUT_FILENO))return 2;
    rlimit core{0,0};
    if(setrlimit(RLIMIT_CORE,&core)||prctl(PR_SET_DUMPABLE,0,0,0,0)||prctl(PR_SET_NO_NEW_PRIVS,1,0,0,0)||clearenv())return 3;
    umask(077);alarm(300);
    const int fd=open("/dev/tty",O_RDWR|O_CLOEXEC|O_NOCTTY);
    if(fd<0)return 3;
    Terminal io(fd);
    io.status("EXPERIMENT ONLY: use a new empty account with a unique password");
    io.status("Same-UID SSH process; independent supply-chain verification unresolved");
    io.status("On interruption or any failure, revoke trial sessions in the official MEGA client");
    mf::trial::Input<32> consent;
    if(!io.read("Type DISPOSABLE to acknowledge these limits (hidden): ",consent.data(),consent.capacity())||std::strcmp(consent.get(),"DISPOSABLE"))return 2;
    consent.clear();
    VolatileRoot root;
    if(!root.create()){io.status("VOLATILE CACHE UNAVAILABLE");return 3;}
    // Never allow SDK console output into the terminal report. The caller's
    // terminal remains available only through our fixed-message interface.
    const int sink=open("/dev/null",O_WRONLY|O_CLOEXEC);
    if(sink<0||dup2(sink,STDOUT_FILENO)<0||dup2(sink,STDERR_FILENO)<0)return 3;
    close(sink);
    int rc=12;
    try{{mf::live::Live sdk(root.path);rc=mf::trial::run(sdk,io);}}
    catch(...){io.status("EXPERIMENT EXCEPTION");rc=12;}
    io.status(rc==0?"DISPOSABLE ACCOUNT LIFECYCLE PASS":"DISPOSABLE ACCOUNT LIFECYCLE INCOMPLETE - REVIEW SESSIONS");
    close(fd);return rc;
}

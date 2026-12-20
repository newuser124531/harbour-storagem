#include "protocol.h"
#include "../disposable-account/live_backend.h"
#include <cerrno>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <fcntl.h>
#include <linux/magic.h>
#include <sys/prctl.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <sys/vfs.h>
#include <unistd.h>
#include "drive_mount.inc"
namespace {
class Pipe {
    int output_;
public:
    explicit Pipe(int fd):output_(fd){}
    bool read(char* data,size_t capacity){
        for(size_t i=0;i<=capacity;++i){char c=0;ssize_t n;
            do{n=::read(STDIN_FILENO,&c,1);}while(n<0&&errno==EINTR);
            if(n!=1||!c)return false;
            if(c=='\n'){data[i]=0;return i>0;}
            if(i==capacity||static_cast<unsigned char>(c)<32||c==127)return false;
            data[i]=c;
        }return false;
    }
    bool reply(const std::string& value){
        if(value.empty()||value.size()>mf::drive::maxFrame)return false;
        size_t pos=0;while(pos<value.size()){ssize_t n=write(output_,value.data()+pos,value.size()-pos);if(n<0&&errno==EINTR)continue;if(n<=0)return false;pos+=size_t(n);}return true;
    }
};
bool cache(const char* path){
    if(!path||path[0]!='/')return false;
    struct stat st{};struct statfs fs{};
    if(lstat(path,&st)||!S_ISDIR(st.st_mode)||st.st_uid!=geteuid()||(st.st_mode&0777)!=0700||statfs(path,&fs)||fs.f_type!=TMPFS_MAGIC||chdir(path))return false;
    return !setenv("HOME",path,1)&&!setenv("TMPDIR",path,1)&&!setenv("XDG_CACHE_HOME",path,1)&&!setenv("XDG_DATA_HOME",path,1)&&!setenv("XDG_CONFIG_HOME",path,1);
}
}
int main(int argc,char** argv){
    if((argc==2||argc==3)&&!std::strcmp(argv[1],"--mount-drive")){
#ifdef MEGAFISH_MOUNT_PROVIDER
        return mountDrive(argc==3?argv[2]:nullptr);
#else
        std::fputs("This build has no FUSE backend.\n",stderr);
        return 2;
#endif
    }
    if(argc!=3||std::strcmp(argv[1],"--disposable-gui")||getuid()==0||getuid()!=geteuid()||getgid()!=getegid()||isatty(0)||isatty(1))return 2;
    const pid_t parent=getppid();rlimit core{0,0};
    if(parent<=1||setrlimit(RLIMIT_CORE,&core)||prctl(PR_SET_DUMPABLE,0,0,0,0)||prctl(PR_SET_NO_NEW_PRIVS,1,0,0,0)||prctl(PR_SET_PDEATHSIG,SIGKILL,0,0,0)||getppid()!=parent||clearenv())return 3;
    umask(077);alarm(7200);
    rlimit fileSize{mf::download::maxBytes,mf::download::maxSavedBytes};
    if(setrlimit(RLIMIT_FSIZE,&fileSize))return 3;
    if(!cache(argv[2]))return 3;
    const int out=fcntl(STDOUT_FILENO,F_DUPFD_CLOEXEC,3),sink=open("/dev/null",O_WRONLY|O_CLOEXEC);
    if(out<0||sink<0||dup2(sink,STDOUT_FILENO)<0||dup2(sink,STDERR_FILENO)<0)return 3;
    close(sink);Pipe io(out);int rc=7;
    try{mf::live::Live sdk(argv[2]);rc=mf::live::serve(sdk,io);}catch(...){rc=7;}
    close(out);return rc;
}

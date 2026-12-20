#include "command_pipe.h"
#include "protocol.h"
#include "../backend/live_backend.h"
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
bool cache(const char* path){
    if(!path||path[0]!='/')return false;
    struct stat st{};struct statfs fs{};
    if(lstat(path,&st)||!S_ISDIR(st.st_mode)||st.st_uid!=geteuid()||(st.st_mode&0777)!=0700||statfs(path,&fs)||fs.f_type!=TMPFS_MAGIC||chdir(path))return false;
    return !setenv("HOME",path,1)&&!setenv("TMPDIR",path,1)&&!setenv("XDG_CACHE_HOME",path,1)&&!setenv("XDG_DATA_HOME",path,1)&&!setenv("XDG_CONFIG_HOME",path,1);
}
}
int main(int argc,char** argv){
    if((argc==2||argc==3)&&!std::strcmp(argv[1],"--mount-drive")){
#ifdef DRIVEFISH_MOUNT_PROVIDER
        return mountDrive(argc==3?argv[2]:nullptr);
#else
        std::fputs("This build has no FUSE backend.\n",stderr);
        return 2;
#endif
    }
    if(argc!=3||std::strcmp(argv[1],"--session")||getuid()==0||getuid()!=geteuid()||getgid()!=getegid()||isatty(0)||isatty(1))return 2;
    const pid_t parent=getppid();rlimit core{0,0};
    if(parent<=1||setrlimit(RLIMIT_CORE,&core)||prctl(PR_SET_DUMPABLE,0,0,0,0)||prctl(PR_SET_NO_NEW_PRIVS,1,0,0,0)||prctl(PR_SET_PDEATHSIG,SIGKILL,0,0,0)||getppid()!=parent||clearenv())return 3;
    umask(077);alarm(7200);
    rlimit fileSize{mf::download::maxBytes,mf::download::maxSavedBytes};
    if(setrlimit(RLIMIT_FSIZE,&fileSize))return 3;
    if(!cache(argv[2]))return 3;
    const int out=fcntl(STDOUT_FILENO,F_DUPFD_CLOEXEC,3),sink=open("/dev/null",O_WRONLY|O_CLOEXEC);
    if(out<0||sink<0||dup2(sink,STDOUT_FILENO)<0||dup2(sink,STDERR_FILENO)<0)return 3;
    close(sink);
    mf::live::CommandPipe pipe(STDIN_FILENO, out);
    int status = 7;
    try {
        mf::live::Live sdk(argv[2]);
        status = mf::live::serve(sdk, pipe);
    } catch (...) {
        // An SDK exception ends the session without exposing its details.
    }
    close(out);
    return status;
}

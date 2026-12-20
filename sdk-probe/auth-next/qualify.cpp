// Fixed public qualification interface only. Never accepts real credentials.
#include "mega_backend.h"
#include "self_test.h"
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fcntl.h>
#include <linux/magic.h>
#include <sys/prctl.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <sys/vfs.h>
#include <unistd.h>
#include <cstring>
namespace {
struct VolatileRoot {
    char path[128] = {};
    bool created=false;
    bool create() {
        struct statfs fs{}; struct stat st{};
        char runtime[64];
        const int n = std::snprintf(runtime,sizeof(runtime),"/run/user/%lu",static_cast<unsigned long>(geteuid()));
        if (n < 0 || static_cast<size_t>(n) >= sizeof(runtime)) return false;
        for (const char* parent : {static_cast<const char*>(runtime), "/dev/shm", "/tmp"}) {
            if (statfs(parent,&fs) || fs.f_type!=TMPFS_MAGIC || stat(parent,&st) || !S_ISDIR(st.st_mode)) continue;
            if (st.st_uid!=geteuid() && !(st.st_uid==0 && (st.st_mode&S_ISVTX))) continue;
            const int size = std::snprintf(path,sizeof(path),"%s/megafish-auth-XXXXXXXX",parent);
            if (size < 0 || static_cast<size_t>(size) >= sizeof(path)) continue;
            if (mkdtemp(path)) { created=true; break; }
        }
        if (!created) return false;
        if (statfs(path,&fs) || fs.f_type!=TMPFS_MAGIC || lstat(path,&st) || !S_ISDIR(st.st_mode) || st.st_uid!=geteuid() || (st.st_mode & 0777)!=0700) return false;
        return !chdir(path) && !setenv("HOME",path,1) && !setenv("TMPDIR",path,1) && !setenv("XDG_CACHE_HOME",path,1) && !setenv("XDG_DATA_HOME",path,1) && !setenv("XDG_CONFIG_HOME",path,1);
    }
    ~VolatileRoot() { if (created) { chdir("/"); std::error_code e; std::filesystem::remove_all(path,e); } }
};
}
int main(int argc,char** argv) {
    if (argc!=2) return 2;
    const bool init=!std::strcmp(argv[1],"--initialise"), pub=!std::strcmp(argv[1],"--public-request"), test=!std::strcmp(argv[1],"--self-test");
    if (!init && !pub && !test) return 2;
    if (pub && (getuid()==0 || geteuid()==0)) return 2;
    rlimit core{0,0};
    if (setrlimit(RLIMIT_CORE,&core) || prctl(PR_SET_DUMPABLE,0,0,0,0) || prctl(PR_SET_NO_NEW_PRIVS,1,0,0,0)) return 3;
    umask(077); alarm(55);
    if (test) return sessionSelfTest();
    // No inherited proxy, trust-store, SDK config or data directory overrides.
    // Dynamic loader environment must also be controlled by the future launcher.
    if (clearenv()) return 3;
    VolatileRoot root;
    if (!root.create()) { std::puts("MEGAFISH VOLATILE CACHE UNAVAILABLE"); return 3; }
    const int status=fcntl(STDOUT_FILENO,F_DUPFD_CLOEXEC,3);
    const int sink=open("/dev/null",O_WRONLY|O_CLOEXEC);
    if (status<0 || sink<0 || dup2(sink,STDOUT_FILENO)<0 || dup2(sink,STDERR_FILENO)<0) return 3;
    close(sink);
    try {
        mf::Result r{true,mf::ok};
        { mf::MegaBackend api(root.path); if (api.loggedIn()) return 4;
          if(pub) r=api.perform(mf::Operation::Public); }
        if (!r.completed) { dprintf(status,"MEGAFISH STRICT PUBLIC TIMEOUT\n"); return 5; }
        if (r.code!=mf::ok) { dprintf(status,"MEGAFISH STRICT PUBLIC ERROR %d\n",r.code); return 6; }
        if (dprintf(status,"%s\n",pub?"MEGAFISH STRICT PUBLIC PASS":"MEGAFISH HARDENED INIT PASS")<0) return 7;
        close(status); return 0;
    } catch(...) { dprintf(status,"MEGAFISH QUALIFICATION FAILED\n"); return 7; }
}

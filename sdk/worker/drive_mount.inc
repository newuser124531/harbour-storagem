#ifdef DRIVEFISH_MOUNT_PROVIDER
#include <filesystem>
#include <iostream>
#include <pwd.h>
#include <termios.h>

namespace {
volatile std::sig_atomic_t mountInterrupted=0;
void stopMount(int){mountInterrupted=1;}

bool readMountInput(const char* label,std::string& value,std::size_t limit,bool secret)
{
    termios saved{};
    if(secret){
        if(tcgetattr(STDIN_FILENO,&saved))return false;
        auto hidden=saved;
        hidden.c_lflag&=~ECHO;
        if(tcsetattr(STDIN_FILENO,TCSAFLUSH,&hidden))return false;
    }
    std::cerr<<label<<std::flush;
    bool complete=false;
    while(!mountInterrupted){
        char ch=0;
        if(read(STDIN_FILENO,&ch,1)!=1)break;
        if(ch=='\n'){complete=!value.empty()&&value.size()<=limit;break;}
        if(ch=='\0'||value.size()>=limit)break;
        value.push_back(ch);
    }
    if(secret){
        tcsetattr(STDIN_FILENO,TCSAFLUSH,&saved);
        std::cerr << '\n';
    }
    return complete;
}

int mountDrive(const char* argument)
{
    namespace fs=std::filesystem;
    if(getuid()==0||getuid()!=geteuid()||getgid()!=getegid()||!isatty(0)||!isatty(2)){
        std::cerr<<"Open a normal-user terminal to mount Cloud Drive.\n";
        return 2;
    }
    const rlimit core{0,0};
    if(setrlimit(RLIMIT_CORE,&core)||prctl(PR_SET_DUMPABLE,0,0,0,0))return 2;
    umask(077);
    const auto* user=getpwuid(getuid());
    if(!user||!user->pw_dir)return 2;
    std::error_code error;
    const auto home=fs::canonical(user->pw_dir,error);
    if(error||home.empty())return 2;
    const auto documents=home/"Documents";
    struct stat documentsInfo{};
    if(!argument&&(fs::canonical(documents,error)!=documents||error||lstat(documents.c_str(),&documentsInfo)||
       !S_ISDIR(documentsInfo.st_mode)||documentsInfo.st_uid!=geteuid())){
        std::cerr<<"Could not open Documents. Supply an empty owner-only folder.\n";
        return 2;
    }
    const auto validTarget=[&](const fs::path& requested){
        const auto target=fs::canonical(requested,error);
        struct stat item{};
        return !error&&target==requested&&!target.string().compare(0,home.string().size()+1,home.string()+"/")&&
            !lstat(target.c_str(),&item)&&S_ISDIR(item.st_mode)&&item.st_uid==geteuid()&&!(item.st_mode&0077)&&
            fs::is_empty(target,error)&&!error;
    };
    if(argument&&!validTarget(fs::path(argument))){
        std::cerr<<"Choose an empty owner-only folder under your home directory.\n";
        return 2;
    }
    if(access("/dev/fuse",R_OK|W_OK)){
        std::cerr<<"FUSE is unavailable to the current user.\n";
        return 2;
    }
    std::string runtime="/run/user/"+std::to_string(getuid());
    struct statfs filesystem{};
    if(statfs(runtime.c_str(),&filesystem)||filesystem.f_type!=TMPFS_MAGIC)runtime="/dev/shm";
    if(statfs(runtime.c_str(),&filesystem)||filesystem.f_type!=TMPFS_MAGIC)return 2;
    auto scratch=runtime+"/drivefish-mount-XXXXXX";
    if(!mkdtemp(&scratch[0]))return 2;
    struct Cache {
        std::string name;
        ~Cache(){std::error_code error;fs::remove_all(name,error);}
    } cache{scratch};
    struct sigaction action{};
    action.sa_handler=stopMount;
    sigemptyset(&action.sa_mask);
    for(int signal:{SIGINT,SIGTERM,SIGHUP})sigaction(signal,&action,nullptr);
    std::vector<std::unique_ptr<mf::Request>> listeners;
    mega::MegaApi::setLogToConsole(false);
    mega::MegaApi api("",scratch.c_str(),"DriveFish for MEGA/read-only-drive");
    api.setPublicKeyPinning(true);
    api.retrySSLerrors(false);
    api.setAutoResumeTransfers(false);
    api.setDefaultFilePermissions(0600);
    api.setDefaultFolderPermissions(0700);
    const auto call=[&](auto request){
        listeners.push_back(std::make_unique<mf::Request>());
        request(listeners.back().get());
        return listeners.back()->wait();
    };
    std::string email,password,mfa;
    mf::Result login{false,mf::unknown};
    if(readMountInput("MEGA email: ",email,1024,false)&&
       readMountInput("MEGA password: ",password,4096,true)){
        login=call([&](mf::Request* listener){api.login(email.c_str(),password.c_str(),listener);});
        if(login.completed&&login.code==mf::mfaRequired&&readMountInput("MEGA authentication code: ",mfa,64,true))
            login=call([&](mf::Request* listener){
                api.multiFactorAuthLogin(email.c_str(),password.c_str(),mfa.c_str(),listener);
            });
    }
    for(auto* value:{&email,&password,&mfa})if(!value->empty())mf::wipe(&(*value)[0],value->size());
    const auto logout=[&]{if(api.isLoggedIn())call([&](mf::Request* listener){api.logout(listener);});};
    if(!mf::session::success(login)||mountInterrupted||
       !mf::session::success(call([&](mf::Request* listener){api.fetchNodes(listener);}))){
        logout();
        std::cerr<<"Could not open the MEGA account.\n";
        return 3;
    }
    const std::unique_ptr<mega::MegaNode> root(api.getRootNode());
    if(!root||mountInterrupted){logout();return 3;}
    const auto target=argument?fs::path(argument):documents/("MEGA Drive-"+mf::drive::handle(root->getHandle()));
    if((!argument&&mkdir(target.c_str(),0700)&&errno!=EEXIST)||!validTarget(target)){
        logout();
        std::cerr<<"Choose an empty owner-only folder under your home directory.\n";
        return 2;
    }
    const std::unique_ptr<mega::MegaMount> mount(mega::MegaMount::create());
    const std::unique_ptr<mega::MegaMountFlags> flags(mega::MegaMountFlags::create());
    if(!mount||!flags||mountInterrupted){logout();return 3;}
    constexpr const char* name="drivefish-drive";
    flags->setName(name);
    flags->setReadOnly(true);
    flags->setEnableAtStartup(false);
    flags->setPersistent(false);
    mount->setHandle(root->getHandle());
    mount->setPath(target.c_str());
    mount->setFlags(flags.get());
    const auto added=call([&](mf::Request* listener){api.addMount(mount.get(),listener);});
    const auto enabled=mf::session::success(added)&&!mountInterrupted&&
        mf::session::success(call([&](mf::Request* listener){api.enableMount(name,listener,false);}));
    if(enabled){
        std::cout<<"Read-only MEGA Drive mounted at "<<target.string()<<". Press Ctrl-C to disconnect.\n"<<std::flush;
        while(!mountInterrupted)std::this_thread::sleep_for(std::chrono::milliseconds(200));
        call([&](mf::Request* listener){api.disableMount(name,listener,false);});
    }else std::cerr<<"Could not mount MEGA Drive. Check device FUSE support and folder access.\n";
    logout();
    return enabled?0:4;
}
}
#endif

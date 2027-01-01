#pragma once
// Numeric transfer telemetry only. Never contains a cloud name or account data.
#include "download.h"
namespace mf { namespace progress {
constexpr const char* cancellation = "transfer-cancel";
constexpr const char* pauseRequest = "transfer-pause";
constexpr const char* pauseConfirmed = "transfer-paused";
constexpr const char* copying = "transfer-copying";
constexpr const char* verifying = "transfer-verifying";
constexpr const char* reconnect = "transfer-reconnect";
constexpr const char* remoteChanges = "remote-node-changes";
constexpr const char* cachedTreeCurrent = "cached-tree-current";
inline bool marker(const std::string& path,bool enabled){
    if(!enabled)return !unlink(path.c_str())||errno==ENOENT;
    const int fd=open(path.c_str(),O_WRONLY|O_CREAT|O_EXCL|O_NOFOLLOW|O_CLOEXEC,0600);
    if(fd<0)return errno==EEXIST;
    return close(fd)==0;
}
constexpr const char* limits="transfer-limits";
constexpr std::uint64_t maxKiB=65536;

inline bool bandwidth(const std::string& path,std::uint64_t& downloadKiB,std::uint64_t& uploadKiB){
    const int fd=open(path.c_str(),O_RDONLY|O_CLOEXEC|O_NOFOLLOW|O_NONBLOCK);
    if(fd<0)return errno==ENOENT;
    struct stat item{};
    char frame[32];
    const auto n=read(fd,frame,sizeof(frame));
    const bool sane=!fstat(fd,&item)&&S_ISREG(item.st_mode)&&item.st_uid==geteuid()&&item.st_nlink==1&&
        !(item.st_mode&0077)&&n>0&&n<ssize_t(sizeof(frame))&&item.st_size==n;
    close(fd);
    if(!sane||frame[n-1]!='\n')return false;
    const auto parts=drive::split(std::string(frame,std::size_t(n-1)),' ');
    return parts.size()==2&&drive::number(parts[0],maxKiB,downloadKiB)&&drive::number(parts[1],maxKiB,uploadKiB);
}
constexpr const char* filename="transfer-progress";
constexpr const char* temporary="transfer-progress-new";
struct Sample { std::uint64_t bytes=0,total=0,speed=0; };
inline bool valid(const Sample& s){return s.total<=download::maxSavedBytes&&s.bytes<=s.total&&s.speed<=10000000000ULL;}
inline bool parse(const std::string& frame,Sample& sample){
    if(frame.empty()||frame.size()>80||frame.back()!='\n')return false;
    auto parts=drive::split(frame.substr(0,frame.size()-1),' ');
    Sample s;
    if(parts.size()!=3||!drive::number(parts[0],download::maxSavedBytes,s.bytes)||
       !drive::number(parts[1],download::maxSavedBytes,s.total)||
       !drive::number(parts[2],10000000000ULL,s.speed)||!valid(s))return false;
    sample=s;return true;
}
inline std::string path(const std::string& cache,const char* name){return cache+"/"+name;}
inline bool clearSamples(const std::string& cache){
    for(auto name:{filename,temporary})if(unlink(path(cache,name).c_str())&&errno!=ENOENT)return false;
    return true;
}
inline bool reset(const std::string& cache){
    if(!clearSamples(cache))return false;
    for(auto name:{pauseRequest,pauseConfirmed,copying,verifying,reconnect})if(unlink(path(cache,name).c_str())&&errno!=ENOENT)return false;
    return true;
}
inline bool publish(const std::string& cache,const Sample& s){
    if(!valid(s))return false;
    const auto tmp=path(cache,temporary),dest=path(cache,filename);
    const auto frame=std::to_string(s.bytes)+" "+std::to_string(s.total)+" "+std::to_string(s.speed)+"\n";
    int fd=open(tmp.c_str(),O_WRONLY|O_CREAT|O_EXCL|O_CLOEXEC|O_NOFOLLOW,0600);
    if(fd<0)return false;
    std::size_t pos=0;
    while(pos<frame.size()){
        const auto n=write(fd,frame.data()+pos,frame.size()-pos);
        if(n<0&&errno==EINTR)continue;
        if(n<=0)break;
        pos+=std::size_t(n);
    }
    const bool closed=close(fd)==0;
    const bool ok=closed&&pos==frame.size()&&rename(tmp.c_str(),dest.c_str())==0;
    if(!ok)unlink(tmp.c_str());
    return ok;
}
inline bool read(const std::string& cache,Sample& sample){
    int fd=open(path(cache,filename).c_str(),O_RDONLY|O_CLOEXEC|O_NOFOLLOW|O_NONBLOCK);
    if(fd<0)return false;
    struct stat st{};
    if(fstat(fd,&st)||!S_ISREG(st.st_mode)||st.st_uid!=geteuid()||st.st_nlink!=1||(st.st_mode&0077)||st.st_size<1||st.st_size>80){close(fd);return false;}
    char buffer[81];std::size_t pos=0;
    while(pos<sizeof(buffer)){
        const auto n=::read(fd,buffer+pos,sizeof(buffer)-pos);
        if(n<0&&errno==EINTR)continue;
        if(n<0){close(fd);return false;}
        if(!n)break;
        pos+=std::size_t(n);
    }
    close(fd);
    return pos==std::size_t(st.st_size)&&parse(std::string(buffer,pos),sample);
}
}}

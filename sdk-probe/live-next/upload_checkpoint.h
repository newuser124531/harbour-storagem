#pragma once
#include "../drive-next/upload.h"

namespace mf { namespace uploadCheckpoint {
constexpr const char* input="upload-checkpoint-in";
constexpr const char* output="upload-checkpoint-out";
constexpr const char* pending="upload-checkpoint-new";
constexpr const char* magic="MFUL1:";
constexpr std::size_t limit=1024u*1024u;

inline std::string leaf(const char* role,int slot)
{
    return slot<0?std::string(role):std::string(role)+"-"+std::to_string(slot);
}

inline bool plausible(const std::string& data){
    return data.size()>6&&data.size()<=limit&&data.compare(0,6,magic)==0;
}

inline bool read(const std::string& path,std::string& data){
    const int fd=open(path.c_str(),O_RDONLY|O_NOFOLLOW|O_NONBLOCK|O_CLOEXEC);
    if(fd<0)return false;
    struct stat st{};
    bool ok=!fstat(fd,&st)&&S_ISREG(st.st_mode)&&st.st_uid==geteuid()&&st.st_nlink==1&&
        !(st.st_mode&0077)&&st.st_size>6&&std::uint64_t(st.st_size)<=limit;
    if(ok){
        data.resize(std::size_t(st.st_size));
        std::size_t readBytes=0;
        while(readBytes<data.size()){
            const auto count=::read(fd,&data[readBytes],data.size()-readBytes);
            if(count<0&&errno==EINTR)continue;
            if(count<=0){ok=false;break;}
            readBytes+=std::size_t(count);
        }
    }
    close(fd);
    return ok&&plausible(data);
}

inline bool write(const std::string& directory,const std::string& data,int slot=-1){
    if(!plausible(data))return false;
    const auto temp=directory+"/"+leaf(pending,slot);
    const auto path=directory+"/"+leaf(output,slot);
    const int fd=open(temp.c_str(),O_WRONLY|O_CREAT|O_EXCL|O_NOFOLLOW|O_CLOEXEC,0600);
    if(fd<0)return false;
    std::size_t written=0;
    while(written<data.size()){
        const auto count=::write(fd,data.data()+written,data.size()-written);
        if(count<0&&errno==EINTR)continue;
        if(count<=0)break;
        written+=std::size_t(count);
    }
    const bool closed=!close(fd);
    const bool ok=closed&&written==data.size()&&!rename(temp.c_str(),path.c_str());
    if(!ok)unlink(temp.c_str());
    return ok;
}
}}

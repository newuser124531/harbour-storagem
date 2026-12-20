#pragma once
// Bound file transfers and publish completed data without overwriting a local file.
#include "drive.h"
#include <cerrno>
#include <fcntl.h>
#include <sys/stat.h>
#include <sys/file.h>
#include <unistd.h>
namespace mf { namespace download {
constexpr std::uint64_t maxBytes=256u*1024u*1024u;
constexpr std::uint64_t maxSavedBytes=8ULL*1024*1024*1024;
// Existing queued downloads may still refer to these on-disk names.
constexpr const char* savedPrefix=".megafish-save-";
constexpr const char* resumePrefix=".megafish-resume-";
constexpr std::uint64_t resumeBlock=8u*1024u*1024u;
constexpr const char* payload="download-payload";
enum class Result { Complete, Refused, Fatal };
enum class Save { Complete, Exists, Error };
inline bool filename(const std::string& s){
    if(s.empty()||s.size()>180||s.front()=='.')return false;
    for(unsigned char c:s)if(c<32||c==127||c=='/'||c=='\\')return false;
    return true;
}
inline bool request(const std::string& line,std::string& handle,std::uint64_t& bytes){
    const auto p=drive::split(line,' ');
    if(p.size()!=3||p[0]!="DOWNLOAD"||!drive::id(p[1])||!drive::number(p[2],maxBytes,bytes))return false;
    handle=p[1];return true;
}
inline bool stageLeaf(const std::string& leaf,const std::string& prefix=savedPrefix){
    if(leaf.size()!=prefix.size()+6||leaf.compare(0,prefix.size(),prefix))return false;
    return std::all_of(leaf.begin()+prefix.size(),leaf.end(),[](char c){
        return (c>='0'&&c<='9')||(c>='a'&&c<='z')||(c>='A'&&c<='Z');
    });
}
inline bool resumeLeaf(const std::string& leaf){
    const std::string prefix(resumePrefix);
    return leaf.size()==prefix.size()+32&&!leaf.compare(0,prefix.size(),prefix)&&
        std::all_of(leaf.begin()+prefix.size(),leaf.end(),[](char c){return drive::digit(c)>=0;});
}
inline std::uint64_t resumeOffset(std::uint64_t stored,std::uint64_t total){
    if(stored>total)return 0;
    return stored==total?total:stored-stored%resumeBlock;
}
inline bool absolutePath(const std::string& path){
    if(path.size()<2||path.front()!='/'||path.back()=='/'||path.find("//")!=std::string::npos)return false;
    for(unsigned char c:path)if(c<32||c==127)return false;
    const auto parts=drive::split(path,'/');
    for(std::size_t i=1;i<parts.size();++i)
        if(parts[i]=="."||parts[i]=="..")return false;
    return true;
}
inline bool stagePath(const std::string& path,const std::string& prefix=savedPrefix){
    if(!absolutePath(path))return false;
    const auto leaf=path.substr(path.rfind('/')+1);
    return prefix==resumePrefix?resumeLeaf(leaf):stageLeaf(leaf,prefix);
}
inline bool savedRequest(const std::string& line,std::string& handle,std::uint64_t& bytes,std::string& stage){
    const auto parts=drive::split(line,' ');
    if(parts.size()!=4||(parts[0]!="SAVE-LARGE"&&parts[0]!="RESUME-SAVE-LARGE")||!drive::id(parts[1])||
       !drive::number(parts[2],maxSavedBytes,bytes)||(parts[0]=="SAVE-LARGE"?bytes<=maxBytes:!bytes)||!drive::unhex(parts[3],stage)||
       !stagePath(stage,parts[0]=="SAVE-LARGE"?savedPrefix:resumePrefix))return false;
    handle=parts[1];
    return true;
}
inline bool checkedFile(int fd,std::uint64_t bytes,std::uint64_t limit=maxBytes){
    struct stat st{};
    return fd>=0&&bytes<=limit&&!fstat(fd,&st)&&S_ISREG(st.st_mode)&&st.st_uid==geteuid()&&st.st_nlink==1&&!(st.st_mode&0077)&&st.st_size>=0&&std::uint64_t(st.st_size)==bytes;
}
// Source is a fixed private RAM file. Destination is a directory chosen by
// the UI, not by the SDK. A same-directory hard link commits without clobber.
inline Save publish(const std::string& source,const std::string& directory,const std::string& name,std::uint64_t bytes){
    if(!filename(name)||bytes>maxBytes)return Save::Error;
    int in=open(source.c_str(),O_RDONLY|O_CLOEXEC|O_NOFOLLOW|O_NONBLOCK);
    if(!checkedFile(in,bytes)){if(in>=0)close(in);return Save::Error;}
    int dir=open(directory.c_str(),O_RDONLY|O_DIRECTORY|O_CLOEXEC|O_NOFOLLOW);
    if(dir<0){close(in);return Save::Error;}
    struct stat st{};
    if(fstatat(dir,name.c_str(),&st,AT_SYMLINK_NOFOLLOW)==0){close(in);close(dir);return Save::Exists;}
    if(errno!=ENOENT){close(in);close(dir);return Save::Error;}
    std::string temp;int out=-1;
    for(unsigned i=0;i<64;++i){
        temp=".drivefish-download-"+std::to_string(getpid())+"-"+std::to_string(i);
        out=openat(dir,temp.c_str(),O_WRONLY|O_CREAT|O_EXCL|O_NOFOLLOW|O_CLOEXEC,0600);
        if(out>=0||errno!=EEXIST)break;
    }
    if(out<0){close(in);close(dir);return Save::Error;}
    bool ok=true;std::uint64_t remaining=bytes;char buf[32768];
    while(remaining&&ok){
        ssize_t n=read(in,buf,static_cast<size_t>(std::min<std::uint64_t>(remaining,sizeof(buf))));
        if(n<0&&errno==EINTR)continue;
        if(n<=0){ok=false;break;}
        ssize_t pos=0;while(pos<n){ssize_t w=write(out,buf+pos,static_cast<size_t>(n-pos));if(w<0&&errno==EINTR)continue;if(w<=0){ok=false;break;}pos+=w;}
        remaining-=static_cast<std::uint64_t>(n);
    }
    char extra=0;ssize_t n;do{n=read(in,&extra,1);}while(n<0&&errno==EINTR);
    ok=ok&&!remaining&&n==0&&checkedFile(in,bytes)&&!fsync(out);
    close(in);if(close(out))ok=false;
    Save result=Save::Error;
    if(ok){if(!linkat(dir,temp.c_str(),dir,name.c_str(),0))result=Save::Complete;else if(errno==EEXIST)result=Save::Exists;}
    unlinkat(dir,temp.c_str(),0);close(dir);
    return result;
}

// Staging is on the chosen filesystem, so publication can link the completed
// file directly. Refuse symlinks, pre-existing destinations and unexpected files.
inline bool privateDirectory(int fd){
    struct stat item{};
    return fd>=0&&!fstat(fd,&item)&&S_ISDIR(item.st_mode)&&item.st_uid==geteuid()&&
        (item.st_mode&0777)==0700;
}
inline Save publishSaved(const std::string& directory,const std::string& stage,const std::string& name,std::uint64_t bytes){
    if((!stageLeaf(stage)&&!resumeLeaf(stage))||!filename(name)||bytes>maxSavedBytes)return Save::Error;
    const int dest=open(directory.c_str(),O_RDONLY|O_DIRECTORY|O_CLOEXEC|O_NOFOLLOW);
    if(dest<0)return Save::Error;
    const int dir=openat(dest,stage.c_str(),O_RDONLY|O_DIRECTORY|O_CLOEXEC|O_NOFOLLOW);
    Save result=Save::Error;
    if(privateDirectory(dir)){
        const int in=openat(dir,payload,O_RDONLY|O_CLOEXEC|O_NOFOLLOW|O_NONBLOCK);
        struct stat opened{},named{};
        if(in>=0&&!flock(in,LOCK_EX|LOCK_NB)&&checkedFile(in,bytes,maxSavedBytes)&&!fsync(in)&&!fstat(in,&opened)&&
           !fstatat(dir,payload,&named,AT_SYMLINK_NOFOLLOW)&&opened.st_dev==named.st_dev&&opened.st_ino==named.st_ino){
            if(!linkat(dir,payload,dest,name.c_str(),0))result=Save::Complete;
            else if(errno==EEXIST)result=Save::Exists;
        }
        if(in>=0)close(in);
    }
    if(dir>=0)close(dir);
    close(dest);
    return result;
}
}}

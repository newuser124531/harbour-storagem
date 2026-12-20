#pragma once
// Stage only an explicitly selected, bounded regular file from Downloads.
// Large transfers use a checked, private disk snapshot of the selected file.
#include "download.h"
#include <sys/statvfs.h>
#include <array>
namespace mf { namespace upload {
constexpr const char* payload="upload-payload";
// Existing queued uploads may still refer to this on-disk name.
constexpr const char* stagePrefix=".megafish-upload-";
inline bool name(const std::string& s){
    if(!download::filename(s))return false;
    // Exclude ambiguous leading/trailing spaces and dot segments.
    return s.front()!=' '&&s.back()!=' ';
}
inline bool request(const std::string& line,std::string& folder,std::string& filename,std::uint64_t& bytes){
    auto p=drive::split(line,' ');
    if(p.size()!=4||p[0]!="UPLOAD"||!drive::id(p[1])||!drive::unhex(p[2],filename)||!name(filename)||!drive::number(p[3],download::maxBytes,bytes))return false;
    folder=p[1];return true;
}
inline bool folderRequest(const std::string& line,std::string& folder,std::string& filename){
    auto p=drive::split(line,' ');
    if(p.size()!=3||p[0]!="MKDIR"||!drive::id(p[1])||!drive::unhex(p[2],filename)||!name(filename))return false;
    folder=p[1];return true;
}
inline bool sourceFile(int fd,struct stat& st,std::uint64_t limit=download::maxBytes){
    return fd>=0&&!fstat(fd,&st)&&S_ISREG(st.st_mode)&&st.st_uid==geteuid()&&st.st_nlink==1&&st.st_size>=0&&std::uint64_t(st.st_size)<=limit;
}
inline bool sameSource(const struct stat& a,const struct stat& b){
    if(a.st_dev!=b.st_dev||a.st_ino!=b.st_ino||a.st_size!=b.st_size||a.st_mtime!=b.st_mtime||a.st_ctime!=b.st_ctime)return false;
#if defined(__APPLE__)
    return a.st_mtimespec.tv_nsec==b.st_mtimespec.tv_nsec&&a.st_ctimespec.tv_nsec==b.st_ctimespec.tv_nsec;
#else
    return a.st_mtim.tv_nsec==b.st_mtim.tv_nsec&&a.st_ctim.tv_nsec==b.st_ctim.tv_nsec;
#endif
}
inline std::string sourceStamp(const struct stat& st){
#if defined(__APPLE__)
    const auto modifiedNs=st.st_mtimespec.tv_nsec,changedNs=st.st_ctimespec.tv_nsec;
#else
    const auto modifiedNs=st.st_mtim.tv_nsec,changedNs=st.st_ctim.tv_nsec;
#endif
    return std::to_string(st.st_dev)+":"+std::to_string(st.st_ino)+":"+std::to_string(st.st_size)+":"+
        std::to_string(std::uint64_t(st.st_mtime))+":"+std::to_string(modifiedNs)+":"+
        std::to_string(std::uint64_t(st.st_ctime))+":"+std::to_string(changedNs);
}
inline bool validStamp(const std::string& stamp){
    const auto fields=drive::split(stamp,':');
    if(fields.size()!=7)return false;
    for(const auto& field:fields){
        std::uint64_t value=0;
        if(!drive::number(field,0xffffffffffffffffULL,value))return false;
    }
    return true;
}
inline bool checkRequest(const std::string& line,std::string& folder,std::string& filename,
                         std::uint64_t& bytes,std::string& source,std::string& stamp){
    const auto fields=drive::split(line,' ');
    if(fields.size()!=6||fields[0]!="CHECK-QUEUED-PUT"||!drive::id(fields[1])||
       !drive::unhex(fields[2],filename)||!name(filename)||
       !drive::number(fields[3],download::maxSavedBytes,bytes)||
       !drive::unhex(fields[4],source)||!download::absolutePath(source)||
       !name(source.substr(source.rfind('/')+1))||!validStamp(fields[5]))return false;
    folder=fields[1];
    stamp=fields[5];
    return true;
}
inline bool largeRequest(const std::string& line,std::string& folder,std::string& filename,
                         std::uint64_t& bytes,std::string& source,std::string& stage,std::string& stamp){
    const auto fields=drive::split(line,' ');
    const bool resume=!fields.empty()&&fields[0]=="RESUME-UPLOAD";
    const bool queued=resume||(!fields.empty()&&fields[0]=="QUEUED-PUT-LARGE");
    if(fields.size()!=(queued?7u:6u)||(!queued&&fields[0]!="UPLOAD-LARGE")||
       !drive::id(fields[1])||!drive::unhex(fields[2],filename)||!name(filename)||
       !drive::number(fields[3],download::maxSavedBytes,bytes)||(resume?!bytes:bytes<=download::maxBytes)||
       !drive::unhex(fields[4],source)||!download::absolutePath(source)||
       !name(source.substr(source.rfind('/')+1))||
       !drive::unhex(fields[5],stage)||!download::stagePath(stage,stagePrefix)||
       (queued&&!validStamp(fields[6])))return false;
    folder=fields[1];
    stamp=queued?fields[6]:std::string{};
    return true;
}

template<class Progress>
bool stageFile(const std::string& directory,const std::string& filename,int dest,
               std::uint64_t& bytes,std::uint64_t limit,std::uint64_t expected,
               const std::string& stamp,bool disk,Progress progress,bool preserveMtime=false){
    bytes=0;
    if(!name(filename)||!download::privateDirectory(dest))return false;
    const int dir=open(directory.c_str(),O_RDONLY|O_DIRECTORY|O_CLOEXEC|O_NOFOLLOW);
    if(dir<0)return false;
    const int in=openat(dir,filename.c_str(),O_RDONLY|O_CLOEXEC|O_NOFOLLOW|O_NONBLOCK);
    close(dir);
    struct stat before{},after{};
    if(!sourceFile(in,before,limit)){
        if(in>=0)close(in);
        return false;
    }
    const auto total=std::uint64_t(before.st_size);
    struct statvfs space{};
    if((disk&&total!=expected)||(!stamp.empty()&&sourceStamp(before)!=stamp)||
       fstatvfs(dest,&space)||!space.f_frsize||
       space.f_bavail<((disk?total:2*total)+8u*1024u*1024u+space.f_frsize-1)/space.f_frsize){
        close(in);
        return false;
    }
    const int out=openat(dest,payload,O_WRONLY|O_CREAT|O_EXCL|O_NOFOLLOW|O_CLOEXEC,0600);
    if(out<0){close(in);return false;}
    std::uint64_t remaining=total;
    bool ok=progress(0,total);
    std::array<char,65536> buffer;
    while(remaining&&ok){
        const auto n=read(in,buffer.data(),static_cast<size_t>(std::min<std::uint64_t>(remaining,buffer.size())));
        if(n<0&&errno==EINTR)continue;
        if(n<=0){ok=false;break;}
        ssize_t pos=0;
        while(pos<n){
            const auto written=write(out,buffer.data()+pos,static_cast<size_t>(n-pos));
            if(written<0&&errno==EINTR)continue;
            if(written<=0){ok=false;break;}
            pos+=written;
        }
        remaining-=static_cast<std::uint64_t>(n);
        if(ok)ok=progress(total-remaining,total);
    }
    char extra=0;
    ssize_t n=0;
    if(ok){
        do{n=read(in,&extra,1);}while(n<0&&errno==EINTR);
        ok=!remaining&&n==0&&sourceFile(in,after,limit)&&sameSource(before,after)&&
            download::checkedFile(out,total,limit);
        if(ok&&preserveMtime){
#if defined(__APPLE__)
            const struct timespec times[2]={{0,UTIME_OMIT},before.st_mtimespec};
#else
            const struct timespec times[2]={{0,UTIME_OMIT},before.st_mtim};
#endif
            ok=futimens(out,times)==0;
        }
    }
    // Discard the snapshot if an edit or replacement overlapped the copy.
    close(in);
    if(close(out))ok=false;
    if(ok)bytes=total;
    else unlinkat(dest,payload,0);
    return ok;
}
inline bool stage(const std::string& directory,const std::string& filename,const std::string& cache,std::uint64_t& bytes){
    bytes=0;
    const int dest=open(cache.c_str(),O_RDONLY|O_DIRECTORY|O_CLOEXEC|O_NOFOLLOW);
    if(dest<0)return false;
    const auto result=stageFile(directory,filename,dest,bytes,download::maxBytes,0,{},false,
        [](std::uint64_t,std::uint64_t){return true;});
    close(dest);
    return result;
}
}}

namespace mf { namespace manage {
enum class Action { Rename, Move, Copy, Trash };
struct Command { Action action=Action::Rename; std::string source, argument; };
inline bool request(const std::string& line,Command& out){
    auto p=drive::split(line,' ');Command c;
    if(p.size()<2||!drive::id(p[1]))return false;
    c.source=p[1];
    if(p[0]=="RENAME"&&p.size()==3){c.action=Action::Rename;if(!drive::unhex(p[2],c.argument)||!upload::name(c.argument))return false;}
    else if((p[0]=="MOVE"||p[0]=="COPY")&&p.size()==3){c.action=p[0]=="COPY"?Action::Copy:Action::Move;if(!drive::id(p[2])||p[2]==p[1])return false;c.argument=p[2];}
    else if(p[0]=="TRASH"&&p.size()==2)c.action=Action::Trash;
    else return false;
    out=std::move(c);return true;
}
inline const drive::Entry* entry(const drive::Page& page,const std::string& id){
    auto e=std::find_if(page.entries.begin(),page.entries.end(),[&](const drive::Entry& item){return item.id==id;});
    return e==page.entries.end()?nullptr:&*e;
}
inline bool allowed(const drive::Page& page,const Command& c){
    if(!drive::valid(page)||!entry(page,c.source))return false;
    if(c.action==Action::Rename)return upload::name(c.argument)&&entry(page,c.source)->name!=c.argument;
    if(c.action==Action::Trash)return true;
    if(c.source==c.argument||c.argument==page.id)return false;
    if(c.argument==page.parent)return drive::id(c.argument);
    auto target=entry(page,c.argument);return target&&target->directory;
}
}}

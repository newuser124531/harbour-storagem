#pragma once
#include "../drive/drive.h"
#include "../auth/session.h"

namespace mf { namespace account {
constexpr std::uint64_t maxValue=9223372036854775807ULL;
constexpr std::size_t maxDetailsFrame=4500;
constexpr std::size_t maxSubscriptions=8;
constexpr std::uint64_t maxTimestamp=253402300799ULL;
constexpr int foregroundTreeTimeoutSeconds = 120;
constexpr int foregroundTreeDeadlineMs = (foregroundTreeTimeoutSeconds + 5) * 1000;
constexpr char foregroundResume[] = "RESUME-FOREGROUND ";
constexpr char timedResumeCommand[] = "RESUME-TIMED ";
constexpr char resumeAuthenticated[] = "RESUME-AUTHENTICATED\n";
enum class DetailsState { Pending, Ready, Unavailable };
struct Subscription {
    std::uint64_t plan=0,status=0,renewal=0,gateway=0;
    std::string method,cycle;
    bool trial=false;
};
struct Details {
    std::string email,identity;
    std::uint64_t plan=0,used=0,capacity=0,transferUsed=0,transferCapacity=0,rubbish=0;
    std::uint64_t expiration=0;
    std::vector<Subscription> subscriptions;
};
inline bool validSubscription(const Subscription& s){
    return s.plan<=100000&&s.status<=2&&s.renewal<=maxTimestamp&&s.gateway<=10000&&
        s.method.size()<=128&&(s.method.empty()||drive::name(s.method))&&
        s.cycle.size()<=32&&(s.cycle.empty()||drive::name(s.cycle));
}
inline bool valid(const Details& a){
    return drive::name(a.email)&&a.email.size()<=320&&drive::name(a.identity)&&a.identity.size()<=64&&a.plan<=100000&&
        a.used<=maxValue&&a.capacity<=maxValue&&a.transferUsed<=maxValue&&a.transferCapacity<=maxValue&&a.rubbish<=maxValue&&
        a.expiration<=maxTimestamp&&a.subscriptions.size()<=maxSubscriptions&&
        std::all_of(a.subscriptions.begin(),a.subscriptions.end(),validSubscription);
}
inline std::string encode(const Details& a){
    if(!valid(a))return "ACCOUNT-ERROR\n";
    auto frame="ACCOUNT|"+drive::hex(a.email)+"|"+drive::hex(a.identity)+"|"+std::to_string(a.plan)+"|"+std::to_string(a.used)+"|"+
        std::to_string(a.capacity)+"|"+std::to_string(a.transferUsed)+"|"+std::to_string(a.transferCapacity)+"|"+
        std::to_string(a.rubbish)+"|"+std::to_string(a.expiration);
    for(const auto& s:a.subscriptions){
        frame+="|"+std::to_string(s.plan)+","+std::to_string(s.status)+","+std::to_string(s.renewal)+","+
            std::to_string(s.gateway)+","+(s.method.empty()?"-":drive::hex(s.method))+","+
            (s.cycle.empty()?"-":drive::hex(s.cycle))+","+(s.trial?"1":"0");
    }
    return frame+"\n";
}
inline bool decode(const std::string& frame,Details& out){
    if(frame.empty()||frame.size()>maxDetailsFrame||frame.back()!='\n')return false;
    auto fields=drive::split(frame.substr(0,frame.size()-1),'|');Details a;
    if(fields.size()<9||fields.size()>10+maxSubscriptions||fields[0]!="ACCOUNT"||!drive::unhex(fields[1],a.email)||!drive::unhex(fields[2],a.identity)||
       !drive::number(fields[3],100000,a.plan)||!drive::number(fields[4],maxValue,a.used)||!drive::number(fields[5],maxValue,a.capacity)||
       !drive::number(fields[6],maxValue,a.transferUsed)||!drive::number(fields[7],maxValue,a.transferCapacity)||
       !drive::number(fields[8],maxValue,a.rubbish))return false;
    if(fields.size()>9&&!drive::number(fields[9],maxTimestamp,a.expiration))return false;
    for(std::size_t i=10;i<fields.size();++i){
        const auto columns=drive::split(fields[i],',');
        Subscription s;
        if(columns.size()!=7||!drive::number(columns[0],100000,s.plan)||!drive::number(columns[1],2,s.status)||
           !drive::number(columns[2],maxTimestamp,s.renewal)||!drive::number(columns[3],10000,s.gateway)||
           (columns[4]!="-"&&!drive::unhex(columns[4],s.method))||(columns[5]!="-"&&!drive::unhex(columns[5],s.cycle))||
           (columns[6]!="0"&&columns[6]!="1"))return false;
        s.trial=columns[6]=="1";
        a.subscriptions.push_back(std::move(s));
    }
    if(!valid(a))return false;
    out=std::move(a);return true;
}
inline std::string encodeIdentity(const std::string& identity)
{
    if (identity.size() > 64 || !drive::name(identity)) return "ACCOUNT-ERROR\n";
    return "ACCOUNT-ID|" + drive::hex(identity) + "\n";
}

inline bool decodeIdentity(const std::string& frame, std::string& identity)
{
    if (frame.size() < 14 || frame.size() > 140 || frame.compare(0, 11, "ACCOUNT-ID|") ||
        frame.back() != '\n') return false;
    return drive::unhex(frame.substr(11, frame.size() - 12), identity) &&
           identity.size() <= 64 && drive::name(identity);
}

constexpr std::size_t maxToken=4096;
inline bool token(const char* value,std::size_t size){
    if(!value||!size||size>maxToken)return false;
    for(std::size_t i=0;i<size;++i){
        const char c=value[i];
        if(!((c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='-'||c=='_'||c=='='))return false;
    }
    return true;
}
inline bool tokenFrame(const std::string& frame,std::string& out){
    if(frame.size()<11||frame.size()>2*maxToken+9||frame.compare(0,8,"SESSION ")||frame.back()!='\n'||(frame.size()-9)%2)return false;
    std::string decoded((frame.size()-9)/2,'\0');bool ok=true;
    for(std::size_t i=0;i<decoded.size();++i){
        const int a=drive::digit(frame[8+2*i]),b=drive::digit(frame[9+2*i]);
        if(a<0||b<0){ok=false;break;}decoded[i]=char(a*16+b);
    }
    ok=ok&&token(decoded.data(),decoded.size());
    if(ok)out.swap(decoded);
    if(!decoded.empty())mf::wipe(&decoded[0],decoded.size());
    return ok;
}
}}

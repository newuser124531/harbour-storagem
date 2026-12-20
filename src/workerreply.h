#pragma once
#include <string>
#include "../sdk-probe/drive-next/drive.h"
namespace mf {
enum class Reply { Wait, Complete, Invalid };
// READY may be read before Qt delivers QProcess::started. Terminal acknowledgements
// are accepted only after successful process exit. No Qt or event loop dependency.
inline Reply inspectReply(const std::string& expected,const std::string& buffer,bool started,bool exited) {
    if(expected.empty())return buffer.empty()?Reply::Wait:Reply::Invalid;
    if(expected=="DRIVE-PAGE") {
        if(buffer.size()>drive::maxFrame)return Reply::Invalid;
        if(exited)return Reply::Invalid;
        const std::string header="DRIVE|", error="DRIVE-ERROR\n";
        if(buffer.size()<header.size()&&header.compare(0,buffer.size(),buffer)==0)return Reply::Wait;
        if(error.compare(0,buffer.size(),buffer)==0)return buffer==error&&started?Reply::Complete:Reply::Wait;
        if(buffer.compare(0,header.size(),header)!=0)return Reply::Invalid;
        if(buffer.size()<4||buffer.compare(buffer.size()-4,4,"END\n")!=0)return Reply::Wait;
        drive::Page p;
        if(!drive::decode(buffer,p))return Reply::Invalid;
        return started?Reply::Complete:Reply::Wait;
    }
    if(expected.compare(0,buffer.size(),buffer)!=0)return Reply::Invalid;
    if(expected=="REVOKED\n")return exited?(buffer==expected?Reply::Complete:Reply::Invalid):Reply::Wait;
    if(exited)return Reply::Invalid;
    return started&&buffer==expected?Reply::Complete:Reply::Wait;
}
}

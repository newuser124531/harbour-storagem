#pragma once
#include "../drive-next/upload.h"

namespace mf { namespace mirror {
enum class Action { Download, Upload, Folder, Trash, LargeDownload, LargeUpload };
struct Request {
    Action action = Action::Download;
    std::string folder, item, name, stage, source, stamp;
    std::uint64_t bytes = 0;
    bool resume = false;
};

inline bool request(const std::string& line, Request& out)
{
    const auto part = drive::split(line, ' ');
    if (part.size() < 3 || !drive::id(part[1])) return false;
    Request parsed;
    parsed.folder = part[1];
    if (part[0] == "SYNC-GET" && part.size() == 4) {
        if (!drive::id(part[2]) || !drive::number(part[3], download::maxBytes, parsed.bytes))
            return false;
        parsed.item = part[2];
    } else if ((part[0]=="SYNC-GET-LARGE"||part[0]=="SYNC-RESUME-GET")&&part.size()==6){
        parsed.resume=part[0]=="SYNC-RESUME-GET";
        if(!drive::id(part[2])||!drive::number(part[3],download::maxSavedBytes,parsed.bytes)||
           (parsed.resume?!parsed.bytes:parsed.bytes<=download::maxBytes)||
           !drive::unhex(part[4],parsed.name)||!upload::name(parsed.name)||!drive::unhex(part[5],parsed.stage)||
           !download::stagePath(parsed.stage,parsed.resume?download::resumePrefix:download::savedPrefix))return false;
        parsed.item=part[2];
        parsed.action=Action::LargeDownload;
    } else if ((part[0]=="SYNC-PUT-LARGE"||part[0]=="SYNC-RESUME-PUT")&&part.size()==8){
        parsed.resume=part[0]=="SYNC-RESUME-PUT";
        if((part[2]!="-"&&!drive::id(part[2]))||!upload::largeRequest(
           std::string(parsed.resume?"RESUME-UPLOAD ":"QUEUED-PUT-LARGE ")+
           part[1]+" "+part[3]+" "+part[4]+" "+part[5]+" "+part[6]+" "+part[7],
           parsed.folder,parsed.name,parsed.bytes,parsed.source,parsed.stage,parsed.stamp))return false;
        parsed.item=part[2];
        parsed.action=Action::LargeUpload;
    } else if (part[0] == "SYNC-PUT" && part.size() == 5) {
        if ((part[2] != "-" && !drive::id(part[2])) ||
            !drive::unhex(part[3], parsed.name) || !upload::name(parsed.name) ||
            !drive::number(part[4], download::maxBytes, parsed.bytes)) return false;
        parsed.action = Action::Upload;
        parsed.item = part[2];
    } else if (part[0] == "SYNC-TRASH" && part.size() == 5) {
        if (!drive::id(part[2]) || !drive::unhex(part[3], parsed.name) || !upload::name(parsed.name) ||
            !drive::number(part[4], download::maxSavedBytes, parsed.bytes)) return false;
        parsed.action = Action::Trash;
        parsed.item = part[2];
    } else if (part[0] == "SYNC-FOLDER" && part.size() == 3) {
        if (!drive::unhex(part[2], parsed.name) || !upload::name(parsed.name)) return false;
        parsed.action = Action::Folder;
    } else return false;
    out = std::move(parsed);
    return true;
}
}}

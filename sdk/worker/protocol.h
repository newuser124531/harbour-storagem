#pragma once
#include "../backend/session_support.h"
#include "../drive/drive.h"
#include "../drive/download.h"
#include "../drive/upload.h"
#include "../drive/views.h"
#include "../drive/clipboard.h"
#include "account_wire.h"
#include "account_access.h"
#include "session_export.h"
#include "sharing.h"
#include "cloud_actions.h"
#include "device_centre.h"
#include "plans.h"
#include "mirror_wire.h"
#include "media_wire.h"
#include "file_requests.h"
#include "session_list.h"
#include "transfer_batch.h"
#include <algorithm>
#include <array>
#include <optional>
#include <string_view>
namespace mf { namespace live {
// A bounded line protocol. Credentials are encoded as lowercase hex so the
// caller cannot inject commands. Passwords and MFA codes are never returned.
// Session tokens only cross the private parent pipe on explicit request.
constexpr size_t maxInput=10304;
inline bool credential(const char* begin, size_t length, char* out, size_t capacity)
{
    if (!length || length % 2 || length / 2 > capacity) return false;
    for (size_t i = 0; i < length / 2; ++i) {
        const auto high = drive::digit(begin[2 * i]);
        const auto low = drive::digit(begin[2 * i + 1]);
        if (high < 0 || low < 0 || !(high || low)) return false;
        out[i] = static_cast<char>(high * 16 + low);
    }
    out[length / 2] = '\0';
    return true;
}
template<std::size_t N> bool takeAccessField(const char*& next,session::Input<N>& field,bool last)
{
    const char* end=std::strchr(next,' ');
    if(last==(end!=nullptr))return false;
    if(!end)end=next+std::strlen(next);
    if(!credential(next,std::size_t(end-next),field.data(),field.capacity()))return false;
    next=last?end:end+1;
    return true;
}
// Account enrolment and recovery are independent of a signed-in drive.
// An empty result leaves the command for the session dispatcher.
template<class Backend, class IO>
std::optional<int> handleAccountAccess(Backend& sdk, IO& io, session::Input<maxInput>& line)
{
    using Result = download::Result;
    constexpr std::array<std::string_view, 4> commands{
        "ENROL ", "RECOVERY-EMAIL ", "ENROL-CONFIRM ", "RECOVERY-KEY "
    };
    const std::string_view frame(line.get());
    const auto command = std::find_if(commands.begin(), commands.end(), [frame](std::string_view prefix){
        return frame.substr(0, prefix.size()) == prefix;
    });
    if (command == commands.end()) return std::nullopt;

    const char* next = line.get() + command->size();
    Result result;
    const char* reply;
    if (*command == "ENROL ") {
        session::Input<254> address;
        session::Input<1024> secret;
        session::Input<128> first, last;
        if (!takeAccessField(next, address, false) || !takeAccessField(next, secret, false) ||
            !takeAccessField(next, first, false) || !takeAccessField(next, last, true) ||
            !cloud::shareEmail(address.get()) || std::strlen(secret.get()) < 8)
            return 4;
        line.clear();
        result = sdk.createNewAccount(address.get(), secret.get(), first.get(), last.get());
        reply = "ENROL-SENT\n";
    } else if (*command == "RECOVERY-EMAIL ") {
        session::Input<254> address;
        if (!takeAccessField(next, address, true) || !cloud::shareEmail(address.get())) return 4;
        line.clear();
        result = sdk.sendRecoveryEmail(address.get());
        reply = "RECOVERY-SENT\n";
    } else {
        const bool recovery = *command == "RECOVERY-KEY ";
        session::Input<1024> link, secret;
        session::Input<22> key;
        if (!takeAccessField(next, link, !recovery) || !accountAccess::link(link.get(), recovery)) return 4;
        if (recovery && (!takeAccessField(next, key, false) || !takeAccessField(next, secret, true) ||
                        !accountAccess::recoveryKey(key.get()) || std::strlen(secret.get()) < 8))
            return 4;
        line.clear();
        result = recovery ? sdk.recoverWithKey(link.get(), key.get(), secret.get())
                          : sdk.confirmNewAccount(link.get());
        reply = recovery ? "RECOVERY-DONE\n" : "ENROL-CONFIRMED\n";
    }

    if (result != Result::Complete)
        reply = result == Result::Refused ? "ACCESS-REFUSED\n" : "ACCESS-FAILED\n";
    if (!io.reply(reply)) return 3;
    return result == Result::Fatal ? 7 : 0;
}

// Backend is duck-typed for tests; the SDK object remains owned by the caller.
template<class B,class IO> int serve(B& sdk,IO& io,session::SettleTime settle=std::chrono::seconds(5)){
    session::Input<1024> email;session::Input<4096> password;session::Input<64> code;
    session::Input<maxInput> line;
    enum State{New,Mfa,Active};State state=New;
    drive::Page current,publicPage,activity;
    std::string publicDestination;
    std::vector<sessions::Row> displayedSessions;
    std::string viewKind,viewTarget,sharedMoveItem,sharedMoveFolder;
    drive::Page sharedMovePage;
    clipboard::Pick pick;
    views::Window window;
    const auto source=[&](const std::string& id)->const drive::Page& {return window.pageFor(current,id);};
    const auto shown=[&](const std::string& id){return views::selected(source(id),id);};
    if(!sdk.fresh()||!io.reply("READY\n"))return 2;
    for(;;){
        line.clear();if(!io.read(line.data(),line.capacity()))return 3;
        const char* cmd=line.get();
        bool resuming = false;
        bool timedResume = false;
        bool foregroundResume = false;
        using Clock = std::chrono::steady_clock;
        const auto milliseconds = [](Clock::time_point since) {
            return std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now()-since).count();
        };
        long long resumeMs = 0;
        const auto reportResume = [&](long long treeMs) {
            return !timedResume || io.reply("RESUME-TIMING " + std::to_string(resumeMs) +
                                            ' ' + std::to_string(treeMs) + '\n');
        };
        if (state == New) {
            const auto access = handleAccountAccess(sdk, io, line);
            if (access) {
                if (*access != 0) return *access;
                continue;
            }
        }
        if (state == New && !std::strncmp(cmd, "LOGIN ", 6)) {
            const char* next = cmd + 6;
            if (!takeAccessField(next, email, false) || !takeAccessField(next, password, true)) return 4;
            line.clear();auto r=sdk.perform(Operation::Login,email.get(),password.get());
            if(r.completed&&r.code==mfaRequired&&!sdk.loggedIn()){state=Mfa;if(!io.reply("MFA\n"))return 3;continue;}
            email.clear();password.clear();
            if(!session::success(r)||!session::awaitState(sdk,true,settle)){io.reply("LOGIN-FAILED\n");return 5;}
        }else if(state==New&&(!std::strncmp(cmd,"RESUME ",7) ||
                  !std::strncmp(cmd,account::foregroundResume,sizeof(account::foregroundResume)-1) ||
                  !std::strncmp(cmd,account::timedResumeCommand,sizeof(account::timedResumeCommand)-1))){
            timedResume = !std::strncmp(cmd,account::timedResumeCommand,sizeof(account::timedResumeCommand)-1);
            foregroundResume = timedResume ||
                !std::strncmp(cmd,account::foregroundResume,sizeof(account::foregroundResume)-1);
            const auto* payload = cmd + (timedResume ? sizeof(account::timedResumeCommand)-1 :
                                         foregroundResume ? sizeof(account::foregroundResume)-1 : 7);
            session::Input<account::maxToken> token;
            if(!credential(payload,std::strlen(payload),token.data(),token.capacity())||!account::token(token.get(),std::strlen(token.get())))return 4;
            const auto started = timedResume ? Clock::now() : Clock::time_point{};
            line.clear();auto r=sdk.perform(Operation::Restore,token.get());token.clear();
            const bool accepted = session::success(r) && session::awaitState(sdk,true,settle);
            if (timedResume) resumeMs = milliseconds(started);
            if(!accepted){
                if (!reportResume(0)) return 3;
                io.reply(r.completed && r.code == invalidSession ? "RESUME-EXPIRED\n" : "RESUME-UNAVAILABLE\n");
                return 5;
            }
            resuming = true;
            if (foregroundResume && !io.reply(account::resumeAuthenticated)) return 3;
        }else if(state==Mfa&&!std::strncmp(cmd,"MFA ",4)){
            if(!credential(cmd+4,std::strlen(cmd+4),code.data(),code.capacity()))return 4;
            line.clear();auto r=sdk.perform(Operation::Mfa,email.get(),password.get(),code.get());email.clear();password.clear();code.clear();
            if(!session::success(r)||!session::awaitState(sdk,true,settle)){io.reply("LOGIN-FAILED\n");return 5;}
        }else if(state==Active){
            const bool guardedUpload=!std::strncmp(cmd,"GUARDED-UPLOAD ",15);
            if(guardedUpload){
                cmd+=15;
                if(std::strncmp(cmd,"SYNC-PUT ",9)&&std::strncmp(cmd,"SYNC-PUT-LARGE ",15)&&
                   std::strncmp(cmd,"SYNC-RESUME-PUT ",16)&&std::strncmp(cmd,"RESUME-UPLOAD ",14)&&
                   std::strncmp(cmd,"QUEUED-PUT-LARGE ",17)&&std::strncmp(cmd,"BATCH-PUT ",10)&&
                   std::strncmp(cmd,"BATCH-RESUME-PUT ",17))return 4;
                sdk.setUploadAdmission([&io](std::size_t index){
                    const auto slot=std::to_string(index);
                    session::Input<32> authorization;
                    return io.reply("UPLOAD-READY "+slot+"\n")&&
                        io.read(authorization.data(),authorization.capacity())&&
                        std::string(authorization.get())=="UPLOAD-START "+slot;
                });
            }else sdk.setUploadAdmission({});
            std::string scrollPage;
            std::vector<std::string> pinned;
            const bool scrolling=!std::strncmp(cmd,"SCROLL ",7);
            if(scrolling){
                if(!views::scrollRequest(cmd,pinned,scrollPage))return 4;
                cmd=scrollPage.c_str();
            }
            if (!std::strcmp(cmd, "ACCOUNT-IDENTITY")) {
                if (!io.reply(account::encodeIdentity(sdk.accountIdentity()))) return 3;
                continue;
            }
            if(!std::strcmp(cmd,"ACCOUNT")){
                using State = account::DetailsState;
                account::Details info;
                const auto state = sdk.accountDetails(info);
                if (!io.reply(state == State::Ready ? account::encode(info) :
                              state == State::Pending ? "ACCOUNT-PENDING\n" : "ACCOUNT-ERROR\n")) return 3;
                continue;
            }
            if(!std::strcmp(cmd,"SUSPEND")){
                const auto result=sdk.perform(Operation::Suspend);
                if(session::success(result)&&session::awaitState(sdk,false,settle))
                    return io.reply("SUSPENDED\n")?0:3;
                io.reply("SUSPEND-FAILED\n");return 6;
            }
            if(!std::strcmp(cmd,"SESSION"))return saveSession(sdk,io,settle);
            if(!std::strcmp(cmd,"REVOKE")){
                auto r=sdk.perform(Operation::Revoke);
                if(r.completed&&(r.code==ok||r.code==invalidSession)&&session::awaitState(sdk,false,settle))return io.reply("REVOKED\n")?0:3;
                io.reply("REVOKE-FAILED\n");return 6;
            }
            if(!std::strcmp(cmd,"ACCOUNT-SECURITY")){
                bool enabled=false;
                const bool ready=sdk.twoFactorEnabled(enabled);
                if(!io.reply(!ready?"CLOUD-REFUSED\n":enabled?"SECURITY-STATE 1\n":"SECURITY-STATE 0\n"))return 3;
                continue;
            }
            if(!std::strcmp(cmd,"MEGA-PLANS")){
                std::vector<plans::Plan> rows;
                if(!io.reply(sdk.listPlans(rows)?plans::encode(rows):"CLOUD-REFUSED\n"))return 3;
                continue;
            }
            if(!std::strcmp(cmd,"ACCOUNT-2FA-SETUP")){
                auto seed=sdk.twoFactorSetup();
                const bool valid=cloud::twoFactorSeed(seed);
                auto reply=valid?"SECURITY-SEED "+seed+"\n":std::string("CLOUD-REFUSED\n");
                const bool sent=io.reply(reply);
                if(!seed.empty())mf::wipe(&seed[0],seed.size());
                if(!reply.empty())mf::wipe(&reply[0],reply.size());
                if(!sent)return 3;
                continue;
            }
            if(!std::strncmp(cmd,"ACCOUNT-2FA ",12)||!std::strncmp(cmd,"ACCOUNT-PASSWORD ",17)){
                auto fields=drive::split(cmd,' ');
                const bool password=fields[0]=="ACCOUNT-PASSWORD";
                if(fields.size()!=(password?4u:3u))return 4;
                session::Input<1024> oldPassword,newPassword;
                session::Input<6> pin;
                const auto& code=fields.back();
                bool valid=code=="-"?password:credential(code.data(),code.size(),pin.data(),pin.capacity())&&
                    cloud::twoFactorPin(pin.get());
                const bool enable=fields[1]=="ON";
                if(password)
                    valid=valid&&credential(fields[1].data(),fields[1].size(),oldPassword.data(),oldPassword.capacity())&&
                        credential(fields[2].data(),fields[2].size(),newPassword.data(),newPassword.capacity());
                else valid=valid&&(enable||fields[1]=="OFF");
                for(auto& text:fields)if(!text.empty())mf::wipe(&text[0],text.size());
                line.clear();
                if(!valid)return 4;
                const auto result=password?sdk.changeAccountPassword(oldPassword.get(),newPassword.get(),pin.get()):
                    sdk.setTwoFactor(enable,pin.get());
                if(result==download::Result::Fatal){io.reply("CLOUD-FAILED\n");return 7;}
                if(!io.reply(result==download::Result::Complete?"CLOUD-OK\n":"CLOUD-REFUSED\n"))return 3;
                continue;
            }
            if(!std::strcmp(cmd,"DEVICE-BACKUPS")||!std::strncmp(cmd,"DEVICE-BACKUPS ",15)){
                std::vector<devices::Backup> rows;
                std::uint64_t offset=0;
                bool more=false;
                const auto parts=drive::split(cmd,' ');
                if(parts.size()>2||(parts.size()==2&&(!drive::number(parts[1],drive::maxCount,offset)||offset%devices::limit)))return 4;
                if(!io.reply(sdk.listDeviceBackups(rows,std::size_t(offset),more)?devices::encode(rows,more):"CLOUD-REFUSED\n"))return 3;
                continue;
            }
            if(!std::strncmp(cmd,"DEVICE-BACKUP ",14)){
                const auto fields=drive::split(cmd,' ');
                if(fields.size()!=3||!drive::id(fields[1])||(fields[2]!="PAUSE"&&fields[2]!="RESUME"))return 4;
                const auto result=sdk.changeDeviceBackup(fields[1],fields[2]=="PAUSE");
                if(result==download::Result::Fatal){io.reply("CLOUD-FAILED\n");return 7;}
                if(!io.reply(result==download::Result::Complete?"CLOUD-OK\n":"CLOUD-REFUSED\n"))return 3;
                continue;
            }
            if(!std::strcmp(cmd,"SESSIONS")){
                displayedSessions.clear();
                if(!io.reply(sdk.listSessions(displayedSessions)?sessions::encode(displayedSessions):"CLOUD-REFUSED\n"))
                    return 3;
                continue;
            }
            if(!std::strncmp(cmd,"KILL-SESSION ",13)){
                const std::string id(cmd+13);
                if(!drive::id(id))return 4;
                const bool displayed=std::any_of(displayedSessions.begin(),displayedSessions.end(),
                    [&](const sessions::Row& row){return row.id==id&&!row.current;});
                const auto result=displayed?sdk.revokeSession(id):download::Result::Refused;
                if(result==download::Result::Fatal){io.reply("CLOUD-FAILED\n");return 7;}
                if(result==download::Result::Complete)displayedSessions.clear();
                if(!io.reply(result==download::Result::Complete?"CLOUD-OK\n":"CLOUD-REFUSED\n"))return 3;
                continue;
            }
            if(!std::strcmp(cmd,"FILE-REQUESTS")){
                std::vector<fileRequest::Receipt> rows;
                if(!sdk.fileRequestList(rows)||rows.size()>fileRequest::limit){
                    if(!io.reply("REQUEST-REFUSED\n"))return 3;
                    continue;
                }
                std::string lines="REQUEST-LIST\n";
                for(const auto& row:rows)if(row.valid())lines+=row.page+"|"+row.upload+"\n";
                if(!io.reply(lines+"END\n"))return 3;
                continue;
            }
            if(!std::strncmp(cmd,"REQUEST-DETAIL ",15)||!std::strncmp(cmd,"REQUEST-UPDATE ",15)){
                const auto fields=drive::split(cmd,' ');
                const bool editing=fields[0]=="REQUEST-UPDATE";
                if(fields.size()!=(editing?9u:3u))return 4;
                const fileRequest::Receipt receipt{fields[1],fields[2]};
                fileRequest::Settings settings;
                if(!receipt.valid()||(editing&&!fileRequest::decodeSettings(fields,settings,false)))return 4;
                const auto result=sdk.fileRequestSettings(editing,receipt,settings);
                if(result==download::Result::Fatal){io.reply("REQUEST-FAILED\n");return 7;}
                const auto response=result==download::Result::Complete?fileRequest::encodeSettings(receipt,settings):
                    std::string("REQUEST-REFUSED\n");
                if(!io.reply(response))return 3;
                continue;
            }
            if(!std::strncmp(cmd,"FILE-REQUEST ",13)){
                const auto fields=drive::split(cmd,' ');
                if(fields.size()<3||(!drive::id(fields[2])&&!(fields[1]=="STOP"&&fields[2]=="-")))return 4;
                auto result=download::Result::Refused;
                fileRequest::Receipt receipt;
                const auto& action=fields[1];
                const auto& folder=fields[2];
                if(action=="CREATE"){
                    std::string title,description,name;
                    if(fields.size()!=6||!fileRequest::field(fields[3],180,false,title)||
                       !fileRequest::field(fields[4],512,true,description)||
                       !fileRequest::field(fields[5],180,false,name))return 4;
                    const auto* entry=manage::entry(source(folder),folder);
                    const bool displayedFolder=current.id==folder||(entry&&entry->directory&&shown(folder));
                    if(viewKind.empty()&&displayedFolder)
                        result=sdk.fileRequest(action,folder,title,description,name,receipt);
                }else if(action=="CHECK"||action=="STOP"){
                    if(fields.size()!=5)return 4;
                    receipt={fields[3],fields[4]};
                    if(!receipt.valid())return 4;
                    result=sdk.fileRequest(action,folder,{},{},{},receipt);
                }else return 4;
                if(result==download::Result::Fatal){io.reply("FILE-REQUEST-FAILED\n");return 7;}
                if(!io.reply(result!=download::Result::Complete?"FILE-REQUEST-REFUSED\n":
                             !receipt.valid()?"FILE-REQUEST-INACTIVE\n":
                             action=="STOP"?"FILE-REQUEST-REMOVED\n":fileRequest::encode(receipt)))return 3;
                continue;
            }
            if(!std::strcmp(cmd,"ACTIVITY-POLL")){
                drive::Page alerts;
                if(!io.reply(sdk.listActivity("ALERTS",0,alerts,true)&&drive::valid(alerts)&&
                             alerts.name=="ALERTS"&&alerts.offset==0?drive::encode(alerts):"CLOUD-REFUSED\n"))return 3;
                continue;
            }
            if(!std::strncmp(cmd,"ACTIVITY-LIST ",14)){
                const auto fields=drive::split(cmd,' ');
                std::uint64_t offset=0;
                if(fields.size()!=3||!cloud::activityKind(fields[1])||
                   !drive::number(fields[2],drive::maxCount,offset)||offset%drive::pageSize)return 4;
                activity={};
                if(!io.reply(sdk.listActivity(fields[1],std::size_t(offset),activity)&&
                             activity.name==fields[1]&&drive::valid(activity)?
                             drive::encode(activity):"CLOUD-REFUSED\n"))return 3;
                continue;
            }
            if(!std::strncmp(cmd,"CONTACT-KEY ",12) || !std::strncmp(cmd,"CONTACT-VERIFY ",15)){
                const auto fields=drive::split(cmd,' ');
                const bool reading=fields[0]=="CONTACT-KEY";
                if(fields.size()!=(reading?2u:3u)||!drive::id(fields[1])||
                   (!reading&&!cloud::fingerprint(fields[2])))return 4;
                const bool allowed=activity.name=="CONTACTS"&&views::selected(activity,fields[1]);
                if(reading){
                    bool verified=false;
                    const auto key=allowed?sdk.contactFingerprint(activity,fields[1],verified):std::string{};
                    if(!io.reply(cloud::fingerprint(key)?"CONTACT-KEY\n"+key+(verified?"|1\nEND\n":"|0\nEND\n"):
                                     "CLOUD-REFUSED\n"))return 3;
                }else{
                    const auto result=allowed?sdk.verifyContact(activity,fields[1],fields[2]):download::Result::Refused;
                    if(result==download::Result::Fatal){io.reply("CLOUD-FAILED\n");return 7;}
                    if(!io.reply(result==download::Result::Complete?"CLOUD-OK\n":"CLOUD-REFUSED\n"))return 3;
                }
                continue;
            }
            if(!std::strncmp(cmd,"ACTIVITY-CHANGE ",16)){
                const auto fields=drive::split(cmd,' ');
                if(fields.size()!=3)return 4;
                const auto& action=fields[1];
                std::string value;
                if(action=="INVITE"){
                    if(!drive::unhex(fields[2],value)||!cloud::shareEmail(value))return 4;
                }else if(action=="READ"){
                    if(fields[2]!="-")return 4;
                }else{
                    value=fields[2];
                    if(!drive::id(value))return 4;
                }
                const auto result=drive::valid(activity)&&cloud::activityAction(activity.name,action)&&
                    (action=="INVITE"||action=="READ"||views::selected(activity,value))?
                    sdk.changeActivity(action,value,activity):download::Result::Refused;
                if(result==download::Result::Fatal){io.reply("CLOUD-FAILED\n");return 7;}
                if(result==download::Result::Complete)activity={};
                if(!io.reply(result==download::Result::Complete?"CLOUD-OK\n":"CLOUD-REFUSED\n"))return 3;
                continue;
            }
            if(!std::strncmp(cmd,"ALBUM-LINK ",11) || !std::strncmp(cmd,"ALBUM-UNLINK ",13)){
                const auto fields=drive::split(cmd,' ');
                if(fields.size()!=2 || !drive::id(fields[1]))return 4;
                if(fields[0]=="ALBUM-LINK"){
                    const auto link=sdk.exportAlbum(fields[1]);
                    if(!io.reply(sharing::albumLink(link)?"ALBUM-LINK "+link+"\n":"LINK-REFUSED\n"))return 3;
                }else if(!io.reply(sdk.removeAlbumLink(fields[1])?"LINK-REMOVED\n":"LINK-REFUSED\n"))return 3;
                continue;
            }
            if(!std::strncmp(cmd,"ALBUM-LIST ",11)){
                std::uint64_t offset=0;
                if(!drive::number(cmd+11,drive::maxCount,offset)||offset%drive::pageSize)return 4;
                drive::Page albums;
                if(!io.reply(sdk.listAlbums(std::size_t(offset),albums)?drive::encode(albums):"CLOUD-REFUSED\n"))return 3;
                continue;
            }
            if(!std::strncmp(cmd,"ALBUM-CHANGE ",13)){
                const auto fields=drive::split(cmd,' ');
                if(fields.size()!=4)return 4;
                const auto& action=fields[1];
                const auto& album=fields[2];
                std::string value;
                if(action=="CREATE"||action=="RENAME"){
                    if((action=="CREATE"?album!="-":!drive::id(album))||
                       !drive::unhex(fields[3],value)||!upload::name(value))return 4;
                }else if(action=="DELETE"){
                    if(!drive::id(album)||fields[3]!="-")return 4;
                }else if(action=="ADD"||action=="REMOVE"||action=="COVER"){
                    if(!drive::id(album)||!drive::id(fields[3]))return 4;
                    value=fields[3];
                }else return 4;
                const bool item=action=="ADD"||action=="REMOVE"||action=="COVER";
                const bool ownView=viewKind!="RUBBISH"&&viewKind!="INCOMING"&&viewKind!="SHARED"&&viewKind!="SHARE-SEARCH";
                const bool scope=action=="ADD"?ownView:viewKind=="ALBUM"&&viewTarget==album;
                const auto result=!item||(scope&&shown(value))?
                    sdk.changeAlbum(action,album,value,source(value)):download::Result::Refused;
                if(result==download::Result::Fatal){io.reply("CLOUD-FAILED\n");return 7;}
                if(!io.reply(result==download::Result::Complete?"CLOUD-OK\n":"CLOUD-REFUSED\n"))return 3;
                continue;
            }
            if(!std::strncmp(cmd,"PUBLIC-OPEN ",12)){
                const auto fields=drive::split(cmd,' ');
                std::string link;
                session::Input<256> password;
                if(fields.size()!=4||!drive::id(fields[1])||!drive::unhex(fields[2],link))return 4;
                const bool locked=fields[3]!="-";
                if(locked?(!sharing::protectedLink(link)||
                   !credential(fields[3].data(),fields[3].size(),password.data(),password.capacity())):
                   !sharing::publicLink(link))return 4;
                publicPage=drive::Page{};
                publicDestination.clear();
                const bool ready=viewKind.empty()&&current.id==fields[1]&&
                    sdk.previewPublicLink(link,locked?password.get():nullptr,publicPage)&&drive::valid(publicPage);
                password.clear();
                if(ready)publicDestination=fields[1];
                if(!io.reply(ready?drive::encode(publicPage):"CLOUD-REFUSED\n"))return 3;
                continue;
            }
            if(!std::strncmp(cmd,"PUBLIC-PAGE ",12)){
                const auto fields=drive::split(cmd,' ');
                std::uint64_t offset=0;
                if(fields.size()!=3||!drive::id(fields[1])||!drive::number(fields[2],drive::maxCount,offset)||
                   offset%drive::pageSize)return 4;
                const auto& folder=fields[1];
                const bool same=folder==publicPage.id;
                const bool child=std::any_of(publicPage.entries.begin(),publicPage.entries.end(),
                    [&](const drive::Entry& row){return row.directory&&row.id==folder;});
                drive::Page page;
                const bool allowed=drive::valid(publicPage)&&!publicDestination.empty()&&
                    viewKind.empty()&&current.id==publicDestination&&!views::virtualPage(publicPage)&&
                    (same||(!offset&&(child||publicPage.parent==folder)));
                const bool listed=allowed&&sdk.previewPublicFolder(folder,std::size_t(offset),page)&&drive::valid(page);
                if(listed)publicPage=std::move(page);
                if(!io.reply(listed?drive::encode(publicPage):"CLOUD-REFUSED\n"))return 3;
                continue;
            }
            if(!std::strncmp(cmd,"PUBLIC-IMPORT ",14)){
                const auto fields=drive::split(cmd,' ');
                if((fields.size()!=2&&fields.size()!=3)||!drive::id(fields[1])||
                   (fields.size()==3&&!drive::id(fields[2])))return 4;
                const auto& folder=fields[1];
                const auto selection=fields.size()==3?fields[2]:"-";
                const bool shownPublic=selection=="-"||(!views::virtualPage(publicPage)&&
                    (selection==publicPage.id||views::selected(publicPage,selection)));
                const auto result=viewKind.empty()&&folder==current.id&&folder==publicDestination&&
                    drive::valid(publicPage)&&shownPublic?sdk.importPreviewedLink(folder,publicPage,selection):
                    download::Result::Refused;
                if(result==download::Result::Fatal){io.reply("CLOUD-FAILED\n");return 7;}
                if(result==download::Result::Complete){publicDestination.clear();publicPage={};current={};}
                if(!io.reply(result==download::Result::Complete?"CLOUD-OK\n":"CLOUD-REFUSED\n"))return 3;
                continue;
            }
            if (!std::strncmp(cmd, "LINK ", 5) || !std::strncmp(cmd, "UNLINK ", 7) ||
                !std::strncmp(cmd, "THUMBNAIL ", 10)) {
                const auto parts = drive::split(cmd, ' ');
                if (parts.size() != 2 || !drive::id(parts[1])) return 4;
                const bool allowed = viewKind != "RUBBISH" && shown(parts[1]);
                if (parts[0] == "THUMBNAIL") {
                    if (!io.reply(allowed && sdk.thumbnail(source(parts[1]),parts[1]) ?
                        "THUMBNAIL-OK\n" : "THUMBNAIL-NONE\n")) return 3;
                } else if (parts[0] == "UNLINK") {
                    if (!io.reply(allowed && sdk.removeLink(source(parts[1]),parts[1]) ?
                        "LINK-REMOVED\n" : "LINK-REFUSED\n")) return 3;
                } else {
                    const auto link = allowed ? sdk.publicLink(source(parts[1]),parts[1], viewKind!="LINKS") : std::string{};
                    if (!io.reply(sharing::publicLink(link) ? "LINK " + link + "\n" : "LINK-REFUSED\n"))
                        return 3;
                }
                continue;
            }
            if(!std::strncmp(cmd,"LINK-PROTECT ",13)||!std::strncmp(cmd,"LINK-EXPIRY ",12)){
                const auto fields=drive::split(cmd,' ');
                if(fields.size()!=3||!drive::id(fields[1]))return 4;
                const bool allowed=viewKind!="RUBBISH"&&shown(fields[1]);
                if(fields[0]=="LINK-PROTECT"){
                    session::Input<256> password;
                    if(!credential(fields[2].data(),fields[2].size(),password.data(),password.capacity()))return 4;
                    const auto link=allowed?sdk.protectLink(source(fields[1]),fields[1],password.get()):std::string{};
                    password.clear();
                    if(!io.reply(sharing::protectedLink(link)?"LINK "+link+"\n":"LINK-REFUSED\n"))return 3;
                }else{
                    std::uint64_t expiry=0;
                    if(!drive::number(fields[2],253402300799ULL,expiry))return 4;
                    const auto result=allowed?sdk.expireLink(source(fields[1]),fields[1],expiry):download::Result::Refused;
                    if(result==download::Result::Fatal){io.reply("CLOUD-FAILED\n");return 7;}
                    if(!io.reply(result==download::Result::Complete?"CLOUD-OK\n":"CLOUD-REFUSED\n"))return 3;
                }
                continue;
            }
            if (!std::strncmp(cmd, "FOLDER-ACCESS ", 14) || !std::strncmp(cmd, "SET-ACCESS ", 11)) {
                const auto parts=drive::split(cmd,' ');
                const bool listing=parts.front()=="FOLDER-ACCESS";
                if ((listing ? (parts.size()!=2 && parts.size()!=3) : parts.size()!=4) || !drive::id(parts[1])) return 4;
                const bool allowed=viewKind!="RUBBISH" && viewKind!="INCOMING" && viewKind!="SHARED" && viewKind!="SHARE-SEARCH" &&
                    shown(parts[1]);
                if (listing) {
                    std::uint64_t offset=0;
                    if (parts.size()==3 && (!drive::number(parts[2],drive::maxCount,offset)||offset%cloud::memberLimit))return 4;
                    std::vector<cloud::Member> members;
                    bool more=false;
                    const bool found=allowed && sdk.folderAccess(source(parts[1]),parts[1],offset,members,more);
                    if (!io.reply(found ? cloud::encodeAccess(members,more) : "CLOUD-REFUSED\n")) return 3;
                } else {
                    std::string email;
                    if ((parts[2]!="REMOVE" && !cloud::shareAccess(parts[2])) ||
                        !drive::unhex(parts[3],email) || !cloud::shareEmail(email)) return 4;
                    const auto result=allowed ? sdk.setFolderAccess(source(parts[1]),parts[1],email,parts[2]) :
                        download::Result::Refused;
                    if (result==download::Result::Fatal) { io.reply("CLOUD-FAILED\n"); return 7; }
                    if (!io.reply(result==download::Result::Complete?"CLOUD-OK\n":"CLOUD-REFUSED\n")) return 3;
                }
                continue;
            }
            if(!std::strncmp(cmd,"NODE-INFO ",10)||!std::strncmp(cmd,"SET-NODE-INFO ",14)){
                const auto parts=drive::split(cmd,' ');
                const bool reading=parts[0]=="NODE-INFO";
                if(parts.size()!=(reading?2u:4u)||!drive::id(parts[1]))return 4;
                const bool shared=viewKind=="SHARED"||viewKind=="INCOMING"||viewKind=="SHARE-SEARCH";
                const bool allowed=viewKind!="RUBBISH"&&shown(parts[1]);
                if(reading){
                    cloud::NodeInfo info;
                    if(!io.reply(allowed&&sdk.nodeInfo(source(parts[1]),parts[1],shared,info)?
                                 cloud::encodeNodeInfo(info):"CLOUD-REFUSED\n"))return 3;
                }else{
                    std::uint64_t label=0;
                    std::string description;
                    if(!drive::number(parts[2],7,label)||!cloud::boundedText(parts[3],3000,description))return 4;
                    const auto result=allowed&&!shared?sdk.setNodeInfo(source(parts[1]),parts[1],label,description):download::Result::Refused;
                    if(result==download::Result::Fatal){io.reply("CLOUD-FAILED\n");return 7;}
                    if(!io.reply(result==download::Result::Complete?"CLOUD-OK\n":"CLOUD-REFUSED\n"))return 3;
                }
                continue;
            }
            if (!std::strncmp(cmd, "VERSIONS ", 9) || !std::strncmp(cmd, "RESTORE-VERSION ", 16) ||
                !std::strncmp(cmd, "DELETE-VERSION ", 15) ||
                !std::strncmp(cmd, "INVITE ", 7) || !std::strncmp(cmd, "IMPORT-FILE ", 12) ||
                !std::strncmp(cmd, "IMPORT-LOCKED ", 14)) {
                const auto parts = drive::split(cmd, ' ');
                const auto& action = parts.front();
                const bool listVersions = action == "VERSIONS";
                const auto count = listVersions && parts.size()==2 ? 2u : action == "INVITE" || action=="IMPORT-LOCKED" ? 4u : 3u;
                if (parts.size() != count || !drive::id(parts[1])) return 4;
                auto result = download::Result::Refused;
                if (action == "IMPORT-FILE") {
                    std::string link;
                    if (!drive::unhex(parts[2], link) || !sharing::publicLink(link)) return 4;
                    if (viewKind.empty() && current.id == parts[1])
                        result = sdk.importPublicFile(parts[1], link);
                } else if(action=="IMPORT-LOCKED") {
                    std::string link;
                    session::Input<256> password;
                    if(!drive::unhex(parts[2],link)||!sharing::protectedLink(link)||
                       !credential(parts[3].data(),parts[3].size(),password.data(),password.capacity()))return 4;
                    if(viewKind.empty()&&current.id==parts[1])
                        result=sdk.importProtectedLink(parts[1],link,password.get());
                    password.clear();
                } else if (listVersions) {
                    std::uint64_t offset=0;
                    if (parts.size()==3 && (!drive::number(parts[2],drive::maxCount,offset)||offset%cloud::versionLimit))return 4;
                    std::vector<cloud::Version> versions;
                    bool more=false;
                    const bool allowed = viewKind != "RUBBISH" && shown(parts[1]);
                    const bool found=allowed && sdk.fileVersions(source(parts[1]),parts[1],offset,versions,more);
                    if (!io.reply(found ? cloud::encodeVersions(versions,more) : "CLOUD-REFUSED\n")) return 3;
                    continue;
                } else if (action == "INVITE") {
                    std::string emailAddress;
                    if (!cloud::shareAccess(parts[2]) || !drive::unhex(parts[3], emailAddress) ||
                        !cloud::shareEmail(emailAddress)) return 4;
                    if (viewKind != "RUBBISH" && shown(parts[1]))
                        result = sdk.inviteToFolder(source(parts[1]),parts[1], emailAddress, parts[2]);
                } else {
                    if (!drive::id(parts[2]) || parts[1] == parts[2]) return 4;
                    if (viewKind != "RUBBISH" && shown(parts[1]))
                        result = sdk.changeFileVersion(source(parts[1]), parts[1], parts[2], action == "DELETE-VERSION");
                }
                if (result == download::Result::Fatal) { io.reply("CLOUD-FAILED\n"); return 7; }
                if (!io.reply(result == download::Result::Complete ? "CLOUD-OK\n" : "CLOUD-REFUSED\n"))
                    return 3;
                if (result == download::Result::Complete && action != "INVITE" && action != "DELETE-VERSION")
                    current = drive::Page{};
                continue;
            }
            if(!std::strncmp(cmd,"EDIT-PUT ",9) || !std::strncmp(cmd,"EDIT-PUT-LARGE ",15)){
                const std::string command(cmd);
                mf::mirror::Request normalized;
                if(!mf::mirror::request("SYNC"+command.substr(4),normalized) ||
                   !drive::id(normalized.item)||normalized.folder!=normalized.item)return 4;
                const auto result=sdk.writeBackEdit(normalized);
                if(result==download::Result::Fatal){io.reply("UPLOAD-FAILED\n");return 7;}
                if(!io.reply(result==download::Result::Complete?"UPLOAD-OK\n":"UPLOAD-REFUSED\n"))return 3;
                continue;
            }
            if (!std::strncmp(cmd,"CHECK-QUEUED-PUT ",17)) {
                std::string folder,name,path,stamp;
                std::uint64_t bytes=0;
                if(!upload::checkRequest(cmd,folder,name,bytes,path,stamp))return 4;
                if(!io.reply(sdk.checkQueuedUpload(folder,name,bytes,path,stamp)?
                             "UPLOAD-MATCH\n":"UPLOAD-UNCONFIRMED\n"))return 3;
                continue;
            }
            if (!std::strncmp(cmd, "QUEUED-GET ", 11)) {
                const auto parts = drive::split(cmd, ' ');
                std::uint64_t bytes = 0;
                std::string name;
                if (parts.size() != 5 || !drive::id(parts[1]) || !drive::id(parts[2]) ||
                    !drive::unhex(parts[3], name) || !download::filename(name) ||
                    !drive::number(parts[4], download::maxBytes, bytes)) return 4;
                const auto result = sdk.download(parts[1], parts[2], bytes, name);
                if (result == download::Result::Fatal) { io.reply("DOWNLOAD-FAILED\n"); return 7; }
                if (!io.reply(result == download::Result::Complete ? "DOWNLOAD-OK\n" : "DOWNLOAD-REFUSED\n"))
                    return 3;
                continue;
            }
            if (!std::strncmp(cmd, "SYNC-", 5)) {
                mirror::Request request;
                if (!mirror::request(cmd, request)) return 4;
                if (request.action == mirror::Action::Download || request.action == mirror::Action::LargeDownload) {
                    const auto result = request.action==mirror::Action::Download?
                        sdk.download(request.folder,request.item,request.bytes):
                        sdk.downloadQueuedSaved(request.folder,request.item,request.bytes,request.stage,request.name,request.resume);
                    if (result == download::Result::Fatal) { io.reply("DOWNLOAD-FAILED\n"); return 7; }
                    if (!io.reply(result == download::Result::Complete ? "DOWNLOAD-OK\n" : "DOWNLOAD-REFUSED\n"))
                        return 3;
                } else {
                    std::string resultId;
                    const auto result = request.action == mirror::Action::LargeUpload ?
                        sdk.uploadSyncLarge(request,&resultId) :
                        request.action == mirror::Action::Upload ?
                        sdk.upload(request.folder, request.name, request.bytes, request.item, &resultId) :
                        request.action == mirror::Action::Trash ?
                        sdk.trashSyncedFile(request.folder, request.item, request.name, request.bytes, &resultId) :
                        sdk.makeFolder(request.folder, request.name, &resultId);
                    if (result == download::Result::Fatal) { io.reply("SYNC-FAILED\n"); return 7; }
                    if (!io.reply(result == download::Result::Complete && drive::id(resultId) ?
                        "SYNC-OK " + resultId + "\n" : "SYNC-REFUSED\n")) return 3;
                }
                continue;
            }
            if(!std::strncmp(cmd,"VERSION-GET ",12)||!std::strncmp(cmd,"VERSION-SAVE-LARGE ",19)||
               !std::strncmp(cmd,"VERSION-RESUME ",15)){
                const auto parts=drive::split(cmd,' ');
                const bool resume=parts[0]=="VERSION-RESUME";
                const bool large=resume||parts[0]=="VERSION-SAVE-LARGE";
                std::uint64_t bytes=0;
                std::string stage;
                if(parts.size()!=(large?5u:4u)||!drive::id(parts[1])||!drive::id(parts[2])||parts[1]==parts[2]||
                   !drive::number(parts[3],large?download::maxSavedBytes:download::maxBytes,bytes)||
                   (large&&((resume?!bytes:bytes<=download::maxBytes)||!drive::unhex(parts[4],stage)||
                    !download::stagePath(stage,resume?download::resumePrefix:download::savedPrefix))))return 4;
                const auto result=viewKind!="RUBBISH"&&shown(parts[1])?
                    sdk.downloadFileVersion(source(parts[1]),parts[1],parts[2],bytes,stage,resume):download::Result::Refused;
                if(result==download::Result::Fatal){io.reply("DOWNLOAD-FAILED\n");return 7;}
                if(!io.reply(result==download::Result::Complete?"DOWNLOAD-OK\n":"DOWNLOAD-REFUSED\n"))return 3;
                continue;
            }
            if(!std::strncmp(cmd,"MEDIA-OPEN ",11)){
                const auto fields=drive::split(cmd,' ');
                std::uint64_t bytes=0;
                if(fields.size()!=3||!drive::id(fields[1])||
                   !drive::number(fields[2],download::maxSavedBytes,bytes)||!bytes)return 4;
                const bool shared=viewKind=="SHARED"||viewKind=="SHARE-SEARCH";
                const bool opened=viewKind!="RUBBISH"&&shown(fields[1])&&
                    sdk.openMedia(source(fields[1]),fields[1],bytes,shared);
                if(!io.reply(opened?"MEDIA-OK\n":"MEDIA-REFUSED\n"))return 3;
                continue;
            }
            if(!std::strncmp(cmd,"VAULT-OPEN ",11)){
                const auto fields=drive::split(cmd,' ');
                std::uint64_t bytes=0;
                if(fields.size()!=3||!drive::id(fields[1])||
                   !drive::number(fields[2],download::maxSavedBytes,bytes)||bytes<=download::maxBytes)return 4;
                const bool opened=viewKind.empty()&&shown(fields[1])&&
                    sdk.openVaultStream(source(fields[1]),fields[1],bytes);
                if(!io.reply(opened?"VAULT-OK\n":"VAULT-REFUSED\n"))return 3;
                continue;
            }
            if(!std::strncmp(cmd,"VAULT-READ ",11)){
                const auto fields=drive::split(cmd,' ');
                std::uint64_t offset=0,bytes=0;
                if(fields.size()!=3||!drive::number(fields[1],download::maxSavedBytes,offset)||
                   !drive::number(fields[2],9*media::vaultMacChunk,bytes)||!bytes)return 4;
                const auto result=sdk.vaultChunk(offset,bytes);
                if(result==download::Result::Fatal){io.reply("VAULT-FAILED\n");return 7;}
                if(!io.reply(result==download::Result::Complete?"VAULT-OK\n":"VAULT-REFUSED\n"))return 3;
                continue;
            }
            if(!std::strncmp(cmd,"MEDIA-READ ",11)){
                const auto fields=drive::split(cmd,' ');
                std::uint64_t offset=0,bytes=0;
                if(fields.size()!=3||!drive::number(fields[1],download::maxSavedBytes,offset)||
                   !drive::number(fields[2],media::chunkBytes,bytes)||!bytes)return 4;
                const auto result=sdk.mediaChunk(offset,bytes);
                if(result==download::Result::Fatal){io.reply("MEDIA-FAILED\n");return 7;}
                if(!io.reply(result==download::Result::Complete?"MEDIA-OK\n":"MEDIA-REFUSED\n"))return 3;
                continue;
            }
            if(!std::strncmp(cmd,"QUEUED-SAVE-LARGE ",18)||!std::strncmp(cmd,"QUEUED-RESUME-LARGE ",20)){
                const auto fields=drive::split(cmd,' ');
                std::string name,stage;
                std::uint64_t bytes=0;
                const bool resume=fields[0]=="QUEUED-RESUME-LARGE";
                if(fields.size()!=6||!drive::id(fields[1])||!drive::id(fields[2])||
                   !drive::number(fields[3],download::maxSavedBytes,bytes)||(resume?!bytes:bytes<=download::maxBytes)||
                   !drive::unhex(fields[4],name)||!download::filename(name)||
                   !drive::unhex(fields[5],stage)||!download::stagePath(stage,resume?download::resumePrefix:download::savedPrefix))return 4;
                const auto result=sdk.downloadQueuedSaved(fields[1],fields[2],bytes,stage,name,resume);
                if(result==download::Result::Fatal){io.reply("DOWNLOAD-FAILED\n");return 7;}
                if(!io.reply(result==download::Result::Complete?"DOWNLOAD-OK\n":"DOWNLOAD-REFUSED\n"))return 3;
                continue;
            }
            if(!std::strncmp(cmd,"BATCH-GET ",10)||!std::strncmp(cmd,"BATCH-PUT ",10)||
               !std::strncmp(cmd,"BATCH-RESUME-",13)){
                std::vector<transferBatch::Item> items;
                bool upload=false;
                if(!transferBatch::decode(cmd,items,upload))return 4;
                std::string result;
                const bool complete=sdk.transferBatch(items,result,upload);
                if(!complete||result.size()!=items.size()||
                   result.find_first_not_of(upload?"012":"01")!=std::string::npos){
                    io.reply("BATCH-FAILED\n");return 7;
                }
                if(upload)current={};
                if(!io.reply("BATCH|"+result+"\n"))return 3;
                continue;
            }
            if(!std::strncmp(cmd,"SAVE-LARGE ",11)||!std::strncmp(cmd,"RESUME-SAVE-LARGE ",18)){
                std::string id,stage;
                std::uint64_t bytes=0;
                if(!download::savedRequest(cmd,id,bytes,stage))return 4;
                const bool shared=viewKind=="SHARED"||viewKind=="SHARE-SEARCH";
                const auto result=viewKind!="RUBBISH"&&shown(id)?
                    sdk.downloadSaved(source(id),id,bytes,stage,shared,cmd[0]=='R'):download::Result::Refused;
                if(result==download::Result::Fatal){io.reply("DOWNLOAD-FAILED\n");return 7;}
                if(!io.reply(result==download::Result::Complete?"DOWNLOAD-OK\n":"DOWNLOAD-REFUSED\n"))return 3;
                continue;
            }
            if(!std::strncmp(cmd,"DOWNLOAD ",9)){
                std::string handle;std::uint64_t bytes=0;
                if(!download::request(cmd,handle,bytes))return 4;
                const auto& page=source(handle);
                const auto selected=std::find_if(page.entries.begin(),page.entries.end(),[&](const drive::Entry& e){return !e.directory&&e.id==handle&&e.size==bytes;});
                const bool shared=viewKind=="SHARED"||viewKind=="SHARE-SEARCH";
                const auto result=viewKind=="RUBBISH"||selected==page.entries.end()?download::Result::Refused:viewKind.empty()?sdk.download(page.id,handle,bytes,selected->name):sdk.downloadView(page,handle,bytes,shared);
                if(result==download::Result::Fatal){io.reply("DOWNLOAD-FAILED\n");return 7;}
                if(!io.reply(result==download::Result::Complete?"DOWNLOAD-OK\n":"DOWNLOAD-REFUSED\n"))return 3;
                continue;
            }
            if(!std::strncmp(cmd,"UPLOAD-LARGE ",13)||!std::strncmp(cmd,"QUEUED-PUT-LARGE ",17)||
               !std::strncmp(cmd,"RESUME-UPLOAD ",14)){
                std::string folder,name,sourcePath,stage,stamp;
                std::uint64_t bytes=0;
                if(!upload::largeRequest(cmd,folder,name,bytes,sourcePath,stage,stamp))return 4;
                const bool queued=!stamp.empty();
                const bool resume=cmd[0]=='R';
                const bool shared=(!queued||resume)&&viewKind=="SHARED"&&folder==viewTarget&&
                    drive::valid(current)&&(current.access=="WRITE"||current.access=="FULL");
                const bool owned=viewKind.empty()&&folder==current.id;
                const auto result=queued||shared||owned?
                    sdk.uploadLarge(folder,name,bytes,sourcePath,stage,stamp,shared,"-",nullptr,resume):
                    download::Result::Refused;
                if(result==download::Result::Fatal){io.reply("UPLOAD-FAILED\n");return 7;}
                if(result==download::Result::Complete)current={};
                if(!io.reply(result==download::Result::Complete?"UPLOAD-OK\n":"UPLOAD-REFUSED\n"))return 3;
                continue;
            }
            if(!std::strncmp(cmd,"UPLOAD ",7)||!std::strncmp(cmd,"MKDIR ",6)){
                const bool uploadFile=!std::strncmp(cmd,"UPLOAD ",7);
                std::string folder,name;std::uint64_t bytes=0;
                if(uploadFile?!upload::request(cmd,folder,name,bytes):!upload::folderRequest(cmd,folder,name))return 4;
                const bool shared=viewKind=="SHARED"&&folder==viewTarget&&
                    drive::valid(current)&&(current.access=="WRITE"||current.access=="FULL");
                const bool owned=viewKind.empty()&&folder==current.id;
                const auto result=!shared&&!owned?download::Result::Refused:
                    uploadFile?sdk.upload(folder,name,bytes,"-",nullptr,shared):sdk.makeFolder(folder,name,nullptr,shared);
                if(result==download::Result::Fatal){io.reply(uploadFile?"UPLOAD-FAILED\n":"MKDIR-FAILED\n");return 7;}
                if(!io.reply(uploadFile?(result==download::Result::Complete?"UPLOAD-OK\n":"UPLOAD-REFUSED\n"):(result==download::Result::Complete?"MKDIR-OK\n":"MKDIR-REFUSED\n")))return 3;
                // Require a fresh page before another mutation or file selection.
                if(result==download::Result::Complete)current=drive::Page{};
                continue;
            }
            if(!std::strncmp(cmd,"VIEW ",5)){
                views::Query query;drive::Page page;if(!views::request(cmd,query))return 4;
                if(sdk.view(query,page)&&views::virtualPage(page)&&drive::valid(page)){
                    current=page;
                    const std::string request(cmd);
                    window.add(request.substr(0,request.rfind(' ')),page,scrolling?&pinned:nullptr);
                    viewTarget=query.term;
                    viewKind=query.kind=="SEARCH"&&views::incomingSearch(query.scope)?"SHARE-SEARCH":query.kind;
                    if(!io.reply(drive::encode(page)))return 3;
                }
                else {current=drive::Page{};viewKind.clear();if(!io.reply("DRIVE-ERROR\n"))return 3;}
                continue;
            }
            if(!std::strncmp(cmd,"LOCATE ",7)){
                auto id=std::string(cmd+7);drive::Page page;if(!drive::id(id))return 4;
                if(!viewKind.empty()&&viewKind!="RUBBISH"&&shown(id)&&sdk.locate(source(id),id,page)&&!views::virtualPage(page)&&drive::valid(page)){
                    current=page;viewKind.clear();window.clear();window.add("NAME:"+page.id,page);
                    if(!io.reply(drive::encode(page)))return 3;
                }else{current=drive::Page{};viewKind.clear();if(!io.reply("DRIVE-ERROR\n"))return 3;}
                continue;
            }
            if(!std::strncmp(cmd,"FAVOURITE ",10)||!std::strncmp(cmd,"UNFAVOURITE ",12)||!std::strncmp(cmd,"RESTORE ",8)){
                auto parts=drive::split(cmd,' ');const bool restoring=parts[0]=="RESTORE";
                if(parts.size()!=(restoring?3u:2u)||!drive::id(parts[1])||(restoring&&parts[2]!="ORIGINAL"&&parts[2]!="ROOT"))return 4;
                auto result=download::Result::Refused;
                if(shown(parts[1])){
                    if(restoring&&viewKind=="RUBBISH")result=sdk.restore(source(parts[1]),parts[1],parts[2]=="ROOT");
                    if(!restoring&&viewKind!="RUBBISH")result=sdk.favourite(source(parts[1]),parts[1],parts[0]=="FAVOURITE");
                }
                if(result==download::Result::Fatal){io.reply("MANAGE-FAILED\n");return 7;}
                if(!io.reply(result==download::Result::Complete?"MANAGE-OK\n":"MANAGE-REFUSED\n"))return 3;
                if(result==download::Result::Complete)current=drive::Page{};
                continue;
            }
            if(!std::strcmp(cmd,"RUBBISH-EMPTY")){
                const auto result=viewKind=="RUBBISH"&&views::virtualPage(current)&&drive::valid(current)?
                    sdk.emptyRubbish(current):download::Result::Refused;
                if(result==download::Result::Fatal){io.reply("MANAGE-FAILED\n");return 7;}
                if(!io.reply(result==download::Result::Complete?"MANAGE-OK\n":"MANAGE-REFUSED\n"))return 3;
                if(result==download::Result::Complete)current=drive::Page{};
                continue;
            }
            if(!std::strncmp(cmd,"FAVOURITE-MANY ",15)){
                const auto parts=drive::split(cmd,' ');
                if(parts.size()<3||parts.size()>2+views::batchLimit||(parts[1]!="ON"&&parts[1]!="OFF"))return 4;
                const std::vector<std::string> ids(parts.begin()+2,parts.end());
                for(const auto& id:ids)if(!drive::id(id))return 4;
                drive::Page selection;
                std::size_t done=0;
                if(viewKind.empty()&&window.selection(current,ids,selection))for(const auto& id:ids){
                    const auto result=sdk.favourite(selection,id,parts[1]=="ON");
                    if(result==download::Result::Fatal){io.reply("MANAGE-FAILED\n");return 7;}
                    if(result!=download::Result::Complete)break;
                    ++done;
                }
                if(done)current=drive::Page{};
                if(!io.reply(!done?"MANAGE-REFUSED\n":done==ids.size()?"MANAGE-OK\n":
                            "MANAGE-PARTIAL "+std::to_string(done)+"\n"))return 3;
                continue;
            }
            if(!std::strncmp(cmd,"RUBBISH-PURGE ",14)||!std::strncmp(cmd,"RUBBISH-RESTORE ",16)){
                const auto parts=drive::split(cmd,' ');
                const bool restoring=parts[0]=="RUBBISH-RESTORE";
                const std::size_t first=restoring?2:1;
                if(parts.size()<=first||parts.size()>first+views::batchLimit||
                   (restoring&&parts[1]!="ROOT"&&parts[1]!="ORIGINAL"))return 4;
                bool allowed=viewKind=="RUBBISH";
                std::set<std::string> seen;
                for(auto i=first;i<parts.size();++i){
                    const auto& id=parts[i];
                    if(!drive::id(id)||!seen.insert(id).second)return 4;
                    if(!shown(id))allowed=false;
                }
                std::size_t done=0;
                if(allowed)for(auto i=first;i<parts.size();++i){
                    const auto result=restoring?sdk.restore(source(parts[i]),parts[i],parts[1]=="ROOT"):
                        sdk.purgeRubbish(source(parts[i]),parts[i]);
                    if(result==download::Result::Fatal){io.reply("MANAGE-FAILED\n");return 7;}
                    if(result!=download::Result::Complete)break;
                    ++done;
                }
                if(done)current=drive::Page{};
                if(!io.reply(!done?"MANAGE-REFUSED\n":done==parts.size()-first?"MANAGE-OK\n":
                            "MANAGE-PARTIAL "+std::to_string(done)+"\n"))return 3;
                continue;
            }
            if(!std::strncmp(cmd,"PICK ",5)){
                auto parts=drive::split(cmd,' ');
                if(parts.size()<3||parts.size()>2+views::batchLimit||(parts[1]!="COPY"&&parts[1]!="MOVE"))return 4;
                const std::vector<std::string> ids(parts.begin()+2,parts.end());
                for(const auto& id:ids)if(!drive::id(id))return 4;
                drive::Page selection;
                const bool ok=viewKind.empty()&&window.selection(current,ids,selection)&&pick.select(selection,parts[1],ids);
                if(!io.reply(ok?"MANAGE-OK\n":"MANAGE-REFUSED\n"))return 3;
                continue;
            }
            if(!std::strncmp(cmd,"SHARE-PICK ",11)){
                const std::string id(cmd+11);
                if(!drive::id(id))return 4;
                sharedMoveItem.clear();sharedMoveFolder.clear();sharedMovePage={};
                const bool allowed=viewKind=="SHARED"&&current.access=="FULL"&&shown(id);
                const auto root=allowed?sdk.sharedMoveRoot(viewTarget):std::string{};
                if(drive::id(root)){
                    sharedMoveItem=id;sharedMoveFolder=viewTarget;sharedMovePage=source(id);
                    if(!io.reply("SHARE-MOVE-ROOT "+root+"\n"))return 3;
                }else if(!io.reply("MANAGE-REFUSED\n"))return 3;
                continue;
            }
            if(!std::strcmp(cmd,"SHARE-PASTE")){
                manage::Command command{manage::Action::Move,sharedMoveItem,viewTarget};
                const auto result=viewKind=="SHARED"&&current.access=="FULL"&&!sharedMoveItem.empty()?
                    sdk.manageShared(sharedMovePage,sharedMoveFolder,command,true):download::Result::Refused;
                if(result==download::Result::Fatal){io.reply("MANAGE-FAILED\n");return 7;}
                if(result==download::Result::Complete){current={};sharedMoveItem.clear();sharedMoveFolder.clear();sharedMovePage={};}
                if(!io.reply(result==download::Result::Complete?"MANAGE-OK\n":"MANAGE-REFUSED\n"))return 3;
                continue;
            }
            if(!std::strcmp(cmd,"DROP-PICK")){
                pick.clear();if(!io.reply("MANAGE-OK\n"))return 3;continue;
            }
            if(!std::strcmp(cmd,"PASTE")||!std::strncmp(cmd,"PASTE ",6)){
                std::vector<manage::Command> commands;
                using Collision=clipboard::Collision;
                const auto args=drive::split(cmd,' ');
                auto collision=Collision::Stop;
                std::string choice;
                if(args.size()==2&&args[1]=="SKIP")collision=Collision::Skip;
                else if(args.size()==2&&args[1]=="KEEP-BOTH")collision=Collision::KeepBoth;
                else if(args.size()==3&&args[1]=="RENAME"){
                    if(!drive::unhex(args[2],choice)||!upload::name(choice))return 4;
                    collision=Collision::Rename;
                }else if(args.size()==3&&(args[1]=="REPLACE"||args[1]=="MERGE")){
                    if(!drive::id(args[2]))return 4;
                    choice=args[2];collision=args[1]=="REPLACE"?Collision::Replace:Collision::Merge;
                }else if(args.size()!=1)return 4;
                std::size_t done=0,skips=0;
                const bool single=collision==Collision::Rename||collision==Collision::Replace||collision==Collision::Merge;
                const bool targetShown=(collision!=Collision::Replace&&collision!=Collision::Merge)||shown(choice);
                if(viewKind.empty()&&(!single||pick.ids.size()==1)&&targetShown&&pick.prepare(current,commands)){
                    for(const auto& command:commands){
                        bool skipped=false;
                        const auto result=sdk.pasteNode(pick.page,command,collision,skipped,choice);
                        if(result==download::Result::Fatal){io.reply("MANAGE-FAILED\n");return 7;}
                        if(result!=download::Result::Complete)break;
                        if(skipped)++skips;else ++done;
                    }
                }
                if(done||skips)pick.clear();
                if(done)current=drive::Page{};
                if(skips){
                    if(!io.reply("MANAGE-SKIPPED "+std::to_string(done)+" "+std::to_string(skips)+"\n"))return 3;
                    continue;
                }
                if(!io.reply(!done?"MANAGE-REFUSED\n":done==commands.size()?"MANAGE-OK\n":
                            "MANAGE-PARTIAL "+std::to_string(done)+"\n"))return 3;
                continue;
            }
            if(!std::strncmp(cmd,"ALBUM-ITEMS ",12)){
                const auto fields=drive::split(cmd,' ');
                std::vector<std::string> ids;
                if(fields.size()<4||(fields[1]!="ADD"&&fields[1]!="REMOVE")||
                   !drive::id(fields[2])||fields[2]==views::virtualId()||!views::batchItems(fields,3,ids))return 4;
                const auto& action=fields[1];
                const auto& album=fields[2];
                const bool scope=action=="ADD"?(viewKind.empty()||views::mediaCollection(viewKind)):
                    viewKind=="ALBUM"&&viewTarget==album;
                drive::Page selection;
                std::size_t done=0;
                if(scope&&window.selection(current,ids,selection)&&
                   std::none_of(selection.entries.begin(),selection.entries.end(),[](const drive::Entry& entry){return entry.directory;})){
                    for(const auto& id:ids){
                        const auto result=sdk.changeAlbum(action,album,id,selection);
                        if(result==download::Result::Fatal){io.reply("MANAGE-FAILED\n");return 7;}
                        if(result!=download::Result::Complete)break;
                        ++done;
                    }
                }
                if(!io.reply(!done?"MANAGE-REFUSED\n":done==ids.size()?"MANAGE-OK\n":
                            "MANAGE-PARTIAL "+std::to_string(done)+"\n"))return 3;
                continue;
            }
            if(!std::strncmp(cmd,"TRASHMANY ",10)){
                std::vector<std::string> ids;if(!views::batch(cmd,ids))return 4;
                drive::Page selection;
                std::size_t done=0;
                const bool media=views::mediaCollection(viewKind);
                if((viewKind.empty()||media)&&window.selection(current,ids,selection)&&
                   (!media||std::none_of(selection.entries.begin(),selection.entries.end(),
                                         [](const drive::Entry& entry){return entry.directory;}))){
                    for(const auto& id:ids){
                        manage::Command command;command.source=id;command.action=manage::Action::Trash;
                        const auto result=sdk.manageNode(selection,command);
                        if(result==download::Result::Fatal){io.reply("MANAGE-FAILED\n");return 7;}
                        if(result!=download::Result::Complete)break;
                        ++done;
                    }
                }
                if(done)current=drive::Page{};
                if(!io.reply(!done?"MANAGE-REFUSED\n":done==ids.size()?"MANAGE-OK\n":
                            "MANAGE-PARTIAL "+std::to_string(done)+"\n"))return 3;
                continue;
            }
            const bool currentFolder=!std::strncmp(cmd,"FOLDER-SELF ",12);
            if(currentFolder||!std::strncmp(cmd,"RENAME ",7)||!std::strncmp(cmd,"MOVE ",5)||!std::strncmp(cmd,"COPY ",5)||!std::strncmp(cmd,"TRASH ",6)){
                manage::Command command;
                if(!manage::request(currentFolder?cmd+12:cmd,command))return 4;
                drive::Page parent;
                if(currentFolder){
                    if(command.action!=manage::Action::Rename&&command.action!=manage::Action::Trash)return 4;
                    if(viewKind.empty()&&drive::valid(current)&&current.id==command.source&&drive::id(current.parent)){
                        // Authorise the folder using its own listing and recheck its real parent in manageNode.
                        parent.id=current.parent;parent.parent="-";parent.name=current.name;parent.total=1;
                        parent.entries.emplace_back(current.id,current.name,true,0);
                    }
                }
                const auto& page=currentFolder?parent:source(command.source);
                const bool shared=!currentFolder&&viewKind=="SHARED"&&drive::valid(current)&&current.access=="FULL"&&
                    command.action!=manage::Action::Copy&&shown(command.source)&&
                    (command.action!=manage::Action::Move||shown(command.argument));
                const auto result=shared?sdk.manageShared(page,viewTarget,command):
                    viewKind.empty()&&manage::allowed(page,command)?sdk.manageNode(page,command):download::Result::Refused;
                if(result==download::Result::Fatal){io.reply("MANAGE-FAILED\n");return 7;}
                if(!io.reply(result==download::Result::Complete?"MANAGE-OK\n":"MANAGE-REFUSED\n"))return 3;
                if(result==download::Result::Complete)current=drive::Page{};
                continue;
            }
            std::string folder;size_t offset=0;drive::Page page;
            std::string order="NAME";
            if(!drive::request(cmd,folder,offset)&&!views::browse(cmd,folder,offset,order))return 4;
            if(folder==views::virtualId())return 4;
            viewKind.clear();
            const bool listed=order=="NAME"?sdk.list(folder,offset,page):sdk.browse(folder,offset,order,page);
            if(listed&&!views::virtualPage(page)&&drive::valid(page)){
                current=page;
                window.add(order+":"+page.id,page,scrolling?&pinned:nullptr);
                if(!io.reply(drive::encode(page)))return 3;
            }
            else {current=drive::Page{};if(!io.reply("DRIVE-ERROR\n"))return 3;}
            continue;
        }else return 4;
        // A verified saved session can report progress before its tree is ready.
        // Cloud commands are only accepted after a successful fetch.
        const auto fetchStarted = timedResume ? Clock::now() : Clock::time_point{};
        const auto treeTimeout = std::chrono::seconds(
            foregroundResume ? account::foregroundTreeTimeoutSeconds : resuming ? 60 : 25);
        const bool fetched = sdk.fetch(treeTimeout);
        if (timedResume && !reportResume(milliseconds(fetchStarted))) return 3;
        if(!fetched){
            if(sdk.loggedIn())sdk.perform(resuming ? Operation::Suspend : Operation::Revoke);
            io.reply(foregroundResume ? "RESUME-TREE-UNAVAILABLE\n" :
                     resuming ? "RESUME-UNAVAILABLE\n" : "LOGIN-FAILED\n");
            return 5;
        }
        state=Active;if(!io.reply("ACTIVE\n"))return 3;
    }
}
}}

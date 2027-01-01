#include "sync_decision.h"
#include "protocol.h"
#include "command_pipe.h"
#include <cassert>
#include <iostream>
#include <functional>
#include <vector>
struct Mock:mf::session::BackendWithCache {
    bool logged=false,needMfa=false,fetchOk=true,revokeOk=true,resumeOk=true,suspendOk=true,accountDetailsOk=true;
    bool deferAccountDetails=false;
    int treeTimeoutSeconds=0;
    bool extraDestination=false, canCreateLink=true, longListing=false;
    unsigned refusePasteAt=0, accessCalls=0, permissionChanges=0, purgeCalls=0, emptyCalls=0, restoreCalls=0;
    unsigned refuseRestoreAt=0, albumCalls=0, refuseAlbumAt=0;
    bool sharedDownload=false,mediaOpened=false;
    bool checkpointDownload=false,checkpointUpload=false;
    char batchStatus='1';
    std::size_t resumedBatchItems=0;
    std::string shareAccess;
    unsigned sharedWrites=0,sharedRenames=0,importCalls=0;
    unsigned loginCalls=0,mfaCalls=0,revokeCalls=0,listCalls=0,downloadCalls=0,uploadCalls=0,folderCalls=0,manageCalls=0;
    std::function<bool(std::size_t)> uploadAdmission;
    void setUploadAdmission(std::function<bool(std::size_t)> value){uploadAdmission=std::move(value);}
    mf::download::Result downloadResult=mf::download::Result::Complete,mutationResult=mf::download::Result::Complete;
    bool fresh()override{return true;}
    bool loggedIn()override{return logged;}
    mf::SessionSecret session()override{if(!logged)return mf::SessionSecret();auto* token=new char[14];std::strcpy(token,"synthetic_123");return mf::SessionSecret(token);}
    bool thumbnail(const mf::drive::Page&, const std::string&){return true;}
    bool removeLink(const mf::drive::Page&, const std::string&){return true;}
    std::string publicLink(const mf::drive::Page&, const std::string&,bool create){
        canCreateLink=create;
        return "https://mega.nz/file/abcdefgh#" + std::string(43, 'A');
    }
    std::string protectLink(const mf::drive::Page& page,const std::string& id,const char* password){
        assert(mf::views::selected(page,id)&&std::string(password)=="fixture");
        return "https://mega.nz/#P!"+std::string(100,'A');
    }
    mf::download::Result expireLink(const mf::drive::Page& page,const std::string& id,std::uint64_t expiry){
        assert(mf::views::selected(page,id)&&expiry==0);
        return mutationResult;
    }
    mf::download::Result importProtectedLink(const std::string& folder,const std::string& link,const char* password){
        assert(folder=="0000000000000001"&&mf::sharing::protectedLink(link)&&std::string(password)=="fixture");
        return mutationResult;
    }
    mf::download::Result trashSyncedFile(const std::string&, const std::string& id, const std::string&,
                                        std::uint64_t, std::string* resultId){
        *resultId = id; return mutationResult;
    }
    bool fileVersions(const mf::drive::Page&, const std::string&, std::size_t, std::vector<mf::cloud::Version>& out, bool&){
        out.push_back({"0000000000000004", 123, 5}); return true;
    }
    bool deletedVersion = false;
    mf::download::Result changeFileVersion(const mf::drive::Page& page, const std::string& id,
                                           const std::string& version, bool remove){
        assert(mf::views::selected(page, id) && version == "0000000000000004");
        deletedVersion |= remove;
        return mutationResult;
    }
    mf::download::Result downloadFileVersion(const mf::drive::Page& page,const std::string& id,
                                             const std::string& version,std::uint64_t bytes,const std::string& = {},bool resume=false){
        assert(mf::views::selected(page,id)&&version=="0000000000000004"&&bytes==5);
        checkpointDownload=resume;
        return downloadResult;
    }
    mf::download::Result inviteToFolder(const mf::drive::Page&, const std::string&, const std::string&, const std::string&){
        return mutationResult;
    }
    bool folderAccess(const mf::drive::Page& page,const std::string& id,std::size_t,std::vector<mf::cloud::Member>& members, bool&){
        ++accessCalls;
        assert(mf::views::selected(page,id));
        if(id!="0000000000000003")return false;
        members.push_back({"friend@example.invalid","WRITE",true});
        return true;
    }
    mf::download::Result setFolderAccess(const mf::drive::Page& page,const std::string& id,
                                        const std::string& email,const std::string& role){
        ++permissionChanges;
        assert(mf::views::selected(page,id)&&id=="0000000000000003");
        assert(email=="friend@example.invalid"&&(role=="FULL"||role=="REMOVE"));
        return mutationResult;
    }
    bool nodeInfo(const mf::drive::Page& page,const std::string& id,bool shared,mf::cloud::NodeInfo& out){
        assert(mf::views::selected(page,id));
        out={"Field notes","/Test/sample",shared?"READ":"OWNER",3,false};
        return true;
    }
    mf::download::Result setNodeInfo(const mf::drive::Page& page,const std::string& id,
                                    std::uint64_t label,const std::string& description){
        assert(mf::views::selected(page,id)&&label==3&&description=="Field notes");
        return mutationResult;
    }
    mf::download::Result importPublicFile(const std::string&, const std::string&){return mutationResult;}
    std::string accountIdentity(){return logged ? "fixture" : "";}
    mf::account::DetailsState accountDetails(mf::account::Details& out){
        using State=mf::account::DetailsState;
        if(!logged||!accountDetailsOk)return State::Unavailable;
        if(deferAccountDetails){deferAccountDetails=false;return State::Pending;}
        out.email="fixture@example.invalid";out.identity="fixture";out.used=123;out.capacity=456;out.plan=1;
        return State::Ready;
    }
    bool listPlans(std::vector<mf::plans::Plan>& rows){rows.push_back({1,1,999,2048,"EUR"});return logged;}
    mf::download::Result createNewAccount(const char* email,const char* password,const char* first,const char* last){
        assert(!logged&&std::string(email)=="fixture@example.invalid"&&std::string(password)=="fixture123"&&
            std::string(first)=="Name"&&std::string(last)=="Test");
        return mf::download::Result::Complete;
    }
    mf::download::Result confirmNewAccount(const char* link){
        assert(!logged&&mf::accountAccess::link(link,false));return mf::download::Result::Complete;
    }
    mf::download::Result sendRecoveryEmail(const char* email){
        assert(!logged&&std::string(email)=="fixture@example.invalid");return mf::download::Result::Complete;
    }
    mf::download::Result recoverWithKey(const char* link,const char* key,const char* password){
        assert(!logged&&mf::accountAccess::link(link,true)&&mf::accountAccess::recoveryKey(key)&&std::string(password)=="fixture123");
        return mf::download::Result::Complete;
    }
    bool fetch(std::chrono::seconds timeout){treeTimeoutSeconds=int(timeout.count());return logged&&fetchOk;}
    mf::Result perform(mf::Operation op,const char* a=nullptr,const char* b=nullptr,const char* c=nullptr)override{
        if(op==mf::Operation::Login){++loginCalls;assert(std::string(a)=="user"&&std::string(b)=="secret");if(needMfa)return {true,mf::mfaRequired};logged=true;return {true,mf::ok};}
        if(op==mf::Operation::Mfa){++mfaCalls;assert(std::string(a)=="user"&&std::string(b)=="secret"&&std::string(c)=="123456");logged=true;return {true,mf::ok};}
        if(op==mf::Operation::Restore){assert(std::string(a)=="synthetic_123");if(!resumeOk)return {true,mf::invalidSession};logged=true;return {true,mf::ok};}
        if(op==mf::Operation::Suspend){if(!suspendOk)return {true,-1};logged=false;return {true,mf::ok};}
        if(op==mf::Operation::Revoke){++revokeCalls;if(!revokeOk)return {true,-1};logged=false;return {true,mf::ok};}
        return {false,mf::unknown};
    }
    mf::download::Result download(const std::string& folder,const std::string& id,std::uint64_t size, const std::string& = {}){
        ++downloadCalls;assert(folder=="0000000000000001"&&id=="0000000000000002"&&size==5);return downloadResult;
    }
    bool previewPublicLink(const std::string& link,const char*,mf::drive::Page& page){
        const bool folder=mf::cloud::folderLink(link);
        page.id=folder?"00000000000000a0":mf::views::virtualId();
        page.parent="-";page.name=folder?"Public folder":"Public file";
        page.total=1;page.entries.emplace_back("0000000000000002","sample.txt",false,5);
        return true;
    }
    bool previewPublicFolder(const std::string&,std::size_t,mf::drive::Page&){return false;}
    mf::download::Result importPreviewedLink(const std::string&,const mf::drive::Page&,const std::string&){
        ++importCalls;
        return mutationResult;
    }
    bool twoFactorEnabled(bool& enabled){enabled=false;return true;}
    std::string twoFactorSetup(){return std::string(32,'A');}
    mf::download::Result setTwoFactor(bool,const char* code){
        assert(std::string(code)=="123456");return mutationResult;
    }
    mf::download::Result changeAccountPassword(const char* oldPassword,const char* newPassword,const char* pin){
        assert(std::string(oldPassword)=="old" && std::string(newPassword)=="new" && !*pin);
        return mutationResult;
    }
    bool listDeviceBackups(std::vector<mf::devices::Backup>& rows,std::size_t,bool&){
        rows.push_back({"0000000000000041","Photos","Test device",3,1,1});
        return true;
    }
    mf::download::Result changeDeviceBackup(const std::string&,bool){return mutationResult;}
    bool listSessions(std::vector<mf::sessions::Row>& rows){
        rows.push_back({"0000000000000020","Current","",1,true});
        rows.push_back({"0000000000000021","Other","GB",1,false});
        return true;
    }
    mf::download::Result revokeSession(const std::string&){return mutationResult;}
    mf::download::Result writeBackEdit(const mf::mirror::Request& request){
        assert(request.folder==request.item);
        return mutationResult;
    }
    mf::download::Result fileRequest(const std::string& action,const std::string&,const std::string&,
                                      const std::string&,const std::string&,mf::fileRequest::Receipt& receipt){
        if(action=="CREATE")receipt={"abcdefghijk","zyxwvutsrqp"};
        return mutationResult;
    }
    bool fileRequestList(std::vector<mf::fileRequest::Receipt>& rows){
        rows.push_back({"abcdefghijk","zyxwvutsrqp"});
        return true;
    }
    mf::download::Result fileRequestSettings(bool,mf::fileRequest::Receipt,mf::fileRequest::Settings&){
        return mutationResult;
    }
    std::string contactFingerprint(const mf::drive::Page&,const std::string&,bool& verified){
        verified=false;
        return std::string(40,'a');
    }
    mf::download::Result verifyContact(const mf::drive::Page&,const std::string&,const std::string& value){
        return value==std::string(40,'a')?mutationResult:mf::download::Result::Refused;
    }
    bool listActivity(const std::string& kind,std::size_t offset,mf::drive::Page& page,bool=false){
        page.id=mf::views::virtualId();page.parent="-";page.name=kind;page.offset=offset;
        page.total=1;page.entries.emplace_back("00000000000000a2","friend@example.invalid",false,0);
        return mf::drive::valid(page);
    }
    mf::download::Result changeActivity(const std::string&,const std::string&,
                                       const mf::drive::Page&){return mutationResult;}
    std::string exportAlbum(const std::string&){
        return "https://mega.nz/collection/abcdefgh#"+std::string(22,'a');
    }
    bool removeAlbumLink(const std::string&){return true;}
    bool listAlbums(std::size_t offset,mf::drive::Page& page){
        page.id=mf::views::virtualId();page.parent="-";page.name="Albums";page.offset=offset;
        page.total=1;page.entries.emplace_back("00000000000000a1","Travel",true,0);
        return mf::drive::valid(page);
    }
    mf::download::Result changeAlbum(const std::string& action,const std::string&,
                                    const std::string& id,const mf::drive::Page& page){
        if(action=="ADD"||action=="REMOVE"||action=="COVER"){
            assert(mf::views::selected(page,id));
            if(++albumCalls==refuseAlbumAt)return mf::download::Result::Refused;
        }
        return mutationResult;
    }
    bool openMedia(const mf::drive::Page& page,const std::string& id,std::uint64_t bytes,bool){
        mediaOpened=mf::views::selected(page,id)&&bytes==5;
        return mediaOpened;
    }
    bool openVaultStream(const mf::drive::Page&,const std::string&,std::uint64_t){return false;}
    mf::download::Result vaultChunk(std::uint64_t,std::uint64_t){return mf::download::Result::Refused;}
    mf::download::Result mediaChunk(std::uint64_t offset,std::uint64_t length){
        return mediaOpened&&mf::media::chunk(offset,length,5)?downloadResult:mf::download::Result::Refused;
    }
    mf::download::Result downloadQueuedSaved(const std::string&,const std::string&,std::uint64_t,
                                             const std::string&,const std::string&,bool resume=false){
        checkpointDownload=resume;
        return downloadResult;
    }
    bool checkQueuedUpload(const std::string&,const std::string&,std::uint64_t,
                           const std::string&,const std::string& stamp){return stamp=="1:2:5:3:0:4:0";}
    bool transferBatch(const std::vector<mf::transferBatch::Item>& items,std::string& results,bool upload){
        if(uploadAdmission)
            for(std::size_t i=0;i<items.size();++i)
                if(!upload||!uploadAdmission(i))return false;
        resumedBatchItems+=std::count_if(items.begin(),items.end(),[](const auto& item){return item.resume;});
        results.assign(items.size(),batchStatus);
        return true;
    }
    mf::download::Result uploadLarge(const std::string&,const std::string&,std::uint64_t,const std::string&,
                                    const std::string&,const std::string&,bool shared,const std::string& = "-",
                                    std::string* = nullptr,bool = false){
        if(uploadAdmission&&!uploadAdmission(0))return mf::download::Result::Fatal;
        if(shared)++sharedWrites;else ++uploadCalls;
        return mutationResult;
    }
    mf::download::Result uploadSyncLarge(const mf::mirror::Request& request,std::string* id){
        if(uploadAdmission&&!uploadAdmission(0))return mf::download::Result::Fatal;
        checkpointUpload=request.resume;
        *id="0000000000000002";
        return mutationResult;
    }
    mf::download::Result downloadSaved(const mf::drive::Page&,const std::string&,std::uint64_t,
                                       const std::string&,bool,bool){return downloadResult;}
    mf::download::Result downloadView(const mf::drive::Page& page,const std::string& id,std::uint64_t size,bool shared = false){
        assert(mf::views::virtualPage(page)&&mf::views::selected(page,id));
        sharedDownload=shared;
        return download("0000000000000001",id,size);
    }
    mf::download::Result pasteNode(const mf::drive::Page& page,const mf::manage::Command& command,
                                  mf::clipboard::Collision collision,bool& skipped,const std::string& choice){
        ++manageCalls;
        assert(mf::views::selected(page,command.source));
        assert(command.argument==(extraDestination?"0000000000000005":"0000000000000003"));
        if(collision==mf::clipboard::Collision::Rename)assert(choice=="new.txt");
        if(manageCalls==refusePasteAt&&collision==mf::clipboard::Collision::Skip){
            skipped=true;
            return mf::download::Result::Complete;
        }
        return manageCalls==refusePasteAt?mf::download::Result::Refused:mutationResult;
    }
    mf::download::Result upload(const std::string& folder,const std::string& name,std::uint64_t size,
        const std::string& = "-",std::string* resultId=nullptr,bool shared=false){
        if(uploadAdmission&&!uploadAdmission(0))return mf::download::Result::Fatal;
        if(shared){++sharedWrites;return mutationResult;}
        if (resultId) *resultId="0000000000000002";
        ++uploadCalls;assert(folder=="0000000000000001"&&name=="sample.txt"&&size==5);return mutationResult;
    }
    mf::download::Result makeFolder(const std::string& folder,const std::string& name,std::string* resultId=nullptr,bool shared=false){
        if(shared){++sharedWrites;return mutationResult;}
        if (resultId) *resultId="0000000000000003";
        ++folderCalls;assert(folder=="0000000000000001"&&name=="New folder");return mutationResult;
    }
    mf::download::Result manageShared(const mf::drive::Page&,const std::string&,
                                      const mf::manage::Command&,bool=false){++sharedRenames;return mutationResult;}
    std::string sharedMoveRoot(const std::string& folder){return folder;}
    mf::download::Result manageNode(const mf::drive::Page& page,const mf::manage::Command& command){
        ++manageCalls;assert(mf::manage::allowed(page,command));assert(command.source=="0000000000000002"||command.source=="0000000000000003");return mutationResult;
    }
    bool browse(const std::string& folder,size_t offset,const std::string& order,mf::drive::Page& page){assert(order=="DESC");return list(folder,offset,page);}
    bool view(const mf::views::Query& q,mf::drive::Page& page){
        if(!list("ROOT",q.offset,page))return false;
        page.id=mf::views::virtualId();page.name=q.kind;
        if(q.kind=="SHARED")page.access=shareAccess;
        return true;
    }
    bool locate(const mf::drive::Page& page,const std::string& id,mf::drive::Page& out){assert(mf::views::selected(page,id));return list("ROOT",0,out);}
    mf::download::Result favourite(const mf::drive::Page& page,const std::string& id,bool){assert(mf::views::selected(page,id));return mutationResult;}
    mf::download::Result restore(const mf::drive::Page& page,const std::string& id,bool){
        ++restoreCalls;
        assert(mf::views::selected(page,id));
        return restoreCalls==refuseRestoreAt?mf::download::Result::Refused:mutationResult;
    }
    mf::download::Result purgeRubbish(const mf::drive::Page& page,const std::string& id){
        ++purgeCalls;
        assert(mf::views::virtualPage(page)&&mf::views::selected(page,id));
        return mutationResult;
    }
    mf::download::Result emptyRubbish(const mf::drive::Page& page){
        ++emptyCalls;
        assert(mf::views::virtualPage(page));
        return mutationResult;
    }
    bool list(const std::string& folder,size_t offset,mf::drive::Page& page){
        ++listCalls;
        if(longListing&&folder=="ROOT"&&(offset==0||offset==24)){
            page.id="0000000000000001";page.parent="-";page.name="Cloud drive";page.offset=offset;page.total=26;
            for(auto i=offset;i<std::min(offset+mf::drive::pageSize,page.total);++i)
                page.entries.emplace_back(mf::drive::handle(i+2),"Sample "+std::to_string(i),i==1||i==3,i==1||i==3?0:5);
            return logged;
        }
        if(offset)return false;
        if(folder=="0000000000000003"||(extraDestination&&folder=="0000000000000005")){
            page.id=folder;page.parent="0000000000000001";page.name="Destination";page.total=0;return logged;
        }
        if(folder!="ROOT")return false;
        page.id="0000000000000001";page.parent="-";page.name="Cloud drive";
        page.entries.push_back({"0000000000000002","sample",false,5});
        page.entries.push_back({"0000000000000003","Destination",true,0});
        if(extraDestination)page.entries.push_back({"0000000000000005","Second destination",true,0});
        page.total=page.entries.size();
        return logged;
    }
};
struct IO {
    std::vector<std::string> input;std::string output;size_t index=0;
    bool read(char* p,size_t max){if(index==input.size()||input[index].empty()||input[index].size()>max)return false;const auto& s=input[index++];std::memcpy(p,s.data(),s.size());p[s.size()]=0;return true;}
    bool reply(const std::string& s){output+=s;return true;}
};
static void checkCommandPipe()
{
    int descriptors[2];
    assert(::pipe(descriptors) == 0);
    mf::live::CommandPipe commands(descriptors[0], descriptors[1]);
    const std::string longCommand(600, 'a');
    assert(commands.reply("ACCOUNT\n" + longCommand + "\nSESSION\n"));
    assert(::close(descriptors[1]) == 0);

    mf::session::Input<600> line;
    assert(commands.read(line.data(), line.capacity()) && std::strcmp(line.get(), "ACCOUNT") == 0);
    assert(commands.read(line.data(), line.capacity()) && longCommand == line.get());
    assert(commands.read(line.data(), line.capacity()) && std::strcmp(line.get(), "SESSION") == 0);
    assert(!commands.read(line.data(), line.capacity()));
    assert(::close(descriptors[0]) == 0);
}

int main(){
    checkCommandPipe();
    const std::string login="LOGIN 75736572 736563726574",mfa="MFA 313233343536";
    {
        mf::views::Window window;
        const auto makePage=[](std::size_t offset){
            mf::drive::Page page;
            page.id="0000000000000001";page.parent="-";page.name="Drive";
            page.total=1000;page.offset=offset;
            for(std::size_t i=0;i<mf::drive::pageSize;++i)
                page.entries.emplace_back(mf::drive::handle(offset+i+2),"file",false,5);
            return page;
        };
        auto current=makePage(0);
        const std::vector<std::string> selected{current.entries.front().id};
        window.add("NAME:one",current);
        for(unsigned i=1;i<=20;++i){
            current=makePage(i*mf::drive::pageSize);
            window.add("NAME:one",current,&selected);
        }
        assert(mf::views::selected(window.pageFor(current,selected.front()),selected.front()));
        assert(!mf::views::selected(window.pageFor(current,mf::drive::handle(3)),mf::drive::handle(3)));
        window.add("NAME:other",current,&selected);
        assert(!mf::views::selected(window.pageFor(current,selected.front()),selected.front()));
    }
    {
        Mock b;
        const auto email=mf::drive::hex("fixture@example.invalid"), secret=mf::drive::hex("fixture123");
        IO io{{"ENROL "+email+" "+secret+" 4e616d65 54657374",
               "ENROL-CONFIRM "+mf::drive::hex("https://mega.app/#confirmAAAAAAAAAAAAAAAAAAAAAA"),
               "RECOVERY-EMAIL "+email,
               "RECOVERY-KEY "+mf::drive::hex("https://mega.nz/#recoverAAAAAAAAAAAAAAAAAAAAAA")+" "+
                   mf::drive::hex("AAAAAAAAAAAAAAAAAAAAAA")+" "+secret,login,"REVOKE"},{},0};
        assert(mf::live::serve(b,io)==0);
        assert(io.output=="READY\nENROL-SENT\nENROL-CONFIRMED\nRECOVERY-SENT\nRECOVERY-DONE\nACTIVE\nREVOKED\n");
        assert(!mf::accountAccess::link("https://mega.nz.evil.invalid/#recoverAAAAAAAA",true));
        assert(!mf::accountAccess::link("https://mega.nz/#cancelAAAAAAAA",true));
        assert(!mf::accountAccess::recoveryKey("AAAAAAAAAAAAAAAAAAAAAB"));
    }
#include "account_test.inc"
    {
        Mock backend;
        IO io{{login,"EDIT-PUT 0000000000000002 0000000000000002 746573742e747874 8","REVOKE"},{},0};
        assert(mf::live::serve(backend,io)==0 && io.output.find("UPLOAD-OK\n")!=std::string::npos);
    }
    {
        Mock backend;
        IO io{{login,"ACCOUNT-SECURITY","ACCOUNT-2FA-SETUP","ACCOUNT-2FA ON 313233343536",
               "ACCOUNT-PASSWORD 6f6c64 6e6577 -","REVOKE"},{},0};
        assert(mf::live::serve(backend,io)==0);
        assert(io.output.find("SECURITY-STATE 0\nSECURITY-SEED "+std::string(32,'A')+
            "\nCLOUD-OK\nCLOUD-OK\n")!=std::string::npos);
    }
    {
        Mock backend;
        const auto link="https://mega.nz/collection/abcdefgh#"+std::string(22,'a');
        assert(mf::sharing::albumLink(link));
        assert(!mf::sharing::publicLink(link));
        assert(mf::sharing::incomingPublicLink(link).empty());
        IO io{{login,"ALBUM-LINK 0000000000000001","ALBUM-UNLINK 0000000000000001","REVOKE"},{},0};
        assert(mf::live::serve(backend,io)==0 && io.output.find("ALBUM-LINK "+link+"\nLINK-REMOVED\n")!=std::string::npos);
    }
    {
        const auto stage=mf::drive::hex("/tmp/.megafish-save-ABC123");
        const auto second=mf::drive::hex("/tmp/.megafish-save-DEF456");
        const std::string firstFile="0000000000000001|0000000000000002|5|73616d706c652e747874|";
        const std::string secondFile="0000000000000001|0000000000000003|5|7365636f6e642e747874|";
        std::vector<mf::transferBatch::Item> rows;
        bool upload=false;
        const auto frame="BATCH-GET "+firstFile+stage+" "+secondFile+second;
        assert(mf::transferBatch::decode(frame,rows,upload)&&rows.size()==2&&!upload);
        assert(!mf::transferBatch::decode("BATCH-GET "+firstFile+stage+" "+secondFile+stage,rows,upload));
        const std::string one="0000000000000001|73616d706c652e747874|5|"+mf::drive::hex("/tmp/sample.txt")+"|";
        const std::string two="0000000000000001|7365636f6e642e747874|5|"+mf::drive::hex("/tmp/second.txt")+"|";
        const std::string stamp="|1:2:5:4:5:6:7";
        const auto firstUpload=one+mf::drive::hex("/tmp/.megafish-upload-ABC123")+stamp;
        const auto secondUpload=two+mf::drive::hex("/tmp/.megafish-upload-DEF456")+stamp;
        assert(mf::transferBatch::decode("BATCH-PUT "+firstUpload+" "+secondUpload,rows,upload)&&upload);
        Mock b;
        IO io{{login,frame,"BATCH-PUT "+firstUpload+" "+secondUpload,"REVOKE"},{},0};
        assert(mf::live::serve(b,io)==0&&io.output.find("BATCH|11\nBATCH|11\nREVOKED\n")!=std::string::npos);
        Mock interrupted;
        interrupted.batchStatus='2';
        IO uncertain{{login,"BATCH-PUT "+firstUpload+" "+secondUpload,"REVOKE"},{},0};
        assert(mf::live::serve(interrupted,uncertain)==0&&uncertain.output.find("BATCH|22\nREVOKED\n")!=std::string::npos);
        IO invalidDownload{{login,frame},{},0};
        assert(mf::live::serve(interrupted,invalidDownload)==7);
        const auto firstCheckpoint=mf::drive::hex("/tmp/"+std::string(mf::download::resumePrefix)+std::string(32,'a'));
        const auto secondCheckpoint=mf::drive::hex("/tmp/"+std::string(mf::download::resumePrefix)+std::string(32,'b'));
        const auto resumeGet="BATCH-RESUME-GET "+firstFile+firstCheckpoint+" "+secondFile+secondCheckpoint;
        const auto resumePut="BATCH-RESUME-PUT "+firstUpload+" "+secondUpload;
        Mock checkpointed;
        IO resumed{{login,resumeGet,resumePut,"REVOKE"},{},0};
        assert(mf::live::serve(checkpointed,resumed)==0&&checkpointed.resumedBatchItems==4);
        assert(resumed.output.find("BATCH|11\nBATCH|11\nREVOKED\n")!=std::string::npos);
        assert(!mf::transferBatch::decode("BATCH-RESUME-GET "+firstFile+stage+" "+secondFile+secondCheckpoint,rows,upload));
        assert(!mf::transferBatch::decode("BATCH-RESUME-GET "+firstFile+firstCheckpoint+" "+secondFile+firstCheckpoint,rows,upload));
        assert(!mf::transferBatch::decode("BATCH-GET "+firstFile+firstCheckpoint+" "+secondFile+secondCheckpoint,rows,upload));
        Mock guarded;
        IO admitted{{login,"GUARDED-UPLOAD "+resumePut,"UPLOAD-START 0","UPLOAD-START 1","REVOKE"},{},0};
        assert(mf::live::serve(guarded,admitted)==0);
        assert(admitted.output.find("UPLOAD-READY 0\nUPLOAD-READY 1\nBATCH|11\nREVOKED\n")!=std::string::npos);
        Mock interruptedUpload;
        const auto guardedUpload="GUARDED-UPLOAD SYNC-PUT 0000000000000001 - 73616d706c652e747874 5";
        IO noAdmission{{login,guardedUpload},{},0};
        assert(mf::live::serve(interruptedUpload,noAdmission)==7&&interruptedUpload.uploadCalls==0);
        assert(noAdmission.output.find("UPLOAD-READY 0\nSYNC-FAILED\n")!=std::string::npos);
        Mock wrongSlot;
        IO mismatched{{login,guardedUpload,"UPLOAD-START 1"},{},0};
        assert(mf::live::serve(wrongSlot,mismatched)==7&&wrongSlot.uploadCalls==0);
        Mock confirmedUpload;
        IO acknowledged{{login,guardedUpload,"UPLOAD-START 0","REVOKE"},{},0};
        assert(mf::live::serve(confirmedUpload,acknowledged)==0&&confirmedUpload.uploadCalls==1);
        assert(acknowledged.output.find("UPLOAD-READY 0\nSYNC-OK 0000000000000002\nREVOKED\n")!=std::string::npos);
    }
    {
        const std::string partial="https://mega.nz/file/abcdefgh";
        assert(mf::sharing::incomingPublicLink("mega://file/abcdefgh")==partial);
        assert(mf::sharing::incomingPublicLink(partial)==partial);
        const auto key = std::string(43, 'A');
        assert(mf::sharing::incomingPublicLink("https://mega.co.nz/#!abcdefgh!"+key)==partial+"#"+key);
        assert(mf::sharing::incomingPublicLink("https://www.mega.nz/file/abcdefgh")==partial);
        assert(mf::sharing::incomingPublicLink("https://mega.app/file/abcdefgh#"+key)==partial+"#"+key);
        assert(mf::sharing::incomingPublicLink("mega://mega.app/file/abcdefgh")==partial);
        assert(mf::sharing::incomingPublicLink("https://mega.app.invalid/file/abcdefgh").empty());
        assert(mf::sharing::incomingPublicLink("https://mega.co.nz.invalid/file/abcdefgh").empty());
        assert(mf::sharing::incomingPublicLink("https://mega.co.nz@invalid/file/abcdefgh").empty());
        assert(mf::sharing::incomingPublicLink(partial+"?extra=1").empty());
        assert(mf::sharing::incomingPublicLink("https://mega.nz.example.invalid/file/abcdefgh").empty());
        const auto initial=mf::media::vaultRange(0,20000000);
        assert(initial==mf::media::vaultRamp+4*mf::media::vaultMacChunk&&
               mf::media::vaultRange(initial,initial+5)==5);
        Mock b;
        IO io{{login,"FILE-REQUESTS",
            "REQUEST-UPDATE abcdefghijk zyxwvutsrqp 5469746c65 - 4e616d65 0 42 1","REVOKE"},{},0};
        assert(mf::live::serve(b,io)==0);
        assert(io.output.find("REQUEST-LIST\nabcdefghijk|zyxwvutsrqp\nEND\n")!=std::string::npos);
        assert(io.output.find("REQUEST-SETTINGS|abcdefghijk|zyxwvutsrqp|5469746c65|-|4e616d65|0|42|1\n")!=std::string::npos);
    }
    {
        const auto source=mf::drive::hex("/tmp/sample.txt");
        const auto stage=mf::drive::hex("/tmp/.megafish-upload-ABC123");
        const auto upload="RESUME-UPLOAD 0000000000000001 73616d706c652e747874 5 "+source+
            " "+stage+" 1:2:5:4:5:6:7";
        std::string folder,name,path,work,stamp;
        std::uint64_t bytes=0;
        assert(mf::upload::largeRequest(upload,folder,name,bytes,path,work,stamp)&&bytes==5);
        assert(!mf::upload::largeRequest(upload+" extra",folder,name,bytes,path,work,stamp));
        Mock b;
        IO io{{login,upload,"FILE-REQUEST STOP - abcdefghijk zyxwvutsrqp",
            "REVOKE"},{},0};
        assert(mf::live::serve(b,io)==0);
        assert(io.output.find("UPLOAD-OK\nFILE-REQUEST-REMOVED\nREVOKED\n")!=std::string::npos);
    }
    {
        Mock b;
        IO io{{login,"LIST ROOT 0",
               "FILE-REQUEST CREATE 0000000000000002 5469746c65 - 4e616d65",
               "FILE-REQUEST CREATE 0000000000000003 5469746c65 - 4e616d65",
               "FILE-REQUEST CHECK 0000000000000003 abcdefghijk zyxwvutsrqp",
               "FILE-REQUEST STOP 0000000000000003 abcdefghijk zyxwvutsrqp",
               "SUSPEND"},{},0};
        assert(mf::live::serve(b,io)==0&&!b.logged&&b.revokeCalls==0);
        assert(io.output.find("FILE-REQUEST-REFUSED\nFILE-REQUEST|abcdefghijk|zyxwvutsrqp\n"
                              "FILE-REQUEST|abcdefghijk|zyxwvutsrqp\nFILE-REQUEST-REMOVED\nSUSPENDED\n")
               !=std::string::npos);
    }
    {
        Mock b;
        IO io{{login,"KILL-SESSION 0000000000000021","SESSIONS",
               "KILL-SESSION 0000000000000020","KILL-SESSION 0000000000000021",
               "KILL-SESSION 0000000000000021","REVOKE"},{},0};
        assert(mf::live::serve(b,io)==0);
        assert(io.output.find("CLOUD-REFUSED\nCLOUD-OK\nCLOUD-REFUSED\nREVOKED\n")!=std::string::npos);
    }
    {mf::views::Query q;assert(mf::views::request("VIEW SEARCH 74657374 24",q)&&q.term=="test"&&q.offset==24);
     for(auto s:{"VIEW SEARCH 00 0","VIEW SEARCH 0a 0","VIEW SEARCH - 0","VIEW PHOTOS abc 0","VIEW RECENT - 1","VIEW ALL - 0","VIEW RUBBISH - 0 extra"})assert(!mf::views::request(s,q));}
    {
        mf::views::Query q;
        assert(mf::views::request("VIEW SEARCH 74657374:0000000000000003:FILES:5:123456:1048576:2:DESCRIPTION 24",q));
        assert(q.scope=="0000000000000003"&&q.term=="test"&&q.nodes=="FILES"&&q.category==5&&
               q.since==123456&&q.minBytes==1048576&&q.label==2&&q.match=="DESCRIPTION"&&q.offset==24);
        assert(!mf::views::request("VIEW SEARCH 61:ROOT:FOLDERS:5:0:0:0:NAME 0",q));
        assert(!mf::views::request("VIEW SEARCH 61:ROOT:ALL:0:0:0:8:NAME 0",q));
        assert(!mf::views::request("VIEW SEARCH 61:SHAREDxyz:ALL:0:0:0:0:NAME 0",q));
        assert(mf::views::request("VIEW SEARCH -:ROOT:FILES:0:0:0:0:NAME 0",q));
        assert(!mf::views::request("VIEW SEARCH -:ROOT:ALL:0:0:0:0:NAME 0",q));
        Mock b;
        IO io{{login,"VIEW SEARCH 61:INCOMING:ALL:0:0:0:0:NAME 0",
               "FOLDER-ACCESS 0000000000000003","DOWNLOAD 0000000000000002 5","REVOKE"},{},0};
        assert(mf::live::serve(b,io)==0&&b.accessCalls==0&&b.sharedDownload);
    }
    {
        const auto description=mf::drive::hex("Field notes");
        Mock b;
        IO io{{login,"LIST ROOT 0","NODE-INFO 0000000000000002","SET-NODE-INFO 0000000000000002 3 "+description,
               "VIEW INCOMING - 0","SET-NODE-INFO 0000000000000002 3 "+description,"REVOKE"},{},0};
        assert(mf::live::serve(b,io)==0);
        assert(io.output.find("NODE-INFO\n3|OWNER|0|"+mf::drive::hex("/Test/sample")+"|"+description+"\nEND\n")!=std::string::npos);
        assert(io.output.find("CLOUD-REFUSED\nREVOKED\n")!=std::string::npos);
        mf::cloud::NodeInfo info;
        assert(mf::cloud::decodeNodeInfo("NODE-INFO\n3|OWNER|1|-|"+description+"\nEND\n",info)&&info.linked);
        assert(!mf::cloud::decodeNodeInfo("NODE-INFO\n8|OWNER|0|-|"+description+"\nEND\n",info));
    }
    {
        Mock b;
        const auto checkpoint=mf::drive::hex("/tmp/"+std::string(mf::download::resumePrefix)+std::string(32,'a'));
        IO io{{login,"LIST ROOT 0","VERSION-GET 0000000000000002 0000000000000004 5",
               "VERSION-RESUME 0000000000000002 0000000000000004 5 "+checkpoint,
               "VIEW RUBBISH - 0","VERSION-GET 0000000000000002 0000000000000004 5","REVOKE"},{},0};
        assert(mf::live::serve(b,io)==0);
        assert(b.checkpointDownload&&io.output.find("DOWNLOAD-OK\nDOWNLOAD-OK\n")!=std::string::npos);
        assert(io.output.find("DOWNLOAD-REFUSED\nREVOKED\n")!=std::string::npos);
    }
    {
        const auto password=mf::drive::hex("fixture");
        const auto link="https://mega.nz/#P!"+std::string(100,'A');
        const auto folder="https://mega.nz/folder/abcdefgh#"+std::string(22,'A');
        assert(mf::cloud::folderLink(folder)&&!mf::cloud::fileLink(folder));
        assert(mf::sharing::canonicalPublicLink("https://mega.nz/#F!abcdefgh!"+std::string(22,'A'))==folder);
        assert(!mf::sharing::protectedLink(link+"/extra"));
        Mock b;
        IO io{{login,"LIST ROOT 0","LINK-PROTECT 0000000000000002 "+password,
               "LINK-EXPIRY 0000000000000002 0","IMPORT-LOCKED 0000000000000001 "+mf::drive::hex(link)+" "+password,
               "LIST ROOT 0","IMPORT-FILE 0000000000000001 "+mf::drive::hex(folder),"REVOKE"},{},0};
        assert(mf::live::serve(b,io)==0);
        assert(io.output.find("LINK "+link+"\nCLOUD-OK\nCLOUD-OK\n")!=std::string::npos);
        assert(io.output.find("CLOUD-OK\nREVOKED\n")!=std::string::npos);
    }
    {Mock b;IO io{{login,"VIEW SEARCH 74657374 0","DOWNLOAD 0000000000000002 5","LOCATE 0000000000000002","REVOKE"},{},0};assert(mf::live::serve(b,io)==0&&b.downloadCalls==1&&io.output.find("DRIVE|fffffffffffffffe|")!=std::string::npos&&io.output.find("DOWNLOAD-OK\nDRIVE|0000000000000001|")!=std::string::npos);}
    {Mock b;IO io{{login,"VIEW RUBBISH - 0","DOWNLOAD 0000000000000002 5","REVOKE"},{},0};assert(mf::live::serve(b,io)==0&&b.downloadCalls==0);}
    {Mock b;IO io{{login,"LIST ROOT 0","PICK COPY 0000000000000002","PASTE","LIST 0000000000000003 0","PASTE","PASTE","REVOKE"},{},0};assert(mf::live::serve(b,io)==0&&b.manageCalls==1);}
    {Mock b;IO io{{login,"LIST ROOT 0","PICK MOVE 0000000000000002","DROP-PICK","LIST 0000000000000003 0","PASTE","REVOKE"},{},0};assert(mf::live::serve(b,io)==0&&b.manageCalls==0);}
    {Mock b;IO io{{login,"VIEW FAVOURITES - 0","PICK COPY 0000000000000002","LIST 0000000000000003 0","PASTE","REVOKE"},{},0};assert(mf::live::serve(b,io)==0&&b.manageCalls==0);}
    {Mock b;IO io{{login,"LIST ROOT 0","PICK COPY 0000000000000003","LIST 0000000000000003 0","PASTE","REVOKE"},{},0};assert(mf::live::serve(b,io)==0&&b.manageCalls==0);}
    {Mock b;b.mutationResult=mf::download::Result::Refused;IO io{{login,"LIST ROOT 0","PICK MOVE 0000000000000002","LIST 0000000000000003 0","PASTE","PASTE","REVOKE"},{},0};assert(mf::live::serve(b,io)==0&&b.manageCalls==2);}
    for(unsigned refuseAt : {0u,2u}){
        Mock b;b.extraDestination=true;b.refusePasteAt=refuseAt;
        IO io{{login,"LIST ROOT 0","PICK COPY 0000000000000002 0000000000000003","LIST 0000000000000005 0",
               "PASTE","LIST 0000000000000005 0","PASTE","REVOKE"},{},0};
        assert(mf::live::serve(b,io)==0&&b.manageCalls==2);
        assert((io.output.find("MANAGE-PARTIAL 1\n")!=std::string::npos)==bool(refuseAt));
        assert(io.output.find("MANAGE-REFUSED\nREVOKED\n")!=std::string::npos);
    }
    {
        Mock b;b.extraDestination=true;b.refusePasteAt=1;
        IO io{{login,"LIST ROOT 0","PICK COPY 0000000000000002 0000000000000003","LIST 0000000000000005 0",
               "PASTE SKIP","REVOKE"},{},0};
        assert(mf::live::serve(b,io)==0&&b.manageCalls==2);
        assert(io.output.find("MANAGE-SKIPPED 1 1\n")!=std::string::npos);
        assert(mf::clipboard::alternateName("notes.txt",false,2)=="notes (2).txt");
        assert(mf::clipboard::alternateName("notes.txt",true,2)=="notes.txt (2)");
    }
    {
        Mock b;b.longListing=true;b.extraDestination=true;
        IO io{{login,"LIST ROOT 0","LIST ROOT 24","DOWNLOAD 0000000000000002 5",
               "PICK COPY 0000000000000002 000000000000001a","LIST 0000000000000005 0","PASTE","REVOKE"},{},0};
        assert(mf::live::serve(b,io)==0&&b.downloadCalls==1&&b.manageCalls==2);
        assert(io.output.find("MANAGE-OK\nREVOKED\n")!=std::string::npos);
    }
    {
        Mock b;IO io{{login,"LIST ROOT 0","PICK COPY 0000000000000002 0000000000000002",
                      "LIST 0000000000000003 0","PASTE","REVOKE"},{},0};
        assert(mf::live::serve(b,io)==0&&b.manageCalls==0);
    }
    {
        const auto email=mf::drive::hex("friend@example.invalid");
        const std::string folder="0000000000000003";
        Mock b;IO io{{login,"VIEW OUTGOING - 0","FOLDER-ACCESS "+folder,"SET-ACCESS "+folder+" FULL "+email,
                      "VIEW INCOMING - 0","FOLDER-ACCESS "+folder,"SET-ACCESS "+folder+" REMOVE "+email,
                      "VIEW LINKS - 0","LINK 0000000000000002","REVOKE"},{},0};
        assert(mf::live::serve(b,io)==0&&b.accessCalls==1&&b.permissionChanges==1&&!b.canCreateLink);
        assert(io.output.find("FOLDER-ACCESS\n"+email+"|WRITE|1\nEND\n")!=std::string::npos);
        assert(io.output.find("CLOUD-REFUSED\nCLOUD-REFUSED\n")!=std::string::npos);
        std::vector<mf::cloud::Member> rows;
        assert(mf::cloud::decodeAccess("FOLDER-ACCESS\n"+email+"|FULL|0\nEND\n",rows)&&rows.size()==1&&!rows[0].pending);
        assert(!mf::cloud::decodeAccess("FOLDER-ACCESS\n"+email+"|INVALID|0\nEND\n",rows));
        assert(!mf::cloud::decodeAccess("FOLDER-ACCESS\n"+email+"|READ|0\n"+email+"|FULL|1\nEND\n",rows));
    }
    {Mock b;IO io{{login,"VIEW FAVOURITES - 0","RESTORE 0000000000000002 ROOT","UNFAVOURITE 0000000000000002","REVOKE"},{},0};assert(mf::live::serve(b,io)==0&&io.output.find("MANAGE-REFUSED\nMANAGE-OK\n")!=std::string::npos);}
    {Mock b;IO io{{login,"VIEW RUBBISH - 0","FAVOURITE 0000000000000002","RESTORE 0000000000000002 ORIGINAL","RESTORE 0000000000000002 ROOT","REVOKE"},{},0};assert(mf::live::serve(b,io)==0&&io.output.find("MANAGE-REFUSED\nMANAGE-OK\nMANAGE-REFUSED\n")!=std::string::npos);}
    {
        Mock b;
        IO io{{login,"LIST ROOT 0","RUBBISH-PURGE 0000000000000002","RUBBISH-EMPTY",
               "VIEW RUBBISH - 0","RUBBISH-PURGE 0000000000000002 0000000000000009",
               "RUBBISH-PURGE 0000000000000002","RUBBISH-EMPTY","VIEW RUBBISH - 0","RUBBISH-EMPTY","REVOKE"},{},0};
        assert(mf::live::serve(b,io)==0&&b.purgeCalls==1&&b.emptyCalls==1);
        assert(io.output.find("MANAGE-REFUSED\nMANAGE-OK\nMANAGE-REFUSED\n")!=std::string::npos);
    }
    {
        Mock b;b.refuseRestoreAt=2;
        IO io{{login,"VIEW RUBBISH - 0","RUBBISH-RESTORE ORIGINAL 0000000000000002 0000000000000003",
               "RUBBISH-RESTORE ORIGINAL 0000000000000002","REVOKE"},{},0};
        assert(mf::live::serve(b,io)==0&&b.restoreCalls==2);
        assert(io.output.find("MANAGE-PARTIAL 1\nMANAGE-REFUSED\n")!=std::string::npos);
    }
    {Mock b;IO io{{login,"BROWSE ROOT 0 DESC","COPY 0000000000000002 0000000000000003","LIST ROOT 0","TRASHMANY 0000000000000002 0000000000000003","REVOKE"},{},0};assert(mf::live::serve(b,io)==0&&b.manageCalls==3);}
    {Mock b;IO io{{login,"LIST ROOT 0","TRASHMANY 0000000000000002 0000000000000009","REVOKE"},{},0};assert(mf::live::serve(b,io)==0&&b.manageCalls==0&&io.output.find("MANAGE-REFUSED\n")!=std::string::npos);}
    {Mock b;IO io{{login,"LIST ROOT 0","TRASHMANY 0000000000000002 0000000000000002"},{},0};assert(mf::live::serve(b,io)==4&&b.manageCalls==0);}
    {
        const std::string folder="0000000000000003";
        const std::string trash="FOLDER-SELF TRASH "+folder;
        Mock b;
        IO io{{login,"LIST ROOT 0",trash,"FOLDER-SELF TRASH 0000000000000001",
               "VIEW PHOTOS - 0",trash,"LIST "+folder+" 0",
               "FOLDER-SELF TRASH 0000000000000002",
               "FOLDER-SELF RENAME "+folder+" "+mf::drive::hex("Renamed"),
               "LIST "+folder+" 0",trash,"REVOKE"}, {}, 0};
        assert(mf::live::serve(b,io)==0&&b.manageCalls==2);
        assert(io.output.find("MANAGE-REFUSED\nMANAGE-REFUSED\nDRIVE|fffffffffffffffe")!=std::string::npos);
        assert(io.output.find("MANAGE-OK\nREVOKED\n")!=std::string::npos);
    }

    {Mock b;IO io{{login,"LIST ROOT 0","REVOKE"},{},0};assert(mf::live::serve(b,io)==0);assert(b.loginCalls==1&&b.listCalls==1&&b.revokeCalls==1);assert(io.output.find("READY\nACTIVE\nDRIVE|")==0&&io.output.find("REVOKED\n")!=std::string::npos);assert(io.output.find("secret")==std::string::npos);}
    {Mock b;b.needMfa=true;IO io{{login,mfa,"REVOKE"},{},0};assert(mf::live::serve(b,io)==0&&b.mfaCalls==1&&io.output=="READY\nMFA\nACTIVE\nREVOKED\n");}
    {Mock b;b.fetchOk=false;IO io{{login},{},0};assert(mf::live::serve(b,io)==5&&b.revokeCalls==1&&io.output=="READY\nLOGIN-FAILED\n");}
    {Mock b;b.revokeOk=false;IO io{{login,"REVOKE"},{},0};assert(mf::live::serve(b,io)==6&&io.output=="READY\nACTIVE\nREVOKE-FAILED\n");}
    for(const auto& command:std::vector<std::string>{"LIST ROOT 0","MFA 313233343536","REVOKE","LOGIN 00 736563726574","LOGIN 75736572 0","LOGIN 75736572 736563726574 extra","LOGIN 75736572 "+std::string(8194,'a'),"RESTORE 123","UPLOAD anything","DOWNLOAD 0000000000000002 5"}){Mock b;IO io{{command},{},0};assert(mf::live::serve(b,io)!=0&&b.loginCalls==0&&io.output=="READY\n");}
    {Mock b;IO io{{login,"LIST ROOT 24","REVOKE"},{},0};assert(mf::live::serve(b,io)==0&&io.output=="READY\nACTIVE\nDRIVE-ERROR\nREVOKED\n");}
    {Mock b;b.needMfa=true;IO io{{login,"LIST ROOT 0"},{},0};assert(mf::live::serve(b,io)!=0&&b.listCalls==0&&b.mfaCalls==0);}
    {Mock b;IO io{{login},{},0};assert(mf::live::serve(b,io)!=0);}
    {Mock b;IO io{{login,"LIST ROOT 0","DOWNLOAD 0000000000000002 5","REVOKE"},{},0};assert(mf::live::serve(b,io)==0&&b.downloadCalls==1&&io.output.find("DOWNLOAD-OK\nREVOKED\n")!=std::string::npos);}
    {Mock b;IO io{{login,"DOWNLOAD 0000000000000002 5","LIST ROOT 0","DOWNLOAD 0000000000000003 5","DOWNLOAD 0000000000000002 6","REVOKE"},{},0};assert(mf::live::serve(b,io)==0&&b.downloadCalls==0&&io.output.find("DOWNLOAD-REFUSED\nDOWNLOAD-REFUSED\nREVOKED\n")!=std::string::npos);}
    {Mock b;b.downloadResult=mf::download::Result::Fatal;IO io{{login,"LIST ROOT 0","DOWNLOAD 0000000000000002 5","REVOKE"},{},0};assert(mf::live::serve(b,io)==7&&b.downloadCalls==1&&b.revokeCalls==0&&io.output.find("DOWNLOAD-FAILED\n")!=std::string::npos);}
    {Mock b;b.downloadResult=mf::download::Result::Refused;IO io{{login,"LIST ROOT 0","DOWNLOAD 0000000000000002 5","REVOKE"},{},0};assert(mf::live::serve(b,io)==0&&b.downloadCalls==1&&io.output.find("DOWNLOAD-REFUSED\nREVOKED\n")!=std::string::npos);}
    for(const auto& cmd:std::vector<std::string>{"DOWNLOAD 0000000000000002 "+std::to_string(mf::download::maxBytes+1),"DOWNLOAD ffffffffffffffff 5","DOWNLOAD 0000000000000002 05","DOWNLOAD 0000000000000002 5 extra"}){Mock b;IO io{{login,"LIST ROOT 0",cmd},{},0};assert(mf::live::serve(b,io)==4&&b.downloadCalls==0);}
    // Check both sides of the declared cap, independently of page selection.
    {std::string id;std::uint64_t size=0;
     const std::string prefix="DOWNLOAD 0000000000000002 ";
     assert(mf::download::request(prefix+std::to_string(mf::download::maxBytes),id,size)&&size==mf::download::maxBytes);
     assert(!mf::download::request(prefix+std::to_string(mf::download::maxBytes+1),id,size));
     std::string folder,name;
     const std::string uploadPrefix="UPLOAD 0000000000000001 61 ";
     assert(mf::upload::request(uploadPrefix+std::to_string(mf::download::maxBytes),folder,name,size)&&size==mf::download::maxBytes);
     assert(!mf::upload::request(uploadPrefix+std::to_string(mf::download::maxBytes+1),folder,name,size));
    }
    const std::string upload="UPLOAD 0000000000000001 "+mf::drive::hex("sample.txt")+" 5",mkdir="MKDIR 0000000000000001 "+mf::drive::hex("New folder");
    {Mock b;IO io{{login,"LIST ROOT 0",mkdir,"LIST ROOT 0",upload,"LIST ROOT 0","REVOKE"},{},0};assert(mf::live::serve(b,io)==0&&b.uploadCalls==1&&b.folderCalls==1&&b.listCalls==3&&io.output.find("UPLOAD-OK\n")!=std::string::npos&&io.output.find("MKDIR-OK\n")!=std::string::npos);}
    {Mock b;IO io{{login,upload,mkdir,"LIST ROOT 0","UPLOAD 0000000000000003 "+mf::drive::hex("sample.txt")+" 5",mkdir,upload,"REVOKE"},{},0};assert(mf::live::serve(b,io)==0&&b.uploadCalls==0&&b.folderCalls==1&&io.output.find("MKDIR-OK\nUPLOAD-REFUSED\n")!=std::string::npos);}
    {Mock b;b.mutationResult=mf::download::Result::Refused;IO io{{login,"LIST ROOT 0",upload,mkdir,"REVOKE"},{},0};assert(mf::live::serve(b,io)==0&&b.uploadCalls==1&&b.folderCalls==1&&io.output.find("UPLOAD-REFUSED\nMKDIR-REFUSED\nREVOKED\n")!=std::string::npos);}
    {Mock b;b.mutationResult=mf::download::Result::Fatal;IO io{{login,"LIST ROOT 0",upload,"REVOKE"},{},0};assert(mf::live::serve(b,io)==7&&b.uploadCalls==1&&b.revokeCalls==0&&io.output.find("UPLOAD-FAILED\n")!=std::string::npos);}
    {Mock b;b.mutationResult=mf::download::Result::Fatal;IO io{{login,"LIST ROOT 0",mkdir,"REVOKE"},{},0};assert(mf::live::serve(b,io)==7&&b.folderCalls==1&&b.revokeCalls==0&&io.output.find("MKDIR-FAILED\n")!=std::string::npos);}
    {Mock b;IO io{{login,"LIST ROOT 0","LIST ROOT 24",upload,"REVOKE"},{},0};assert(mf::live::serve(b,io)==0&&b.uploadCalls==0&&io.output.find("DRIVE-ERROR\nUPLOAD-REFUSED\n")!=std::string::npos);}
    for(const auto& cmd:std::vector<std::string>{"UPLOAD ROOT 6162 5","UPLOAD 0000000000000001 2e2e2f78 5","UPLOAD 0000000000000001 61 "+std::to_string(mf::download::maxBytes+1),"UPLOAD 0000000000000001 00 5","UPLOAD 0000000000000001 61 05","MKDIR 0000000000000001 2f78","MKDIR 0000000000000001 61 extra","MKDIR 0000000000000001 6120"}){Mock b;IO io{{login,"LIST ROOT 0",cmd},{},0};assert(mf::live::serve(b,io)==4&&b.uploadCalls==0&&b.folderCalls==0);}
    const std::string rename="RENAME 0000000000000002 "+mf::drive::hex("renamed.txt"),move="MOVE 0000000000000002 0000000000000003",trash="TRASH 0000000000000002";
    {Mock b;IO io{{login,"LIST ROOT 0",rename,"LIST ROOT 0",move,"LIST ROOT 0",trash,"REVOKE"},{},0};assert(mf::live::serve(b,io)==0&&b.manageCalls==3&&b.revokeCalls==1);assert(io.output.find("MANAGE-OK\nREVOKED\n")!=std::string::npos);}
    {Mock b;IO io{{login,rename,"LIST ROOT 0","TRASH 0000000000000001","MOVE 0000000000000002 0000000000000004","MOVE 0000000000000003 0000000000000002","MOVE 0000000000000002 0000000000000001","RENAME 0000000000000002 "+mf::drive::hex("sample"),rename,trash,"REVOKE"},{},0};assert(mf::live::serve(b,io)==0&&b.manageCalls==1);assert(io.output.find("MANAGE-OK\nMANAGE-REFUSED\nREVOKED\n")!=std::string::npos);}
    {Mock b;b.mutationResult=mf::download::Result::Refused;IO io{{login,"LIST ROOT 0",rename,move,trash,"REVOKE"},{},0};assert(mf::live::serve(b,io)==0&&b.manageCalls==3);}
    {Mock b;b.mutationResult=mf::download::Result::Fatal;IO io{{login,"LIST ROOT 0",trash,"REVOKE"},{},0};assert(mf::live::serve(b,io)==7&&b.manageCalls==1&&b.revokeCalls==0&&io.output.find("MANAGE-FAILED\n")!=std::string::npos);}
    for(const auto& cmd:std::vector<std::string>{"TRASH ROOT","TRASH 0000000000000002 extra","MOVE 0000000000000002 0000000000000002","MOVE 0000000000000002 ROOT","RENAME 0000000000000002 2f78","RENAME 0000000000000002 00","REMOVE 0000000000000002"}){Mock b;IO io{{login,"LIST ROOT 0",cmd},{},0};assert(mf::live::serve(b,io)==4&&b.manageCalls==0);}
    {Mock b;b.logged=true;mf::drive::Page p;assert(b.list("ROOT",0,p));p.parent="0000000000000004";mf::manage::Command command;assert(mf::manage::request("MOVE 0000000000000002 0000000000000004",command)&&mf::manage::allowed(p,command));p.parent="-";assert(!mf::manage::allowed(p,command));}
    {
        using mf::sync::Decision;
        using mf::sync::decide;
        assert(decide(true,false,false,true,false,false)==Decision::Upload);
        assert(decide(false,true,false,false,true,false)==Decision::Download);
        assert(decide(true,true,false,true,true,false)==Decision::Compare);
        assert(decide(true,true,true,true,false,false)==Decision::Upload);
        assert(decide(true,true,true,false,true,false)==Decision::Download);
        assert(decide(true,true,true,true,true,false)==Decision::Compare);
        assert(decide(false,true,true,false,false,false)==Decision::Conflict);
        assert(decide(true,false,true,false,false,false)==Decision::Conflict);
        assert(decide(true,true,true,false,false,false)==Decision::None);
        assert(decide(true,true,true,true,false,true)==Decision::None);
        assert(decide(false,true,false,false,true,true)==Decision::None);
        assert(decide(true,false,false,true,false,true)==Decision::Upload);
    }
    {
        const auto link = "https://mega.nz/file/abcdefgh#" + std::string(43, 'A');
        assert(mf::sharing::publicLink(link));
        assert(mf::sharing::publicLink("https://mega.nz/folder/abcdefgh#" + std::string(22, 'A')));
        assert(!mf::sharing::publicLink(link + "/file/anything"));
        assert(!mf::sharing::publicLink("https://mega.nz.example/file/abcdefgh#" + std::string(43, 'A')));
        Mock b;
        IO io{{login,"LINK 0000000000000002","LIST ROOT 0","LINK 0000000000000002",
               "THUMBNAIL 0000000000000002","UNLINK 0000000000000002","VIEW RUBBISH - 0",
               "LINK 0000000000000002","REVOKE"},{},0};
        assert(mf::live::serve(b,io)==0);
        assert(io.output.find("ACTIVE\nLINK-REFUSED\n")!=std::string::npos);
        assert(io.output.find("LINK "+link+"\nTHUMBNAIL-OK\nLINK-REMOVED\n")!=std::string::npos);
        assert(io.output.find("LINK-REFUSED\nREVOKED\n")!=std::string::npos);
    }
    {
        Mock b;
        IO io{{login,"SYNC-GET 0000000000000001 0000000000000002 5",
               "SYNC-PUT 0000000000000001 0000000000000002 " + mf::drive::hex("sample.txt") + " 5",
               "SYNC-FOLDER 0000000000000001 " + mf::drive::hex("New folder"),"REVOKE"},{},0};
        assert(mf::live::serve(b,io)==0);
        assert(b.downloadCalls==1 && b.uploadCalls==1 && b.folderCalls==1);
        assert(io.output.find("DOWNLOAD-OK\nSYNC-OK 0000000000000002\nSYNC-OK 0000000000000003\n")!=std::string::npos);
        mf::mirror::Request sync;
        assert(!mf::mirror::request("SYNC-PUT 0000000000000001 older 61 5",sync));
        assert(!mf::mirror::request("SYNC-FOLDER 0000000000000001 2e2e",sync));
    }
    {
        const std::string folder="0000000000000001", file="0000000000000002";
        const auto name=mf::drive::hex("sample.txt");
        const auto source=mf::drive::hex("/tmp/sample.txt");
        const auto partial=mf::drive::hex("/tmp/"+std::string(mf::download::resumePrefix)+std::string(32,'a'));
        const auto staging=mf::drive::hex("/tmp/.megafish-upload-ABC123");
        const std::string stamp="1:2:5:3:0:4:0";
        const auto check="CHECK-QUEUED-PUT "+folder+" "+name+" 5 "+source+" ";
        const auto get="SYNC-RESUME-GET "+folder+" "+file+" 5 "+name+" ";
        const auto put="SYNC-RESUME-PUT "+folder+" "+file+" "+name+" 5 "+source+" "+staging+" "+stamp;
        Mock b;
        IO io{{login,check+stamp,check+"1:2:5:3:0:5:0",get+partial,put,"REVOKE"},{},0};
        assert(mf::live::serve(b,io)==0);
        assert(b.checkpointDownload&&b.checkpointUpload&&b.uploadCalls==0);
        assert(io.output.find("UPLOAD-MATCH\nUPLOAD-UNCONFIRMED\nDOWNLOAD-OK\nSYNC-OK "+file+"\n")!=std::string::npos);
        mf::mirror::Request request;
        assert(!mf::mirror::request(get+staging,request));
        IO malformed{{login,check+"invalid-stamp"},{},0};
        assert(mf::live::serve(b,malformed)==4);
    }
    {
        using mf::sync::Decision;
        assert(mf::sync::backup(false,false,false,false) == Decision::Upload);
        assert(mf::sync::backup(true,false,false,false) == Decision::Compare);
        assert(mf::sync::backup(false,true,false,false) == Decision::Conflict);
        assert(mf::sync::backup(true,true,true,true) == Decision::Conflict);
        assert(mf::sync::backup(true,true,true,false) == Decision::Upload);

        const std::string folder = "0000000000000001", file = "0000000000000002";
        const std::string shownFolder = "0000000000000003", previous = "0000000000000004";
        const auto link = "https://mega.nz/file/abcdefgh#" + std::string(43, 'A');
        const auto address = mf::drive::hex("fixture@example.invalid");
        Mock backend;
        IO io{{login, "VERSIONS " + file, "LIST ROOT 0", "VERSIONS " + file,
               "INVITE " + shownFolder + " WRITE " + address,
               "RESTORE-VERSION " + file + " " + previous,
               "IMPORT-FILE " + folder + " " + mf::drive::hex(link),
               "LIST ROOT 0", "IMPORT-FILE " + folder + " " + mf::drive::hex(link),
               "QUEUED-GET " + folder + " " + file + " 73616d706c65 5",
               "SYNC-TRASH " + folder + " " + file + " 73616d706c65 5",
               "REVOKE"}, {}, 0};
        assert(mf::live::serve(backend,io) == 0);
        assert(io.output.find("ACTIVE\nCLOUD-REFUSED\n") != std::string::npos);
        assert(io.output.find("VERSIONS\n" + previous + "|123|5\nEND\nCLOUD-OK\nCLOUD-OK\n"
                              "CLOUD-REFUSED\n") != std::string::npos);
        assert(io.output.find("CLOUD-OK\nDOWNLOAD-OK\nSYNC-OK " + file + "\nREVOKED\n") != std::string::npos);
        Mock removal;
        IO deleteVersion{{login, "DELETE-VERSION " + file + " " + previous,
            "LIST ROOT 0", "DELETE-VERSION " + file + " " + previous, "VERSIONS " + file, "REVOKE"}, {}, 0};
        assert(mf::live::serve(removal, deleteVersion) == 0 && removal.deletedVersion);
        assert(deleteVersion.output.find("ACTIVE\nCLOUD-REFUSED\n") != std::string::npos);
        assert(deleteVersion.output.find("CLOUD-OK\nVERSIONS\n") != std::string::npos);
        Mock protectedCurrent;
        IO deleteCurrent{{login, "LIST ROOT 0", "DELETE-VERSION " + file + " " + file}, {}, 0};
        assert(mf::live::serve(protectedCurrent, deleteCurrent) == 4 && !protectedCurrent.deletedVersion);
        std::vector<mf::cloud::Version> versions;
        assert(mf::cloud::decodeVersions("VERSIONS\n" + previous + "|123|5\nEND\n",versions));
        assert(versions.size() == 1 && versions.front().bytes == 5);
        assert(!mf::cloud::decodeVersions("VERSIONS\n" + previous + "|123|5\n" + previous + "|123|5\nEND\n",versions));
        assert(!mf::cloud::decodeVersions("VERSIONS\n" + previous + "|-1|5\nEND\n",versions));
        assert(!mf::cloud::shareEmail("fixture@example.invalid\n"));
        assert(!mf::cloud::fileLink("https://mega.nz/folder/abcdefgh#" + std::string(22, 'A')));
        mf::views::Query query;
        assert(mf::views::request("VIEW INCOMING - 0",query));
        assert(mf::views::request("VIEW SHARED " + shownFolder + " 24",query));
        assert(query.term == shownFolder && query.offset == 24);
        assert(!mf::views::request("VIEW SHARED fffffffffffffffe 0",query));
        mf::mirror::Request trash;
        assert(!mf::mirror::request("SYNC-TRASH " + folder + " " + file + " 2e2e 5",trash));
    }
    {
        const std::string root="0000000000000001", node="0000000000000002", album="00000000000000a1";
        const auto link="https://mega.nz/file/abcdefgh#"+std::string(43,'A');
        Mock backend;
        IO io{{login,"ALBUM-LIST 0","ALBUM-CHANGE ADD "+album+" "+node,
               "PUBLIC-IMPORT "+root,"LIST ROOT 0","ALBUM-CHANGE ADD "+album+" "+node,
               "ALBUM-CHANGE COVER "+album+" "+node,
               "PUBLIC-OPEN "+root+" "+mf::drive::hex(link)+" -","PUBLIC-IMPORT "+root,"REVOKE"}, {}, 0};
        assert(mf::live::serve(backend,io)==0);
        assert(io.output.find("D|"+album+"|0|54726176656c\nEND\nCLOUD-REFUSED\nCLOUD-REFUSED\n")!=std::string::npos);
        assert(io.output.find("CLOUD-OK\nCLOUD-REFUSED\nDRIVE|fffffffffffffffe|")!=std::string::npos);
        assert(io.output.find("END\nCLOUD-OK\nREVOKED\n")!=std::string::npos);
        assert(io.output.find(link)==std::string::npos);
        std::string handle,stage;
        std::uint64_t bytes=0;
        const std::string save="SAVE-LARGE "+node+" 268435457 ";
        assert(mf::download::savedRequest(save+mf::drive::hex("/fixture/.megafish-save-AB12cd"),handle,bytes,stage));
        assert(!mf::download::savedRequest(save+mf::drive::hex("/fixture/.megafish-save-AB12cd/../elsewhere"),handle,bytes,stage));
        assert(!mf::download::savedRequest(save+mf::drive::hex(".megafish-save-AB12cd"),handle,bytes,stage));
        mf::drive::Page incoming;
        incoming.id=mf::views::virtualId();incoming.parent="-";incoming.name="Shared folder";incoming.access="FULL";
        mf::drive::Page decoded;
        assert(mf::drive::decode(mf::drive::encode(incoming),decoded)&&decoded.access=="FULL");
        incoming.access="OWNER";
        assert(!mf::drive::valid(incoming));
    }
    {
        const std::string node="0000000000000002", folder="0000000000000003", album="00000000000000a1";
        const std::string trash="TRASHMANY "+node;
        const std::string add="ALBUM-ITEMS ADD "+album+" "+node;
        const std::string remove="ALBUM-ITEMS REMOVE "+album+" "+node;
        Mock backend;
        IO io{{login,"VIEW PHOTOS - 0",add,remove,trash,"VIEW VIDEOS - 0",add,trash,
               "VIEW ALBUM "+album+" 0",remove,trash,
               "VIEW PHOTOS - 0","TRASHMANY "+node+" "+folder,
               "VIEW INCOMING - 0",add,trash,"REVOKE"}, {}, 0};
        assert(mf::live::serve(backend,io)==0);
        assert(backend.albumCalls==3&&backend.manageCalls==3);
        assert(io.output.find("MANAGE-OK\nMANAGE-REFUSED\nMANAGE-OK\n")!=std::string::npos);
        assert(io.output.find("MANAGE-REFUSED\nMANAGE-REFUSED\nREVOKED\n")!=std::string::npos);

        Mock partial;
        partial.longListing=true;
        partial.refuseAlbumAt=2;
        const auto remaining=mf::drive::handle(26);
        IO batch{{login,"VIEW PHOTOS - 0","SCROLL "+node+" VIEW PHOTOS - 24",
                  add+" "+remaining,"SCROLL "+remaining+" VIEW PHOTOS - 0",
                  "ALBUM-ITEMS ADD "+album+" "+remaining,
                  "SCROLL "+remaining+" VIEW VIDEOS - 0","ALBUM-ITEMS ADD "+album+" "+remaining,
                  "REVOKE"}, {}, 0};
        assert(mf::live::serve(partial,batch)==0&&partial.albumCalls==3);
        assert(batch.output.find("MANAGE-PARTIAL 1\n")!=std::string::npos);
        assert(batch.output.find("MANAGE-REFUSED\nREVOKED\n")!=std::string::npos);

        Mock duplicate;
        IO repeated{{login,"VIEW PHOTOS - 0",add+" "+node}, {}, 0};
        assert(mf::live::serve(duplicate,repeated)==4&&duplicate.albumCalls==0);

        mf::drive::Page original, decoded;
        original.id=mf::views::virtualId();original.name="Photos";original.parent="-";original.total=1;
        original.entries.emplace_back(node,"Coast.jpg",false,5);
        original.entries.back().metadata=true;
        assert(mf::drive::decode(mf::drive::encode(original),decoded)&&!decoded.entries.front().linked);
        original.entries.back().linked=true;
        original.entries.back().favourite=true;
        assert(mf::drive::decode(mf::drive::encode(original),decoded)&&decoded.entries.front().linked&&decoded.entries.front().favourite);
    }
    {
        const std::string root="0000000000000001", node="0000000000000002", shared="0000000000000003";
        const std::string sharedView="VIEW SHARED "+shared+" 0";
        const std::string upload="UPLOAD "+shared+" "+mf::drive::hex("sample.txt")+" 5";
        const std::string mkdir="MKDIR "+shared+" "+mf::drive::hex("New folder");
        const std::string rename="RENAME "+node+" "+mf::drive::hex("New name");
        for(const auto& access:{"READ","WRITE","FULL"}){
            Mock backend;
            backend.shareAccess=access;
            IO io{{login,sharedView,"MKDIR "+root+" "+mf::drive::hex("New folder"),
                   rename,sharedView,upload,sharedView,mkdir,mkdir,"REVOKE"}, {}, 0};
            assert(mf::live::serve(backend,io)==0);
            assert(backend.sharedWrites==(backend.shareAccess=="READ"?0u:2u));
            assert(backend.sharedRenames==(backend.shareAccess=="FULL"?1u:0u));
            assert(backend.folderCalls==0&&backend.uploadCalls==0);
        }
    }
    {
        Mock backend;
        const std::string accept="ACTIVITY-CHANGE ACCEPT 00000000000000a2";
        IO io{{login,accept,"ACTIVITY-LIST CONTACTS 0",accept,"ACTIVITY-LIST REQUESTS 0",
               "ACTIVITY-CHANGE ACCEPT 00000000000000a3",accept,accept,"REVOKE"}, {}, 0};
        assert(mf::live::serve(backend,io)==0);
        assert(io.output.find("END\nCLOUD-REFUSED\nCLOUD-OK\nCLOUD-REFUSED\nREVOKED\n")!=std::string::npos);
    }
    {
        const std::string folder="0000000000000001", node="0000000000000002";
        const std::string file=mf::drive::hex("/fixture/device/sample.txt");
        const std::string stage=mf::drive::hex("/fixture/stage/.megafish-upload-AB12cd");
        const auto upload=folder+" 73616d706c652e747874 268435457 "+file+" "+stage;
        Mock backend;
        IO io{{login,"UPLOAD-LARGE "+upload,"LIST ROOT 0","UPLOAD-LARGE "+upload,
               "QUEUED-PUT-LARGE "+upload+" 1:2:268435457:3:0:4:0",
               "MEDIA-READ 0 2","LIST ROOT 0","MEDIA-OPEN "+node+" 5","MEDIA-READ 1 4",
               "MEDIA-READ 4 2","REVOKE"}, {}, 0};
        assert(mf::live::serve(backend,io)==0);
        assert(io.output.find("ACTIVE\nUPLOAD-REFUSED\n")!=std::string::npos);
        assert(io.output.find("UPLOAD-OK\nUPLOAD-OK\nMEDIA-REFUSED\n")!=std::string::npos);
        assert(io.output.find("MEDIA-OK\nMEDIA-OK\nMEDIA-REFUSED\nREVOKED\n")!=std::string::npos);
        assert(backend.uploadCalls==2);

        mf::media::Range range;
        assert(mf::media::httpRange("bytes=2-10",8,range)&&range.start==2&&range.end==7);
        assert(mf::media::httpRange("bytes=2-",8,range)&&range.start==2&&range.end==7);
        assert(mf::media::httpRange("bytes=-2",8,range)&&range.start==6&&range.end==7);
        for(const auto* bad:{"bytes=8-","bytes=1-0","bytes=1-2,3-4","bytes=-0","items=0-8"})
            assert(!mf::media::httpRange(bad,8,range));
        assert(mf::download::resumeOffset(mf::download::resumeBlock+5,268435457)==mf::download::resumeBlock);
        assert(mf::download::resumeOffset(268435457,268435457)==268435457);
        assert(mf::download::resumeOffset(268435458,268435457)==0);
        std::string id,path;
        std::uint64_t bytes=0;
        const auto resumeStage=mf::drive::hex("/fixture/.megafish-resume-"+std::string(32,'a'));
        assert(mf::download::savedRequest("RESUME-SAVE-LARGE "+node+" 268435457 "+resumeStage,id,bytes,path));
        assert(!mf::download::savedRequest("SAVE-LARGE "+node+" 268435457 "+resumeStage,id,bytes,path));
    }
    {
        const auto link="https://mega.nz/folder/abcdefgh#"+std::string(22,'A');
        const std::string root="0000000000000001", node="0000000000000002";
        Mock backend;
        IO io{{login,"LIST ROOT 0","PUBLIC-OPEN "+root+" "+mf::drive::hex(link)+" -",
               "PUBLIC-IMPORT "+root+" 00000000000000a3","PUBLIC-IMPORT "+root+" "+node,
               "PUBLIC-IMPORT "+root+" "+node,"REVOKE"}, {}, 0};
        assert(mf::live::serve(backend,io)==0);
        assert(io.output.find("END\nCLOUD-REFUSED\nCLOUD-OK\nCLOUD-REFUSED\nREVOKED\n")!=std::string::npos);
        assert(backend.importCalls==1);
    }
    std::cout<<"LIVE PROTOCOL TESTS PASS\n";
}

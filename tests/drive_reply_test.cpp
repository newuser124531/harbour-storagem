#include "../src/workerreply.h"
#include "../sdk-probe/drive-next/demo_drive.h"
#include <cassert>
#include <iostream>
using namespace mf;
int main() {
    using mf::Reply;
    // Both event orders must yield the same ready state; partial data cannot
    // dispatch a command. Acknowledged revocation also requires clean exit.
    assert(inspectReply("READY\n","READY\n",false,false)==Reply::Wait);
    assert(inspectReply("READY\n","READY\n",true,false)==Reply::Complete);
    assert(inspectReply("READY\n","REA",true,false)==Reply::Wait);
    assert(inspectReply("READY\n","READY\n",true,true)==Reply::Invalid);
    assert(inspectReply("READY\n","READY\nEXTRA",true,false)==Reply::Invalid);
    assert(inspectReply("REVOKED\n","REVOKED\n",true,false)==Reply::Wait);
    assert(inspectReply("REVOKED\n","REVOKED\n",false,true)==Reply::Complete);
    assert(inspectReply("REVOKED\n","REVOK",false,true)==Reply::Invalid);
    assert(inspectReply("","EXTRA",true,false)==Reply::Invalid);
    assert(inspectReply("DRIVE-PAGE","DRIVE-ERROR\n",true,false)==Reply::Complete);
    drive::DemoDrive demo;drive::Page p,q;
    assert(demo.list("ROOT",0,p));assert(p.total==4&&p.parent=="-");
    const auto root=drive::encode(p);assert(drive::decode(root,q)&&q.id==p.id&&q.entries.size()==4);
    for(std::size_t n=0;n<root.size();++n)assert(inspectReply("DRIVE-PAGE",root.substr(0,n),true,false)==Reply::Wait);
    assert(inspectReply("DRIVE-PAGE",root,true,false)==Reply::Complete);
    assert(inspectReply("DRIVE-PAGE",root+"END\n",true,false)==Reply::Invalid);
    assert(inspectReply("DRIVE-PAGE",std::string(drive::maxFrame+1,'x'),true,false)==Reply::Invalid);
    assert(demo.list(drive::handle(3),0,p)&&p.entries.size()==24);
    assert(demo.list(drive::handle(3),24,p)&&p.entries.size()==6&&p.total==30);
    assert(drive::decode(drive::encode(p),q)&&q.offset==24);
    assert(demo.list(drive::handle(4),0,p)&&p.entries.empty());
    assert(!demo.list(drive::handle(5),0,p));assert(!demo.list(drive::handle(3),48,p));
    std::string folder;std::size_t offset=0;
    assert(drive::request("LIST ROOT 0",folder,offset));
    for(const auto& bad:{"LIST ROOT -1","LIST ROOT 01","LIST ROOT 1","LIST ROOT 99999999999999999999","LIST ROOT 0 extra","LIST 000000000000000G 0","LIST ffffffffffffffff 0"})assert(!drive::request(bad,folder,offset));
    assert(demo.list("ROOT",0,p));p.entries[0].name="name|\nEND\n\xc3\xa9";
    assert(drive::decode(drive::encode(p),q)&&q.entries[0].name==p.entries[0].name);
    p.entries[1].id=p.entries[0].id;assert(drive::encode(p)=="DRIVE-ERROR\n");
    assert(demo.list("ROOT",0,p));p.entries[0].name=std::string(drive::maxName+1,'a');assert(drive::encode(p)=="DRIVE-ERROR\n");
    assert(demo.list("ROOT",0,p));p.entries[0].name=std::string("x\0y",3);assert(drive::encode(p)=="DRIVE-ERROR\n");
    assert(!drive::decode("DRIVE|0000000000000001|-|0|1|61\nEND\n",q));
    std::cout<<"MEGAFISH DRIVE/REPLY PASS\n";
}

#pragma once
#include "../sdk/drive/drive.h"
namespace mf { namespace drive {
// Public fixtures only; IDs are not MEGA account handles.
class DemoDrive final : public Backend {
public:
    bool list(const std::string& folder,std::size_t offset,Page& out) override {
        Page p; std::vector<Entry> all;
        if(folder=="ROOT"||folder==handle(1)) {
            p.id=handle(1);p.parent="-";p.name="Cloud drive";
            all={{handle(2),"Documents",true,0},{handle(3),"Photos",true,0},{handle(4),"Empty folder",true,0},{handle(5),"Welcome.txt",false,1540}};
        } else if(folder==handle(2)) {
            p.id=handle(2);p.parent=handle(1);p.name="Documents";
            all={{handle(6),"Archive",true,0},{handle(7),"Research notes.pdf",false,132864},{handle(8),"Travel & expenses.xlsx",false,24681}};
        } else if(folder==handle(3)) {
            p.id=handle(3);p.parent=handle(1);p.name="Photos";
            for(unsigned i=1;i<=30;++i)all.push_back({handle(100+i),"Photo "+std::to_string(i)+".jpg",false,2048000+i});
        } else if(folder==handle(4)||folder==handle(6)) {
            p.id=folder;p.parent=handle(folder==handle(4)?1:2);p.name=folder==handle(4)?"Empty folder":"Archive";
        } else return false;
        p.total=all.size();p.offset=offset;if(offset>p.total||offset%pageSize)return false;
        p.entries.assign(all.begin()+offset,all.begin()+std::min(p.total,offset+pageSize));
        if(!valid(p))return false;
        out=std::move(p);return true;
    }
};
} }

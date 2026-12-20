#include "envelope.h"
#include <cassert>
#include <sstream>
#include <string>
#include <iostream>
using namespace mf::vault;
struct MemorySink final:Sink {
    std::string pending,published;
    bool failed=false,commitFails=false,aborted=false,committed=false;
    bool write(const unsigned char* data,std::size_t n)override{if(failed)return false;pending.append(reinterpret_cast<const char*>(data),n);return true;}
    bool commit()override{if(commitFails)return false;published.swap(pending);committed=true;return true;}
    void abort()noexcept override{if(!pending.empty())sodium_memzero(&pending[0],pending.size());pending.clear();aborted=true;}
};
std::string encrypted(const std::string& input,const Key& key,const Id& id){std::istringstream in(input);MemorySink sink;assert(seal(in,sink,key,id,input.size())==Result::Complete&&sink.committed&&!sink.aborted);return sink.published;}
void rejects(const std::string& cipher,const Key& key,const Id& id,std::uint64_t cap){std::istringstream in(cipher);MemorySink sink;assert(open(in,sink,key,id,cap)!=Result::Complete&&sink.aborted&&!sink.committed&&sink.published.empty()&&sink.pending.empty());}
int main(){
    Key key{},other{};Id id{},wrong{};assert(generate(key,id)&&generate(other,wrong));
    for(auto n:{std::size_t(0),std::size_t(1),chunk-1,chunk,chunk+1,3*chunk+17}){
        std::string plain(n,'\0');for(std::size_t i=0;i<n;++i)plain[i]=char((i*17)%251);
        const auto cipher=encrypted(plain,key,id);assert(cipher!=encrypted(plain,key,id));
        std::istringstream in(cipher);MemorySink sink;assert(open(in,sink,key,id,n)==Result::Complete&&sink.committed&&sink.published==plain);
        rejects(cipher,other,id,n);rejects(cipher,key,wrong,n);rejects(cipher+"x",key,id,n);rejects(cipher.substr(0,cipher.size()-1),key,id,n);
        for(auto offset:{std::size_t(0),std::size_t(8),std::size_t(32),cipher.size()-1}){auto modified=cipher;modified[offset]^=1;rejects(modified,key,id,n);}
        if(n)rejects(cipher,key,id,n-1);
        {std::istringstream in(cipher);MemorySink sink;sink.commitFails=true;assert(open(in,sink,key,id,n)==Result::OutputError&&sink.aborted&&!sink.committed);}
        {std::istringstream in(cipher);MemorySink sink;sink.failed=true;assert(open(in,sink,key,id,n)==Result::OutputError&&sink.aborted&&!sink.committed);}
    }
    {std::istringstream in("over");MemorySink sink;assert(seal(in,sink,key,id,3)==Result::LimitExceeded&&sink.aborted&&!sink.committed);}
    {std::istringstream in("test");MemorySink sink;sink.commitFails=true;assert(seal(in,sink,key,id,4)==Result::OutputError&&sink.aborted&&!sink.committed);}
    {
        const std::string plain(2*chunk+31,'s');
        const auto* data=reinterpret_cast<const unsigned char*>(plain.data());
        MemorySink sink;
        Sealer writer(sink,key,id,plain.size());
        assert(writer.append(data,chunk-1)==Result::Complete);
        assert(writer.append(data+chunk-1,plain.size()-chunk+1)==Result::Complete);
        assert(!sink.committed&&sink.published.empty());
        assert(writer.finish()==Result::Complete&&sink.committed);
        std::istringstream in(sink.published);
        MemorySink output;
        assert(open(in,output,key,id,plain.size())==Result::Complete&&output.published==plain);
    }
    {
        MemorySink sink;
        {
            Sealer writer(sink,key,id,1);
            assert(writer.append(reinterpret_cast<const unsigned char*>("x"),1)==Result::Complete);
        }
        assert(sink.aborted&&!sink.committed&&sink.pending.empty());
    }
    // Removing, duplicating and reordering complete authenticated records must fail.
    const auto cipher=encrypted(std::string(2*chunk,'q'),key,id);const auto prefix=magic.size()+crypto_secretstream_xchacha20poly1305_HEADERBYTES;
    const auto record=4+chunk+overhead;
    rejects(cipher.substr(0,prefix)+cipher.substr(prefix+record),key,id,2*chunk);
    rejects(cipher.substr(0,prefix+record)+cipher.substr(prefix),key,id,3*chunk);
    rejects(cipher.substr(0,prefix)+cipher.substr(prefix+record,record)+cipher.substr(prefix,record)+cipher.substr(prefix+2*record),key,id,2*chunk);
    sodium_memzero(key.data(),key.size());sodium_memzero(other.data(),other.size());
    std::cout<<"DRIVEFISH VAULT ENVELOPE TESTS PASS\n";
}

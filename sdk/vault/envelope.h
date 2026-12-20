#pragma once
// Versioned, authenticated streaming envelopes. No paths, filenames, account
// identifiers or key persistence are handled here. The caller supplies a
// random object identifier and an independently generated vault key. A sink
// MUST keep its output private until commit, and discard it on abort.
#include <sodium.h>
#include <array>
#include <algorithm>
#include <cstdint>
#include <istream>

namespace mf { namespace vault {
constexpr std::size_t chunk=65536;
constexpr std::size_t overhead=crypto_secretstream_xchacha20poly1305_ABYTES;
using Key=std::array<unsigned char,crypto_secretstream_xchacha20poly1305_KEYBYTES>;
using Id=std::array<unsigned char,32>;
constexpr std::array<unsigned char,8> magic{{'M','F','V','A','U','L','T',1}};
struct Sink {
    virtual ~Sink()=default;
    virtual bool write(const unsigned char*,std::size_t)=0;
    virtual bool commit()=0;
    virtual void abort() noexcept=0;
};
enum class Result { Complete, InputError, OutputError, AuthenticationError, LimitExceeded, InitialisationError };
inline bool ready(){
    return sodium_init()>=0&&crypto_secretstream_xchacha20poly1305_statebytes()==sizeof(crypto_secretstream_xchacha20poly1305_state)&&
        crypto_secretstream_xchacha20poly1305_keybytes()==Key{}.size()&&crypto_secretstream_xchacha20poly1305_headerbytes()==crypto_secretstream_xchacha20poly1305_HEADERBYTES&&
        crypto_secretstream_xchacha20poly1305_abytes()==overhead;
}
inline bool generate(Key& key,Id& id){if(!ready())return false;crypto_secretstream_xchacha20poly1305_keygen(key.data());randombytes_buf(id.data(),id.size());return true;}
namespace detail {
struct Buffers {
    crypto_secretstream_xchacha20poly1305_state state{};
    std::array<unsigned char,chunk> plain{};
    std::array<unsigned char,chunk+overhead> cipher{};
    ~Buffers(){sodium_memzero(&state,sizeof(state));sodium_memzero(plain.data(),plain.size());}
};
struct Transaction {
    Sink& sink;bool committed=false;
    explicit Transaction(Sink& s):sink(s){}
    ~Transaction(){if(!committed)sink.abort();}
    Result finish(){committed=sink.commit();return committed?Result::Complete:Result::OutputError;}
};
inline bool exact(std::istream& in,unsigned char* data,std::size_t n){in.read(reinterpret_cast<char*>(data),std::streamsize(n));return in.gcount()==std::streamsize(n)&&!in.bad();}
inline std::array<unsigned char,40> associated(const Id& id){std::array<unsigned char,40> out{};std::copy(magic.begin(),magic.end(),out.begin());std::copy(id.begin(),id.end(),out.begin()+magic.size());return out;}
inline std::array<unsigned char,4> length(std::size_t n){return {{static_cast<unsigned char>(n>>24),static_cast<unsigned char>(n>>16),static_cast<unsigned char>(n>>8),static_cast<unsigned char>(n)}};}
inline std::uint32_t length(const std::array<unsigned char,4>& n){return (std::uint32_t(n[0])<<24)|(std::uint32_t(n[1])<<16)|(std::uint32_t(n[2])<<8)|n[3];}
}
class Sealer {
    detail::Transaction transaction_;
    detail::Buffers buffers_;
    const std::array<unsigned char,40> associated_;
    const std::uint64_t limit_;
    std::uint64_t total_=0;
    std::size_t buffered_=0;
    bool finished_=false;
    Result status_=Result::InitialisationError;

    Result writeChunk(bool final){
        unsigned long long bytes=0;
        if(crypto_secretstream_xchacha20poly1305_push(&buffers_.state,buffers_.cipher.data(),&bytes,
            buffers_.plain.data(),buffered_,associated_.data(),associated_.size(),
            final?crypto_secretstream_xchacha20poly1305_TAG_FINAL:crypto_secretstream_xchacha20poly1305_TAG_MESSAGE)||
            bytes!=buffered_+overhead)return Result::AuthenticationError;
        const auto frame=detail::length(std::size_t(bytes));
        auto& sink=transaction_.sink;
        if(!sink.write(frame.data(),frame.size())||!sink.write(buffers_.cipher.data(),std::size_t(bytes)))
            return Result::OutputError;
        sodium_memzero(buffers_.plain.data(),buffered_);
        buffered_=0;
        return Result::Complete;
    }

public:
    Sealer(Sink& destination,const Key& key,const Id& id,std::uint64_t maxBytes):
        transaction_(destination),associated_(detail::associated(id)),limit_(maxBytes)
    {
        std::array<unsigned char,crypto_secretstream_xchacha20poly1305_HEADERBYTES> header{};
        if(!ready()||crypto_secretstream_xchacha20poly1305_init_push(&buffers_.state,header.data(),key.data()))return;
        status_=destination.write(magic.data(),magic.size())&&destination.write(header.data(),header.size())?
            Result::Complete:Result::OutputError;
    }
    Sealer(const Sealer&)=delete;
    Sealer& operator=(const Sealer&)=delete;
    Result status()const{return status_;}
    Result append(const unsigned char* data,std::size_t bytes){
        if(finished_)return Result::InputError;
        if(status_!=Result::Complete)return status_;
        if(bytes>limit_-total_)return status_=Result::LimitExceeded;
        total_+=bytes;
        while(bytes){
            const auto count=std::min(bytes,chunk-buffered_);
            std::copy_n(data,count,buffers_.plain.data()+buffered_);
            buffered_+=count;
            data+=count;
            bytes-=count;
            if(buffered_==chunk&&(status_=writeChunk(false))!=Result::Complete)return status_;
        }
        return status_;
    }
    Result finish(){
        if(finished_)return Result::InputError;
        finished_=true;
        if(status_!=Result::Complete)return status_;
        status_=writeChunk(true);
        if(status_==Result::Complete)status_=transaction_.finish();
        return status_;
    }
};

inline Result seal(std::istream& input,Sink& destination,const Key& key,const Id& id,std::uint64_t maxBytes){
    Sealer writer(destination,key,id,maxBytes);
    if(writer.status()!=Result::Complete)return writer.status();
    std::array<unsigned char,chunk> plain{};
    for(;;){
        input.read(reinterpret_cast<char*>(plain.data()),std::streamsize(chunk));
        const auto got=input.gcount();
        const auto result=got<0||input.bad()||(input.fail()&&!input.eof())?
            Result::InputError:writer.append(plain.data(),std::size_t(got));
        sodium_memzero(plain.data(),plain.size());
        if(result!=Result::Complete)return result;
        if(input.eof())return writer.finish();
    }
}
inline Result open(std::istream& input,Sink& destination,const Key& key,const Id& id,std::uint64_t maxBytes){
    detail::Transaction transaction(destination);
    if(!ready())return Result::InitialisationError;
    detail::Buffers b;const auto ad=detail::associated(id);
    std::array<unsigned char,magic.size()> version{};
    std::array<unsigned char,crypto_secretstream_xchacha20poly1305_HEADERBYTES> header{};
    if(!detail::exact(input,version.data(),version.size())||version!=magic||!detail::exact(input,header.data(),header.size())||
       crypto_secretstream_xchacha20poly1305_init_pull(&b.state,header.data(),key.data()))return Result::AuthenticationError;
    std::uint64_t total=0;
    for(;;){
        std::array<unsigned char,4> frame{};
        if(!detail::exact(input,frame.data(),frame.size()))return Result::AuthenticationError;
        const auto n=detail::length(frame);if(n<overhead||n>chunk+overhead||!detail::exact(input,b.cipher.data(),n))return Result::AuthenticationError;
        unsigned long long plain=0;unsigned char tag=0;
        if(crypto_secretstream_xchacha20poly1305_pull(&b.state,b.plain.data(),&plain,&tag,b.cipher.data(),n,ad.data(),ad.size())||plain!=n-overhead)return Result::AuthenticationError;
        if(plain>maxBytes-total)return Result::LimitExceeded;
        total+=plain;
        const bool final=tag==crypto_secretstream_xchacha20poly1305_TAG_FINAL;
        if(!final&&(tag!=crypto_secretstream_xchacha20poly1305_TAG_MESSAGE||plain!=chunk))return Result::AuthenticationError;
        if(!destination.write(b.plain.data(),std::size_t(plain)))return Result::OutputError;
        sodium_memzero(b.plain.data(),b.plain.size());
        if(final){
            // Never publish a valid prefix, truncated stream, or appended bytes.
            if(input.peek()!=std::char_traits<char>::eof()||input.bad()||!input.eof())return Result::AuthenticationError;
            return transaction.finish();
        }
    }
}
}}

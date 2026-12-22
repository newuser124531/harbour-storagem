#include <libraw/libraw.h>

#include <algorithm>
#include <cerrno>
#include <cstdint>
#include <cstdio>
#include <fcntl.h>
#include <memory>
#include <sys/prctl.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>

namespace {
constexpr std::uint64_t maximumPixels=64'000'000;
constexpr std::size_t maximumSource=160u*1024u*1024u;
constexpr int maximumSide=1600;

bool dimensions(int width,int height)
{
    return width>0&&height>0&&width<=16000&&height<=16000&&
        std::uint64_t(width)*std::uint64_t(height)<=maximumPixels;
}

bool restrictResources()
{
    const rlimit core{0,0}, memory{768u*1024u*1024u,768u*1024u*1024u}, cpu{10,10};
    return !setrlimit(RLIMIT_CORE,&core)&&!setrlimit(RLIMIT_AS,&memory)&&!setrlimit(RLIMIT_CPU,&cpu)&&
        !prctl(PR_SET_DUMPABLE,0,0,0,0)&&!prctl(PR_SET_NO_NEW_PRIVS,1,0,0,0);
}

std::vector<std::uint8_t> readImage(const char* path)
{
    int fd=open(path,O_RDONLY|O_CLOEXEC|O_NOFOLLOW|O_NONBLOCK);
    const auto closeFile=[](int* openFd){if(*openFd>=0)close(*openFd);};
    const std::unique_ptr<int,decltype(closeFile)> file(&fd,closeFile);
    struct stat identity{};
    if(fd<0||fstat(fd,&identity)||!S_ISREG(identity.st_mode)||identity.st_uid!=geteuid()||
       identity.st_size<=0||std::uint64_t(identity.st_size)>maximumSource)return {};
    std::vector<std::uint8_t> bytes(std::size_t(identity.st_size));
    std::size_t readBytes=0;
    while(readBytes<bytes.size()){
        const auto count=read(fd,bytes.data()+readBytes,bytes.size()-readBytes);
        if(count<0&&errno==EINTR)continue;
        if(count<=0)return {};
        readBytes+=std::size_t(count);
    }
    return bytes;
}

bool sendBytes(const std::uint8_t* data,std::size_t size)
{
    return fwrite(data,1,size,stdout)==size;
}

bool sendBitmap(const std::uint8_t* image,int width,int height,std::size_t stride,int channels)
{
    if(!image||!dimensions(width,height)||(channels!=1&&channels!=3)||
       stride<std::size_t(width)*channels)return false;
    const auto longest=std::max({width,height,maximumSide});
    const auto outputWidth=std::max(1,width*maximumSide/longest);
    const auto outputHeight=std::max(1,height*maximumSide/longest);
    if(std::printf("P6\n%d %d\n255\n",outputWidth,outputHeight)<0)return false;
    std::vector<std::uint8_t> row(std::size_t(outputWidth)*3);
    for(int y=0;y<outputHeight;++y){
        const auto* source=image+std::size_t(y*height/outputHeight)*stride;
        for(int x=0;x<outputWidth;++x){
            const auto* pixel=source+std::size_t(x*width/outputWidth)*channels;
            if(channels==1)std::fill_n(row.data()+std::size_t(x)*3,3,*pixel);
            else std::copy_n(pixel,3,row.data()+std::size_t(x)*3);
        }
        if(!sendBytes(row.data(),row.size()))return false;
    }
    return true;
}

bool rawBitmap(const libraw_processed_image_t* image)
{
    if(!image||image->type!=LIBRAW_IMAGE_BITMAP||!dimensions(image->width,image->height)||
       image->bits!=8||(image->colors!=1&&image->colors!=3))return false;
    return std::uint64_t(image->width)*image->height*image->colors==image->data_size&&
        sendBitmap(image->data,image->width,image->height,std::size_t(image->width)*image->colors,image->colors);
}

bool decodeRaw(std::vector<std::uint8_t>& bytes)
{
    LibRaw raw;
    if(raw.open_buffer(bytes.data(),bytes.size())!=LIBRAW_SUCCESS)return false;
    const auto& size=raw.imgdata.sizes;
    if(!dimensions(size.raw_width,size.raw_height))return false;
    using Preview=std::unique_ptr<libraw_processed_image_t,decltype(&LibRaw::dcraw_clear_mem)>;
    if(raw.unpack_thumb()==LIBRAW_SUCCESS){
        Preview preview(raw.dcraw_make_mem_thumb(),LibRaw::dcraw_clear_mem);
        if(preview&&preview->type==LIBRAW_IMAGE_JPEG&&preview->data_size>0&&preview->data_size<=8*1024*1024)
            return sendBytes(preview->data,preview->data_size);
        if(preview&&preview->type==LIBRAW_IMAGE_BITMAP&&preview->bits==8)return rawBitmap(preview.get());
    }
    raw.imgdata.params.half_size=1;
    raw.imgdata.params.output_bps=8;
    raw.imgdata.params.use_camera_wb=1;
    if(raw.unpack()!=LIBRAW_SUCCESS||raw.dcraw_process()!=LIBRAW_SUCCESS)return false;
    const Preview preview(raw.dcraw_make_mem_image(),LibRaw::dcraw_clear_mem);
    return rawBitmap(preview.get());
}
}

int main(int argc,char** argv)
{
    if(argc!=2||getuid()==0||getuid()!=geteuid()||getgid()!=getegid()||!restrictResources())return 2;
    try{
        auto bytes=readImage(argv[1]);
        return !bytes.empty()&&decodeRaw(bytes)&&std::fflush(stdout)==0?0:3;
    }catch(...){return 3;}
}

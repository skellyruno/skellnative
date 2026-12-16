// Independent binary fixture for the optional editor resource. No DSP or SDK.
#include "VisualLayoutResource.h"
#include <chrono>
#include <cstdio>
#include <vector>
#include <stdexcept>

namespace {
using Bytes=std::vector<unsigned char>;
using namespace forge_visual;
void require(bool ok,const char* message){if(!ok)throw std::runtime_error(message);}
void put(Bytes& b,std::size_t at,std::uint32_t value,unsigned count){
    for(unsigned i=0;i<count;++i)b.at(at+i)=static_cast<unsigned char>(value>>(8*i));
}
void seal(Bytes& b){put(b,b.size()-4,crc32(b.data(),b.size()-4),4);}
struct Fixture {
    std::array<unsigned char,32> fingerprint{};
    std::array<unsigned char,16> product{};
    std::array<std::uint32_t,3> ids{{0,42,0x7fffffffu}};
    Fixture(){fingerprint.fill(0xab);product.fill(0x12);}
    Bytes make() const {
        Bytes b(headerSize+2*recordSize+4,0);
        std::memcpy(b.data(),"SKFGUI01",8);put(b,8,420,2);put(b,10,260,2);put(b,12,2,2);
        std::memcpy(b.data()+16,fingerprint.data(),fingerprint.size());
        std::memcpy(b.data()+48,product.data(),product.size());
        const auto add=[&](std::size_t q,unsigned kind,std::uint32_t id,unsigned x,unsigned y){
            b.at(q)=static_cast<unsigned char>(kind);put(b,q+2,1,2);put(b,q+4,id,4);
            put(b,q+8,x,2);put(b,q+10,y,2);put(b,q+12,100,2);put(b,q+14,100,2);put(b,q+16,'G',2);
        };
        add(headerSize,1,42,20,40);add(headerSize+recordSize,2,0,80,80);seal(b);return b;
    }
    bool decodeBytes(const Bytes& b,Layout& out) const {
        return decode(b.data(),b.size(),fingerprint.data(),product.data(),ids.data(),ids.size(),out);
    }
    ResourceStatus read(const std::filesystem::path& path,Layout& out) const {
        return readResource(path,fingerprint.data(),product.data(),ids.data(),ids.size(),out);
    }
};
struct Directory {
    std::filesystem::path path;
    Directory(){
        const auto tick=std::chrono::steady_clock::now().time_since_epoch().count();
        for(unsigned i=0;i<100;++i){
            auto p=std::filesystem::temp_directory_path()/("skell-visual-test-"+std::to_string(tick)+"-"+std::to_string(i));
            if(std::filesystem::create_directory(p)){path=p;return;}
        }
        throw std::runtime_error("cannot reserve test directory");
    }
    ~Directory(){std::error_code ec;std::filesystem::remove_all(path,ec);}
};
void write(const std::filesystem::path& p,const Bytes& b){
    std::ofstream out(p,std::ios::binary|std::ios::trunc);
    out.write(reinterpret_cast<const char*>(b.data()),static_cast<std::streamsize>(b.size()));
    out.close();require(bool(out),"fixture write");
}
}
int main(){
    try {
        const Fixture f;const auto valid=f.make();Layout out{};out.width=777;
        require(f.decodeBytes(valid,out)&&out.enabled&&out.width==420&&out.height==260&&out.count==2,"valid codec");
        require(hit(out,f.ids.data(),3,100,100)==0,"topmost hit");
        require(hit(out,f.ids.data(),3,419,259)==3,"empty hit");
        require(next(out,f.ids.data(),3,3,true)==1&&next(out,f.ids.data(),3,1,true)==0,"focus order");
        const auto reject=[&](const Bytes& b){Layout sentinel{};sentinel.width=777;require(!f.decodeBytes(b,sentinel)&&!sentinel.enabled&&sentinel.width==777,"invalid codec mutated layout");};
        for(const std::size_t offset: {std::size_t(0),std::size_t(16),std::size_t(48),headerSize,headerSize+1,headerSize+4,headerSize+9}){
            auto b=valid;b.at(offset)=0xff;seal(b);reject(b);
        }
        auto b=valid;b.back()^=1;reject(b);b=valid;b.pop_back();reject(b);
        Directory tmp;const auto resource=tmp.path/"visual.skellui";Layout initial{};initial.width=777;
        require(f.read(resource,initial)==ResourceStatus::absent&&!initial.enabled&&initial.width==777,"missing resource");
        write(resource,valid);require(f.read(resource,initial)==ResourceStatus::loaded&&initial.enabled&&initial.width==420,"valid resource");
        const auto badFile=[&](const Bytes& bytes){write(resource,bytes);Layout sentinel{};sentinel.width=777;require(f.read(resource,sentinel)==ResourceStatus::invalid&&!sentinel.enabled&&sentinel.width==777,"invalid resource mutated layout");};
        badFile(Bytes{});badFile(Bytes(maxBytes+1,0));badFile(b);
        Layout sentinel{};sentinel.width=777;
        require(f.read(tmp.path,sentinel)==ResourceStatus::invalid&&!sentinel.enabled&&sentinel.width==777,"directory resource");
        std::puts("PASS: independent layout codec, hit/focus and transactional resource tests");return 0;
    } catch(const std::exception& e){std::fprintf(stderr,"FAIL: %s\n",e.what());return 1;}
}

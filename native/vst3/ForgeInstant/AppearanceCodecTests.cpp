#include "VisualLayout.h"
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <vector>
#include <string>
#include <algorithm>
#define CHECK(x) do{if(!(x)){std::fprintf(stderr,"FAIL line %d\n",__LINE__);std::abort();}}while(false)
using namespace forge_visual;
using Bytes=std::vector<unsigned char>;
void seal(Bytes& b){auto c=crc32(b.data(),b.size()-4);for(unsigned i=0;i<4;++i)b[b.size()-4+i]=static_cast<unsigned char>(c>>(i*8));}
void fixture(const std::string& path,bool styled,unsigned font,unsigned finish){
    std::ifstream in(path,std::ios::binary);CHECK(bool(in));Bytes raw{std::istreambuf_iterator<char>(in),{}};CHECK(raw.size()>4);const auto n=u32(raw.data());CHECK(n&&n<=24);const auto offset=4+4*n;CHECK(raw.size()>offset+headerSize);std::array<std::uint32_t,24> ids{};for(unsigned j=0;j<n;++j)ids[j]=u32(raw.data()+4+4*j);Bytes b(raw.begin()+offset,raw.end());
    const auto fp=b.data()+16,product=b.data()+48;
    Layout out{};CHECK(decode(b.data(),b.size(),fp,product,ids.data(),n,out));CHECK(out.appearance.enabled==styled&&out.width==800&&out.height==500);CHECK(out.count>0);
    if(styled){
        CHECK(out.appearance.font==font&&out.appearance.finish==finish);
        const auto q=b.data()+b.size()-20;
        for(unsigned i=0;i<4;++i)for(unsigned j=0;j<3;++j)CHECK(out.appearance.colours[i][j]==q[3*i+j]);
        for(unsigned off:{12u,13u,14u,15u}){auto bad=b;bad[bad.size()-20+off]=255;seal(bad);Layout sentinel{};sentinel.width=777;CHECK(!decode(bad.data(),bad.size(),fp,product,ids.data(),n,sentinel)&&sentinel.width==777&&!sentinel.appearance.enabled);}
        auto bad=b;bad[7]='1';seal(bad);CHECK(!decode(bad.data(),bad.size(),fp,product,ids.data(),n,out));
    }
    auto bad=b;bad.pop_back();CHECK(!decode(bad.data(),bad.size(),fp,product,ids.data(),n,out));
    bad=b;bad.back()^=1;CHECK(!decode(bad.data(),bad.size(),fp,product,ids.data(),n,out));
    bad=b;bad[48]^=1;seal(bad);CHECK(!decode(bad.data(),bad.size(),fp,product,ids.data(),n,out));
    for(unsigned i=0;i<out.count;++i){const auto& c=out.items[i];if(c.kind!=Kind::label)CHECK(hit(out,ids.data(),n,c.x+c.w/2,c.y+c.h/2)==parameterIndex(ids.data(),n,c.param));}
}
int main(int argc,char** argv){CHECK(argc==2);const unsigned finishes[]={0,1,2,0,2,0};for(unsigned i=0;i<3;++i){for(unsigned j=0;j<6;++j)fixture(std::string(argv[1])+"/"+std::to_string(i)+"-"+std::to_string(j)+".bin",true,j%3,finishes[j]);fixture(std::string(argv[1])+"/"+std::to_string(i)+"-legacy.bin",false,0,0);}std::puts("PASS: 18 styled and 3 legacy Python-generated resources, identity, geometry, selectors, CRC, reserved bytes, hit tests and transactional rejection");}

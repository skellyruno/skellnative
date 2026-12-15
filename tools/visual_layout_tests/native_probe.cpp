#include "VisualLayout.h"
#include <fstream>
#include <iostream>
#include <iterator>
#include <vector>
#include <string>
int main(int argc,char** argv){
    if(argc!=2)return 2;
    std::ifstream in(argv[1],std::ios::binary);
    std::vector<unsigned char> data((std::istreambuf_iterator<char>(in)),{});
    std::array<unsigned char,32> fp{};fp.fill(0xab);
    std::array<unsigned char,16> uid{0x12,0x34,0x56,0x78,0x12,0x34,0x56,0x78,0x90,0xab,0x12,0x34,0x56,0x78,0x90,0xab};
    const std::uint32_t ids[]={0,42,0x7fffffff};forge_visual::Layout l{};l.width=777;
    if(!forge_visual::decode(data.data(),data.size(),fp.data(),uid.data(),ids,3,l)){
        if(l.width!=777||l.enabled)return 3;
        return 1;
    }
    std::cout<<l.width<<' '<<l.height<<' '<<l.count<<'\n';
    for(unsigned i=0;i<l.count;++i){const auto& c=l.items[i];std::cout<<static_cast<unsigned>(c.kind)<<' '<<c.param<<' '<<c.x<<' '<<c.y<<' '<<c.w<<' '<<c.h;for(auto t:c.text){if(!t)break;std::cout<<' '<<static_cast<unsigned>(t);}std::cout<<'\n';}
    std::cout<<forge_visual::hit(l,ids,3,100,100)<<' '<<forge_visual::hit(l,ids,3,239,159)<<' '<<forge_visual::next(l,ids,3,3,true)<<' '<<forge_visual::next(l,ids,3,1,true)<<'\n';
}

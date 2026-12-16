#include "VisualLayoutResource.h"
#include <iostream>
int main(int argc,char** argv){
    if(argc!=2)return 4;
    std::array<unsigned char,32> fp{};fp.fill(0xab);
    const std::array<unsigned char,16> uid{0x12,0x34,0x56,0x78,0x12,0x34,0x56,0x78,0x90,0xab,0x12,0x34,0x56,0x78,0x90,0xab};
    const std::uint32_t ids[]={0,42,0x7fffffff};
    forge_visual::Layout l{};l.width=777;
    const auto status=forge_visual::readResource(argv[1],fp.data(),uid.data(),ids,3,l);
    if(status==forge_visual::ResourceStatus::loaded)return l.enabled&&l.width==420?0:3;
    if(l.enabled||l.width!=777)return 3;
    return status==forge_visual::ResourceStatus::absent?1:2;
}

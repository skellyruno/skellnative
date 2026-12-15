#include "InteractiveContract.h"
#include <cstdio>
#include <cstdlib>
#include <thread>
#define CHECK(x) do { if(!(x)) {std::fprintf(stderr,"failed %d\n",__LINE__);std::abort();} } while(false)
int main(){
    using namespace forgehost;
    Events<4> list;CHECK(list.add({4,2,.2},8));CHECK(list.add({0,1,.1},8));CHECK(list.add({4,2,.3},8));CHECK(!list.add({9,1,.4},8));CHECK(!list.add({0,1,NAN},8));CHECK(list.add({8,3,1.},8));CHECK(!list.add({0,3,.4},8));
    auto p=list.sort();CHECK(p[0].offset==0&&p[1].value==.2&&p[2].value==.3&&p[3].offset==8);list.clear();CHECK(list.count()==0);
    State<3>::Values v{.1,.5,.9},out{};std::array<unsigned char,32> hash{};hash[0]=42;
    auto bytes=State<3>::encode(v,hash);CHECK(State<3>::decode(bytes,hash,out)&&out==v);bytes[0]^=1;CHECK(!State<3>::decode(bytes,hash,out)&&out==v);
    bytes=State<3>::encode({NAN,0.,0.},hash);CHECK(!State<3>::decode(bytes,hash,out)&&out==v);
    Snapshot<3> snap;snap.publish({0.,0.,0.});std::atomic<bool> done{false};
    std::thread writer([&]{for(int i=0;i<100000;++i){double n=double(i%1000)/1000.;snap.publish({n,n,n});}done.store(true);});
    unsigned coherent=0;std::uint64_t version=0;while(!done.load()){if(snap.read(out,version)){CHECK(out[0]==out[1]&&out[1]==out[2]);++coherent;}}
    writer.join();CHECK(snap.read(out,version)&&out[0]==.999&&out[1]==.999&&out[2]==.999);std::printf("PASS bounded events, state validation, 100000 concurrent publishes (%u coherent reads)\n",coherent);
}

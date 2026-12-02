#include <SkellNative/DualDirectionWeights.h>
#include <iostream>
#include <iomanip>
using namespace skellnative::spatial;
int main(){const DirectionArray geometry{{{0,0,0},{.04,0,0},{0,.04,0},{0,0,.04}}};double hz;DirectionPoint a{},b{};std::cout<<std::setprecision(17);while(std::cin>>hz>>a.x>>a.y>>a.z>>b.x>>b.y>>b.z){const auto w=dualDirectionWeights(geometry,a,b,hz);if(!w.valid)return 1;for(const auto& row:w.weights)for(const auto v:row)std::cout<<v.real()<<' '<<v.imag()<<' ';std::cout<<'\n';}}

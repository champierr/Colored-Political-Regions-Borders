#include "map_data.hpp"
#include <cassert>
#include <iostream>
#include <random>

int main() {
  std::mt19937 rng(1751);
  std::uniform_real_distribution<float> coord(-4000,4000);
  for (size_t count : {1u,2u,371u,641u,1024u,10000u}) {
    std::vector<cprb::Center> input;
    for(size_t i=0;i<count;++i) input.push_back({coord(rng),coord(rng),uint32_t(i+100),uint32_t(rng()&0xffffff)});
    cprb::MapData map;assert(map.update(input));
    assert(map.centers.size()==count && map.nodes.size()==count*2-1);
    assert(!map.update(input));
    auto tex=map.texels();size_t leaves=0;
    for(size_t i=0;i<map.nodes.size();++i) {
      const auto& n=map.nodes[i]; assert(n.escape>i && n.escape<=map.nodes.size());
      if(n.leaf) {
        ++leaves;const auto& c=input[n.center];
        assert(uint32_t(tex[3*i+1][2])+(uint32_t(tex[3*i+1][3])<<16)==c.owner);
        assert(std::lround(tex[3*i+2][0]*255)==((c.rgb>>16)&255));
      }
    }
    assert(leaves==count);
    // Independent exhaustive nearest-two oracle, including points outside the map.
    for(int q=0;q<100;++q) {
      float x=coord(rng)*2,y=coord(rng)*2;
      std::vector<float> distances;
      for(auto c:input) distances.push_back((x-c.x)*(x-c.x)+(y-c.y)*(y-c.y));
      std::sort(distances.begin(),distances.end());
      float a=std::numeric_limits<float>::infinity(),b=a;
      size_t at=0;
      while(at<map.nodes.size()) {
        auto n=map.nodes[at];float dx=std::max({n.minx-x,x-n.maxx,0.f});
        float dy=std::max({n.miny-y,y-n.maxy,0.f});
        if(dx*dx+dy*dy>b) {at=n.escape;continue;}
        if(n.leaf) {float d=dx*dx+dy*dy;if(d<a){b=a;a=d;}else if(d<b)b=d;}
        ++at;
      }
      assert(a==distances[0]);if(count>1)assert(b==distances[1]);
    }
    input.back().owner=0xffffffff;input.back().rgb=0xff0080;
    assert(map.update(input));tex=map.texels();
    bool found=false;
    for(size_t i=0;i<map.nodes.size();++i)if(map.nodes[i].leaf&&map.nodes[i].center==count-1){
      assert(tex[3*i+1][2]==65535 && tex[3*i+1][3]==65535);found=true;
    }
    assert(found);
  }
  cprb::MapData empty;empty.update({});assert(empty.texels().empty());
  std::cout<<"BVH and texture tests passed (up to 10000 centers, full 32-bit owners).\n";
}

#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <numeric>
#include <stdexcept>
#include <vector>

namespace cprb {
struct Center { float x, y; uint32_t owner, rgb; };
struct Node {
  float minx, miny, maxx, maxy;
  size_t escape, center;
  bool leaf;
};
// Preorder BVH with escape links: a pixel needs no stack and never drops a center.
class MapData {
public:
  std::vector<Center> centers;
  std::vector<Node> nodes;
  bool update(const std::vector<Center>& input) {
    bool geometry = input.size() != centers.size();
    for (size_t i=0; !geometry && i<input.size(); ++i)
      geometry = input[i].x != centers[i].x || input[i].y != centers[i].y;
    bool changed = geometry;
    for (size_t i=0; !changed && i<input.size(); ++i)
      changed = input[i].owner != centers[i].owner || input[i].rgb != centers[i].rgb;
    if (!changed) return false;
    centers = input;
    if (geometry) {
      nodes.clear();
      if (!input.empty()) {
        std::vector<size_t> order(input.size());
        std::iota(order.begin(), order.end(), size_t(0));
        build(order, 0, order.size());
      }
    }
    return true;
  }
  std::vector<std::array<float,4>> texels() const {
    // Float addressing must be exact. This is a representation/hardware guard,
    // never truncation: the entire overlay fails visibly in the runtime log.
    if (nodes.size() > (size_t(1)<<24)/3)
      throw std::length_error("Map texture exceeds exact float addressing");
    std::vector<std::array<float,4>> out(nodes.size()*3);
    for (size_t i=0;i<nodes.size();++i) {
      const auto& n=nodes[i];
      out[3*i] = {n.minx,n.miny,n.maxx,n.maxy};
      uint32_t owner=n.leaf?centers[n.center].owner:0;
      out[3*i+1] = {float(n.escape), n.leaf?1.f:0.f,
                    float(owner&65535),float(owner>>16)};
      uint32_t rgb=n.leaf?centers[n.center].rgb:0;
      out[3*i+2] = {float((rgb>>16)&255)/255.f,float((rgb>>8)&255)/255.f,
                    float(rgb&255)/255.f,0.f};
    }
    return out;
  }
private:
  void build(std::vector<size_t>& order,size_t first,size_t last) {
    const auto& c=centers[order[first]];
    Node n{c.x,c.y,c.x,c.y,0,order[first],last-first==1};
    for(size_t j=first+1;j<last;++j) {
      const auto& p=centers[order[j]];
      n.minx=std::min(n.minx,p.x);n.miny=std::min(n.miny,p.y);
      n.maxx=std::max(n.maxx,p.x);n.maxy=std::max(n.maxy,p.y);
    }
    size_t at=nodes.size();nodes.push_back(n);
    if (!n.leaf) {
      bool x=n.maxx-n.minx>=n.maxy-n.miny;
      size_t middle=first+(last-first)/2;
      std::nth_element(order.begin()+first,order.begin()+middle,order.begin()+last,
        [&](size_t a,size_t b) {
          float va=x?centers[a].x:centers[a].y,vb=x?centers[b].x:centers[b].y;
          return va==vb?a<b:va<vb;
        });
      build(order,first,middle);build(order,middle,last);
    }
    nodes[at].escape=nodes.size();
  }
};
}

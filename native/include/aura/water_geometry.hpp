#pragma once
#include <algorithm>
#include <array>
#include <cmath>

namespace aura {
// Original processed water.dat quads are commonly a two-row strip (0,1,2,3),
// not a perimeter ring. The old triangle fan left a gap across those quads.
// Preserve all original vertices and the strip diagonal; also accept valid
// perimeter-ordered quads. Reject degenerate/nonconvex projected boundaries.
template<class Polygon>
std::array<int,6> water_triangle_indices(const Polygon& poly) {
    constexpr std::array<int,6> invalid{-1,-1,-1,-1,-1,-1};
    if(poly.n==3) return {0,1,2,-1,-1,-1};
    if(poly.n!=4) return invalid;
    double x=0,y=0;
    for(int i=0;i<4;++i){
        if(!std::isfinite(poly.x[i])||!std::isfinite(poly.y[i]))return invalid;
        x+=poly.x[i]*.25;y+=poly.y[i]*.25;
    }
    std::array<int,4> order{0,1,2,3};
    std::sort(order.begin(),order.end(),[&](int a,int b){
        return std::atan2(poly.y[a]-y,poly.x[a]-x)<std::atan2(poly.y[b]-y,poly.x[b]-x);
    });
    std::rotate(order.begin(),std::find(order.begin(),order.end(),0),order.end());
    for(int i=0;i<4;++i){
        const int a=order[i],b=order[(i+1)%4],c=order[(i+2)%4];
        const double cross=(poly.x[b]-poly.x[a])*(poly.y[c]-poly.y[b])-
                           (poly.y[b]-poly.y[a])*(poly.x[c]-poly.x[b]);
        if(cross<=1e-8)return invalid;
    }
    if(order==std::array<int,4>{0,1,3,2}||order==std::array<int,4>{0,2,3,1})
        return {0,1,2,1,3,2};
    return {order[0],order[1],order[2],order[0],order[2],order[3]};
}
}

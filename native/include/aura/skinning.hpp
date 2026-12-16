#pragma once
#include "aura/renderware.hpp"
#include <cmath>
#include <stdexcept>

namespace aura {
struct SkinInfluence {
    std::array<std::uint16_t,4> joints{};
    std::array<float,4> weights{};
};
struct SkinBinding {
    std::vector<std::size_t> frames;
    std::vector<rw::Transform> inverse_bind;
    std::vector<SkinInfluence> vertices;
};
inline rw::Transform compose_skin_transform(const rw::Transform& a,const rw::Transform& b) {
    auto basis=a;
    basis[3]={};
    return {rw::transform_point(basis,b[0]),rw::transform_point(basis,b[1]),
            rw::transform_point(basis,b[2]),rw::transform_point(a,b[3])};
}
inline std::vector<rw::Transform> skin_palette(const SkinBinding& skin,
                                               const std::vector<rw::Frame>& posed) {
    if(skin.frames.size()!=skin.inverse_bind.size() || skin.frames.size()>256)
        throw std::runtime_error("Invalid skin palette");
    std::vector<rw::Transform> result;
    for(std::size_t i=0;i<skin.frames.size();++i)
        result.push_back(compose_skin_transform(posed.at(skin.frames[i]).world,skin.inverse_bind[i]));
    return result;
}
// Transform a bind-space normal by the inverse-transpose of the bone basis.
// This keeps lighting correct when an animation or parent frame contains
// non-uniform scale (the common transform-point path is not valid for normals).
inline std::array<double,3> transform_normal(const rw::Transform& t,
                                              const std::array<double,3>& n) {
    const double a=t[0][0], b=t[1][0], c=t[2][0];
    const double d=t[0][1], e=t[1][1], f=t[2][1];
    const double g=t[0][2], h=t[1][2], i=t[2][2];
    const double A=e*i-f*h, B=f*g-d*i, C=d*h-e*g;
    const double D=c*h-b*i, E=a*i-c*g, F=b*g-a*h;
    const double G=b*f-c*e, H=c*d-a*f, I=a*e-b*d;
    const double det=a*A+b*B+c*C;
    if(!std::isfinite(det) || std::abs(det)<=1e-12)
        throw std::runtime_error("Singular skin normal transform");
    // inverse-transpose multiplied by n, expressed in the column-major basis.
    return {(A*n[0]+B*n[1]+C*n[2])/det,
            (D*n[0]+E*n[1]+F*n[2])/det,
            (G*n[0]+H*n[1]+I*n[2])/det};
}

// Palette maps bind mesh coordinates to posed world coordinates.
inline rw::Mesh deform_skin(const rw::Mesh& bind,const SkinBinding& skin,
                            const std::vector<rw::Transform>& palette) {
    if(bind.vertices.size()!=skin.vertices.size() || palette.size()!=skin.frames.size())
        throw std::runtime_error("Invalid skin vertex count or palette");
    auto result=bind;
    for(std::size_t i=0;i<bind.vertices.size();++i) {
        const auto& v=bind.vertices[i];
        const auto& influence=skin.vertices[i];
        std::array<double,3> p{},n{};
        double sum=0;
        for(unsigned j=0;j<4;++j) {
            const double w=influence.weights[j];
            if(!std::isfinite(w)||w<0) throw std::runtime_error("Invalid skin weight");
            if(w==0) continue;
            if(influence.joints[j]>=palette.size())
                throw std::runtime_error("Invalid skin bone index");
            const auto& t=palette.at(influence.joints[j]);
            const auto point=rw::transform_point(t,{v.position[0],v.position[1],v.position[2]});
            const auto normal=bind.has_normals ? transform_normal(t,{v.normal[0],v.normal[1],v.normal[2]}) : std::array<double,3>{};
            for(unsigned k=0;k<3;++k){p[k]+=w*point[k];n[k]+=w*normal[k];}
            sum+=w;
        }
        if(sum<=0) throw std::runtime_error("Unweighted skin vertex");
        const auto length=std::hypot(n[0],n[1],n[2]);
        for(unsigned k=0;k<3;++k) {
            if(!std::isfinite(p[k])||!std::isfinite(n[k])) throw std::runtime_error("Invalid posed vertex");
            result.vertices[i].position[k]=static_cast<float>(p[k]/sum);
            if(bind.has_normals && length>1e-12)
                result.vertices[i].normal[k]=static_cast<float>(n[k]/length);
        }
    }
    return result;
}
}

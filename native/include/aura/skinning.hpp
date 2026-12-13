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
// Palette maps bind mesh coordinates to posed world coordinates.
// Normals assume rigid bone transforms; nonuniform scaling is unsupported.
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
            const auto& t=palette.at(influence.joints[j]);
            const auto point=rw::transform_point(t,{v.position[0],v.position[1],v.position[2]});
            auto basis=t; basis[3]={};
            const auto normal=rw::transform_point(basis,{v.normal[0],v.normal[1],v.normal[2]});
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

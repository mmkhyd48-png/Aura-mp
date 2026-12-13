#pragma once
#include "aura/skinning.hpp"
#include <cstring>
namespace aura {
// Modern non-native RenderWare skin payload. Frame mapping is supplied by
// the caller in palette order; legacy and platform-native layouts are rejected.
inline SkinBinding decode_skin_payload(rw::Bytes bytes,std::size_t vertices,
    std::vector<std::size_t> frames) {
    if(!bytes.data||bytes.size<4||vertices>65536)throw std::runtime_error("Invalid skin payload");
    const unsigned bones=bytes.data[0],used=bytes.data[1],maxWeights=bytes.data[2];
    if(!bones||!used||used>bones||!maxWeights||maxWeights>4||frames.size()!=bones)
        throw std::runtime_error("Unsupported skin header");
    const std::size_t required=4+used+vertices*20+std::size_t(bones)*64;
    if(bytes.size<required)throw std::runtime_error("Truncated skin payload");
    std::array<bool,256> seen{};
    for(unsigned i=0;i<used;++i){
        auto index=bytes.data[4+i];
        if(index>=bones||seen[index])throw std::runtime_error("Invalid used bone list");
        seen[index]=true;
    }
    auto read_float=[&](std::size_t offset){
        std::uint32_t bits=0;
        for(unsigned i=0;i<4;++i)bits|=std::uint32_t(bytes.data[offset+i])<<(8*i);
        float value;std::memcpy(&value,&bits,4);
        if(!std::isfinite(value))throw std::runtime_error("Nonfinite skin value");
        return value;
    };
    SkinBinding result;
    result.frames=std::move(frames);
    result.vertices.resize(vertices);
    const std::size_t indices=4+used,weights=indices+vertices*4;
    for(std::size_t v=0;v<vertices;++v){
        double sum=0;unsigned active=0;
        for(unsigned j=0;j<4;++j){
            auto index=bytes.data[indices+v*4+j];
            auto weight=read_float(weights+v*16+j*4);
            if(weight<0||weight>1||(weight>0&&(index>=bones||!seen[index])))
                throw std::runtime_error("Invalid skin influence");
            result.vertices[v].joints[j]=index;
            result.vertices[v].weights[j]=weight;
            sum+=weight;active+=weight>0;
        }
        if(sum<=0||active>maxWeights)throw std::runtime_error("Invalid skin weights");
    }
    const auto matrices=weights+vertices*16;
    for(unsigned b=0;b<bones;++b){
        rw::Transform matrix{};
        for(unsigned col=0;col<4;++col)
            for(unsigned row=0;row<3;++row)
                matrix[col][row]=read_float(matrices+b*64+col*16+row*4);
        result.inverse_bind.push_back(matrix);
    }
    // Optional trailing split-mesh metadata is not interpreted.
    return result;
}
}

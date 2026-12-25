#include "aura/collision.hpp"
#include "ColBounds.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <stdexcept>

namespace aura {
namespace {
constexpr double cell_size=16;
constexpr double cell_bound=1000000000;
bool cell_coord(double x, std::int32_t& out) {
    const auto c=std::floor(x/cell_size);
    if(!std::isfinite(c)||std::abs(c)>cell_bound)return false;
    out=static_cast<std::int32_t>(c);return true;
}
std::uint64_t cell_key(std::int32_t x,std::int32_t y) {
    return (std::uint64_t(static_cast<std::uint32_t>(x))<<32)|static_cast<std::uint32_t>(y);
}
}
void GroundCollision::rebuild_index() const {
    if(!index_dirty_)return;
    ++index_rebuilds_;
    cells_.clear();broad_.clear();
    std::size_t references=0;
    for(std::size_t i=0;i<faces_.size();++i){
        const auto& p=faces_[i].points;
        std::int32_t x0,x1,y0,y1;
        if(!cell_coord(std::min({p[0][0],p[1][0],p[2][0]}),x0)||
           !cell_coord(std::max({p[0][0],p[1][0],p[2][0]}),x1)||
           !cell_coord(std::min({p[0][1],p[1][1],p[2][1]}),y0)||
           !cell_coord(std::max({p[0][1],p[1][1],p[2][1]}),y1)) {broad_.push_back(i);continue;}
        const auto w=std::int64_t(x1)-x0+1,h=std::int64_t(y1)-y0+1;
        if(w>64||h>64||w*h>64||references+static_cast<std::size_t>(w*h)>2000000){broad_.push_back(i);continue;}
        for(auto x=x0;x<=x1;++x)for(auto y=y0;y<=y1;++y)cells_[cell_key(x,y)].push_back(i);
        references+=static_cast<std::size_t>(w*h);
    }
    index_dirty_=false;
}
bool GroundCollision::append(rw::Bytes col, const WorldObject& object) {
    if (!col.data || !col.size || col.size > 32 * 1024 * 1024) {
        throw std::runtime_error("Invalid COL buffer size");
    }
    std::size_t offset = 0;
    std::unordered_map<std::string, sa::ColModel> models;
    auto key = object.model;
    for (auto& c : key) if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
    while (offset < col.size) {
        const auto* record = col.data + offset;
        if (col.size - offset < 72) throw std::runtime_error("Truncated COL record");
        std::uint32_t size = 0;
        for (unsigned i = 0; i < 4; ++i) size |= std::uint32_t(record[4+i]) << (8*i);
        if (size < 64 || size > col.size - offset - 8) throw std::runtime_error("Invalid COL record length");
        if (std::memcmp(record, "COLL", 4) && std::memcmp(record, "COL2", 4) &&
            std::memcmp(record, "COL3", 4) && std::memcmp(record, "COL4", 4)) {
            throw std::runtime_error("Unknown COL record");
        }
        std::string name;
        for (unsigned i = 8; i < 30 && record[i]; ++i) {
            const auto c = record[i];
            name += static_cast<char>(c >= 'A' && c <= 'Z' ? c + ('a' - 'A') : c);
        }
        if (name == key) {
            if (!models.empty()) throw std::runtime_error("Duplicate COL model");
            if (sa::ParseColModels(record, std::size_t(size) + 8, models) != 1) {
                throw std::runtime_error("Malformed COL model");
            }
        }
        offset += std::size_t(size) + 8;
    }
    const auto found = models.find(key);
    if (found == models.end() || found->second.tris.empty()) return false;

    const auto& model = found->second;
    if (model.tris.size() > 1000000 - faces_.size()) throw std::runtime_error("Collision face budget exceeded");
    std::vector<CollisionFace> placed;
    placed.reserve(model.tris.size());
    for (const auto& triangle : model.tris) {
        CollisionFace face{{}, triangle.material};
        const std::array<unsigned, 3> indices{triangle.a, triangle.b, triangle.c};
        for (unsigned i = 0; i < 3; ++i) {
            const auto vertex = 3 * indices[i];
            if (vertex + 2 >= model.verts.size()) throw std::runtime_error("Invalid COL vertex index");
            face.points[i] = rw::transform_point(object.world,
                {model.verts[vertex], model.verts[vertex + 1], model.verts[vertex + 2]});
        }
        const auto ux=face.points[1][0]-face.points[0][0], uy=face.points[1][1]-face.points[0][1], uz=face.points[1][2]-face.points[0][2];
        const auto vx=face.points[2][0]-face.points[0][0], vy=face.points[2][1]-face.points[0][1], vz=face.points[2][2]-face.points[0][2];
        const auto area=std::hypot(uy*vz-uz*vy, uz*vx-ux*vz, ux*vy-uy*vx);
        if (!std::isfinite(area)) throw std::runtime_error("Non-finite COL triangle");
        if (area <= 1e-10) continue;
        placed.push_back(face);
    }
    faces_.insert(faces_.end(), placed.begin(), placed.end());
    index_dirty_=true;
    return true;
}
void GroundCollision::replace_static(GroundCollision&& replacement) {
    if (!replacement.dynamic_faces_.empty())
        throw std::runtime_error("Expected static collision window");
    faces_ = std::move(replacement.faces_);
    static_sealed_ = !dynamic_faces_.empty();
    if (static_sealed_) static_faces_ = faces_;
    else static_faces_.clear();
    cells_.clear(); broad_.clear(); index_dirty_ = true;
}

void CollisionLibrary::add(rw::Bytes col) {
    constexpr std::size_t max_bytes = 128 * 1024 * 1024;
    if (!col.data || !col.size || col.size > 32 * 1024 * 1024 ||
        col.size > max_bytes - bytes_)
        throw std::runtime_error("Invalid collision archive size");
    std::map<std::string,std::vector<Record>> parsed;
    std::size_t offset = 0;
    while (offset < col.size) {
        const auto* record = col.data + offset;
        const auto remaining = col.size - offset;
        // Loose exports from IMG archives may have zero sector padding.
        if (remaining <= 2047 &&
            std::all_of(record, record + remaining, [](std::uint8_t b){ return b == 0; })) break;
        if (remaining < 72) throw std::runtime_error("Truncated COL record");
        std::uint32_t size = 0;
        for (unsigned i = 0; i < 4; ++i) size |= std::uint32_t(record[4+i]) << (8*i);
        if (size < 64 || size > remaining - 8) throw std::runtime_error("Invalid COL record length");
        const auto length = std::size_t(size) + 8;
        std::unordered_map<std::string,sa::ColBound> bounds;
        if (sa::ParseColBounds(record,length,bounds) != 1 || bounds.size() != 1)
            throw std::runtime_error("Malformed COL bounds");
        const auto& entry = *bounds.begin();
        Record cached;
        cached.bytes.assign(record, record+length);
        cached.center = {entry.second.center[0],entry.second.center[1],entry.second.center[2]};
        cached.radius = entry.second.radius;
        cached.model_id = std::uint16_t(record[30]) | (std::uint16_t(record[31]) << 8);
        if (entry.first.empty() || !std::isfinite(cached.radius) || cached.radius < 0 ||
            !std::all_of(cached.center.begin(),cached.center.end(),[](double v){return std::isfinite(v);}))
            throw std::runtime_error("Invalid collision bounds");
        parsed[entry.first].push_back(std::move(cached));
        offset += length;
    }
    for (auto& entry : parsed) {
        auto& existing = records_[entry.first];
        for (auto& record : entry.second) {
            if (std::any_of(existing.begin(),existing.end(),[&](const Record& old){return old.bytes==record.bytes;})) continue;
            existing.push_back(std::move(record)); ++count_;
        }
    }
    bytes_ += col.size;
}
const std::vector<CollisionLibrary::Record>* CollisionLibrary::find(std::string model) const {
    for (auto& c : model) if (c >= 'A' && c <= 'Z') c += 'a' - 'A';
    const auto it = records_.find(model);
    return it == records_.end() ? nullptr : &it->second;
}
const CollisionLibrary::Record* CollisionLibrary::find_for(const WorldObject& object) const {
    const auto* records = find(object.model);
    if (!records || records->empty()) return nullptr;
    if (records->size()==1) return &records->front();
    // Repacked archives can contain several records with the same name.
    // Choose an unambiguous exact ID; never stack conflicting geometry.
    const Record* match=nullptr;
    for (const auto& record : *records) if (record.model_id==object.id) {
        if (match) return nullptr;
        match=&record;
    }
    return match;
}
GroundCollision CollisionLibrary::build_window(const std::vector<WorldObject>& objects,
    std::array<double,3> center, unsigned interior, double radius) const {
    if (!std::isfinite(radius) || radius <= 0 || interior > 255 ||
        !std::all_of(center.begin(),center.end(),[](double v){return std::isfinite(v);}))
        throw std::runtime_error("Invalid collision window");
    GroundCollision result;
    for (const auto& object : objects) {
        if (object.interior != interior) continue;
        const auto* record = find_for(object);
        if (!record) continue;
        const auto world_center = rw::transform_point(object.world,record->center);
        // Use the COL bounding sphere rather than the placement origin:
        // terrain and bridges can span several hundred metres.
        if (std::hypot(world_center[0]-center[0],world_center[1]-center[1]) <= radius+record->radius)
            result.append({record->bytes.data(),record->bytes.size()},object);
    }
    return result;
}
bool GroundCollision::append_dynamic(std::uint16_t id, rw::Bytes col, const WorldObject& object) {
    if (id == 0 || dynamic_faces_.size() >= 512) return false;
    if (!static_sealed_) { static_faces_ = faces_; static_sealed_ = true; }
    const auto before = faces_.size();
    const bool static_dirty = index_dirty_;
    if (!append(col, object)) return false;
    dynamic_faces_[id] = std::vector<CollisionFace>(faces_.begin()+before, faces_.end());
    faces_.resize(before);
    // Dynamic geometry is kept out of the static spatial index. Moving one
    // synchronized object now replaces only its own face vector; static cells
    // remain valid and do not require a full rebuild.
    index_dirty_ = static_dirty; return true;
}
void GroundCollision::move_dynamic(std::uint16_t id,const std::array<float,3>& from,
                                   const std::array<float,3>& to,double yaw_delta) {
    auto found=dynamic_faces_.find(id);
    if (found==dynamic_faces_.end()) return;
    const double c=std::cos(yaw_delta), s=std::sin(yaw_delta);
    for (auto& face:found->second) for (auto& p:face.points) {
        const double x=p[0]-from[0], y=p[1]-from[1];
        p={to[0]+c*x-s*y,to[1]+s*x+c*y,to[2]+(p[2]-from[2])};
    }
}
void GroundCollision::remove_dynamic(std::uint16_t id) {
    if (!dynamic_faces_.erase(id)) return;
    faces_ = static_faces_;
}
void GroundCollision::clear_dynamic() { if (dynamic_faces_.empty()) return; dynamic_faces_.clear(); faces_=static_faces_; index_dirty_=true; }

std::optional<GroundHit> GroundCollision::trace(double x, double y, double top, double bottom) const {
    if (!std::isfinite(x) || !std::isfinite(y) || !std::isfinite(top) ||
        !std::isfinite(bottom) || bottom > top) throw std::runtime_error("Invalid ground query");
    std::optional<GroundHit> hit;
    rebuild_index();
    auto test=[&](std::size_t index) {
        const auto& face=faces_[index];
        const auto& a = face.points[0];
        const auto& b = face.points[1];
        const auto& c = face.points[2];
        const auto ux = b[0]-a[0], uy = b[1]-a[1], uz = b[2]-a[2];
        const auto vx = c[0]-a[0], vy = c[1]-a[1], vz = c[2]-a[2];
        const auto area = ux*vy-uy*vx;
        if (std::abs(area) < 1e-12) return;
        const auto px = x-a[0], py = y-a[1];
        const auto u = (px*vy-py*vx)/area, v = (ux*py-uy*px)/area;
        if (!(u >= 0 && v >= 0 && u+v <= 1)) return;
        const auto height = a[2]+u*uz+v*vz;
        if (!(height >= bottom && height <= top) || (hit && height <= hit->height)) return;
        std::array<double, 3> normal{uy*vz-uz*vy, uz*vx-ux*vz, area};
        const auto length = std::hypot(normal[0], normal[1], normal[2]);
        if (!std::isfinite(length)) return;
        for (auto& component : normal) component /= area < 0 ? -length : length;
        hit = GroundHit{height, normal, face.material};
    };
    std::int32_t cx,cy;
    if(!cell_coord(x,cx)||!cell_coord(y,cy)){for(std::size_t i=0;i<faces_.size();++i)test(i);}
    else {
        const auto found=cells_.find(cell_key(cx,cy));
        if(found==cells_.end()){for(auto i:broad_)test(i);}
        else {
            const auto& local=found->second;
            auto a=local.begin(),b=broad_.cbegin();
            while(a!=local.end()||b!=broad_.cend()){
                if(b==broad_.cend()||(a!=local.end()&&*a<*b))test(*a++);else test(*b++);
            }
        }
    }
    // Dynamic objects are bounded to 512 instances and queried separately so
    // updates never invalidate/rebuild the static spatial index.
    for (const auto& [id, dynamic] : dynamic_faces_)
        for (std::size_t i=0; i<dynamic.size(); ++i) {
            const auto& face=dynamic[i];
            const auto& a=face.points[0]; const auto& b=face.points[1]; const auto& c=face.points[2];
            const auto ux=b[0]-a[0], uy=b[1]-a[1], uz=b[2]-a[2], vx=c[0]-a[0], vy=c[1]-a[1], vz=c[2]-a[2];
            const auto area=ux*vy-uy*vx; if (std::abs(area)<1e-12) continue;
            const auto px=x-a[0], py=y-a[1], u=(px*vy-py*vx)/area, v=(ux*py-uy*px)/area;
            if (u<0 || v<0 || u+v>1) continue;
            const auto height=a[2]+u*uz+v*vz; if (height<bottom || height>top || (hit && height<=hit->height)) continue;
            std::array<double,3> normal{uy*vz-uz*vy, uz*vx-ux*vz, area}; const auto length=std::hypot(normal[0],normal[1],normal[2]); if (!std::isfinite(length)) continue;
            for (auto& component:normal) component /= area<0 ? -length : length;
            hit=GroundHit{height,normal,face.material};
        }
    return hit;
}
std::array<double, 2> GroundCollision::resolve_horizontal(double x, double y, double z, double radius) const {
    if (!std::isfinite(x)||!std::isfinite(y)||!std::isfinite(z)||!std::isfinite(radius)||radius<=0||radius>2)
        throw std::runtime_error("Invalid horizontal collision query");
    rebuild_index();
    auto result=std::array<double,2>{x,y};
    for (unsigned pass=0; pass<3; ++pass) {
        bool moved=false;
        auto test=[&](const CollisionFace& f) {
            const auto ux=f.points[1][0]-f.points[0][0], uy=f.points[1][1]-f.points[0][1];
            const auto vx=f.points[2][0]-f.points[0][0], vy=f.points[2][1]-f.points[0][1];
            const auto nz=ux*vy-uy*vx;
            const auto nx=(f.points[1][1]-f.points[0][1])*(f.points[2][2]-f.points[0][2])-
                          (f.points[1][2]-f.points[0][2])*(f.points[2][1]-f.points[0][1]);
            const auto ny=(f.points[1][2]-f.points[0][2])*(f.points[2][0]-f.points[0][0])-
                          (f.points[1][0]-f.points[0][0])*(f.points[2][2]-f.points[0][2]);
            if (std::abs(nz)<1e-9 && std::hypot(nx,ny)<1e-9) return;
            const auto minz=std::min({f.points[0][2],f.points[1][2],f.points[2][2]})-0.9;
            const auto maxz=std::max({f.points[0][2],f.points[1][2],f.points[2][2]})+1.8;
            if (z<minz||z>maxz) return;
            const auto minx=std::min({f.points[0][0],f.points[1][0],f.points[2][0]})-radius;
            const auto maxx=std::max({f.points[0][0],f.points[1][0],f.points[2][0]})+radius;
            const auto miny=std::min({f.points[0][1],f.points[1][1],f.points[2][1]})-radius;
            const auto maxy=std::max({f.points[0][1],f.points[1][1],f.points[2][1]})+radius;
            if(result[0]<minx||result[0]>maxx||result[1]<miny||result[1]>maxy)return;
            const auto len=std::hypot(nx,ny); if(len<1e-9)return;
            const auto d=((result[0]-f.points[0][0])*nx+(result[1]-f.points[0][1])*ny)/len;
            if(std::abs(d)>=radius)return;
            const auto side=d>=0?1.0:-1.0;
            result[0]+=side*nx/len*(radius-std::abs(d));
            result[1]+=side*ny/len*(radius-std::abs(d)); moved=true;
        };
        std::int32_t cx,cy;
        if(cell_coord(result[0],cx)&&cell_coord(result[1],cy)) {
            const auto found=cells_.find(cell_key(cx,cy));
            if(found!=cells_.end()) for(auto i:found->second)test(faces_[i]);
            for(auto i:broad_)test(faces_[i]);
        } else for(const auto& f:faces_)test(f);
        for (const auto& [id, dynamic] : dynamic_faces_)
            for (const auto& face : dynamic) test(face);
        if(!moved)break;
    }
    return result;
}
void step_walker(WalkerState& state, const GroundCollision& ground,
                 std::array<double, 2> move, bool jump_pressed, double seconds, double speed, double gravity) {
    if (!std::isfinite(speed) || speed < 0 || speed > 8 ||
        !std::isfinite(seconds) || seconds < 0 || seconds > 0.1 ||
        !std::isfinite(state.vertical_speed) ||
        !std::all_of(state.feet.begin(), state.feet.end(), [](double v){ return std::isfinite(v); }) ||
        !std::all_of(move.begin(), move.end(), [](double v){ return std::isfinite(v) && std::abs(v) <= 1; })) {
        throw std::runtime_error("Invalid walker step");
    }
    if (!seconds) return;
    if (!std::isfinite(gravity) || gravity < 0.1 || gravity > 100.0) throw std::runtime_error("Invalid gravity");
    constexpr double max_step = 0.3;
    const auto magnitude = std::max(1.0, std::hypot(move[0], move[1]));
    const auto steps = static_cast<unsigned>(std::ceil(seconds * 120));
    const auto dt = seconds / steps;
    if (jump_pressed && state.grounded) {
        state.vertical_speed = 4.2;
        state.grounded = false;
    }
    for (unsigned i = 0; i < steps; ++i) {
        auto& feet = state.feet;
        const auto target_x=feet[0] + move[0] * speed * dt / magnitude;
        const auto target_y=feet[1] + move[1] * speed * dt / magnitude;
        const auto resolved=ground.resolve_horizontal(target_x,target_y,feet[2]);
        feet[0]=resolved[0]; feet[1]=resolved[1];
        if (state.grounded) {
            const auto floor = ground.trace(feet[0], feet[1], feet[2] + max_step, feet[2] - max_step);
            if (floor && floor->normal[2] >= 0.65) {
                feet[2] = floor->height;
                state.vertical_speed = 0;
                continue;
            }
            state.grounded = false;
        }
        state.vertical_speed -= gravity * dt;
        const auto next = feet[2] + state.vertical_speed * dt;
        if (state.vertical_speed <= 0) {
            const auto floor = ground.trace(feet[0], feet[1], feet[2], next);
            if (floor && floor->normal[2] >= 0.65) {
                feet[2] = floor->height;
                state.vertical_speed = 0;
                state.grounded = true;
                continue;
            }
        }
        feet[2] = next;
    }
}
}

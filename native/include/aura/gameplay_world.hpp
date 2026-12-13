#pragma once
#include "aura/gameplay.hpp"
#include "aura/character_render.hpp"

namespace aura {
struct GameplayWorldLimits {
    double radius = 150;
    std::size_t objects = 64;
    std::size_t loads = 8;
    std::size_t bytes = 96 * 1024 * 1024;
};

// Owns the placement list and collision snapshot. Archive streams and indexes
// must outlive the session. Call from a single host/render thread.
class GameplayWorld {
public:
    GameplayWorld(std::vector<WorldObject> objects,
                  std::vector<WorldArchiveSource> archives,
                  TextureParents parents, GroundCollision ground,
                  WalkerState spawn, unsigned interior,
                  GameplayWorldLimits limits = {})
        : objects_(std::move(objects)), ground_(std::move(ground)),
          controller_(spawn), window_(std::move(archives), std::move(parents)),
          interior_(interior), limits_(limits) {
        if (objects_.empty() || !limits_.objects || !limits_.loads || !limits_.bytes ||
            !std::isfinite(limits_.radius) || limits_.radius <= 0 ||
            !std::isfinite(spawn.vertical_speed) ||
            !std::all_of(spawn.feet.begin(), spawn.feet.end(),
                         [](double v){ return std::isfinite(v); }))
            throw std::runtime_error("Invalid gameplay world");
        refresh(controller_);
    }

    void update(GameplayInput input, double seconds) {
        auto next = controller_;
        next.update(ground_, input, seconds);
        refresh(next);
        controller_ = next;
    }

    void set_character(rw::Mesh mesh,std::vector<rw::Texture> textures) {
        (void)character_preview(mesh,textures,controller_.walker().feet,controller_.heading(),controller_.camera());
        character_=std::move(mesh); character_textures_=std::move(textures);
    }
    void clear_character() { character_.reset(); character_textures_.clear(); }
    PreviewScene frame() const {
        const auto camera = controller_.camera();
        auto result=window_.prepare_preview(objects_, &camera);
        if(character_) append_character_preview(result,character_preview(*character_,character_textures_,controller_.walker().feet,controller_.heading(),camera));
        return result;
    }
    const WalkerState& walker() const { return controller_.walker(); }
    Locomotion locomotion() const { return controller_.locomotion(); }
    std::size_t resident_count() const { return window_.residents().size(); }
private:
    void refresh(const GameplayController& controller) {
        window_.update(objects_, controller.walker().feet, interior_, limits_.radius,
                       limits_.objects, limits_.loads, limits_.bytes);
    }
    std::vector<WorldObject> objects_;
    GroundCollision ground_;
    GameplayController controller_;
    WorldWindow window_;
    unsigned interior_;
    GameplayWorldLimits limits_;
    std::optional<rw::Mesh> character_;
    std::vector<rw::Texture> character_textures_;
};
}

#include "aura/asset_discovery.hpp"
#include <cassert>
int main(){ const auto error=aura::validate_game_assets("/definitely/missing/aura-assets"); assert(!error.empty()); }

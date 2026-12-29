#include "../platform/ios/render_math.hpp"
#include <limits>
int main() {
    using aura::ios_drawable_resolution;
    const auto landscape = ios_drawable_resolution(1024,768,2,.85);
    if (!landscape || (*landscape)[0] != 1741 || (*landscape)[1] != 1306) return 1;
    // Repeated layout notifications with the same UIKit bounds must be idempotent.
    for (int i=0;i<100;++i)
        if (ios_drawable_resolution(1024,768,2,.85) != landscape) return 2;
    const auto portrait = ios_drawable_resolution(768,1024,2,.85);
    if (!portrait || (*portrait)[0] != (*landscape)[1] || (*portrait)[1] != (*landscape)[0]) return 3;
    const auto low = ios_drawable_resolution(1024,768,2,.65);
    if (!low || (*low)[0] != 1331 || (*low)[1] != 998) return 4;
    const auto high = ios_drawable_resolution(1024,768,2,1);
    if (!high || (*high)[0] != 2048 || (*high)[1] != 1536) return 5;
    if (ios_drawable_resolution(0,768,2,.85) ||
        ios_drawable_resolution(1024,768,2,.49) ||
        ios_drawable_resolution(1024,768,0,.85) ||
        ios_drawable_resolution(std::numeric_limits<double>::quiet_NaN(),768,2,.85))
        return 6;
    return 0;
}

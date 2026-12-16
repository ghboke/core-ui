// Standalone: cl /std:c++17 /EHsc /Isrc/ui test/src/live_resize_test.cpp
#include "live_resize.h"
#include <iostream>

int main() {
    using ui::LiveResizeExtent;
    using ui::SurfaceExtent;
    SurfaceExtent allocated{1366, 768};
    int grows = 0;
    for (int w = 1100; w <= 1800; ++w) {
        const auto next = LiveResizeExtent(allocated, {w, 768});
        if (next.width < w || next.height != 768) return 1;
        if (next.width != allocated.width) ++grows;
        allocated = next;
    }
    if (grows > 5) return 2;
    auto shrink = LiveResizeExtent({3840, 2160}, {800, 600});
    if (shrink.width != 800 || shrink.height != 600) return 3;
    auto corner = LiveResizeExtent({1400, 800}, {1380, 810});
    if (corner.width != 1400 || corner.height != 906) return 4;
    if (LiveResizeExtent({16380, 800}, {16383, 800}).width != 16383) return 5;
    if (LiveResizeExtent({}, {123, 456}).height != 456) return 6;
    std::cout << "live resize extent checks passed\n";
}

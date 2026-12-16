#pragma once

namespace ui {

struct SurfaceExtent {
    int width;
    int height;
};

// For non-scaling HWND flip chains only. Reuse the larger buffer on
// shrink, reserve a small margin on the growing axis. The exact logical
// viewport is still laid out and painted for every submitted frame.
inline SurfaceExtent LiveResizeExtent(SurfaceExtent current, SurfaceExtent client) {
    constexpr int limit = 16384;
    if (current.width <= 0 || current.height <= 0 ||
        client.width <= 0 || client.height <= 0 ||
        client.width > limit || client.height > limit) return client;
    auto reserve = [](int have, int need) {
        if (need <= have) return have;
        return need <= 16384 - 96 ? need + 96 : need;
    };
    SurfaceExtent next{reserve(current.width, client.width),
                       reserve(current.height, client.height)};
    // At most one extra megapixel per buffer (8 MiB for two BGRA buffers).
    // In particular, do not retain a maximized surface on a long shrink.
    if (1LL * next.width * next.height - 1LL * client.width * client.height > 1048576)
        return client;
    return next;
}

} // namespace ui

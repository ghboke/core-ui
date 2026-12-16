#pragma once

#include <dwrite.h>
#include <wrl/client.h>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace ui {

// Owned by one Renderer (and hence one thread). A draw slot only survives
// while it is part of the current frame. Neither positions nor brushes are
// cached: movement, hover, opacity and theme colors remain live.
class TextCache {
    template<typename T> using Ptr = Microsoft::WRL::ComPtr<T>;
    struct Run {
        std::wstring text;
        Ptr<IDWriteTextFormat> format;
        Ptr<IDWriteTextLayout> layout;
        float width, height;
        DWRITE_TEXT_ALIGNMENT align;
        DWRITE_PARAGRAPH_ALIGNMENT vertical;
        bool wrap;
    };
    struct Metric {
        std::wstring text;
        Ptr<IDWriteTextFormat> format;
        float width = 0, value = 0;
        bool height = false;
    };
    static constexpr size_t maxRuns = 320;
    static constexpr size_t maxMetrics = 512;
    static constexpr size_t maxLength = 128;
    std::vector<Run> runs;
    std::vector<Metric> metrics;
    size_t cursor = 0;
    bool pending = false;
public:
    void reset() { runs.clear(); metrics.clear(); cursor = 0; }
    void begin() { cursor = 0; }
    void end() { if (runs.size() > cursor) runs.resize(cursor); }

    // Called once per DrawText, followed by store() on a successful miss.
    IDWriteTextLayout* next(const std::wstring& text, IDWriteTextFormat* fmt,
                            float w, float h, DWRITE_TEXT_ALIGNMENT align,
                            DWRITE_PARAGRAPH_ALIGNMENT vertical, bool wrap) {
        pending = false;
        if (text.size() > maxLength || cursor == maxRuns) return nullptr;
        if (runs.size() == cursor) runs.emplace_back();
        auto& r = runs[cursor++];
        if (r.layout && r.format.Get() == fmt && r.width == w && r.height == h &&
            r.align == align && r.vertical == vertical && r.wrap == wrap &&
            r.text == text) return r.layout.Get();
        pending = true;
        r = {text, fmt, nullptr, w, h, align, vertical, wrap};
        return nullptr;
    }
    void store(IDWriteTextLayout* layout) {
        if (pending && cursor && cursor <= runs.size()) runs[cursor-1].layout = layout;
        pending = false;
    }

    // Direct mapped. Hash collisions are misses, never a source of sizes.
    template<typename F>
    float measure(const std::wstring& text, IDWriteTextFormat* fmt, float width,
                  bool height, F&& compute) {
        if (text.size() > maxLength) return compute();
        if (metrics.empty()) metrics.resize(maxMetrics);
        auto hash = std::hash<std::wstring>{}(text) ^ (reinterpret_cast<uintptr_t>(fmt) >> 4);
        auto& m = metrics[(hash + (height ? 137u : 0u)) % maxMetrics];
        if (m.format.Get() == fmt && m.width == width && m.height == height &&
            m.text == text) return m.value;
        const float result = compute();
        if (result > 0) m = {text, fmt, width, result, height};
        return result;
    }
};
} // namespace ui

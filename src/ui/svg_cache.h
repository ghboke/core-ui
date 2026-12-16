#pragma once

#include "display_list.h"

#include <algorithm>
#include <d2d1_3.h>
#include <string>
#include <vector>
#include <wrl/client.h>

namespace ui {

// Small, single-layer SVGs (e.g. folder and toolbar icons) otherwise require
// a new COM stream and DOM on every replay. Keep only this renderer's live
// documents. Position, transform and opacity are still applied per command.
class SvgReplayCache {
    using Docs = std::vector<Microsoft::WRL::ComPtr<ID2D1SvgDocument>>;
    struct Slot {
        std::string xml;
        float w, h;
        Docs docs;
        bool used;
    };
    std::vector<Slot> slots;
public:
    Docs* lookup(const SvgDocumentRef& ref) {
        if (ref.steps.size() != 1 || ref.viewport_w > 128 || ref.viewport_h > 128)
            return nullptr;
        const auto& item = ref.steps.front();
        if (!item.shadow_xml.empty() || item.xml.size() > 4096 ||
            item.xml.find("href") != std::string::npos) return nullptr;
        for (auto& s : slots) {
            if (s.w == ref.viewport_w && s.h == ref.viewport_h && s.xml == item.xml) {
                s.used = true;
                return &s.docs;
            }
        }
        if (slots.size() >= 80) return nullptr;
        slots.push_back({item.xml, ref.viewport_w, ref.viewport_h, {}, true});
        return &slots.back().docs;
    }
    void end() {
        slots.erase(std::remove_if(slots.begin(), slots.end(),
            [](const Slot& s) { return !s.used; }), slots.end());
        for (auto& s : slots) s.used = false;
    }
    void reset() { slots.clear(); }
};
} // namespace ui

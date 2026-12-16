// Standalone, no window or graphics device required.
#include "text_cache.h"
#include "svg_cache.h"

int main() {
    ui::TextCache text;
    int calls = 0;
    auto compute = [&] { return float(++calls); };
    if (text.measure(L"label", nullptr, 42, true, compute) != 1) return 1;
    if (text.measure(L"label", nullptr, 42, true, compute) != 1) return 2;
    if (text.measure(L"label", nullptr, 43, true, compute) != 2) return 3;
    text.reset();
    if (text.measure(L"label", nullptr, 43, true, compute) != 3) return 4;
    const std::wstring large(129, L'x');
    text.measure(large, nullptr, 43, true, compute);
    text.measure(large, nullptr, 43, true, compute);
    if (calls != 5) return 5;

    ui::SvgReplayCache svg;
    ui::SvgDocumentRef doc;
    doc.viewport_w = doc.viewport_h = 20;
    if (svg.lookup(doc)) return 6;
    doc.steps.emplace_back();
    doc.steps.front().xml = "<svg/>";
    auto* data = svg.lookup(doc);
    if (!data) return 7;
    data->emplace_back();
    svg.end();
    if (svg.lookup(doc)->size() != 1) return 8;
    svg.end();
    svg.end();
    if (!svg.lookup(doc)->empty()) return 9;
    doc.steps.front().xml = "<svg><use href='#icon'/></svg>";
    if (svg.lookup(doc)) return 10;
    return 0;
}

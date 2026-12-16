// cl /std:c++17 /EHsc /Isrc/ui test/src/style_index_test.cpp src/ui/css/{css_parser,selector,value,cascade}.cpp
#include "style_index.h"
#include "css/cascade.h"
#include "css/css_parser.h"

#include <iostream>
#include <stdexcept>

using namespace ui::css;

static void require(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

static size_t check(const std::string& css) {
    auto parsed = ParseStylesheet(css);
    require(parsed.ok && !parsed.stylesheet.rules.empty(), "Failed to load CSS");
    const auto& plain = parsed.stylesheet;
    auto fast = plain;
    fast.index = std::make_shared<StyleIndex>(fast);
    require(!fast.index->affectsChildren({"active"}, {"active"}), "Stable class cascaded");
    const auto vars = CollectRootVars(plain);
    size_t comparisons = 0;
    auto compare = [&](const MatchNode& n) {
        auto a = ComputeStyle(plain, n, {}, vars);
        auto b = ComputeStyle(fast, n, {}, vars);
        require(a.decls.size() == b.decls.size(), "Rule count changed");
        for (const auto& [key, val] : a.decls) {
            const auto& actual = b.decls.at(key);
            require(val.specificity == actual.specificity && val.sourceOrder == actual.sourceOrder &&
                    val.value == actual.value, "Winning declaration changed");
        }
        ++comparisons;
    };
    // Build a matching chain for every selector in the application. Repeat
    // with both static and bound classes and all state bits switched off.
    for (const auto& rule : plain.rules) {
        for (const auto& selector : rule.selectors) {
            std::vector<MatchNode> path(selector.compounds.size());
            for (size_t i = 0; i < path.size(); ++i) {
                auto& n = path[i];
                n.tag = "div";
                n.parent = i ? &path[i - 1] : nullptr;
                for (const auto& p : selector.compounds[i].parts) {
                    switch (p.kind) {
                        case SimpleKind::Tag: n.tag = p.name; break;
                        case SimpleKind::Class:
                            n.classes.push_back(p.name);
                            if (i + 1 < path.size()) {
                                require(fast.index->affectsChildren({}, {p.name}) &&
                                        fast.index->affectsChildren({p.name}, {}),
                                        "Class dependency dropped");
                            }
                            break;
                        case SimpleKind::Id: n.id = p.name; break;
                        case SimpleKind::Attr: n.attrs[p.name] = p.attrValue; break;
                        case SimpleKind::Pseudo: n.stateBits |= PseudoToBit(p.name); break;
                        default: break;
                    }
                }
                for (bool dynamic : {false, true}) {
                    const auto bits = dynamic ? fast.index->states(n.tag, n.id, {}, n.classes)
                                              : fast.index->states(n.tag, n.id, n.classes, {});
                    const auto mask = i + 1 == path.size() ? bits.self : bits.children;
                    require((n.stateBits & mask) == n.stateBits, "State dependency dropped");
                }
            }
            if (path.empty()) continue;
            compare(path.back());
            for (auto& n : path) n.stateBits = 0;
            compare(path.back());
            for (auto& n : path) {
                n.classes.push_back("night");
                n.classes.push_back("chosen");
                n.stateBits = state::Hover | state::Pressed | state::Focus;
            }
            compare(path.back());
        }
    }
    return comparisons;
}

int main() try {
    auto comparisons = check(R"(
        * { color: red; }
        .tool:hover > svg, #save, svg:active { color: green; }
        [data-state=ready]:hover, svg.chosen, .chosen { color: blue; }
        :disabled .icon, #tab:focus svg, .tool:checked { color: yellow; }
        .night .tool:hover .icon, .chosen { color: pink; }
        .night .tool:hover .icon, .chosen { color: gray; }
    )");
    auto small = ParseStylesheet(".entry:hover{color:red;} .tool:hover .glyph{color:green;}");
    StyleIndex index(small.stylesheet);
    require(!index.states("div", "", {"browser"}, {}).children, "Pane must not restyle the list");
    require(!index.states("div", "", {"entry"}, {}).children, "Row needs only its own style");
    require(index.states("div", "", {}, {"tool"}).children & state::Hover, "Missing descendant hover");
    std::cout << comparisons << " cascade comparisons passed\n";
    return 0;
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}

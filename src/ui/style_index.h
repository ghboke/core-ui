#pragma once

// Index of a finished stylesheet. Index by one *required*
// key per compound. False positives go through the original selector matcher;
// discarding an ambiguous selector (or using stale dynamic classes) is unsafe.
#include "css/selector.h"
#include <algorithm>
#include <unordered_map>
#include <unordered_set>

namespace ui::css {
class StyleIndex {
public:
    struct States { uint32_t self = 0, children = 0; };

private:
    struct Bucket {
        States bits;
        std::vector<size_t> rules;
    };
    using Map = std::unordered_map<std::string, Bucket>;
    Bucket any_;
    Map ids_, classes_, tags_;
    std::unordered_set<std::string> ancestorClasses_;

    Bucket& bucket(const CompoundSelector& c) {
        for (auto kind : {SimpleKind::Id, SimpleKind::Class, SimpleKind::Tag}) {
            for (const auto& p : c.parts) {
                if (p.kind != kind) continue;
                if (kind == SimpleKind::Id) return ids_[p.name];
                if (kind == SimpleKind::Class) return classes_[p.name];
                return tags_[p.name];
            }
        }
        return any_;
    }

    template<typename F>
    void visit(const std::string& tag, const std::string& id,
               const std::vector<std::string>& classes, F fn) const {
        fn(any_);
        if (!tag.empty()) {
            auto it = tags_.find(tag);
            if (it != tags_.end()) fn(it->second);
        }
        if (!id.empty()) {
            auto it = ids_.find(id);
            if (it != ids_.end()) fn(it->second);
        }
        for (const auto& name : classes) {
            auto it = classes_.find(name);
            if (it != classes_.end()) fn(it->second);
        }
    }

public:
    explicit StyleIndex(const Stylesheet& sheet) {
        for (size_t i = 0; i < sheet.rules.size(); ++i) {
            for (const auto& sel : sheet.rules[i].selectors) {
                if (sel.compounds.empty()) continue;
                bucket(sel.compounds.back()).rules.push_back(i);
                for (const auto& c : sel.compounds) {
                    uint32_t mask = 0;
                    for (const auto& part : c.parts) {
                        if (part.kind == SimpleKind::Pseudo) mask |= PseudoToBit(part.name);
                        if (part.kind == SimpleKind::Class && &c != &sel.compounds.back())
                            ancestorClasses_.insert(part.name);
                    }
                    if (!mask) continue;
                    auto& bits = bucket(c).bits;
                    // In ".tool:hover .glyph", only a tool needs to propagate
                    // hover. Rows and panes with thousands of children do not.
                    if (&c == &sel.compounds.back()) bits.self |= mask;
                    else bits.children |= mask;
                }
            }
        }
    }

    // A dynamic class used only on the right-hand side can affect its
    // owner, but never the cascade of its children. Compare the symmetric
    // difference: keeping "bigTile" while toggling "chosen" is common.
    bool affectsChildren(const std::vector<std::string>& before,
                         const std::vector<std::string>& after) const {
        const auto changed = [&](const auto& a, const auto& b) {
            for (const auto& name : a) {
                if (std::find(b.begin(), b.end(), name) == b.end() && ancestorClasses_.count(name))
                    return true;
            }
            return false;
        };
        return changed(before, after) || changed(after, before);
    }

    States states(const std::string& tag, const std::string& id,
                  const std::vector<std::string>& classes,
                  const std::vector<std::string>& dynamic) const {
        States out;
        auto add = [&](const Bucket& b) {
            out.self |= b.bits.self;
            out.children |= b.bits.children;
        };
        visit(tag, id, classes, add);
        for (const auto& name : dynamic) {
            auto it = classes_.find(name);
            if (it != classes_.end()) add(it->second);
        }
        return out;
    }

    void candidates(const MatchNode& node, std::vector<size_t>& out) const {
        visit(node.tag, node.id, node.classes, [&](const Bucket& b) {
            out.insert(out.end(), b.rules.begin(), b.rules.end());
        });
        // Grouped selectors may occur under multiple keys. Keep a single
        // copy of each rule in stylesheet order, including specificity ties.
        if (out.size() > 1) {
            std::sort(out.begin(), out.end());
            out.erase(std::unique(out.begin(), out.end()), out.end());
        }
    }
};
} // namespace ui::css

// Link with core-ui. The test uses a hidden window and no input injection.
#include "ui_core.h"
#include <iostream>
#include <string>

int main() {
    if (ui_init() != 0) return 1;
    auto page = ui_page_load_string(R"uix(<window title="Fixture" width="600" height="400" />
<script>
export default {
 data(){return {rows:[], tag:"A"}}
}
</script>
<template>
 <div id="root">
  <div v-for="(r,i) in rows" :key="r.id" class="row"><label>{{r.name}}-{{tag}}-{{i}}</label></div>
 </div>
</template>
<style>
.row {height: 28px;}
.row:hover label {color: red;}
</style>)uix");
    if (!page) return 2;
    auto window = ui_page_prepare_window(page, nullptr);
    if (!window) return 3;
    int result = 0;
    for (int i = 0; i < 40 && !result; ++i) {
        const char* rows = i % 2
            ? R"([{"id":1,"name":"One"},{"id":3,"name":"Three"},{"id":2,"name":"Two"}])"
            : R"([{"id":2,"name":"Second"},{"id":1,"name":"First"}])";
        if (ui_page_set_json(page, "rows", rows) != 0) { result = 4; break; }
        ui_page_set_int(page, "tag", i);
        ui_window_relayout(window);
        auto* raw = ui_debug_dump_tree(window);
        if (!raw) { result = 5; break; }
        const std::string tree(raw);
        ui_debug_free(raw);
        const auto suffix = "-" + std::to_string(i) + "-";
        const auto has = [&](const std::string& name, int row) {
            return tree.find(name + suffix + std::to_string(row)) != std::string::npos;
        };
        if (i % 2) {
            if (!has("One", 0) || !has("Three", 1) || !has("Two", 2)) result = 6;
        } else if (!has("Second", 0) || !has("First", 1) ||
                   tree.find("Three-") != std::string::npos) {
            result = 7;
        }
    }
    ui_window_destroy(window);
    ui_page_destroy(page);
    ui_shutdown();
    if (!result) std::cout << "40 keyed row updates passed\n";
    return result;
}

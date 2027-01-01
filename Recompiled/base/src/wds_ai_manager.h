#pragma once

#include <vector.hpp>

struct path_graph;
struct resource_key;

struct wds_ai_manager {
    _std::vector<path_graph *> path_graph_list;

    wds_ai_manager();

    path_graph *get_path_graph(const resource_key &id);

    void add_path_graph(path_graph *pg);
};

#pragma once

#include <vector.hpp>

struct astar_node;

class astar_priority_queue {
    _std::vector<astar_node *> heap;

public:
    astar_priority_queue();

    void clear()
    {
        this->heap.clear();
    }

    bool empty() const
    {
        return this->heap.empty();
    }
};

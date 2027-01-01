#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>

// Cars as turned rectangles on the ground, and a grid to find the ones nearby. Knows nothing about the game.
namespace car_boxes {

enum kind_t : uint8_t { REAL, DISTANT, PARKED };

struct box_t {
    float x = 0;
    float y = 0;
    float z = 0;
    float fx = 0;  // forward, length 1
    float fz = 1;
    float half_length = 2.3f;
    float half_width = 0.95f;
    kind_t kind = REAL;
    bool still = false;  // parked, will not go away
    bool loose = false;  // lifted, thrown or turned over
    int index = 0;
    uint32_t id = 0;     // 0: nobody. The lower one goes first where two ways cross
};

// How far two cars are inside each other, negative: gap between them (never larger than the real one)
inline float depth(const box_t &a, const box_t &b, float along = 0.0f, float side = 0.0f)
{
    if (std::fabs(a.y - b.y) > 3.0f) {
        return -100.0f;
    }
    const float dx = b.x - a.x;
    const float dz = b.z - a.z;
    const float al = a.half_length + along;
    const float aw = a.half_width + side;
    const float c = std::fabs(a.fx * b.fx + a.fz * b.fz);
    const float s = std::fabs(a.fx * b.fz - a.fz * b.fx);
    const float on_a = al + b.half_length * c + b.half_width * s - std::fabs(dx * a.fx + dz * a.fz);
    const float beside_a = aw + b.half_length * s + b.half_width * c - std::fabs(dx * a.fz - dz * a.fx);
    const float on_b = b.half_length + al * c + aw * s - std::fabs(dx * b.fx + dz * b.fz);
    const float beside_b = b.half_width + al * s + aw * c - std::fabs(dx * b.fz - dz * b.fx);
    return std::min({on_a, beside_a, on_b, beside_b});
}

struct ahead_t {
    bool inside = false;     // in the way of the first car
    float room = 1.0e6f;     // free metres in front of its bumper
    bool mutual = false;     // each has the other one in front: crossing or merging ways, not a queue
    float direction = 1.0f;  // cosine between both
};

inline ahead_t look_ahead(const box_t &me, const box_t &other, float side)
{
    ahead_t result;
    if (std::fabs(me.y - other.y) > 3.0f) {
        return result;
    }
    const float dx = other.x - me.x;
    const float dz = other.z - me.z;
    const float along = dx * me.fx + dz * me.fz;
    if (along <= 0.0f) {
        return result;
    }
    const float cosine = me.fx * other.fx + me.fz * other.fz;
    const float c = std::fabs(cosine);
    const float s = std::fabs(me.fx * other.fz - me.fz * other.fx);
    const float beside = std::fabs(dx * me.fz - dz * me.fx);
    result.direction = cosine;
    result.inside = beside < me.half_width + side + other.half_length * s + other.half_width * c;
    result.room = along - me.half_length - other.half_length * c - other.half_width * s;
    result.mutual = -(dx * other.fx + dz * other.fz) > 0.0f;
    return result;
}

template <int Buckets>
class grid_t {
public:
    grid_t()
    {
        clear();
    }

    void clear()
    {
        m_entries.clear();
        std::fill(m_heads.begin(), m_heads.end(), -1);
    }

    void add(const box_t &box)
    {
        const int cx = cell(box.x);
        const int cz = cell(box.z);
        int &head = m_heads[bucket(cx, cz)];
        m_entries.push_back({box, cx, cz, head});
        head = static_cast<int>(m_entries.size()) - 1;
    }

    size_t size() const
    {
        return m_entries.size();
    }

    const box_t &operator[](size_t i) const
    {
        return m_entries[i].box;
    }

    // Every box whose middle may be within the radius. func returns false to stop.
    template <typename Func>
    void around(float x, float z, float radius, Func func) const
    {
        for (int cx = cell(x - radius); cx <= cell(x + radius); ++cx) {
            for (int cz = cell(z - radius); cz <= cell(z + radius); ++cz) {
                for (int i = m_heads[bucket(cx, cz)]; i >= 0; i = m_entries[static_cast<size_t>(i)].next) {
                    const auto &entry = m_entries[static_cast<size_t>(i)];
                    if (entry.cx == cx && entry.cz == cz && !func(entry.box)) {
                        return;
                    }
                }
            }
        }
    }

private:
    struct entry_t {
        box_t box;
        int cx;
        int cz;
        int next;
    };

    static int cell(float v)
    {
        return static_cast<int>(std::floor(v / 16.0f));
    }

    static size_t bucket(int cx, int cz)
    {
        return (static_cast<uint32_t>(cx) * 73856093u ^ static_cast<uint32_t>(cz) * 19349663u) %
               static_cast<uint32_t>(Buckets);
    }

    std::vector<entry_t> m_entries;
    std::vector<int> m_heads = std::vector<int>(Buckets, -1);
};

}  // namespace car_boxes

#include "carnage_pack.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <iterator>
#include <vector>

namespace {

constexpr uint32_t FOURCC_DDS = 0x20534444;
constexpr size_t DDS_HEADER = 128;

constexpr uint32_t PCM_MAGIC = 0x204D4350;
constexpr uint32_t PCM_VERSION = 0x601;
constexpr uint32_t PCM_MATERIAL = 1;
constexpr uint32_t PCM_MESH = 2;

constexpr uint32_t RESOURCE_ALS = 3;
constexpr uint32_t RESOURCE_ENTITY = 4;
constexpr uint32_t RESOURCE_TEXTURE = 6;
constexpr uint32_t RESOURCE_IFL = 8;
constexpr uint32_t RESOURCE_SCRIPT = 15;

constexpr uint32_t VENOM_BONES = 60;
constexpr uint32_t CARNAGE_BONES = 48;
constexpr size_t MATRIX = 64;

uint32_t get(const uint8_t *data, size_t offset)
{
    uint32_t value;
    std::memcpy(&value, data + offset, 4);
    return value;
}

void put(uint8_t *data, size_t offset, uint32_t value)
{
    std::memcpy(data + offset, &value, 4);
}

float get_float(const uint8_t *data, size_t offset)
{
    float value;
    std::memcpy(&value, data + offset, 4);
    return value;
}

void put_float(uint8_t *data, size_t offset, float value)
{
    std::memcpy(data + offset, &value, 4);
}

// Same as string_hash of the game.
constexpr uint32_t hash_of(const char *text)
{
    uint32_t result = 0;
    for (; *text != '\0'; ++text) {
        const char c = *text;
        result = result * 33 + static_cast<uint8_t>(c >= 'A' && c <= 'Z' ? c + 32 : c);
    }
    return result;
}

// ---------------------------------------------------------------------------------------------
// Directory of a pack

struct entry {
    size_t at;  // position of the entry itself
    uint32_t hash;
    uint32_t type;
    size_t offset;  // of the data, from the start of the file
    size_t size;
};

struct directory {
    enum list { TEXTURES = 2, MESH_FILES, MESHES, MORPH_FILES, MORPHS, MATERIAL_FILES, MATERIALS, ANIM_FILES, ANIMS,
                SCENE_ANIMS, SKELETONS, LIST_COUNT };

    size_t base = 0;
    std::vector<entry> resources;
    std::array<std::vector<entry>, LIST_COUNT> lists;

    // `size` bytes of the start of the file are available, `total` is the size of the whole file.
    bool read(const uint8_t *data, size_t size, size_t total)
    {
        if (size < 0x30) {
            return false;
        }

        const size_t start = get(data, 0x18);
        this->base = get(data, 0x1C);
        constexpr size_t HEAD = 0x10 + 0x2BC;
        if (start > size || start + HEAD > size || this->base > size || start >= this->base) {
            return false;
        }

        const size_t head = start + 0x10;
        const auto align = [start](size_t p, size_t n) { return start + ((p - start + n - 1) & ~(n - 1)); };
        const auto count = [data, head](size_t i) -> size_t { return get(data, head + i * 8 + 4) & 0xFFFF; };

        size_t p = align(head + 0x2BC, 8) + count(0) * 4;
        p = align(p, 8);
        for (size_t i = 0; i < count(1); ++i, p += 16) {
            if (p + 16 > this->base) {
                return false;
            }
            const entry e{p, get(data, p), get(data, p + 4), this->base + get(data, p + 8), get(data, p + 12)};
            if (e.offset > total || e.size > total - e.offset) {
                return false;
            }
            this->resources.push_back(e);
        }

        for (size_t v = TEXTURES; v < LIST_COUNT; ++v) {
            p = align(p, 8);
            for (size_t i = 0; i < count(v); ++i, p += 12) {
                if (p + 12 > this->base) {
                    return false;
                }
                const uint32_t info = get(data, p + 4);
                const entry e{p, get(data, p), info & 0xFF, this->base + get(data, p + 8), info >> 8};
                if (e.offset > total || e.size > total - e.offset) {
                    return false;
                }
                this->lists[v].push_back(e);
            }
        }

        return true;
    }

    const entry *resource(uint32_t hash, uint32_t type) const
    {
        for (const auto &e : this->resources) {
            if (e.hash == hash && e.type == type) {
                return &e;
            }
        }
        return nullptr;
    }

    const entry *find(list which, uint32_t hash) const
    {
        for (const auto &e : this->lists[which]) {
            if (e.hash == hash) {
                return &e;
            }
        }
        return nullptr;
    }

    // Writes changed entries back; the game searches them binary, so they are sorted again.
    void write(uint8_t *data) const
    {
        const auto store = [data](const std::vector<entry> &entries, size_t entry_size, size_t base_offset) {
            auto sorted = entries;
            std::stable_sort(sorted.begin(), sorted.end(), [entry_size](const entry &a, const entry &b) {
                if (entry_size == 16 && a.type != b.type) {
                    return a.type < b.type;
                }
                return a.hash < b.hash;
            });
            for (size_t i = 0; i < sorted.size(); ++i) {
                const size_t at = entries[i].at;
                const auto &e = sorted[i];
                put(data, at, e.hash);
                put(data, at + 8, static_cast<uint32_t>(e.offset - base_offset));
                if (entry_size == 16) {
                    put(data, at + 4, e.type);
                    put(data, at + 12, static_cast<uint32_t>(e.size));
                } else {
                    put(data, at + 4, e.type | static_cast<uint32_t>(e.size) << 8);
                }
            }
        };

        store(this->resources, 16, this->base);
        for (const auto which : {TEXTURES, MESHES, MATERIALS}) {
            store(this->lists[which], 12, this->base);
        }
    }
};

struct file_reader {
    FILE *file;
    size_t size = 0;

    explicit file_reader(const std::string &path) : file(std::fopen(path.c_str(), "rb"))
    {
        if (this->file != nullptr && std::fseek(this->file, 0, SEEK_END) == 0) {
            const long end = std::ftell(this->file);
            this->size = end > 0 ? static_cast<size_t>(end) : 0;
        }
    }

    file_reader(const file_reader &) = delete;
    file_reader &operator=(const file_reader &) = delete;

    ~file_reader()
    {
        if (this->file != nullptr) {
            std::fclose(this->file);
        }
    }

    bool read(size_t offset, size_t count, std::vector<uint8_t> &out)
    {
        if (this->file == nullptr || offset > this->size || count > this->size - offset) {
            return false;
        }
        out.resize(count);
        return std::fseek(this->file, static_cast<long>(offset), SEEK_SET) == 0 &&
               std::fread(out.data(), 1, count, this->file) == count;
    }

    bool read_directory(directory &out)
    {
        std::vector<uint8_t> head;
        if (!this->read(0, 0x30, head)) {
            return false;
        }
        const size_t base = get(head.data(), 0x1C);
        return base >= 0x30 && base < 0x100000 && this->read(0, base, head) &&
               out.read(head.data(), head.size(), this->size);
    }
};

// ---------------------------------------------------------------------------------------------
// Mesh: Carnage's surface is moved into Venom's bind pose, so Venom's skeleton and animations fit

struct bone_fit {
    uint8_t target;  // bone of Venom
    bool world;      // scaled along the world axes (torso, head) or along the bone (limbs)
    float scale[3];
};

constexpr float FINGER[3] = {1.8f, 1.7f, 1.7f};

// The bones of Carnage in the order of its mesh.
constexpr bone_fit FIT[CARNAGE_BONES] = {
    {0, true, {1.75f, 1.7f, 1.7f}},      // PELVIS
    {1, true, {1.8f, 1.72f, 1.7f}},      // SPINE
    {2, true, {1.95f, 2.0f, 1.75f}},     // SPINE1
    {3, true, {2.15f, 1.9f, 1.8f}},      // SPINE2
    {4, true, {1.75f, 1.7f, 1.7f}},      // NECK
    {5, true, {1.7f, 1.7f, 1.7f}},       // NECK1
    {6, true, {1.7f, 1.7f, 1.7f}},       // HEAD
    {6, true, {1.7f, 1.7f, 1.7f}},       // PONYTAIL1 (lower jaw), moves with the head
    {8, false, {1.8f, 2.0f, 1.9f}},      // L CLAVICLE
    {9, false, {2.36f, 1.95f, 1.95f}},   // UPPERARM
    {10, false, {1.86f, 1.9f, 1.9f}},    // FOREARM
    {11, false, {2.0f, 1.85f, 1.85f}},   // HAND
    {12, false, {FINGER[0], FINGER[1], FINGER[2]}},
    {13, false, {FINGER[0], FINGER[1], FINGER[2]}},
    {14, false, {FINGER[0], FINGER[1], FINGER[2]}},
    {15, false, {FINGER[0], FINGER[1], FINGER[2]}},
    {16, false, {FINGER[0], FINGER[1], FINGER[2]}},
    {17, false, {FINGER[0], FINGER[1], FINGER[2]}},
    {18, false, {FINGER[0], FINGER[1], FINGER[2]}},
    {19, false, {FINGER[0], FINGER[1], FINGER[2]}},
    {20, false, {FINGER[0], FINGER[1], FINGER[2]}},
    {27, false, {1.8f, 1.8f, 1.8f}},     // PROP HAND
    {28, false, {1.86f, 1.9f, 1.9f}},    // FORETWIST
    {29, false, {1.86f, 1.9f, 1.9f}},    // FORETWIST1
    {30, false, {1.8f, 2.0f, 1.9f}},     // R CLAVICLE
    {31, false, {2.36f, 1.95f, 1.95f}},
    {32, false, {1.86f, 1.9f, 1.9f}},
    {33, false, {2.0f, 1.85f, 1.85f}},
    {34, false, {FINGER[0], FINGER[1], FINGER[2]}},
    {35, false, {FINGER[0], FINGER[1], FINGER[2]}},
    {36, false, {FINGER[0], FINGER[1], FINGER[2]}},
    {37, false, {FINGER[0], FINGER[1], FINGER[2]}},
    {38, false, {FINGER[0], FINGER[1], FINGER[2]}},
    {39, false, {FINGER[0], FINGER[1], FINGER[2]}},
    {40, false, {FINGER[0], FINGER[1], FINGER[2]}},
    {41, false, {FINGER[0], FINGER[1], FINGER[2]}},
    {42, false, {FINGER[0], FINGER[1], FINGER[2]}},
    {49, false, {1.8f, 1.8f, 1.8f}},
    {50, false, {1.86f, 1.9f, 1.9f}},
    {51, false, {1.86f, 1.9f, 1.9f}},
    {52, false, {1.53f, 1.7f, 1.7f}},    // L THIGH
    {53, false, {1.6f, 1.65f, 1.65f}},   // CALF
    {54, false, {1.65f, 1.65f, 1.65f}},  // FOOT
    {55, false, {1.65f, 1.65f, 1.65f}},  // TOE0
    {56, false, {1.53f, 1.7f, 1.7f}},    // R THIGH
    {57, false, {1.6f, 1.65f, 1.65f}},
    {58, false, {1.65f, 1.65f, 1.65f}},
    {59, false, {1.65f, 1.65f, 1.65f}},
};
constexpr uint32_t PONYTAIL = 7;
constexpr uint32_t HEAD = 6;

struct bone_transform {
    float axes[3][3];  // row vectors: v' = (v - from) * axes + to
    float normals[3][3];
    float from[3];
    float to[3];
};

void cross(const float *a, const float *b, float *out)
{
    out[0] = a[1] * b[2] - a[2] * b[1];
    out[1] = a[2] * b[0] - a[0] * b[2];
    out[2] = a[0] * b[1] - a[1] * b[0];
}

std::array<bone_transform, CARNAGE_BONES> make_transforms(const uint8_t *carnage_bones, const uint8_t *venom_bones)
{
    const auto cell = [](const uint8_t *bones, size_t bone, size_t row, size_t column) {
        return get_float(bones, bone * MATRIX + (row * 4 + column) * 4);
    };

    std::array<bone_transform, CARNAGE_BONES> result{};
    for (size_t i = 0; i < CARNAGE_BONES; ++i) {
        const auto &fit = FIT[i];
        auto &t = result[i];
        for (size_t r = 0; r < 3; ++r) {
            for (size_t c = 0; c < 3; ++c) {
                if (fit.world) {
                    t.axes[r][c] = r == c ? fit.scale[r] : 0.0f;
                    continue;
                }
                for (size_t k = 0; k < 3; ++k) {
                    t.axes[r][c] +=
                        cell(carnage_bones, i, k, r) * fit.scale[k] * cell(venom_bones, fit.target, k, c);
                }
            }
        }

        // Inverse transpose without the common factor, the result is normalized anyway. A mirroring does not occur.
        cross(t.axes[1], t.axes[2], t.normals[0]);
        cross(t.axes[2], t.axes[0], t.normals[1]);
        cross(t.axes[0], t.axes[1], t.normals[2]);
        const float det = t.axes[0][0] * t.normals[0][0] + t.axes[0][1] * t.normals[0][1] + t.axes[0][2] * t.normals[0][2];
        for (auto &row : t.normals) {
            for (auto &value : row) {
                value /= det;
            }
        }

        for (size_t c = 0; c < 3; ++c) {
            t.from[c] = cell(carnage_bones, i == PONYTAIL ? HEAD : i, 3, c);
            t.to[c] = cell(venom_bones, fit.target, 3, c);
        }
    }
    return result;
}

struct bounds {
    float low[3]{1e9f, 1e9f, 1e9f};
    float high[3]{-1e9f, -1e9f, -1e9f};

    void add(const float *p)
    {
        for (size_t i = 0; i < 3; ++i) {
            this->low[i] = std::min(this->low[i], p[i]);
            this->high[i] = std::max(this->high[i], p[i]);
        }
    }

    // center (4 floats) and radius
    void store(uint8_t *data, size_t offset) const
    {
        float square = 0;
        for (size_t i = 0; i < 3; ++i) {
            const float half = (this->high[i] - this->low[i]) * 0.5f;
            square += half * half;
            put_float(data, offset + i * 4, this->low[i] + half);
        }
        put_float(data, offset + 12, 1.0f);
        put_float(data, offset + 16, std::sqrt(square));
    }
};

struct mesh_view {
    size_t record = 0;  // first mesh
    std::vector<std::pair<uint32_t, size_t>> materials;

    bool read(const std::vector<uint8_t> &file, uint32_t bones)
    {
        const auto *data = file.data();
        if (file.size() < 0x1000 || get(data, 0) != PCM_MAGIC || get(data, 4) != PCM_VERSION || get(data, 0xC) != 0x20) {
            return false;
        }

        for (size_t i = 0; i < std::min<uint32_t>(get(data, 8), 32); ++i) {
            const size_t at = 0x20 + i * 12;
            const uint32_t type = get(data, at) >> 24;
            const size_t offset = get(data, at + 4);
            const size_t name = get(data, at + 8);
            if (offset + 0x60 > file.size() || name + 32 > file.size()) {
                return false;
            }
            if (type == PCM_MATERIAL) {
                this->materials.emplace_back(get(data, name), offset);
            } else if (type == PCM_MESH && this->record == 0) {
                this->record = offset;
            }
        }

        return this->record != 0 && get(data, this->record + 0x10) == bones &&
               get(data, this->record + 0x14) + bones * MATRIX <= file.size() &&
               get(data, this->record + 0xC) + get(data, this->record + 8) * 8 <= file.size();
    }
};

// Vertex: position 3, normal 3, texture 2, bones 4 (index into the list of the section), weights 4
constexpr size_t VERTEX = 64;

bool fit_mesh(std::vector<uint8_t> &file, const mesh_view &mesh, const uint8_t *venom_bones)
{
    auto *data = file.data();
    const auto transforms = make_transforms(data + get(data, mesh.record + 0x14), venom_bones);

    bounds all;
    const uint32_t sections = get(data, mesh.record + 8);
    for (uint32_t s = 0; s < sections; ++s) {
        const size_t section = get(data, get(data, mesh.record + 0xC) + s * 8 + 4);
        if (section + 0x60 > file.size()) {
            return false;
        }

        const uint32_t palette_size = get(data, section + 8);
        const size_t palette = get(data, section + 0xC);
        const size_t count = get(data, section + 0x38);
        const size_t vertices = get(data, section + 0x3C);
        if (palette + palette_size * 2 > file.size() || get(data, section + 0x48) != VERTEX ||
            get(data, section + 0x40) != count * VERTEX || vertices + count * VERTEX > file.size()) {
            return false;
        }

        std::vector<uint16_t> bones(palette_size);
        std::memcpy(bones.data(), data + palette, palette_size * 2);

        bounds box;
        for (size_t i = 0; i < count; ++i) {
            auto *vertex = data + vertices + i * VERTEX;
            float position[3]{};
            float normal[3]{};
            float total = 0;
            for (size_t k = 0; k < 4; ++k) {
                const float index = get_float(vertex, 32 + k * 4);
                const float weight = get_float(vertex, 48 + k * 4);
                if (weight <= 0.0f || index < 0.0f) {
                    continue;
                }
                const auto slot = static_cast<size_t>(index + 0.5f);
                if (slot >= bones.size() || bones[slot] >= CARNAGE_BONES) {
                    return false;
                }

                const auto &t = transforms[bones[slot]];
                for (size_t c = 0; c < 3; ++c) {
                    float p = t.to[c];
                    float n = 0;
                    for (size_t r = 0; r < 3; ++r) {
                        p += (get_float(vertex, r * 4) - t.from[r]) * t.axes[r][c];
                        n += get_float(vertex, 12 + r * 4) * t.normals[r][c];
                    }
                    position[c] += weight * p;
                    normal[c] += weight * n;
                }
                total += weight;
            }

            const float length = std::sqrt(normal[0] * normal[0] + normal[1] * normal[1] + normal[2] * normal[2]);
            if (total <= 0.0f || length <= 0.0f) {
                return false;
            }
            for (size_t c = 0; c < 3; ++c) {
                position[c] /= total;
                put_float(vertex, c * 4, position[c]);
                put_float(vertex, 12 + c * 4, normal[c] / length);
            }
            box.add(position);
        }

        for (auto &bone : bones) {
            bone = FIT[bone].target;
        }
        std::memcpy(data + palette, bones.data(), palette_size * 2);
        box.store(data, section + 0x10);
        all.add(box.low);
        all.add(box.high);
    }

    all.store(data, mesh.record + 0x20);
    return true;
}

// Carnage's mesh file with Venom's bones and Venom's mesh name.
const char *build_mesh(const std::vector<uint8_t> &venom, std::vector<uint8_t> &carnage, mesh_view &result)
{
    mesh_view old;
    if (!old.read(venom, VENOM_BONES) || !result.read(carnage, CARNAGE_BONES)) {
        return "mesh format";
    }
    if (old.materials.size() < result.materials.size()) {
        return "materials";
    }

    const auto *venom_bones = venom.data() + get(venom.data(), old.record + 0x14);
    if (!fit_mesh(carnage, result, venom_bones)) {
        return "mesh data";
    }

    const size_t bones = (carnage.size() + 15) & ~size_t{15};
    if (bones + VENOM_BONES * MATRIX > venom.size()) {
        return "mesh size";
    }
    carnage.resize(venom.size());
    std::memcpy(carnage.data() + bones, venom_bones, VENOM_BONES * MATRIX);
    put(carnage.data(), result.record + 0x10, VENOM_BONES);
    put(carnage.data(), result.record + 0x14, static_cast<uint32_t>(bones));
    std::memcpy(carnage.data() + get(carnage.data(), result.record), venom.data() + get(venom.data(), old.record), 32);
    return nullptr;
}

// ---------------------------------------------------------------------------------------------
// Textures

struct change_entry {
    const void *data;
    carnage_pack::texture_change change;
};
std::array<change_entry, 3> g_changes{};

uint16_t red_color(uint16_t color)
{
    const int r = (color >> 11) * 255 / 31;
    const int g = (color >> 5 & 63) * 255 / 63;
    const int b = (color & 31) * 255 / 31;
    // Venom's tentacles are dark violet: use the brightness for red, keep a little in the shadows for black lines.
    const int light = std::min(255, (r * 3 + g * 4 + b * 3) / 5);
    const int red = std::min(255, light * 5 / 4);
    const int rest = light / 8;
    return static_cast<uint16_t>((red * 31 / 255) << 11 | (rest * 63 / 255) << 5 | (rest * 31 / 255));
}

struct texture_source {
    const char *name;
    std::vector<uint8_t> data{};
};

bool load_texture(file_reader &file, const directory &dir, texture_source &texture)
{
    const auto *e = dir.resource(hash_of(texture.name), RESOURCE_TEXTURE);
    return e != nullptr && file.read(e->offset, e->size, texture.data) && texture.data.size() > DDS_HEADER &&
           get(texture.data.data(), 0) == FOURCC_DDS;
}

bool is_eye(uint32_t hash)
{
    static const auto hashes = []() {
        std::vector<uint32_t> result;
        for (int i = 0; i < 100; ++i) {
            char name[24];
            std::snprintf(name, sizeof(name), "venom_eye_%02d", i);
            result.push_back(hash_of(name));
        }
        return result;
    }();
    return std::find(hashes.begin(), hashes.end(), hash) != hashes.end();
}

// ---------------------------------------------------------------------------------------------
// Attack animations of Carnage in the place of Venom's. Name and position stay, so that animation tables, moves and the
// directory of the pack stay valid; bone lengths are adapted while playing (carnage_retarget.h).

// Header of an animation, all offsets are relative to it
constexpr size_t ANIM_NEXT = 0x04;
constexpr size_t ANIM_NAME = 0x08;
constexpr size_t ANIM_NAME_SIZE = 0x20;
constexpr size_t ANIM_SKELETON = 0x28;
constexpr size_t ANIM_COMPONENT_DATA = 0x44;
constexpr size_t ANIM_FRAMES = 0x50;
constexpr size_t ANIM_HEADER = 0x60;

// Data of the root: total movement, number of signals, then the signals sorted by frame
constexpr size_t ROOT_COMPONENT = 4;
constexpr size_t ROOT_MOVEMENT = 0x10;
constexpr size_t ROOT_SIGNAL_COUNT = 0x20;
constexpr size_t ROOT_SIGNALS = 0x30;

// Venom's legs are longer by this factor, so are his steps
constexpr float STEP = 1.53f;

struct own_animation {
    const char *slot;
    const char *source;
    std::array<uint16_t, 3> chain;  // frames at which the next attack may follow, 0 = none
    size_t offset = 0;              // in the pack
    size_t room = 0;                // up to the next animation, stays free behind a shorter one
    std::vector<uint8_t> data{};
};

// Length of the animation at `at` within an animation file that ends at `end`.
size_t animation_size(const uint8_t *header, size_t at, size_t end)
{
    const size_t next = get(header, ANIM_NEXT);
    return at >= end ? 0 : next == 0 ? end - at : next <= end - at ? next : 0;
}

// His groups of sounds only exist in the boss levels, these are the nearest ones of Venom. carnage_sounds.cpp has the same
// list for the case that his bank is not there.
bool g_own_sounds = false;
constexpr uint32_t SOUNDS[][2] = {
    {0x276CECAA, 0x24A66ECC}, {0x758EF2D0, 0x2441237A}, {0x1587DE73, 0x24A66ECC},
    {0x15855CEA, 0x24A66ECC}, {0xD47828FF, 0x7E092BC8},
};

bool adapt_signals(std::vector<uint8_t> &anim, const std::array<uint16_t, 3> &chain)
{
    const size_t table = get(anim.data(), ANIM_COMPONENT_DATA);
    if (table > anim.size() || anim.size() - table < 4 + 7 * 4) {
        return false;
    }
    const size_t root = table + get(anim.data(), table + 4 + ROOT_COMPONENT * 4);
    if (root > anim.size() || anim.size() - root < ROOT_SIGNALS) {
        return false;
    }
    for (size_t i = 0; i < 3; ++i) {
        put_float(anim.data(), root + ROOT_MOVEMENT + i * 4, get_float(anim.data(), root + ROOT_MOVEMENT + i * 4) * STEP);
    }

    // u16 frame, u8 index, u8 number of values, name, bone, values
    struct signal {
        uint16_t frame;
        std::vector<uint8_t> data;
    };
    std::vector<signal> signals;
    const uint32_t count = get(anim.data(), root + ROOT_SIGNAL_COUNT);
    size_t at = root + ROOT_SIGNALS;
    for (uint32_t i = 0; i < count; ++i) {
        if (at + 12 > anim.size() || at + 12 + anim[at + 3] * size_t{4} > anim.size()) {
            return false;
        }
        const size_t length = 12 + anim[at + 3] * size_t{4};
        const auto start = anim.begin() + static_cast<std::ptrdiff_t>(at);
        signals.push_back({static_cast<uint16_t>(get(anim.data(), at)), {start, start + static_cast<std::ptrdiff_t>(length)}});
        for (size_t k = 12; k < length; k += 4) {
            for (const auto &sound : SOUNDS) {
                if (!g_own_sounds && get(signals.back().data.data(), k) == sound[0]) {
                    put(signals.back().data.data(), k, sound[1]);
                }
            }
        }
        at += length;
    }

    // One of several "attack" signals becomes the start of the time for the next attack, both have no values.
    for (const uint16_t frame : chain) {
        if (frame == 0) {
            continue;
        }
        const auto surplus = std::find_if(signals.rbegin(), signals.rend(), [](const signal &s) {
            return get(s.data.data(), 4) == hash_of("attack") && s.data.size() == 12;
        });
        if (surplus == signals.rend() || frame >= get(anim.data(), ANIM_FRAMES)) {
            return false;
        }
        surplus->frame = frame;
        put(surplus->data.data(), 4, hash_of("CMBT_CHAIN"));
        put(surplus->data.data(), 8, hash_of("Fakeroot"));
    }
    std::stable_sort(signals.begin(), signals.end(), [](const signal &a, const signal &b) { return a.frame < b.frame; });

    at = root + ROOT_SIGNALS;
    for (size_t i = 0; i < signals.size(); ++i) {
        auto &s = signals[i];
        s.data[0] = static_cast<uint8_t>(s.frame);
        s.data[1] = static_cast<uint8_t>(s.frame >> 8);
        s.data[2] = static_cast<uint8_t>(i);
        std::copy(s.data.begin(), s.data.end(), anim.begin() + static_cast<std::ptrdiff_t>(at));
        at += s.data.size();
    }
    return true;
}

// Reads and checks everything, changes nothing.
bool prepare_animation(const uint8_t *pack, const directory &target, file_reader &file, const directory &source,
                       own_animation &anim)
{
    const auto *slot = target.find(directory::ANIMS, hash_of(anim.slot));
    const auto *other = source.find(directory::ANIMS, hash_of(anim.source));
    const auto &files = target.lists[directory::ANIM_FILES];
    const auto &other_files = source.lists[directory::ANIM_FILES];
    if (slot == nullptr || other == nullptr || files.size() != 1 || other_files.size() != 1) {
        return false;
    }

    const size_t end = files[0].offset + files[0].size;
    const size_t other_end = other_files[0].offset + other_files[0].size;
    std::vector<uint8_t> header;
    if (slot->offset + ANIM_HEADER > end || !file.read(other->offset, ANIM_HEADER, header)) {
        return false;
    }
    anim.offset = slot->offset;
    anim.room = animation_size(pack + slot->offset, slot->offset, end);
    const size_t size = animation_size(header.data(), other->offset, other_end);
    if (size < ANIM_HEADER || size > anim.room || !file.read(other->offset, size, anim.data)) {
        return false;
    }

    std::memcpy(anim.data.data() + ANIM_NEXT, pack + anim.offset + ANIM_NEXT, 4);
    std::memcpy(anim.data.data() + ANIM_NAME, pack + anim.offset + ANIM_NAME, ANIM_NAME_SIZE);
    std::memcpy(anim.data.data() + ANIM_SKELETON, pack + anim.offset + ANIM_SKELETON, 4);
    if (get(anim.data.data(), carnage_pack::ANIMATION_MARK_OFFSET) != 0) {
        return false;
    }
    put(anim.data.data(), carnage_pack::ANIMATION_MARK_OFFSET, carnage_pack::ANIMATION_MARK);
    return adapt_signals(anim.data, anim.chain);
}

// Position of the animation name in the state that plays `category`, 0 = not found or not unique.
size_t find_state_animation(const uint8_t *als, size_t size, const char *category, const char *animation)
{
    size_t result = 0;
    for (size_t at = 0; at + 16 <= size; at += 4) {
        if (get(als, at) == hash_of(category) && get(als, at + 12) == hash_of(animation)) {
            if (result != 0) {
                return 0;
            }
            result = at + 12;
        }
    }
    return result;
}

bool g_own_animations = false;
std::vector<uint8_t> g_skeleton;

// Order as in carnage_travel.h
constexpr const char *CLIPS[]{"CNG_JmpLch2Fly", "CNG_JmpFly", "CNG_JmpLnd", "CNG_JmpAttkLeap", "CNG_JmpAttkHit", "CNG_JmpPreLch", "CNG_ZipLch", "CNG_ZipLch2Fly"};
std::array<std::vector<uint8_t>, std::size(CLIPS)> g_clips;

void read_clips(file_reader &file, const directory &source)
{
    const auto &files = source.lists[directory::ANIM_FILES];
    for (size_t i = 0; i < std::size(CLIPS); ++i) {
        const auto *e = source.find(directory::ANIMS, hash_of(CLIPS[i]));
        std::vector<uint8_t> header;
        if (!g_clips[i].empty() || e == nullptr || files.size() != 1 || !file.read(e->offset, ANIM_HEADER, header)) {
            continue;
        }
        const size_t size = animation_size(header.data(), e->offset, files[0].offset + files[0].size);
        if (size < ANIM_HEADER || size > 0x10000 || !file.read(e->offset, size, g_clips[i])) {
            g_clips[i].clear();
        }
    }
}

bool insert_animations(uint8_t *pack, const directory &target, file_reader &file, const directory &source)
{
    // The first two are used by the attack set of carnage_moves.cpp, the third by attacks from the air. The big wave
    // takes the place of an animation only Carnage's victims need, and the state of the fifth tentacle attack, which
    // the attack set does not use, plays it.
    std::array<own_animation, 4> anims{{
        {"VenAITenta_2", "CNG_TentacleBlast", {11, 14, 17}},
        {"VenAIWhirlwind", "CNG_TentWhipLt", {}},
        {"VenAerialFlail", "CNG_Jmp2_Smash", {}},
        {"VenTentaSlamCNG", "CNG_Burst", {}},
    }};
    for (auto &anim : anims) {
        if (!prepare_animation(pack, target, file, source, anim)) {
            return false;
        }
    }

    const auto *als = target.resource(hash_of("venom"), RESOURCE_ALS);
    const auto *bones = source.find(directory::SKELETONS, hash_of("carnage"));
    if (als == nullptr || bones == nullptr) {
        return false;
    }
    const size_t state = find_state_animation(pack + als->offset, als->size, "Tentacle_5", "VenTenta_5");
    if (state == 0 || (g_skeleton.empty() && !file.read(bones->offset, bones->size, g_skeleton))) {
        return false;
    }

    for (const auto &anim : anims) {
        std::memcpy(pack + anim.offset, anim.data.data(), anim.data.size());
    }
    put(pack, als->offset + state, hash_of("VenTentaSlamCNG"));
    return true;
}

// All three or none, the drain needs them together.
void mark_drain(uint8_t *pack, const directory &target)
{
    constexpr const char *NAMES[3] = {"VenBiteSwallow", "VenFeedLoop", "VenFeedRelease"};
    size_t offsets[3]{};
    for (size_t i = 0; i < 3; ++i) {
        const auto *anim = target.find(directory::ANIMS, hash_of(NAMES[i]));
        if (anim == nullptr || get(pack, anim->offset + carnage_pack::ANIMATION_MARK_OFFSET) != 0) {
            return;
        }
        offsets[i] = anim->offset;
    }
    for (uint32_t i = 0; i < 3; ++i) {
        put(pack, offsets[i] + carnage_pack::ANIMATION_MARK_OFFSET, carnage_pack::DRAIN_MARK + 1 + i);
    }
}

bool g_drain_heal = false;

// Venom heals in his script: class feed_loop gives 7 points per turn of the loop. activate() sets them:
// push 7.0, push this, store at +0xC.
bool change_heal(uint8_t *script, size_t size, float factor)
{
    constexpr uint16_t CODE[]{0x1D01, 0x40E0, 0x0000, 0x1D06, 0xFFF8, 0x1C07, 0x000C};
    size_t found = 0;
    for (size_t at = 0; at + sizeof(CODE) <= size; at += 2) {
        if (std::memcmp(script + at, CODE, sizeof(CODE)) == 0) {
            if (found != 0) {
                return false;
            }
            found = at;
        }
    }
    if (found == 0) {
        return false;
    }

    // the upper half of a number comes first
    uint8_t value[4];
    put_float(value, 0, 7.0f * factor);
    std::memcpy(script + found + 2, value + 2, 2);
    std::memcpy(script + found + 4, value, 2);
    return true;
}

// The long tentacles of the attacks are tubes the game builds itself: grey picture times a colour. Colour and
// profile stand in the entity in front of the name of the picture; Carnage's own entity has red and barbs.
void recolor_tentacles(uint8_t *entity, size_t size)
{
    constexpr char PICTURE[] = "shaded_tentacles";
    constexpr size_t LENGTH = sizeof(PICTURE) - 1;
    constexpr uint32_t VIOLET = 0xFF533E68;
    constexpr uint32_t RED = 0xFFFF2C2C;
    constexpr uint32_t SMOOTH = 0;
    constexpr uint32_t BARBED = 6;
    for (size_t at = 16; at + LENGTH <= size; at += 4) {
        if (std::memcmp(entity + at, PICTURE, LENGTH) == 0 && get(entity, at - 16) == VIOLET &&
            get(entity, at - 12) == SMOOTH) {
            put(entity, at - 16, RED);
            put(entity, at - 12, BARBED);
        }
    }
}

}  // namespace

namespace carnage_pack {

void make_red(uint8_t *dds, size_t size)
{
    if (size <= DDS_HEADER || get(dds, 0) != FOURCC_DDS) {
        return;
    }

    const uint32_t format = get(dds, 84);
    constexpr uint32_t DXT1 = 0x31545844;
    constexpr uint32_t DXT3 = 0x33545844;
    constexpr uint32_t DXT5 = 0x35545844;
    if (format != DXT1 && format != DXT3 && format != DXT5) {
        return;
    }

    const size_t block = format == DXT1 ? 8 : 16;
    for (size_t at = DDS_HEADER; at + block <= size; at += block) {
        auto *colors = dds + at + block - 8;
        uint16_t c[2];
        uint32_t indices;
        std::memcpy(c, colors, 4);
        std::memcpy(&indices, colors + 4, 4);
        const bool four = c[0] > c[1];
        c[0] = red_color(c[0]);
        c[1] = red_color(c[1]);
        if (format == DXT1) {
            // The order of the two colours selects between four colours and three plus transparent.
            if (four && c[0] < c[1]) {
                std::swap(c[0], c[1]);
                indices ^= 0x55555555;
            } else if (four && c[0] == c[1]) {
                indices = 0;
            } else if (!four && c[0] > c[1]) {
                std::swap(c[0], c[1]);
                // exchange 0 and 1, keep 2 (middle) and 3 (transparent)
                indices ^= ~(indices >> 1) & 0x55555555;
            }
        }
        std::memcpy(colors, c, 4);
        std::memcpy(colors + 4, &indices, 4);
    }
}

texture_change find_change(const void *data)
{
    for (const auto &e : g_changes) {
        if (e.data != nullptr && e.data == data) {
            return e.change;
        }
    }
    return {};
}

bool has_own_animations()
{
    return g_own_animations;
}

bool has_drain_heal()
{
    return g_drain_heal;
}

const std::vector<uint8_t> &skeleton()
{
    return g_skeleton;
}

const std::vector<uint8_t> &clip(int index)
{
    return g_clips[static_cast<size_t>(index)];
}

void forget_changes()
{
    g_changes = {};
}

const char *convert(uint8_t *pack, size_t size, const std::string &folder, const options &opt)
{
    forget_changes();

    directory target;
    if (!target.read(pack, size, size)) {
        return "directory of VENOM";
    }

    file_reader file{folder + "CH_VWR_CARNAGE.PCPACK"};
    directory source;
    if (!file.read_directory(source)) {
        return "CH_VWR_CARNAGE.PCPACK not readable";
    }

    // Mesh
    const auto *old_mesh = target.find(directory::MESH_FILES, hash_of("venom"));
    const auto *new_mesh = source.find(directory::MESH_FILES, hash_of("carnage"));
    if (old_mesh == nullptr || new_mesh == nullptr) {
        return "mesh files";
    }

    const std::vector<uint8_t> venom(pack + old_mesh->offset, pack + old_mesh->offset + old_mesh->size);
    std::vector<uint8_t> carnage;
    mesh_view view;
    if (!file.read(new_mesh->offset, new_mesh->size, carnage)) {
        return "mesh of CARNAGE";
    }
    if (const char *error = build_mesh(venom, carnage, view); error != nullptr) {
        return error;
    }

    // Textures: Carnage has no animated eyes, their pictures make room. One of them stays, all others refer to it.
    std::array<texture_source, 4> textures{
        {{"carnage_01"}, {"carnage_02"}, {"carnage_03"}, {"us_char_sphrmap_ink_15b"}}};
    for (auto &texture : textures) {
        if (!load_texture(file, source, texture)) {
            return "textures of CARNAGE";
        }
    }

    const uint32_t kept = hash_of("venom_eye_30");
    const auto *kept_eye = target.resource(kept, RESOURCE_TEXTURE);
    const auto *eye_list = target.resource(hash_of("venom_eye"), RESOURCE_IFL);
    if (kept_eye == nullptr || eye_list == nullptr) {
        return "eyes";
    }

    std::vector<std::pair<size_t, size_t>> gaps;  // start, end
    std::vector<uint32_t> free_names;
    for (const auto &e : target.resources) {
        if (e.type == RESOURCE_TEXTURE && e.hash != kept && is_eye(e.hash)) {
            gaps.emplace_back(e.offset, e.offset + ((e.size + 127) & ~size_t{127}));
            free_names.push_back(e.hash);
        }
    }
    std::sort(gaps.begin(), gaps.end());
    std::pair<size_t, size_t> room{0, 0};
    for (size_t i = 0; i < gaps.size();) {
        auto run = gaps[i++];
        for (; i < gaps.size() && gaps[i].first == run.second; ++i) {
            run.second = gaps[i].second;
        }
        if (run.second - run.first > room.second - room.first) {
            room = run;
        }
    }

    size_t needed = 0;
    for (const auto &texture : textures) {
        needed += (texture.data.size() + 127) & ~size_t{127};
    }
    if (needed > room.second - room.first || free_names.size() < textures.size()) {
        return "space for textures";
    }

    // Everything is available, from here on the pack is changed.
    std::memcpy(pack + old_mesh->offset, carnage.data(), carnage.size());
    const size_t mesh_start = old_mesh->offset;
    const size_t mesh_end = mesh_start + old_mesh->size;
    for (auto &e : target.lists[directory::MESHES]) {
        if (e.offset >= mesh_start && e.offset < mesh_end) {
            e.offset = mesh_start + view.record;
        }
    }
    size_t material = 0;
    for (auto &e : target.lists[directory::MATERIALS]) {
        if (e.offset >= mesh_start && e.offset < mesh_end) {
            const auto &m = view.materials[std::min(material, view.materials.size() - 1)];
            if (material < view.materials.size()) {
                e.hash = m.first;
            }
            e.offset = mesh_start + m.second;
            ++material;
        }
    }

    const size_t kept_offset = kept_eye->offset;
    const size_t kept_size = kept_eye->size;
    const auto rename = [&](std::vector<entry> &entries, bool typed, uint32_t old_hash, uint32_t hash, size_t offset,
                            size_t length) {
        for (auto &e : entries) {
            if (e.hash == old_hash && (!typed || e.type == RESOURCE_TEXTURE)) {
                e.hash = hash;
                e.offset = offset;
                e.size = length;
                break;
            }
        }
    };
    size_t at = room.first;
    for (size_t i = 0; i < free_names.size(); ++i) {
        uint32_t hash = free_names[i];
        size_t offset = kept_offset;
        size_t length = kept_size;
        if (i < textures.size()) {
            const auto &data = textures[i].data;
            std::memcpy(pack + at, data.data(), data.size());
            hash = hash_of(textures[i].name);
            offset = at;
            length = data.size();
            at += (length + 127) & ~size_t{127};
        }
        rename(target.resources, true, free_names[i], hash, offset, length);
        rename(target.lists[directory::TEXTURES], false, free_names[i], hash, offset, length);
    }

    // The list of the eye pictures: "venom_eye_NN.tga" in every line
    constexpr char EYE[] = "venom_eye_";
    constexpr size_t EYE_LENGTH = sizeof(EYE) - 1;
    for (size_t i = eye_list->offset; i + EYE_LENGTH + 2 <= eye_list->offset + eye_list->size; ++i) {
        if (std::memcmp(pack + i, EYE, EYE_LENGTH) == 0) {
            pack[i + EYE_LENGTH] = '3';
            pack[i + EYE_LENGTH + 1] = '0';
        }
    }

    // Optional parts: attack animations, red tentacles and the icons of the health bar
    g_own_sounds = opt.own_sounds;
    g_own_animations = opt.own_animations && insert_animations(pack, target, file, source);
    if (g_own_animations) {
        read_clips(file, source);
    }
    if (opt.drain_look) {
        mark_drain(pack, target);
    }
    const auto *script = target.resource(hash_of("venom"), RESOURCE_SCRIPT);
    g_drain_heal = script != nullptr && change_heal(pack + script->offset, script->size, opt.drain_heal);
    if (const auto *e = target.resource(hash_of("venom"), RESOURCE_ENTITY); e != nullptr) {
        recolor_tentacles(pack + e->offset, e->size);
    }
    if (const auto *e = target.resource(hash_of("venom_tentacles"), RESOURCE_TEXTURE); e != nullptr) {
        make_red(pack + e->offset, e->size);
        g_changes[0] = {pack + e->offset, {true, 0}};
    }

    file_reader boss_file{folder + "PK_V12_VENVSCAR.PCPACK"};
    directory boss;
    if (boss_file.read_directory(boss)) {
        constexpr const char *ICONS[2][2] = {{"i_hg_venom_icon", "i_hg_carnage_icon"},
                                             {"i_hg_venom_icon_white", "i_hg_carnage_icon_white"}};
        for (size_t i = 0; i < 2; ++i) {
            const auto *icon = target.resource(hash_of(ICONS[i][0]), RESOURCE_TEXTURE);
            texture_source other{ICONS[i][1]};
            if (icon != nullptr && load_texture(boss_file, boss, other) && other.data.size() == icon->size) {
                std::memcpy(pack + icon->offset, other.data.data(), other.data.size());
                g_changes[i + 1] = {pack + icon->offset, {false, hash_of(ICONS[i][1])}};
            }
        }
    }

    target.write(pack);
    return nullptr;
}

}  // namespace carnage_pack

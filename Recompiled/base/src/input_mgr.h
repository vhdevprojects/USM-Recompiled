#pragma once

#include "singleton.h"

#include "float.hpp"
#include "game_control.h"
#include "variable.h"

#include <map.hpp>

struct rumble_manager;
struct input_device;
struct device_axis;

inline constexpr float AXIS_MAX = 1.0f;
inline constexpr float AXIS_MID = 0.0f;
inline constexpr float AXIS_MIN = -1.0f;

enum device_id_t : int {
    INVALID_DEVICE_ID = -1,

    MOUSE1_DEVICE = 11,
};

inline constexpr auto MAX_MOUSE_DEVICES = 1;

inline constexpr auto MAX_KEYBOARD_DEVICES = 1;

struct input_mgr : singleton {
    rumble_manager *rumble_ptr;

    _std::map<device_id_t, input_device *> device_map;
    _std::map<int, game_control> control_map;

    int field_20;

    bool field_24;
    bool field_25;
    bool field_26;
    float (*m_state_callback)(int);
    float (*m_delta_callback)(int);
    void *field_30[8];
    input_device *keyboard_devices[MAX_KEYBOARD_DEVICES];
    input_device *mouse_devices[MAX_MOUSE_DEVICES];
    device_id_t field_58;

    input_mgr();

    void *operator new(size_t size);

    void operator delete(void *ptr, size_t size);

    //virtual
    ~input_mgr();

    void insert_device(input_device *a2);

    void poll_devices();

    float get_control_delta(int a2, device_id_t a3) const;

    void register_control(const game_control &control);

    void scan_devices();

    void frame_advance(Float a2);

    float get_control_state(int a2, device_id_t a3) const;

    void set_control_state_monkey_callback(float (*a2)(int));

    void set_control_delta_monkey_callback(float (*a2)(int));

    input_device *get_device_from_map(device_id_t id) const;

    input_device *get_device_from_map_internal(device_id_t a2) const;

    void clear_mapping();

    void map_control(int a2, device_id_t a3, int a4);

    void map_control(int a2, const device_axis &a3);

    static void create_inst();

    //0x009685DC
    static input_mgr *&instance;
};

extern bool &pc_inserted_devices;

extern void input_mgr_patch();

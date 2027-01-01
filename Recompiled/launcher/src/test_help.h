#pragma once

// Only for tests of the launcher: a controller that exists in SDL alone and a log of what the launcher shows.
// --pad-script="60 down 20 south 90 shot:C:/a.png quit" : numbers are pictures to wait, names are buttons, stick-up/-down/-left/-right the left stick
// --log=FILE : a line for every change, with the areas for the mouse in points of the window
#include <SDL3/SDL.h>

#include <cstdio>
#include <sstream>
#include <string>

namespace test_help {

class virtual_pad {
public:
    void start(const std::string &script, bool playstation)
    {
        if (script.empty()) {
            return;
        }
        this->words.str(script);
        SDL_VirtualJoystickDesc desc;
        SDL_INIT_INTERFACE(&desc);
        desc.type = SDL_JOYSTICK_TYPE_GAMEPAD;
        desc.naxes = SDL_GAMEPAD_AXIS_COUNT;
        desc.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
        desc.vendor_id = playstation ? 0x054C : 0x045E;
        desc.product_id = playstation ? 0x0CE6 : 0x028E;
        desc.name = playstation ? "DualSense Wireless Controller" : "Xbox 360 Controller";
        this->id = SDL_AttachVirtualJoystick(&desc);
        this->stick = this->id != 0 ? SDL_OpenJoystick(this->id) : nullptr;
        SDL_Log("virtual pad %u: %s", this->id, this->stick != nullptr ? "ok" : SDL_GetError());
    }

    // Once per picture. "" = nothing for the caller, otherwise "quit" or "shot:FILE"
    std::string step()
    {
        if (this->stick == nullptr || --this->wait > 0) {
            return {};
        }
        if (this->button >= 0) {
            SDL_SetJoystickVirtualButton(this->stick, this->button, false);
            this->button = -1;
            this->wait = 6;
            return {};
        }
        if (this->pushed) {
            SDL_SetJoystickVirtualAxis(this->stick, SDL_GAMEPAD_AXIS_LEFTX, 0);
            SDL_SetJoystickVirtualAxis(this->stick, SDL_GAMEPAD_AXIS_LEFTY, 0);
            this->pushed = false;
            this->wait = 6;
            return {};
        }
        std::string word;
        if (!(this->words >> word)) {
            return {};
        }
        if (word == "quit" || word.rfind("shot:", 0) == 0) {
            return word;
        }
        if (word.rfind("stick-", 0) == 0) {
            const bool vertical = word == "stick-up" || word == "stick-down";
            const Sint16 value = word == "stick-up" || word == "stick-left" ? -32000 : 32000;
            SDL_SetJoystickVirtualAxis(this->stick, vertical ? SDL_GAMEPAD_AXIS_LEFTY : SDL_GAMEPAD_AXIS_LEFTX, value);
            this->pushed = true;
            this->wait = 5;
        } else if (word[0] >= '0' && word[0] <= '9') {
            this->wait = SDL_atoi(word.c_str());
        } else {
            this->button = word == "south"   ? SDL_GAMEPAD_BUTTON_SOUTH
                           : word == "east"  ? SDL_GAMEPAD_BUTTON_EAST
                           : word == "start" ? SDL_GAMEPAD_BUTTON_START
                           : word == "up"    ? SDL_GAMEPAD_BUTTON_DPAD_UP
                           : word == "down"  ? SDL_GAMEPAD_BUTTON_DPAD_DOWN
                           : word == "left"  ? SDL_GAMEPAD_BUTTON_DPAD_LEFT
                                             : SDL_GAMEPAD_BUTTON_DPAD_RIGHT;
            SDL_SetJoystickVirtualButton(this->stick, this->button, true);
            this->wait = 5;
        }
        return {};
    }

private:
    std::istringstream words;
    SDL_JoystickID id = 0;
    SDL_Joystick *stick = nullptr;
    int wait = 0;
    int button = -1;
    bool pushed = false;
};

class state_log {
public:
    void open(const std::string &path) { this->file = path.empty() ? nullptr : std::fopen(path.c_str(), "w"); }
    ~state_log()
    {
        if (this->file != nullptr) {
            std::fclose(this->file);
        }
    }
    bool wanted() const { return this->file != nullptr; }
    void write(const std::string &text)
    {
        if (this->file != nullptr && text != this->last) {
            this->last = text;
            std::fprintf(this->file, "%s\n", text.c_str());
            std::fflush(this->file);
        }
    }

private:
    FILE *file = nullptr;
    std::string last;
};

}  // namespace test_help

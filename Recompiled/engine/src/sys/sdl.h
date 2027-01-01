// SDL3 is loaded while the program runs; without it everything works on without a picture, sound and keys
#pragma once
#include "plat.h"
#include <SDL3/SDL.h>
#define SDLF(X) X(Init)X(InitSubSystem)X(GetError)X(SetHint)X(SetAppMetadata)X(CreateWindow)X(DestroyWindow)X(PollEvent)X(GetWindowSize)X(SetWindowSize)X(ShowWindow)X(SetWindowTitle)X(SetWindowFullscreen)X(GetPrimaryDisplay)X(GetDesktopDisplayMode)X(GetWindowProperties)X(GetPointerProperty)X(SetWindowRelativeMouseMode)X(GetKeyFromScancode)X(ShowSimpleMessageBox)X(RaiseWindow)X(SetClipboardText)\
 X(OpenGamepad)X(CloseGamepad)X(GetGamepadAxis)X(GetGamepadButton)X(GetGamepadID)X(RumbleGamepad)X(GetGamepadName)X(GetGamepadType)X(OpenAudioDeviceStream)X(ResumeAudioStreamDevice)X(PutAudioStreamData)X(DestroyAudioStream)X(GetCurrentVideoDriver)X(GetCurrentAudioDriver)X(GetWindowFlags)X(GetFullscreenDisplayModes)X(free)X(SetWindowBordered)X(SyncWindow)X(GetRealGamepadType)X(GetGamepadVendor)X(GetGamepadProduct)X(GetGamepadConnectionState)X(SendGamepadEffect)X(SetGamepadLED)X(GetKeyName)
typedef struct{
#define X(n) __typeof__(&SDL_##n) n;
SDLF(X)
#undef X
}SDLT;
SDLT*sdl(void);// 0 if it is not there

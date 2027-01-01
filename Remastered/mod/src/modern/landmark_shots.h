#pragma once

struct IDirect3DDevice9;

// Test help: takes the pictures of the 15 landmarks for the gallery by itself, three of every one, some seconds after a
// game was loaded. Only active with TestLandmarks=1 in [Photo]. It uses the calls of the photo mode, see photo.cpp.
namespace landmark_shots {

// At the start, once
void configure(bool on);
bool is_on();

// True while the world stands still for it (loading a place or taking pictures)
bool is_holding();

// Called instead of the photo mode. True = the simulation step has to be left out.
bool step(float dt);

// The picture of the game is complete, nothing of this project lies above it yet
void picture(IDirect3DDevice9 *dev);

}  // namespace landmark_shots

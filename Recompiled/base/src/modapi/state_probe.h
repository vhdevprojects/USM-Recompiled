#pragma once

// Measuring tool for the split: which variables inside of binkw32.dll change while the game runs? Those must not exist twice.
// USM_STATE_PROBE=60 in the environment: writes state_before.bin and state_after.bin (sections .data and .bss) after 60 s.
namespace state_probe {

void start();

}  // namespace state_probe

#pragma once

// Two things against crashes: the list of the figures and cars that are drawn is guarded, and a crash writes where it
// happened to usm_modern.log (registers and the way there), so that it can be found without a debugger.
void crash_log_patch();

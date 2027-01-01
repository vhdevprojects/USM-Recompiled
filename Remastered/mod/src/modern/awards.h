#pragma once

// Awards with tokens as reward and the page "Awards & stats": Pause > City goals, then "select".
// Settings: usm_modern.ini, section [Awards]. Progress: usm_awards.ini next to USM.exe, see stats.h.
extern void awards_patch();

namespace awards {

// Grants what is reached. first: a savegame that was not known before.
void check(bool first);

// The page is shown (or its keys are still held)
bool is_open();
// The page can be opened from the status page, for its hint
bool is_available();
// For that hint, in the current language
const char *title();

}  // namespace awards

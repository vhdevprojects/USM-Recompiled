#pragma once

#include <string>

// Changed values of usm_modern.ini. modern_ini::get_string() sees them at once, the file follows: only the changed values
// are replaced in it, comments and order stay.
namespace ini_store {

// Value that was changed in this session. False = the one of the file counts.
bool find(const char *section, const char *key, std::string &value);

// Written at once, or with the next flush() while the values are held back.
void set(const char *section, const char *key, const std::string &value);

// For the settings page, where a slider changes its value many times
void hold(bool on);
void flush();

// The file is write-protected or could not be written. The values stay for this session.
bool write_failed();

}  // namespace ini_store

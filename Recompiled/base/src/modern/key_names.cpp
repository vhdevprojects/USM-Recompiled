#include "key_names.h"

#include "language.h"

#include <windows.h>

namespace {

struct special_key {
    unsigned scan_code;
    const wchar_t *name;
};

// Only keys with words on them. Letters, digits and signs keep the name of the layout, they really are printed there.
constexpr special_key ENGLISH[]{
    {0x01, L"Esc"},       {0x0E, L"Backspace"}, {0x0F, L"Tab"},         {0x1C, L"Enter"},      {0x1D, L"Ctrl"},      {0x2A, L"Shift"},
    {0x36, L"Right Shift"}, {0x38, L"Alt"},     {0x39, L"Space"},       {0x3A, L"Caps Lock"},  {0x45, L"Num Lock"},  {0x46, L"Scroll Lock"},
    {0x47, L"Num 7"},     {0x48, L"Num 8"},     {0x49, L"Num 9"},       {0x4B, L"Num 4"},      {0x4C, L"Num 5"},     {0x4D, L"Num 6"},
    {0x4F, L"Num 1"},     {0x50, L"Num 2"},     {0x51, L"Num 3"},       {0x52, L"Num 0"},      {0x53, L"Num Del"},   {0x11C, L"Num Enter"},
    {0x11D, L"Right Ctrl"}, {0x138, L"Alt Gr"}, {0x147, L"Home"},       {0x148, L"Up"},        {0x149, L"Page Up"},  {0x14B, L"Left"},
    {0x14D, L"Right"},    {0x14F, L"End"},      {0x150, L"Down"},       {0x151, L"Page Down"}, {0x152, L"Insert"},   {0x153, L"Delete"},
};

}  // namespace

std::wstring key_name_of(unsigned scan_code)
{
    if (language::current() == language::english) {
        for (const auto &key : ENGLISH) {
            if (key.scan_code == scan_code) {
                return key.name;
            }
        }
    }

    wchar_t name[64]{};
    const int length = scan_code != 0 ? GetKeyNameTextW(static_cast<LONG>(scan_code << 16), name, 64) : 0;
    return length > 0 ? std::wstring(name, static_cast<size_t>(length)) : std::wstring();
}

std::string key_name_1252(unsigned scan_code)
{
    const auto name = key_name_of(scan_code);
    char text[64]{};
    const int length = WideCharToMultiByte(1252, 0, name.c_str(), static_cast<int>(name.size()), text, sizeof(text), nullptr, nullptr);
    return {text, static_cast<size_t>(length > 0 ? length : 0)};
}

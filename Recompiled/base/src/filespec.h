#pragma once

#include "mstring.h"

struct filespec {
    mString m_dir;
    mString m_name;
    mString m_ext;

    filespec() = default;

    filespec(const mString &a2, const mString &a3, const mString &a4);

    filespec(const mString &a2);

    //0x004AD750
    ~filespec() = default;

    [[nodiscard]] mString fullname() const;

    [[nodiscard]] mString name() const;

    void extract(const mString &a2);
};

extern void filespec_patch();

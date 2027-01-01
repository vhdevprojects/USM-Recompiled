#pragma once

#include "os_file.h"

struct text_file {
    os_file io;
    mString field_34;
    char *buffer;
    int bufpos;
    int bufamt;
    bool opened;
    int field_54;

    text_file();

    mString get_name() const;

    void open(const mString &a2, int dwShareMode);

    bool is_open() const;

    bool at_eof() const;

    char peek_char() const;

    char read_char();

    void eat_whitespace();

    void sub_5BC320();

    void read(char *a2, int a3);

    void read(int *a2);

    void read(float *a3);

    void read(mString *a1);

    void write(const mString &str);
};

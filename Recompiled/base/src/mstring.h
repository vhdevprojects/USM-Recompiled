#pragma once

#include "mcontainer.h"

#include "mash.h"
#include "nlPlatformEnum.h"
#include "slab_allocator.h"
#include "variable.h"

#include <windef.h>

extern int &mString_count;

//0x00936BD0
extern const char *(&packfile_dir)[4];

//0x00936BF0
extern const char *(&packfile_ext)[4];

inline constexpr size_t MAX_MSTRING_LENGTH = 65535u;

struct from_mash_in_place_constructor;
struct mash_info_struct;

struct mString : mContainer {
    struct fmtd {
        int value;
    };

    char *guts;

public:
    slab_allocator::slab_t *field_C;

    mString();

    mString(from_mash_in_place_constructor *);

    mString(mString::fmtd fmt, const char *Format, ...);

    mString(const char *a2);

    explicit mString(float a2);

    explicit mString(int a2);

    mString(const mString &a2);

    mString(int a2, const char *Format, ...);

    mString &operator=(const char *a2);

    mString &operator=(const mString &a2);

    void copy(const char *a1, int a2);

    void copy(const mString &a2);

    ~mString();

    inline void set_size(size_t size)
    {
        this->m_size = size;
    }

    inline bool empty() const
    {
        return m_size == 0;
    }

    inline int size() const
    {
        return m_size;
    }

    inline int length() const
    {
        return m_size;
    }

    void initialize(mash::allocation_scope);

    void destruct_mashed_class();

    void update_guts(const char *from_string, int n);

    int compare(const char *str) const;

    bool is_equal(const char *a2) const;

    mString truncate(int a2);

    void append(char a3);

    void append(const char *from_string, int from_string_length = -1);

    struct pos_t {
        int value;

        operator int()
        {
            return value;
        }
    };

    int find(pos_t a2, char a3) const;

    int find(const char *str, int a3 = 0) const;

    [[nodiscard]] mString slice(int start, int end);

    mString &operator+=(const char *a2);

    mString &operator+=(const mString &a2);

    [[nodiscard]] mString substr(int a3, int Count) const;

    const char *c_str() const;

    char *data();

    void finalize(mash::allocation_scope);

    mString &to_lower();

    mString &to_upper();

    char at(int i) const;

    char operator[](int i) const;

    void unmash(mash_info_struct *a1, void *a2);

    void custom_unmash(mash_info_struct *a1, void *a2);

    void destroy_guts();

    bool operator==(const char *a2) const;

    int rfind(const char *str) const;

    int rfind(char a2, int a3 = -1) const;

    [[nodiscard]] static mString from_int(int a2);

    [[nodiscard]] int to_int() const;

    [[nodiscard]] double to_float() const;

    mString &remove_leading(const char *a1);

    mString &remove_trailing(const char *a2);

    mString &remove_surrounding_whitespace();

    [[nodiscard]] static mString from_float(float a2);

    friend mString operator+(const char *a2, const mString &a3);

    friend mString operator+(const mString &arg4, const char *Source);

    friend mString operator+(const mString &arg4, const mString &a3);

    friend bool operator==(const mString &a1, const mString &a2);

    friend bool operator!=(const mString &a1, const mString &a2);

    friend bool operator<(const mString &a1, const mString &a2);
    friend bool operator>(const mString &a1, const mString &a2);

    [[nodiscard]] static mString get_standalone_filename(const mString &str, _nlPlatformEnum a3);

    static int npos;

    static char *&null;
};

extern void *dialog_box_formatting(mString *out_string, mString a2, int a3, int a4);

void sub_79F7D0(int *a1, int a2);

int sub_79F690(int *a1, int a2);

signed int sub_79F760(int *a1);

//signed int sub_79E180(int a1, char *a2, int a3, int *a4);

int sub_79E490(int a1, char *a2);

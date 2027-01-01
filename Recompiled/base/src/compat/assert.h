// Replaces <assert.h> for the whole project (see CMakeLists.txt).
// The original game has no such checks and carries on. A failed check is written to usm_asserts.log once
// per place and the game keeps running. Only constant ones, assert(0), still stop: they mark missing code.
// No include guard: like the standard header it may be included several times.
#undef assert

#ifndef USM_ASSERT_DECLARED
#define USM_ASSERT_DECLARED
#ifdef __cplusplus
extern "C" {
#endif
void usm_assert_failed(const char *expression, const char *file, int line);
void usm_assert_stop(const char *expression, const char *file, int line) __attribute__((noreturn));
#ifdef __cplusplus
}
#endif
#endif

#define assert(expression)                                                         \
    ((expression) ? (void)0                                                        \
     : (__builtin_constant_p(!(expression)) ? usm_assert_stop(#expression, __FILE__, __LINE__)   \
                                            : usm_assert_failed(#expression, __FILE__, __LINE__)))

#ifndef __cplusplus
#undef static_assert
#define static_assert _Static_assert
#endif

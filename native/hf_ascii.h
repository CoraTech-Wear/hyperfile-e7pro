#ifndef HF_ASCII_H
#define HF_ASCII_H

/*
 * ASCII-only character helpers.
 *
 * Do NOT use <ctype.h> (isspace/isdigit/isxdigit/tolower...) in code that is
 * linked into a shared object for the Youdao E7 Pro: the Bootlin uClibc-ng
 * toolchain compiles those macros into references to __ctype_b_loc() and
 * __ctype_tolower_loc(), which the device rootfs libc.so.0 (uClibc) does not
 * export. The dynamic loader then fails the whole dlopen() and Falcon reports
 * "could not load module filename '<name>'". These helpers inline to plain
 * comparisons and never touch libc tables.
 */

static inline int hf_is_space(unsigned char c)
{
    return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f' || c == '\v';
}

static inline int hf_is_digit(unsigned char c)
{
    return c >= '0' && c <= '9';
}

static inline int hf_is_xdigit(unsigned char c)
{
    return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
}

static inline int hf_to_lower(unsigned char c)
{
    return (c >= 'A' && c <= 'Z') ? (int)(c + ('a' - 'A')) : (int)c;
}

#endif /* HF_ASCII_H */

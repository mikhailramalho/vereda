// Models of <string.h> and <strings.h> functions, written from the C
// standard (C17 7.24) for programs that call them without a body. memcpy,
// memmove and memset are handled by the walker itself, and so are memcmp,
// bcmp and memchr when their length has a constant bound; their loops here
// run only for a length the walker cannot bound. Each loop runs only
// as far as the result needs, as glibc's do: the walker unrolls every
// iteration, and --unwind bounds each loop. For strlen on a finite object,
// the walker can instead encode the first zero and the guarded read checks
// directly; that reduction has no loop for --unwind to bound.
#include <stddef.h>
#include <locale.h>
#include <stdint.h>

void *memset(void *, int, size_t);
void *malloc(size_t);
void *memcpy(void *, const void *, size_t);
void *memmove(void *, const void *, size_t);
int tolower(int);
void *__VERIFIER_nondet_pointer(void);
int __VERIFIER_nondet_int(void);
unsigned long __VERIFIER_nondet_ulong(void);
// Gives the whole object p points into nondet contents (the walker does).
void __vereda_havoc(void *p);
// Checks an access extent before converting an element count to bytes.
void __vereda_check_memory_extent(int fits, int padding);

// Linked only for threaded programs. Each
// iteration is an ordinary pair of SC byte accesses, even for overlap.
void *memcpy(void *dst, const void *src, size_t n) {
  volatile unsigned char *d = dst;
  const volatile unsigned char *s = src;
  for (size_t i = 0; i < n; ++i)
    d[i] = s[i];
  return dst;
}

void *memmove(void *dst, const void *src, size_t n) {
  volatile unsigned char *d = dst;
  const volatile unsigned char *s = src;
  if ((uintptr_t)d > (uintptr_t)s) {
    while (n) {
      --n;
      d[n] = s[n];
    }
  } else {
    for (size_t i = 0; i < n; ++i)
      d[i] = s[i];
  }
  return dst;
}

void *memset(void *dst, int c, size_t n) {
  volatile unsigned char *d = dst;
  for (size_t i = 0; i < n; ++i)
    d[i] = (unsigned char)c;
  return dst;
}

size_t strlen(const char *s) {
  size_t n = 0;
  while (s[n])
    ++n;
  return n;
}

size_t strnlen(const char *s, size_t max) {
  size_t n = 0;
  while (n < max && s[n])
    ++n;
  return n;
}

int strcmp(const char *a, const char *b) {
  const unsigned char *x = (const unsigned char *)a, *y = (const unsigned char *)b;
  for (;;) {
    unsigned char left = *x, right = *y;
    if (left != right || !left)
      return left - right;
    ++x;
    ++y;
  }
}

int strncmp(const char *a, const char *b, size_t n) {
  const unsigned char *x = (const unsigned char *)a, *y = (const unsigned char *)b;
  for (; n; --n, ++x, ++y)
    if (*x != *y || !*x)
      return *x - *y;
  return 0;
}

char *strcpy(char *dst, const char *src) {
  char *d = dst;
  while ((*d++ = *src++))
    ;
  return dst;
}

char *stpcpy(char *dst, const char *src) {
  while ((*dst = *src)) {
    ++dst;
    ++src;
  }
  return dst;
}

char *strncpy(char *dst, const char *src, size_t n) {
  size_t i = 0;
  for (; i < n && src[i]; ++i)
    dst[i] = src[i];
  memset(dst + i, 0, n - i); // the padding, without a loop
  return dst;
}

char *stpncpy(char *dst, const char *src, size_t n) {
  size_t i = 0;
  for (; i < n && src[i]; ++i)
    dst[i] = src[i];
  char *end = dst + i;
  memset(dst + i, 0, n - i);
  return end;
}

char *strcat(char *dst, const char *src) {
  strcpy(dst + strlen(dst), src);
  return dst;
}

char *strncat(char *dst, const char *src, size_t n) {
  size_t i = strlen(dst);
  size_t j = 0;
  while (j < n && src[j]) {
    dst[i++] = src[j++];
  }
  dst[i] = 0;
  return dst;
}

char *strchr(const char *s, int c) {
  for (;; ++s) {
    if (*s == (char)c)
      return (char *)s;
    if (!*s)
      return NULL;
  }
}

size_t strspn(const char *s, const char *accept) {
  size_t n = 0;
  for (; s[n]; ++n) {
    const char *a;
    for (a = accept; *a && *a != s[n]; ++a)
      ;
    if (!*a)
      break;
  }
  return n;
}

size_t strcspn(const char *s, const char *reject) {
  size_t n = 0;
  for (; s[n]; ++n) {
    const char *r;
    for (r = reject; *r && *r != s[n]; ++r)
      ;
    if (*r)
      break;
  }
  return n;
}

char *strpbrk(const char *s, const char *accept) {
  for (; *s; ++s) {
    const char *a;
    for (a = accept; *a && *a != *s; ++a)
      ;
    if (*a)
      return (char *)s;
  }
  return NULL;
}

// Returns from inside the loop, so that comparing n equal bytes takes n
// iterations and no extra visit to test the count.
int memcmp(const void *a, const void *b, size_t n) {
  const unsigned char *x = a, *y = b;
  if (!n)
    return 0;
  do {
    if (*x != *y)
      return *x - *y;
    ++x;
    ++y;
  } while (--n);
  return 0;
}

int bcmp(const void *a, const void *b, size_t n) { return memcmp(a, b, n); }

void *memchr(const void *s, int c, size_t n) {
  const unsigned char *p = s;
  for (; n; --n, ++p)
    if (*p == (unsigned char)c)
      return (void *)p;
  return NULL;
}

char *strstr(const char *haystack, const char *needle) {
  if (!*needle)
    return (char *)haystack;
  for (; *haystack; ++haystack) {
    const char *h = haystack, *n = needle;
    while (*n && *h == *n) {
      ++h;
      ++n;
    }
    if (!*n)
      return (char *)haystack;
  }
  return NULL;
}

char *strndup(const char *s, size_t n) {
  size_t m = strnlen(s, n);
  char *d = malloc(m + 1);
  if (!d)
    return NULL;
  memcpy(d, s, m);
  d[m] = 0;
  return d;
}

size_t wcslen(const wchar_t *s) {
  size_t n = 0;
  while (s[n])
    ++n;
  return n;
}

// C17 7.29.4.2.1: copies through the first zero wide character inclusive.
wchar_t *wcscpy(wchar_t *dst, const wchar_t *src) {
  wchar_t *d = dst;
  while ((*d++ = *src++))
    ;
  return dst;
}

// POSIX wcpncpy: wcsncpy returning the end of the copied prefix.
wchar_t *wcpncpy(wchar_t *dst, const wchar_t *src, size_t n) {
  __vereda_check_memory_extent(n <= SIZE_MAX / sizeof(wchar_t), 1);
  size_t i = 0;
  for (; i < n && src[i]; ++i)
    dst[i] = src[i];
  memset((char *)dst + i * sizeof(wchar_t), 0, (n - i) * sizeof(wchar_t));
  return dst + i;
}

// C17 7.29.4.2.2: copies at most n wide elements, stops at source zero,
// pads the rest; no extra terminator after n.
wchar_t *wcsncpy(wchar_t *dst, const wchar_t *src, size_t n) {
  wcpncpy(dst, src, n);
  return dst;
}

// Both POSIX duplicates copy the terminator and return null on failure.
#define DEFINE_DUP(NAME, CHAR, LENGTH)                                    \
CHAR *NAME(const CHAR *s) {                                               \
  size_t bytes = (LENGTH(s) + 1) * sizeof(CHAR);                          \
  CHAR *d = malloc(bytes);                                                \
  if (!d)                                                                 \
    return NULL;                                                          \
  return memcpy(d, s, bytes);                                             \
}
DEFINE_DUP(strdup, char, strlen)
DEFINE_DUP(wcsdup, wchar_t, wcslen)
#undef DEFINE_DUP

// C17 7.29.4: the wide-character counterparts of the functions above. wchar_t
// is signed on Linux, and the comparisons compare it as wchar_t.
wchar_t *wmemchr(const wchar_t *s, wchar_t c, size_t n) {
  for (size_t i = 0; i < n; ++i)
    if (s[i] == c)
      return (wchar_t *)&s[i];
  return NULL;
}

wchar_t *wmemset(wchar_t *s, wchar_t c, size_t n) {
  for (size_t i = 0; i < n; ++i)
    s[i] = c;
  return s;
}

int wmemcmp(const wchar_t *a, const wchar_t *b, size_t n) {
  for (size_t i = 0; i < n; ++i)
    if (a[i] != b[i])
      return a[i] < b[i] ? -1 : 1;
  return 0;
}

wchar_t *wmemcpy(wchar_t *d, const wchar_t *s, size_t n) {
  __vereda_check_memory_extent(n <= SIZE_MAX / sizeof(wchar_t), 0);
  return (wchar_t *)memcpy(d, s, n * sizeof(wchar_t));
}

wchar_t *wmemmove(wchar_t *d, const wchar_t *s, size_t n) {
  __vereda_check_memory_extent(n <= SIZE_MAX / sizeof(wchar_t), 0);
  return (wchar_t *)memmove(d, s, n * sizeof(wchar_t));
}

wchar_t *wcschr(const wchar_t *s, wchar_t c) {
  for (;; ++s) {
    if (*s == c)
      return (wchar_t *)s;
    if (!*s)
      return NULL;
  }
}

// Search once per match. Convert the needle before checking for zero
// so an int that narrows to the terminator never advances beyond it.
#define DEFINE_RCHR(NAME, CHAR, ARG, FIND)                                \
CHAR *NAME(const CHAR *s, ARG c) {                                        \
  if (!(CHAR)c)                                                           \
    return FIND(s, 0);                                                    \
  const CHAR *last = NULL;                                                \
  for (const CHAR *p; (p = FIND(s, c)); s = p + 1)                        \
    last = p;                                                             \
  return (CHAR *)last;                                                    \
}
DEFINE_RCHR(strrchr, char, int, strchr)
DEFINE_RCHR(wcsrchr, wchar_t, wchar_t, wcschr)
#undef DEFINE_RCHR

int wcscmp(const wchar_t *a, const wchar_t *b) {
  while (*a && *a == *b) {
    ++a;
    ++b;
  }
  return *a < *b ? -1 : *a > *b;
}

char *index(const char *s, int c) { return strchr(s, c); }

char *rindex(const char *s, int c) { return strrchr(s, c); }

void bzero(void *p, size_t n) { memset(p, 0, n); }

void bcopy(const void *src, void *dst, size_t n) { memmove(dst, src, n); }

void *memccpy(void *dst, const void *src, int c, size_t n) {
  unsigned char *d = dst;
  const unsigned char *s = src;
  for (; n; --n) {
    *d = *s++;
    if (*d++ == (unsigned char)c)
      return d;
  }
  return NULL;
}

int strcasecmp(const char *a, const char *b) {
  const unsigned char *x = (const unsigned char *)a, *y = (const unsigned char *)b;
  while (*x && tolower(*x) == tolower(*y)) {
    ++x;
    ++y;
  }
  return tolower(*x) - tolower(*y);
}

int strncasecmp(const char *a, const char *b, size_t n) {
  const unsigned char *x = (const unsigned char *)a, *y = (const unsigned char *)b;
  for (; n; --n, ++x, ++y)
    if (tolower(*x) != tolower(*y) || !*x)
      return tolower(*x) - tolower(*y);
  return 0;
}

// Collation is strcmp's order in the "C" locale, where a program starts
// (C17 7.11.1.1p4). Once setlocale has been given a locale, strcoll and
// strxfrm give any result; setlocale returns any pointer, as it would
// without a body.
static int c_collation = 1;
// The walker uses this for wide output conversions. A locale request may
// fail, so leaving the C locale only permits non-ASCII conversion success.
volatile int __vereda_c_ctype = 1;
// The same for the decimal point and digit grouping of bodyless output,
volatile int __vereda_c_numeric = 1;
// and for the messages %m writes untranslated.
volatile int __vereda_c_messages = 1;

// "C" and "POSIX" name the C locale, which every implementation has (C17
// 7.11.1.1p3, POSIX), so selecting it cannot fail; any other name, ""
// included, may select another locale. Compared without a loop, so that
// no bound is needed to unwind one.
static int c_locale_name(const char *s) {
  return (s[0] == 'C' && !s[1]) ||
         (s[0] == 'P' && s[1] == 'O' && s[2] == 'S' && s[3] == 'I' && s[4] == 'X' && !s[5]);
}

char *setlocale(int category, const char *locale) {
  if (locale) {
    int c = c_locale_name(locale);
    c_collation = 0;
    if (category == LC_CTYPE || category == LC_ALL)
      __vereda_c_ctype = c;
    if (category == LC_NUMERIC || category == LC_ALL)
      __vereda_c_numeric = c;
    if (category == LC_MESSAGES || category == LC_ALL)
      __vereda_c_messages = c;
  }
  return __VERIFIER_nondet_pointer();
}

int strcoll(const char *a, const char *b) {
  return c_collation ? strcmp(a, b) : __VERIFIER_nondet_int();
}

size_t strxfrm(char *dst, const char *src, size_t n) {
  if (!c_collation) {
    if (n)
      __vereda_havoc(dst);
    return __VERIFIER_nondet_ulong();
  }
  size_t len = strlen(src);
  if (len < n)
    for (size_t i = 0; i <= len; ++i)
      dst[i] = src[i];
  return len;
}

char *strerror(int errnum) { return (char *)(errnum ? "Unknown error" : "Success"); }

// POSIX strtok_r: skips the leading delimiters, then ends the token at the
// next one, if any, and saves where the next call starts.
char *strtok_r(char *str, const char *delim, char **save) {
  if (!str)
    str = *save;
  str += strspn(str, delim);
  if (!*str) {
    *save = str;
    return NULL;
  }
  char *end = str + strcspn(str, delim);
  if (*end)
    *end++ = 0;
  *save = end;
  return str;
}

char *strtok(char *str, const char *delim) {
  static char *save;
  return strtok_r(str, delim, &save);
}

// BSD strsep: unlike strtok, it does not skip leading delimiters, so a
// token can be empty.
char *strsep(char **sp, const char *delim) {
  char *tok = *sp;
  if (!tok)
    return NULL;
  char *end = tok + strcspn(tok, delim);
  if (*end)
    *end++ = 0;
  else
    end = NULL;
  *sp = end;
  return tok;
}

// Capacities and lengths count characters, including for wmemcpy.
// Measure once and copy the fitting prefix in a single call.
#define DEFINE_BOUNDED_COPIES(CHAR, LCPY, LCAT, LENGTH, COPY)             \
size_t LCPY(CHAR *dst, const CHAR *src, size_t size) {                    \
  size_t srclen = LENGTH(src);                                            \
  if (size > 0) {                                                         \
    size_t n = srclen < size - 1 ? srclen : size - 1;                     \
    COPY(dst, src, n);                                                    \
    dst[n] = 0;                                                           \
  }                                                                       \
  return srclen;                                                          \
}                                                                         \
                                                                          \
size_t LCAT(CHAR *dst, const CHAR *src, size_t size) {                    \
  size_t srclen = LENGTH(src);                                            \
  if (size == 0)                                                          \
    return srclen;                                                        \
  size_t dstlen = 0;                                                      \
  while (dstlen < size && dst[dstlen])                                    \
    ++dstlen;                                                             \
  if (dstlen != size) {                                                   \
    size_t n = srclen < size - dstlen - 1 ? srclen : size - dstlen - 1;   \
    COPY(dst + dstlen, src, n);                                           \
    dst[dstlen + n] = 0;                                                  \
  }                                                                       \
  return dstlen + srclen;                                                 \
}
DEFINE_BOUNDED_COPIES(char, strlcpy, strlcat, strlen, memcpy)
DEFINE_BOUNDED_COPIES(wchar_t, wcslcpy, wcslcat, wcslen, wmemcpy)
#undef DEFINE_BOUNDED_COPIES

// glibc fortified copies abort before writing beyond the supplied bound.
void abort(void) __attribute__((noreturn));
void __chk_fail(void) __attribute__((noreturn));

void __chk_fail(void) {
  abort();
}

size_t __strlcpy_chk(char *dst, const char *src, size_t n,
                     size_t destlen) {
  if (destlen < n)
    __chk_fail();
  return strlcpy(dst, src, n);
}

size_t __strlcat_chk(char *dst, const char *src, size_t n,
                     size_t destlen) {
  if (destlen < n)
    __chk_fail();
  return strlcat(dst, src, n);
}

size_t __wcslcpy_chk(wchar_t *dst, const wchar_t *src, size_t n,
                     size_t destlen) {
  if (destlen < n)
    __chk_fail();
  return wcslcpy(dst, src, n);
}

size_t __wcslcat_chk(wchar_t *dst, const wchar_t *src, size_t n,
                     size_t destlen) {
  if (destlen < n)
    __chk_fail();
  return wcslcat(dst, src, n);
}

void *__memset_chk(void *dst, int c, size_t len, size_t destlen) {
  if (len > destlen)
    __chk_fail();
  return memset(dst, c, len);
}

void *__memcpy_chk(void *dst, const void *src, size_t len, size_t destlen) {
  if (len > destlen)
    __chk_fail();
  return memcpy(dst, src, len);
}

void *__memmove_chk(void *dst, const void *src, size_t len, size_t destlen) {
  if (len > destlen)
    __chk_fail();
  return memmove(dst, src, len);
}

void *__mempcpy_chk(void *dst, const void *src, size_t len, size_t destlen) {
  if (len > destlen)
    __chk_fail();
  memcpy(dst, src, len);
  return (char *)dst + len;
}

char *__strcpy_chk(char *dst, const char *src, size_t destlen) {
  size_t srclen = strlen(src);
  if (srclen >= destlen)
    __chk_fail();
  return memcpy(dst, src, srclen + 1);
}

char *__stpcpy_chk(char *dst, const char *src, size_t destlen) {
  // Unlike the wide counterpart, glibc sizes the source before any write.
  size_t len = strlen(src);
  if (len >= destlen)
    __chk_fail();
  memcpy(dst, src, len + 1);
  return dst + len;
}

char *__strncpy_chk(char *dst, const char *src, size_t n, size_t destlen) {
  if (n > destlen)
    __chk_fail();
  return strncpy(dst, src, n);
}

char *__stpncpy_chk(char *dst, const char *src, size_t n, size_t destlen) {
  if (n > destlen)
    __chk_fail();
  return stpncpy(dst, src, n);
}

// Check the supplied bound before each access, preserving prefix writes
// and their actual-object checks when a later character will abort.
char *__strncat_chk(char *dst, const char *src, size_t n, size_t destlen) {
  size_t d = strnlen(dst, destlen);
  if (d == destlen)
    __chk_fail();
  for (size_t i = 0; i < n; ++i) {
    if (d == destlen)
      __chk_fail();
    char c = src[i];
    dst[d++] = c;
    if (!c)
      return dst;
  }
  // As glibc, write the final NUL only when the last character copied was
  // not NUL; a zero count copies none and writes nothing.
  if (n) {
    if (d == destlen)
      __chk_fail();
    dst[d] = 0;
  }
  return dst;
}

char *__strcat_chk(char *dst, const char *src, size_t destlen) {
  return __strncat_chk(dst, src, SIZE_MAX, destlen);
}

// glibc's wide checked sizes count wchar_t elements, rather than bytes.
static size_t checked_wcsnlen(const wchar_t *src, size_t n) {
  size_t len = 0;
  while (len < n && src[len])
    ++len;
  return len;
}

wchar_t *__wmemcpy_chk(wchar_t *dst, const wchar_t *src, size_t n, size_t destlen) {
  if (n > destlen)
    __chk_fail();
  return wmemcpy(dst, src, n);
}

wchar_t *__wmemmove_chk(wchar_t *dst, const wchar_t *src, size_t n, size_t destlen) {
  if (n > destlen)
    __chk_fail();
  return wmemmove(dst, src, n);
}

wchar_t *__wmempcpy_chk(wchar_t *dst, const wchar_t *src, size_t n, size_t destlen) {
  __wmemcpy_chk(dst, src, n, destlen);
  return dst + n;
}

wchar_t *__wmemset_chk(wchar_t *dst, wchar_t c, size_t n, size_t destlen) {
  if (n > destlen)
    __chk_fail();
  return wmemset(dst, c, n);
}

wchar_t *__wcpcpy_chk(wchar_t *dst, const wchar_t *src, size_t destlen) {
  for (size_t i = 0;; ++i) {
    if (i == destlen)
      __chk_fail();
    wchar_t c = src[i];
    dst[i] = c;
    if (!c)
      return dst + i;
  }
}

wchar_t *__wcscpy_chk(wchar_t *dst, const wchar_t *src, size_t destlen) {
  __wcpcpy_chk(dst, src, destlen);
  return dst;
}

wchar_t *__wcsncpy_chk(wchar_t *dst, const wchar_t *src, size_t n, size_t destlen) {
  if (n > destlen)
    __chk_fail();
  return wcsncpy(dst, src, n);
}

wchar_t *__wcpncpy_chk(wchar_t *dst, const wchar_t *src, size_t n, size_t destlen) {
  if (n > destlen)
    __chk_fail();
  return wcpncpy(dst, src, n);
}

wchar_t *__wcsncat_chk(wchar_t *dst, const wchar_t *src, size_t n, size_t destlen) {
  size_t d = checked_wcsnlen(dst, destlen);
  if (d == destlen)
    __chk_fail();
  for (size_t i = 0; i < n; ++i) {
    if (d == destlen)
      __chk_fail();
    wchar_t c = src[i];
    dst[d++] = c;
    if (!c)
      return dst;
  }
  if (n) {
    if (d == destlen)
      __chk_fail();
    dst[d] = 0;
  }
  return dst;
}

wchar_t *__wcscat_chk(wchar_t *dst, const wchar_t *src, size_t destlen) {
  return __wcsncat_chk(dst, src, SIZE_MAX, destlen);
}

char *__strdup(const char *s) {
  return strdup(s);
}

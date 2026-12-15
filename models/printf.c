// Models of the printf functions that write to memory: sprintf, snprintf,
// vsprintf and vsnprintf (C17 7.21.6.5, 7.21.6.6, 7.21.6.12, 7.21.6.13),
// glibc's asprintf and vasprintf, and the _chk forms glibc's headers call
// under _FORTIFY_SOURCE. Each byte is a store to the buffer, so a write
// past its end is one the valid dereference checks (issue #29) will see;
// snprintf writes at most n - 1 bytes and the NUL and leaves the rest of
// the buffer alone. The integer, character, string, pointer, %n and %%
// conversions, with their flags, width, precision and length, write the
// bytes glibc writes in the C locale. A floating conversion writes nondet
// bytes, none of them NUL, as many as the field can take: at least one and
// at most its width or the longest text the conversion can give.
#include <errno.h>
#include <limits.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <wchar.h>

void *malloc(size_t);
void free(void *);
char __VERIFIER_nondet_char(void);
unsigned __VERIFIER_nondet_uint(void);
int __VERIFIER_nondet_int(void);
unsigned long __VERIFIER_nondet_ulong(void);
int __vereda_c_locale(void);
extern int __vereda_c_numeric;
void __VERIFIER_assume(int);
void __vereda_format_unsupported(void);
size_t __vereda_object_size(const void *p);

// Byte len of the text goes to s[len] if len < cap. These are macros so
// that len stays a value, not memory.
#define PUT(c)                                                                             \
  do {                                                                                     \
    if (len < cap)                                                                         \
      s[len] = (c);                                                                        \
    ++len;                                                                                 \
  } while (0)
#define PAD(c, k)                                                                          \
  for (int64_t k_ = (k); k_ > 0; --k_)                                                         \
  PUT(c)

// The text of %s for the string at p, its wide characters narrowed (the C
// locale's %ls) when wide; returns len past it. A function, called with p
// and with glibc's text for a null p, so that the pointer read is never a
// choice of the two: a read through such a choice takes every known byte,
// the format's too, to the memory arrays, and the format no longer folds.
static uint64_t string(char *s, size_t cap, uint64_t len, const void *p, int wide, int prec,
                     int64_t width, int left) {
#define AT(i) (wide ? (char)((const wchar_t *)p)[i] : ((const char *)p)[i])
  // A string with no NUL in its object reads one character past the
  // object's end, which the bounds check reports (C17 7.21.6.1p8: without
  // a precision covering it, the array must hold a NUL), and stops there, so
  // that its length never passes what is left of the object.
  size_t room = __vereda_object_size(p) / (wide ? sizeof(wchar_t) : 1);
  int n = 0;
  while ((prec < 0 || n < prec) && AT(n) && (size_t)n < room)
    ++n;
  if (!left)
    PAD(' ', width - n);
  for (int i = 0; i < n; ++i)
    PUT(AT(i));
  if (left)
    PAD(' ', width - n);
  return len;
#undef AT
}

// C-locale conversion is exact, including glibc's zero-byte Unicode tags.
// Other locales retain both failure and a complete multibyte character.
static int wide_length(wint_t ch, int c_locale) {
  if (ch <= 127)
    return 1;
  if (c_locale)
    return ch >= 0xe0000 && ch <= 0xe007f ? 0 : -1;
  int n = __VERIFIER_nondet_int();
  __VERIFIER_assume(n >= -1 && n <= MB_LEN_MAX);
  return n;
}

static uint64_t wide_bytes(char *s, size_t cap, uint64_t len, wint_t ch, int n,
                         int c_locale) {
  if (ch <= 127 || c_locale) {
    if (n)
      PUT((char)ch);
  } else {
    for (int i = 0; i < n; ++i) {
      char c = __VERIFIER_nondet_char();
      if (!c)
        c = 1;
      PUT(c);
    }
  }
  return len;
}

static uint64_t wide_string(char *s, size_t cap, uint64_t len, const wchar_t *p,
                          int prec, int64_t width, int left, int *failed) {
  int c_locale = __vereda_c_locale();
  size_t room = __vereda_object_size(p) / sizeof(wchar_t), count = 0, total = 0;
  while ((prec < 0 || total < (unsigned)prec) && p[count] && count < room) {
    int n = wide_length(p[count], c_locale);
    if (n < 0) {
      errno = EILSEQ;
      *failed = 1;
      break;
    }
    if (prec >= 0 && (unsigned)n > (unsigned)prec - total)
      break;
    total += n;
    ++count;
  }
  // glibc 2.42 measures right-justified strings before emitting them. With
  // a precision, that first pass detects errors before any padding/text.
  if (*failed && width > 0 && !left && prec >= 0)
    return len;
  if (!left) {
    if (*failed) {
      if (width > 0) {
        PAD(' ', width);
        PUT(' ');
      }
    } else {
      PAD(' ', width - (int)total);
    }
  }
  size_t emit = total;
  if (*failed) {
    // glibc emits whole pieces before an encoding error. In the C locale
    // each non-tag byte is one character; other encodings may fill less
    // than 256 bytes in a piece, so retain any complete-character prefix.
    if (c_locale)
      emit -= emit % 256;
    else {
      emit = __VERIFIER_nondet_ulong();
      if (emit > total)
        emit = total;
    }
  }
  size_t written = 0;
  for (size_t i = 0; i < count && written < emit; ++i) {
    int n = wide_length(p[i], c_locale);
    __VERIFIER_assume(n >= 0 && (unsigned)n <= emit - written);
    len = wide_bytes(s, cap, len, p[i], n, c_locale);
    written += n;
  }
  __VERIFIER_assume(written == emit);
  if (left && !*failed)
    PAD(' ', width - (int)total);
  return len;
}

// An allocation that may fail, under the allocator's own policy (so
// --force-malloc-success applies).
static int allocation_fails(void) {
  void *probe = malloc(1);
  free(probe);
  return !probe;
}

// Writes the text of f and ap to s, at most cap bytes of it, and returns its
// whole length. With nomem, the output is growing allocated memory: glibc
// may fail to grow it before any conversion, which then does not run (no
// later %n store or source read). Failing between two literal characters
// has no effect that failing at the next conversion lacks.
// Locale-dependent grouping preserves a shared count without selecting a
// particular separator or grouping rule. Zero digits are possible at precision
// zero; only the field width supplies a mandatory lower bound.
static uint64_t locale_text(char *s, size_t cap, uint64_t len, uint64_t width,
                            uint64_t most) {
  if (most < width)
    most = width;
  uint64_t k = ((uint64_t)__VERIFIER_nondet_uint() << 32) |
               __VERIFIER_nondet_uint();
  __VERIFIER_assume(k >= width && k <= most);
  size_t avail = len < cap ? cap - len : 0;
  for (size_t j = 0; j < avail && j < k; ++j) {
    char ch = __VERIFIER_nondet_char();
    __VERIFIER_assume(ch != 0);
    s[len + j] = ch;
  }
  return len + k;
}

// Inline the shared engine so a non-allocating entry has no unreachable
// allocation-failure calls in its IR call graph.
static __attribute__((always_inline)) uint64_t format(char *s, size_t cap, const char *f, va_list ap, int *failed,
                     int *nomem) {
  uint64_t len = 0;
  for (; *f; ++f) {
    if (nomem && *f == '%' && allocation_fails()) {
      *nomem = 1;
      break;
    }
    if (*f != '%') {
      PUT(*f);
      continue;
    }
    int left = 0, plus = 0, space = 0, alt = 0, zero = 0, grouped = 0,
        prec = -1;
    int64_t width = 0;
    for (++f;; ++f) {
      if (*f == '-')
        left = 1;
      else if (*f == '+')
        plus = 1;
      else if (*f == ' ')
        space = 1;
      else if (*f == '#')
        alt = 1;
      else if (*f == '0')
        zero = 1;
      else if (*f == '\'')
        grouped = 1;
      else
        break;
    }
    if (*f == '*') {
      width = va_arg(ap, int);
      ++f;
      if (width < 0) {
        left = 1;
        width = -width;
      }
    }
    for (; *f >= '0' && *f <= '9'; ++f) {
      if (width > (INT_MAX - (*f - '0')) / 10) {
        errno = EOVERFLOW;
        *failed = 1;
        return len;
      }
      width = width * 10 + (*f - '0');
    }
    if (*f == '.') {
      prec = 0;
      if (*++f == '*') {
        prec = va_arg(ap, int);
        ++f;
        if (prec < 0)
          prec = -1;
      }
      for (; *f >= '0' && *f <= '9'; ++f) {
        if (prec > (INT_MAX - (*f - '0')) / 10) {
          errno = EOVERFLOW;
          *failed = 1;
          return len;
        }
        prec = prec * 10 + (*f - '0');
      }
    }
    // The length: H for hh, q for ll and j, l for l, z and t (as wide as
    // long on Linux), h and L as written.
    char size = 0;
    if (*f == 'h' || *f == 'l') {
      size = *f;
      if (f[1] == *f) {
        size = size == 'h' ? 'H' : 'q';
        ++f;
      }
      ++f;
    } else if (*f == 'j' || *f == 'q') {
      size = 'q';
      ++f;
    } else if (*f == 'z' || *f == 't') {
      size = 'l';
      ++f;
    } else if (*f == 'L') {
      size = 'L';
      ++f;
    }
    char conv = *f;
    if (!conv)
      break;
    if (conv == 'C' || conv == 'S') { // glibc's %lc and %ls
      conv += 'a' - 'A';
      size = 'l';
    }
    const void *p = conv == 's' || conv == 'p' ? va_arg(ap, const void *) : NULL;
    if (conv == '%') {
      PUT('%');
    } else if (conv == 'c') {
      if (size == 'l' && failed) {
        wint_t ch = va_arg(ap, wint_t);
        int c_locale = __vereda_c_locale();
        int n = wide_length(ch, c_locale);
        if (n < 0) {
          errno = EILSEQ;
          *failed = 1;
          break;
        }
        if (!left)
          PAD(' ', width - n);
        len = wide_bytes(s, cap, len, ch, n, c_locale);
        if (left)
          PAD(' ', width - n);
      } else {
        char c = va_arg(ap, int);
        if (!left)
          PAD(' ', width - 1);
        PUT(c);
        if (left)
          PAD(' ', width - 1);
      }
    } else if (conv == 's' && p) {
      if (size == 'l' && failed) {
        len = wide_string(s, cap, len, p, prec, width, left, failed);
        if (*failed)
          break;
      } else {
        len = string(s, cap, len, p, size == 'l', prec, width, left);
      }
    } else if (conv == 's' || (conv == 'p' && !p)) { // glibc's text for null
      len = string(s, cap, len, conv == 'p' ? "(nil)" : prec < 0 || prec >= 6 ? "(null)" : "",
                   0, conv == 'p' ? -1 : prec, width, left);
    } else if (conv == 'n') {
      void *at = va_arg(ap, void *);
      int count = len > INT_MAX ? -1 : (int)len;
      if (len > INT_MAX)
        errno = EOVERFLOW;
      if (size == 'H')
        *(signed char *)at = count;
      else if (size == 'h')
        *(short *)at = count;
      else if (size == 'l')
        *(long *)at = count;
      else if (size == 'q' || size == 'L')
        *(long long *)at = count;
      else
        *(int *)at = count;
    } else if (conv == 'd' || conv == 'i' || conv == 'u' || conv == 'o' || conv == 'x' ||
               conv == 'X' || conv == 'p') {
      unsigned long long u;
      char sign = 0;
      if (conv == 'p') {
        u = (uintptr_t)p;
        sign = plus ? '+' : space ? ' ' : 0; // glibc signs a non-null pointer
        alt = 1;
        conv = 'x';
        size = sizeof p > 4 ? 'q' : 0;
      } else if (conv == 'd' || conv == 'i') {
        long long v = size == 'l'                   ? va_arg(ap, long)
                      : size == 'q' || size == 'L' ? va_arg(ap, long long)
                                                    : va_arg(ap, int);
        if (size == 'H')
          v = (signed char)v;
        else if (size == 'h')
          v = (short)v;
        sign = v < 0 ? '-' : plus ? '+' : space ? ' ' : 0;
        u = v < 0 ? 0ull - v : v;
      } else {
        u = size == 'l'                   ? va_arg(ap, unsigned long)
            : size == 'q' || size == 'L' ? va_arg(ap, unsigned long long)
                                          : va_arg(ap, unsigned);
        if (size == 'H')
          u = (unsigned char)u;
        else if (size == 'h')
          u = (unsigned short)u;
      }
      if (grouped && !__vereda_c_numeric &&
          (conv == 'd' || conv == 'i' || conv == 'u') && (u || prec != 0)) {
        // Locale grouping is implementation dependent. Preserve bounded
        // output and its count without guessing a locale's separators.
        uint64_t digits = prec > 20 ? (uint64_t)prec : 20;
        uint64_t most = digits + MB_LEN_MAX * (digits - 1) + 1;
        if (most < (uint64_t)width)
          most = width;
        len = locale_text(s, cap, len, width, most);
        continue;
      }
      unsigned base = conv == 'o' ? 8 : conv == 'x' || conv == 'X' ? 16 : 10;
      char ten = conv == 'X' ? 'A' : 'a';
      // The digits, last first, from the end of tmp, each at a fixed place.
      // There is a step for each digit the argument's type can have in the
      // base, whatever the value, and the steps are written out, not
      // looped over: a loop that ends on the value has to be unwound to its
      // longest text, 20 digits, before any bound proves it ended, and the
      // program's own loops are then unwound that far too. nd counts the
      // digits by comparing u with base^k, not by testing the quotients, so
      // a length needs no division (#1326). A value of 32 bits or fewer
      // divides as 32 bits, which the solver finds cheaper.
      char tmp[24];
      int wide = size == 'q' || size == 'L' || (size == 'l' && sizeof(long) > 4);
      int bits = size == 'H' ? 8 : size == 'h' ? 16 : wide ? 64 : 32;
      int most = base == 16  ? bits / 4
                 : base == 8 ? (bits + 2) / 3
                             : bits == 8 ? 3 : bits == 16 ? 5 : bits == 32 ? 10 : 20;
      int nd = 0;
      unsigned long long pk = 1; // base^k at step k; no step needs it past 2^63
// A 64-bit value has 22 digits in base 8, the most of any.
#define UP(M)                                                                              \
  M(0) M(1) M(2) M(3) M(4) M(5) M(6) M(7) M(8) M(9) M(10) M(11) M(12) M(13) M(14) M(15)    \
  M(16) M(17) M(18) M(19) M(20) M(21)
#define DOWN(M)                                                                            \
  M(21) M(20) M(19) M(18) M(17) M(16) M(15) M(14) M(13) M(12) M(11) M(10) M(9) M(8) M(7)   \
  M(6) M(5) M(4) M(3) M(2) M(1) M(0)
#define DIGIT(k)                                                                           \
  if (k < most) {                                                                          \
    unsigned d = v % base;                                                                 \
    tmp[sizeof tmp - 1 - k] = d < 10 ? '0' + d : ten + d - 10;                             \
    if (u >= pk)                                                                           \
      nd = k + 1;                                                                          \
    v /= base;                                                                             \
    pk *= base;                                                                            \
  }
#define COPY(k)                                                                            \
  if (k < most && k < nd)                                                                  \
    PUT(tmp[sizeof tmp - 1 - k]);
      if (wide && base == 10) {
        // Bitwuzla takes far longer on twenty 64-bit divisions by 10^k than
        // on 32-bit ones (#1326), so the value is cut into three pieces
        // below 10^9, with two 64-bit divisions, and each piece's digits
        // are divided as 32 bits.
        unsigned long long hi = u / 1000000000;
        unsigned top = u / 1000000000000000000ull, mid = hi - top * 1000000000ull,
                 v = u - hi * 1000000000;
        DIGIT(0) DIGIT(1) DIGIT(2) DIGIT(3) DIGIT(4) DIGIT(5) DIGIT(6) DIGIT(7) DIGIT(8)
        v = mid;
        DIGIT(9) DIGIT(10) DIGIT(11) DIGIT(12) DIGIT(13) DIGIT(14) DIGIT(15) DIGIT(16) DIGIT(17)
        v = top;
        DIGIT(18) DIGIT(19)
      } else if (wide) {
        unsigned long long v = u;
        UP(DIGIT)
      } else {
        unsigned v = u;
        UP(DIGIT)
      }
      if (!nd && prec) // zero is one digit, or none with a precision of 0
        nd = 1;
      int64_t zeros = prec > nd ? prec - nd : 0;
      if (conv == 'o' && alt && !zeros && (u || !nd))
        zeros = 1;
      int prefix = alt && u && (conv == 'x' || conv == 'X');
      int64_t fill = width - (sign != 0) - 2 * prefix - zeros - nd;
      if (zero && !left && prec < 0 && fill > 0) {
        zeros += fill;
        fill = 0;
      }
      if (!left)
        PAD(' ', fill);
      if (sign)
        PUT(sign);
      if (prefix) {
        PUT('0');
        PUT(conv);
      }
      PAD('0', zeros);
      DOWN(COPY)
      if (left)
        PAD(' ', fill);
    } else if (conv == 'f' || conv == 'F' || conv == 'e' || conv == 'E' || conv == 'g' ||
               conv == 'G' || conv == 'a' || conv == 'A') {
      // Kept in a volatile local: the value is not used, and InstCombine
      // would delete the read with its check that the argument was passed.
      if (size == 'L') {
        volatile long double unused = va_arg(ap, long double);
      } else {
        volatile double unused = va_arg(ap, double);
      }
      // The longest text: sign, digits, point, exponent. %f has as many
      // integer digits as the largest value, 309 for double and 4933 for
      // long double; the exponents have up to 4 digits; %a's mantissa has
      // 13 hex digits after the point for double, 16 for long double.
      unsigned digits = prec < 0 ? 6 : prec;
      unsigned most = conv == 'f' || conv == 'F' ? (size == 'L' ? 4933 : 309) + digits + 2
                      : conv == 'e' || conv == 'E' ? digits + 9
                      : conv == 'g' || conv == 'G' ? (digits ? digits : 1) + 8
                      : (prec < 0 ? 16 : digits) + 12;
      if (grouped && !__vereda_c_numeric) {
        len = locale_text(s, cap, len, width, (uint64_t)most * (1 + MB_LEN_MAX));
        continue;
      }
      if (most < (unsigned)width)
        most = width;
      unsigned lo = (unsigned)width > 1 ? (unsigned)width : 1;
      unsigned k = __VERIFIER_nondet_uint();
      if (k < lo)
        k = lo;
      if (k > most)
        k = lo;
      if (len < cap) {
        size_t avail = cap - len;
        for (unsigned i = 0; i < most; ++i) {
          if ((i < k) & (i < avail)) {
            char c = __VERIFIER_nondet_char();
            if (!c)
              c = 1;
            s[len + i] = c;
          }
        }
      }
      len += k;
    } else {
      // An unknown conversion must not silently disappear: that would
      // invent buffer contents and counts for following %n conversions.
      __vereda_format_unsupported();
    }
  }
  return len;
}

// The result as an int; a length past INT_MAX fails (EOVERFLOW in POSIX).
static int result(uint64_t len) {
  if (len > INT_MAX) {
    errno = EOVERFLOW;
    return -1;
  }
  return (int)len;
}

int vsnprintf(char *s, size_t n, const char *f, va_list ap) {
  int failed = 0;
  uint64_t len = format(s, n ? n - 1 : 0, f, ap, &failed, NULL);
  if (n)
    s[len < n - 1 ? len : n - 1] = 0;
  return failed ? -1 : result(len);
}

int vsprintf(char *s, const char *f, va_list ap) { return vsnprintf(s, SIZE_MAX, f, ap); }

int vasprintf(char **p, const char *f, va_list ap) {
  // One pass, into an object whose size is chosen to be the text's length
  // plus one: each %n store happens once, after the text before it, and no
  // conversion reads its source again. glibc may also fail its final
  // allocation after the last conversion.
  size_t size = __VERIFIER_nondet_ulong();
  __VERIFIER_assume(size > 0);
  char *s = malloc(size);
  int failed = 0, nomem = !s;
  uint64_t len = nomem ? 0 : format(s, size - 1, f, ap, &failed, &nomem);
  if (!failed && !nomem && allocation_fails())
    nomem = 1;
  if (failed || nomem) {
    if (nomem)
      errno = ENOMEM;
    free(s);
    *p = NULL;
    return -1;
  }
  __VERIFIER_assume(size == len + 1);
  s[len] = 0;
  *p = s;
  return result(len);
}

int sprintf(char *s, const char *f, ...) {
  va_list ap;
  va_start(ap, f);
  int r = vsprintf(s, f, ap);
  va_end(ap);
  return r;
}

int snprintf(char *s, size_t n, const char *f, ...) {
  va_list ap;
  va_start(ap, f);
  int r = vsnprintf(s, n, f, ap);
  va_end(ap);
  return r;
}

int asprintf(char **p, const char *f, ...) {
  va_list ap;
  va_start(ap, f);
  int r = vasprintf(p, f, ap);
  va_end(ap);
  return r;
}

// snprintf's supplied bound is checked before any format, argument or
// destination access, even when the text would fit. Keep the ordinary stores
// below: an inflated supplied bound does not establish actual object bounds.
void __chk_fail(void) __attribute__((noreturn));

// The remaining checked forms still use the ordinary formatting rules.
int __vsprintf_chk(char *s, int flag, size_t slen, const char *f, va_list ap) {
  return vsprintf(s, f, ap);
}

int __vsnprintf_chk(char *s, size_t n, int flag, size_t slen, const char *f, va_list ap) {
  if (n > slen)
    __chk_fail();
  return vsnprintf(s, n, f, ap);
}

int __vasprintf_chk(char **p, int flag, const char *f, va_list ap) {
  return vasprintf(p, f, ap);
}

int __sprintf_chk(char *s, int flag, size_t slen, const char *f, ...) {
  va_list ap;
  va_start(ap, f);
  int r = vsprintf(s, f, ap);
  va_end(ap);
  return r;
}

int __snprintf_chk(char *s, size_t n, int flag, size_t slen, const char *f, ...) {
  va_list ap;
  va_start(ap, f);
  int r = __vsnprintf_chk(s, n, flag, slen, f, ap);
  va_end(ap);
  return r;
}

int __asprintf_chk(char **p, int flag, const char *f, ...) {
  va_list ap;
  va_start(ap, f);
  int r = vasprintf(p, f, ap);
  va_end(ap);
  return r;
}

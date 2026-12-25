// Models of <stdlib.h> functions, written from the C standard (C17 7.22),
// and of POSIX and glibc functions that allocate their result.
#include <dirent.h>
#include <errno.h>
#include <glob.h>
#include <float.h>
#include <fenv.h>
#include <inttypes.h>
#include <limits.h>
#include <netdb.h>
#include <stdlib.h>

void *malloc(size_t);
void free(void *);
void *memcpy(void *, const void *, size_t);
// The bytes from p to the end of its object; the walker computes it.
size_t __vereda_object_size(const void *p);
// The walker's checks of free(p), without the free.
void __vereda_check_free(void *p);
void *memalign(size_t, size_t);
int __VERIFIER_nondet_int(void);
unsigned long __VERIFIER_nondet_ulong(void);
void __VERIFIER_assume(int);
// Gives the whole object p points into nondet contents (the walker does).
void __vereda_havoc(void *p);

// A new object with the old contents up to the smaller size, as glibc
// does; realloc(p, 0) frees p and returns null, as glibc does. On failure
// the old object stays. A p that free could not take is undefined even
// where the allocation fails (C17 7.22.3.5p3), so it is checked first.
void *realloc(void *p, size_t n) {
  if (!p)
    return malloc(n);
  __vereda_check_free(p);
  if (!n) {
    free(p);
    return NULL;
  }
  void *q = malloc(n);
  if (!q)
    return NULL;
  size_t old = __vereda_object_size(p);
  memcpy(q, p, old < n ? old : n);
  free(p);
  return q;
}

// reallocarray (glibc 2.26, POSIX 2024): realloc of n * size bytes, but
// null with errno ENOMEM where the product overflows, p left as it was.
void *reallocarray(void *p, size_t n, size_t size) {
  size_t bytes;
  if (__builtin_mul_overflow(n, size, &bytes)) {
    errno = ENOMEM;
    return NULL;
  }
  return realloc(p, bytes);
}

// realpath (POSIX): the absolute path of path, len characters and a NUL,
// in resolved, which must hold PATH_MAX bytes, or with a null resolved in
// a new object of len + 1 bytes, as glibc allocates. getcwd (POSIX): the
// working directory's, in buf of size bytes, null with ERANGE where it
// does not fit and EINVAL for a size of 0; with a null buf glibc
// allocates size bytes, or len + 1 for a size of 0. The characters are
// not modelled. Either may fail (ENOENT, EACCES, ...), and errno may
// change at any call (POSIX 2.3).
char *realpath(const char *path, char *resolved) {
  errno = __VERIFIER_nondet_int();
  size_t len = __VERIFIER_nondet_ulong();
  if (!len || len >= PATH_MAX)
    return NULL;
  if (!resolved && !(resolved = malloc(len + 1)))
    return NULL;
  __vereda_havoc(resolved);
  resolved[len] = 0;
  return resolved;
}

char *getcwd(char *buf, size_t size) {
  errno = __VERIFIER_nondet_int();
  size_t len = __VERIFIER_nondet_ulong();
  if (!len || len >= PATH_MAX || (buf && !size) || (size && len >= size))
    return NULL;
  if (!buf && !(buf = malloc(size ? size : len + 1)))
    return NULL;
  __vereda_havoc(buf);
  buf[len] = 0;
  return buf;
}

// glibc's: realpath(path, NULL), and getcwd(NULL, 0) unless $PWD names the
// working directory, which gives the same allocation.
char *canonicalize_file_name(const char *path) { return realpath(path, NULL); }
char *get_current_dir_name(void) { return getcwd(NULL, 0); }

// C17 7.22.4.6: null or a string the library owns, in a static buffer: an
// object on the heap would be left unfreed for valid-memcleanup.
char *getenv(const char *name) {
  static char value[128];
  if (__VERIFIER_nondet_int())
    return NULL;
  __vereda_havoc(value);
  value[__VERIFIER_nondet_ulong() % sizeof value] = 0;
  return value;
}

// scandir (POSIX): reads n entries of dir, each into a new object, keeps
// those filter accepts (all with a null filter) in a new array stored in
// *namelist, sorted with compar where given, and frees the others; -1
// where dir cannot be read or memory runs out, everything freed, as glibc
// does. The entries' contents are not modelled.
int scandir(const char *dir, struct dirent ***namelist,
            int (*filter)(const struct dirent *),
            int (*compar)(const struct dirent **, const struct dirent **)) {
  errno = __VERIFIER_nondet_int();
  int n = __VERIFIER_nondet_int();
  if (n < 0)
    return -1;
  struct dirent **v = NULL;
  if (n && !(v = calloc(n, sizeof *v)))
    return -1;
  int k = 0;
  for (int i = 0; i < n; ++i) {
    struct dirent *d = malloc(sizeof *d);
    if (!d) {
      while (k)
        free(v[--k]);
      free(v);
      return -1;
    }
    __vereda_havoc(d);
    if (!filter || filter(d))
      v[k++] = d;
    else
      free(d);
  }
  if (compar)
    qsort(v, k, sizeof *v, (int (*)(const void *, const void *))compar);
  *namelist = v;
  return k;
}

// glob (POSIX): adds n names matching pattern, each in a new object, to
// gl_pathv after gl_offs null pointers (GLOB_DOOFFS) and, with GLOB_APPEND,
// the names of earlier calls, and ends it with a null pointer. It fails
// with GLOB_NOSPACE, with GLOB_ABORTED where a directory cannot be read and
// errfunc returns nonzero or GLOB_ERR is set, and with GLOB_NOMATCH where
// nothing matches, unless GLOB_NOCHECK makes the pattern the one name; the
// names added before a failure stay, as POSIX allows. The names are not
// modelled. globfree frees what glob allocated, as glibc's does.
int glob(const char *pattern, int flags, int (*errfunc)(const char *, int), glob_t *g) {
  if (!(flags & GLOB_DOOFFS))
    g->gl_offs = 0;
  if (!(flags & GLOB_APPEND)) {
    g->gl_pathc = 0;
    g->gl_pathv = NULL;
  }
  size_t n = __VERIFIER_nondet_ulong();
  int r = 0;
  if (__VERIFIER_nondet_int() &&
      ((errfunc && errfunc(pattern, __VERIFIER_nondet_int())) || (flags & GLOB_ERR)))
    r = GLOB_ABORTED;
  else if (!n && (flags & GLOB_NOCHECK))
    n = 1;
  else if (!n)
    r = GLOB_NOMATCH;
  if (!n && (g->gl_pathv || !(flags & GLOB_DOOFFS)))
    return r;
  size_t old = g->gl_offs + g->gl_pathc, max = SIZE_MAX / sizeof(char *);
  if (old >= max || n >= max - old)
    return GLOB_NOSPACE;
  char **v = g->gl_pathv ? realloc(g->gl_pathv, (old + n + 1) * sizeof *v)
                         : calloc(old + n + 1, sizeof *v);
  if (!v)
    return GLOB_NOSPACE;
  g->gl_pathv = v;
  v[old] = NULL;
  for (size_t i = 0; i < n; ++i) {
    size_t len = __VERIFIER_nondet_ulong();
    __VERIFIER_assume(len < PATH_MAX);
    char *s = malloc(len + 1);
    if (!s)
      return GLOB_NOSPACE;
    __vereda_havoc(s);
    s[len] = 0;
    v[old + i] = s;
    v[old + i + 1] = NULL;
    ++g->gl_pathc;
  }
  return r;
}

void globfree(glob_t *g) {
  if (!g->gl_pathv)
    return;
  for (size_t i = 0; i < g->gl_pathc; ++i)
    free(g->gl_pathv[g->gl_offs + i]);
  free(g->gl_pathv);
  g->gl_pathv = NULL;
}

// getaddrinfo (POSIX): a list of one or more addresses in *res, each in a
// new object that holds its socket address too, the first with a canonical
// name in an object of its own under AI_CANONNAME, as glibc allocates them
// for freeaddrinfo; or an EAI_ code (negative in glibc), EAI_NONAME where
// node and service are both null and EAI_BADFLAGS for AI_CANONNAME without
// a node. The fields are not modelled.
int getaddrinfo(const char *node, const char *service, const struct addrinfo *hints,
                struct addrinfo **res) {
  if (!node && !service)
    return EAI_NONAME;
  int canon = hints && (hints->ai_flags & AI_CANONNAME);
  if (canon && !node)
    return EAI_BADFLAGS;
  int e = __VERIFIER_nondet_int();
  if (e) {
    __VERIFIER_assume(e < 0);
    return e;
  }
  struct addrinfo *head = NULL, **p = &head;
  do {
    struct addrinfo *a = malloc(sizeof *a + sizeof(struct sockaddr_storage));
    if (!a) {
      freeaddrinfo(head);
      return EAI_MEMORY;
    }
    __vereda_havoc(a);
    __VERIFIER_assume(a->ai_addrlen <= sizeof(struct sockaddr_storage));
    a->ai_addr = (struct sockaddr *)(a + 1);
    a->ai_canonname = NULL;
    a->ai_next = NULL;
    *p = a;
    p = &a->ai_next;
  } while (__VERIFIER_nondet_int());
  if (canon) {
    size_t len = __VERIFIER_nondet_ulong();
    __VERIFIER_assume(len < NI_MAXHOST);
    if (!(head->ai_canonname = malloc(len + 1))) {
      freeaddrinfo(head);
      return EAI_MEMORY;
    }
    __vereda_havoc(head->ai_canonname);
    head->ai_canonname[len] = 0;
  }
  *res = head;
  return 0;
}

void freeaddrinfo(struct addrinfo *ai) {
  while (ai) {
    struct addrinfo *p = ai;
    ai = ai->ai_next;
    free(p->ai_canonname);
    free(p);
  }
}

// Any value from 0 to RAND_MAX (C17 7.22.2.1), whatever the seed: srand does
// nothing.
void srand(unsigned seed) { (void)seed; }

int rand(void) {
  int r = __VERIFIER_nondet_int();
  __VERIFIER_assume(r >= 0 && r <= 2147483647); // glibc's RAND_MAX
  return r;
}

// C17 7.22.3.1: null for an alignment the implementation does not support,
// here one that is not a power of two (errno EINVAL, as glibc); C17 dropped
// C11's rule that n be a multiple of it. The object comes from malloc, so
// free takes it, at an address that is a multiple of align.
void *aligned_alloc(size_t align, size_t n) {
  if (!align || (align & (align - 1))) {
    errno = EINVAL;
    return NULL;
  }
  void *p = malloc(n);
  __VERIFIER_assume(((uintptr_t)p & (align - 1)) == 0);
  return p;
}

// POSIX: align must be a power of two and a multiple of sizeof(void *);
// there is no condition on n. *p is written only on success, and a null
// from malloc(0) is a success.
int posix_memalign(void **p, size_t align, size_t n) {
  if (!align || (align & (align - 1)) || align % sizeof(void *))
    return EINVAL;
  void *q = aligned_alloc(align, n);
  if (n && !q)
    return ENOMEM;
  *p = q;
  return 0;
}

// The obsolete memalign (glibc's <malloc.h>) does not fail on an alignment
// that is not a power of two: glibc takes 0 to 16 as malloc does and rounds
// a larger one up. Such an alignment is plain malloc here, which promises
// less alignment than glibc gives. valloc aligns to the page, 4096 bytes.
void *memalign(size_t align, size_t n) {
  return !align || (align & (align - 1)) ? malloc(n) : aligned_alloc(align, n);
}
void *valloc(size_t n) { return aligned_alloc(4096, n); }

// Quotient and remainder, truncated toward zero (C17 7.22.6.2); imaxdiv is
// <inttypes.h>'s (C17 7.8.2.2). imaxabs (C17 7.8.2.1) gives the absolute
// value; its INTMAX_MIN case is undefined. A struct result of a bodyless
// call is unsupported, so these need their bodies.
div_t div(int n, int d) { return (div_t){n / d, n % d}; }
ldiv_t ldiv(long n, long d) { return (ldiv_t){n / d, n % d}; }
lldiv_t lldiv(long long n, long long d) { return (lldiv_t){n / d, n % d}; }
imaxdiv_t imaxdiv(intmax_t n, intmax_t d) { return (imaxdiv_t){n / d, n % d}; }
intmax_t imaxabs(intmax_t n) { return n < 0 ? -n : n; }

// atoi, atol and atoll share one reader; it accumulates in unsigned long long,
// so the model wraps where an out-of-range result is undefined in C.
static unsigned long long atoi_helper(const char *s) {
  while (*s == ' ' || (*s >= '\t' && *s <= '\r'))
    ++s;
  int neg = *s == '-';
  if (*s == '-' || *s == '+')
    ++s;
  unsigned long long n = 0;
  for (; *s >= '0' && *s <= '9'; ++s)
    n = n * 10 + (*s - '0');
  return neg ? -n : n;
}

int atoi(const char *s) { return atoi_helper(s); }
long atol(const char *s) { return atoi_helper(s); }
long long atoll(const char *s) { return atoi_helper(s); }

// C17 7.22.5.1.
void *bsearch(const void *key, const void *base, size_t nmemb, size_t size,
              int (*compar)(const void *, const void *)) {
  size_t lo = 0, hi = nmemb;
  while (lo < hi) {
    size_t mid = lo + (hi - lo) / 2;
    const char *p = (const char *)base + mid * size;
    int r = compar(key, p);
    if (!r)
      return (void *)p;
    if (r < 0)
      hi = mid;
    else
      lo = mid + 1;
  }
  return NULL;
}

// C17 7.22.5.2, as an insertion sort. Elements are swapped whole, through
// a buffer of an element's size: a byte at a time, the swap was a loop that
// had to be unwound once per byte of an element.
void qsort(void *base, size_t nmemb, size_t size,
           int (*compar)(const void *, const void *)) {
  // An array of two or more elements is at least twice an element's size,
  // so past this test the buffer stays within PTRDIFF_MAX; with fewer, size
  // can be anything.
  if (nmemb < 2)
    return;
  char *b = base;
  char t[size ? size : 1];
  for (size_t i = 1; i < nmemb; ++i)
    for (size_t j = i; j; --j) {
      char *p = b + (j - 1) * size, *q = p + size;
      if (compar(p, q) <= 0)
        break;
      memcpy(t, p, size);
      memcpy(p, q, size);
      memcpy(q, t, size);
    }
}

// The value of digit c in bases up to 36, or 36 if c is no digit.
static int digit(int c) {
  if (c >= '0' && c <= '9')
    return c - '0';
  c |= 32;
  return c >= 'a' && c <= 'z' ? c - 'a' + 10 : 36;
}

// Reads an integer as strtol and its kin do (C17 7.22.1.4), for a type whose
// largest value is max, signed or not. Past the type's range it sets errno to
// ERANGE and gives the nearest limit; an unsigned type negates in its own
// arithmetic, so "-1" gives its largest value. A base C does not define
// sets errno to EINVAL, as glibc does.
static unsigned long long strto(const char *nptr, char **endptr, int base,
                                unsigned long long max, int sign) {
  if (base < 0 || base == 1 || base > 36) {
    errno = EINVAL;
    return 0;
  }
  const char *s = nptr;
  while (*s == ' ' || (*s >= '\t' && *s <= '\r'))
    ++s;
  int neg = *s == '-';
  if (*s == '-' || *s == '+')
    ++s;
  if ((base == 0 || base == 16) && s[0] == '0' && (s[1] | 32) == 'x' && digit(s[2]) < 16) {
    s += 2;
    base = 16;
  } else if (!base)
    base = *s == '0' ? 8 : 10;
  unsigned long long limit = max + (sign && neg), n = 0;
  unsigned long long cutoff = limit / base;
  int lastDigit = limit % base;
  int over = 0;
  const char *start = s;
  for (int d; (d = digit(*s)) < base; ++s) {
    if (n > cutoff || (n == cutoff && d > lastDigit))
      over = 1;
    else
      n = n * base + d;
  }
  if (endptr)
    *endptr = (char *)(s == start ? nptr : s);
  if (over) {
    errno = ERANGE;
    return sign && neg ? -limit : max;
  }
  return neg ? -n : n;
}

long strtol(const char *s, char **end, int base) { return strto(s, end, base, LONG_MAX, 1); }
unsigned long strtoul(const char *s, char **end, int base) {
  return strto(s, end, base, ULONG_MAX, 0);
}
long long strtoll(const char *s, char **end, int base) { return strto(s, end, base, LLONG_MAX, 1); }
unsigned long long strtoull(const char *s, char **end, int base) {
  return strto(s, end, base, ULLONG_MAX, 0);
}

// C17 7.22.1.3, in the C locale. Counters saturate beyond every supported
// floating format's range, but scanning always continues to the exact end.
struct fp_subject {
  unsigned long long n;
  int neg, kind, hex, digits, exponent, over, range_unknown;
};

static int fp_word(const char *s, const char *word) {
  while (*word) {
    if ((*s | 32) != *word++)
      return 0;
    ++s;
  }
  return 1;
}

static void strtofp(const char *nptr, char **endptr, struct fp_subject *out) {
  struct fp_subject r = {0};
  const char *s = nptr;
  while (*s == ' ' || (*s >= '\t' && *s <= '\r'))
    ++s;
  r.neg = *s == '-';
  if (*s == '-' || *s == '+')
    ++s;
  if (fp_word(s, "inf")) {
    s += 3;
    if (fp_word(s, "inity"))
      s += 5;
    r.kind = 2;
  } else if (fp_word(s, "nan")) {
    s += 3;
    r.kind = 3;
    if (*s == '(') {
      const char *p = s + 1;
      while ((*p >= '0' && *p <= '9') || (*p >= 'a' && *p <= 'z') ||
             (*p >= 'A' && *p <= 'Z') || *p == '_')
        ++p;
      if (*p == ')')
        s = p + 1;
    }
  } else {
    if (s[0] == '0' && (s[1] | 32) == 'x' &&
        (digit(s[2]) < 16 || (s[2] == '.' && digit(s[3]) < 16))) {
      r.hex = 1;
      s += 2;
    }
    int base = r.hex ? 16 : 10, fraction = 0;
    unsigned long long cutoff = r.hex ? ULLONG_MAX / 16 : ULLONG_MAX / 10;
    int last = r.hex ? 15 : ULLONG_MAX % 10;
    for (;;) {
      int d = digit(*s);
      if (d < base) {
        r.kind = 1;
        if (r.n || d) {
          if (r.digits < 100000)
            ++r.digits;
          else
            r.range_unknown = 1;
          if (r.n > cutoff || (r.n == cutoff && d > last))
            r.over = 1;
          else
            r.n = (r.hex ? r.n << 4 : r.n * 10) + d;
        }
        if (fraction) {
          if (r.exponent > -100000)
            r.exponent -= r.hex ? 4 : 1;
          else {
            r.over = 1;
            r.range_unknown = 1;
          }
        }
        ++s;
      } else if (*s == '.' && !fraction) {
        fraction = 1;
        ++s;
      } else
        break;
    }
    if (r.kind && (*s | 32) == (r.hex ? 'p' : 'e')) {
      const char *p = s + 1;
      int neg = *p == '-', e = 0;
      if (*p == '-' || *p == '+')
        ++p;
      if (digit(*p) < 10) {
        do {
          if (e < 200000)
            e = e * 10 + digit(*p);
          else
            r.range_unknown = 1;
          ++p;
        } while (digit(*p) < 10);
        r.exponent += neg ? -e : e;
        s = p;
      }
    }
  }
  if (endptr)
    *endptr = (char *)(r.kind ? s : nptr);
  *out = r;
}

float __VERIFIER_nondet_float(void);
double __VERIFIER_nondet_double(void);
long double __VERIFIER_nondet_long_double(void);

// Exact binary scales, built from the IEEE encodings used by our x86 targets.
// This avoids symbolic floating operations for every step of exponentiation.
static float fp_scale_f(int e) {
  union { unsigned u; float f; } v;
  v.u = e >= -126 ? (unsigned)(e + 127) << 23
                  : 1u << (e + 149);
  return v.f;
}
static double fp_scale_d(int e) {
  union { unsigned long long u; double f; } v;
  v.u = e >= -1022 ? (unsigned long long)(e + 1023) << 52
                   : 1ull << (e + 1074);
  return v.f;
}
static long double fp_scale_l(int e) {
  union { struct { unsigned long long mant; unsigned short exp; } bits;
          long double f; } v = {0};
  v.bits.mant = e >= -16382 ? 1ull << 63 : 1ull << (e + 16445);
  v.bits.exp = e >= -16382 ? e + 16383 : 0;
  return v.f;
}

// Balanced decimal tables contain only powers admitted by each format.
// The exact-path range check ensures that the index is in the chosen table.
#define FP_POW10_10(TYPE, e) \
  (e <= 5 ? \
    (e <= 2 ? \
      (e <= 1 ? (e <= 0 ? (TYPE)1e0L : (TYPE)1e1L) : (TYPE)1e2L) \
    : \
      (e <= 4 ? (e <= 3 ? (TYPE)1e3L : (TYPE)1e4L) : (TYPE)1e5L)) \
  : \
    (e <= 8 ? \
      (e <= 7 ? (e <= 6 ? (TYPE)1e6L : (TYPE)1e7L) : (TYPE)1e8L) \
    : \
      (e <= 9 ? (TYPE)1e9L : (TYPE)1e10L)))
#define FP_POW10_22(TYPE, e) \
  (e <= 11 ? \
    (e <= 5 ? \
      (e <= 2 ? \
        (e <= 1 ? (e <= 0 ? (TYPE)1e0L : (TYPE)1e1L) : (TYPE)1e2L) \
      : \
        (e <= 4 ? (e <= 3 ? (TYPE)1e3L : (TYPE)1e4L) : (TYPE)1e5L)) \
    : \
      (e <= 8 ? \
        (e <= 7 ? (e <= 6 ? (TYPE)1e6L : (TYPE)1e7L) : (TYPE)1e8L) \
      : \
        (e <= 10 ? (e <= 9 ? (TYPE)1e9L : (TYPE)1e10L) : (TYPE)1e11L))) \
  : \
    (e <= 17 ? \
      (e <= 14 ? \
        (e <= 13 ? (e <= 12 ? (TYPE)1e12L : (TYPE)1e13L) : (TYPE)1e14L) \
      : \
        (e <= 16 ? (e <= 15 ? (TYPE)1e15L : (TYPE)1e16L) : (TYPE)1e17L)) \
    : \
      (e <= 20 ? \
        (e <= 19 ? (e <= 18 ? (TYPE)1e18L : (TYPE)1e19L) : (TYPE)1e20L) \
      : \
        (e <= 21 ? (TYPE)1e21L : (TYPE)1e22L))))
#define FP_POW10_27(TYPE, e) \
  (e <= 13 ? \
    (e <= 6 ? \
      (e <= 3 ? \
        (e <= 1 ? \
          (e <= 0 ? (TYPE)1e0L : (TYPE)1e1L) \
        : \
          (e <= 2 ? (TYPE)1e2L : (TYPE)1e3L)) \
      : \
        (e <= 5 ? (e <= 4 ? (TYPE)1e4L : (TYPE)1e5L) : (TYPE)1e6L)) \
    : \
      (e <= 10 ? \
        (e <= 8 ? \
          (e <= 7 ? (TYPE)1e7L : (TYPE)1e8L) \
        : \
          (e <= 9 ? (TYPE)1e9L : (TYPE)1e10L)) \
      : \
        (e <= 12 ? (e <= 11 ? (TYPE)1e11L : (TYPE)1e12L) : (TYPE)1e13L))) \
  : \
    (e <= 20 ? \
      (e <= 17 ? \
        (e <= 15 ? \
          (e <= 14 ? (TYPE)1e14L : (TYPE)1e15L) \
        : \
          (e <= 16 ? (TYPE)1e16L : (TYPE)1e17L)) \
      : \
        (e <= 19 ? (e <= 18 ? (TYPE)1e18L : (TYPE)1e19L) : (TYPE)1e20L)) \
    : \
      (e <= 24 ? \
        (e <= 22 ? \
          (e <= 21 ? (TYPE)1e21L : (TYPE)1e22L) \
        : \
          (e <= 23 ? (TYPE)1e23L : (TYPE)1e24L)) \
      : \
        (e <= 26 ? (e <= 25 ? (TYPE)1e25L : (TYPE)1e26L) : (TYPE)1e27L))))

// The integer and scale must both be exact in the destination format. One
// multiplication/division then rounds once, including for strtof. Outside
// this range a wrong rounding would be a wrong answer; nondeterminism is not.
// Linked model arithmetic rounds to nearest. Directed modes use the bounded
// fallback, which permits signed results and finite overflow endpoints.
// Powers 10^10, 10^22 and 10^27 fit binary significands of 24, 53 and
// 64 bits exactly. Hexadecimal scaling includes subnormal powers of two.
// SUB10 is the least integer k with 10^k >= the smallest subnormal:
// -44 for binary32, -323 for binary64, and -4950 for x87 extended.
#define FP_MODEL(NAME, TYPE, NONDET, SCALE, MANT, DEC, POW, MINEXP, MAXEXP, MIN10, MAX10, SUB10, MIN, MAX, INF, NAN) \
TYPE NAME(const char *s, char **end) { \
  struct fp_subject r; \
  strtofp(s, end, &r); \
  TYPE v; \
  if (!r.kind) return 0; \
  if (r.kind == 2) v = INF; \
  else if (r.kind == 3) v = NAN; \
  /* Accumulation never wraps: n == 0 still means all zero digits when \
     an extremely long fraction has clipped the exponent counter. */ \
  else if (!r.n) v = 0; \
  else { \
    int exact = !r.over && fegetround() == FE_TONEAREST; \
    /* n is exact iff its odd part has at most MANT bits: equivalently, \
       n / 2^MANT is smaller than its lowest set bit. */ \
    if (MANT < 64 && (r.n >> (MANT % 64)) >= (r.n & -r.n)) exact = 0; \
    if (!r.hex && (r.digits > DEC || r.exponent < -POW || r.exponent > POW)) exact = 0; \
    if (r.hex && (r.exponent < MINEXP - MANT || r.exponent > MAXEXP - 1)) exact = 0; \
    if (exact) { \
      int e = r.exponent < 0 ? -r.exponent : r.exponent; \
      TYPE scale; \
      if (r.hex) scale = SCALE(r.exponent); \
      else scale = POW == 10 ? FP_POW10_10(TYPE, e) : \
                   POW == 22 ? FP_POW10_22(TYPE, e) : FP_POW10_27(TYPE, e); \
      v = (TYPE)r.n; \
      if (!r.hex && r.exponent < 0) v /= scale; else v *= scale; \
      if (v == INF) errno = ERANGE; \
    } else { \
      /* Decimal magnitude lies in [10^order, 10^(order+1)); hex lies \
         in [2^order, 2^(order+4)), since its leading digit has 1..4 bits. \
         Clipped counters cannot justify either bound. */ \
      int order = r.exponent + (r.hex ? 4 * (r.digits - 1) : r.digits - 1); \
      int normal = r.hex ? order >= MINEXP - 1 : order >= MIN10; \
      int nonzero = r.hex ? order >= MINEXP - MANT \
                          : order >= SUB10; \
      int finite = r.hex ? order + 4 <= MAXEXP - 1 : order < MAX10; \
      v = NONDET(); \
      __VERIFIER_assume(v >= 0); \
      if (!r.range_unknown && normal) __VERIFIER_assume(v >= MIN); \
      if (!r.range_unknown && nonzero) __VERIFIER_assume(v > 0); \
      if (!r.range_unknown && finite) __VERIFIER_assume(v <= MAX); \
      if (v == 0) v = 0; \
      /* glibc can report a tiny input rounded up to MIN, or overflow \
         rounded to MAX instead of infinity in a directed mode. */ \
      int endpoint = (v == MIN && (r.range_unknown || !normal)) || \
          (v == MAX && (r.range_unknown || !finite) && fegetround() != FE_TONEAREST); \
      if (v == INF || ((v < MIN || endpoint) && __VERIFIER_nondet_int())) errno = ERANGE; \
    } \
  } \
  return r.neg ? -v : v; \
}

FP_MODEL(strtof, float, __VERIFIER_nondet_float, fp_scale_f, FLT_MANT_DIG, 15, 10,
         FLT_MIN_EXP, FLT_MAX_EXP, FLT_MIN_10_EXP, FLT_MAX_10_EXP, -44,
         FLT_MIN, FLT_MAX, __builtin_inff(), __builtin_nanf(""))
FP_MODEL(strtod, double, __VERIFIER_nondet_double, fp_scale_d, DBL_MANT_DIG, 15, 22,
         DBL_MIN_EXP, DBL_MAX_EXP, DBL_MIN_10_EXP, DBL_MAX_10_EXP, -323,
         DBL_MIN, DBL_MAX, __builtin_inf(), __builtin_nan(""))
FP_MODEL(strtold, long double, __VERIFIER_nondet_long_double, fp_scale_l, LDBL_MANT_DIG,
         19, 27, LDBL_MIN_EXP, LDBL_MAX_EXP, LDBL_MIN_10_EXP, LDBL_MAX_10_EXP, -4950,
         LDBL_MIN, LDBL_MAX, __builtin_infl(), __builtin_nanl(""))
#undef FP_MODEL
#undef FP_POW10_10
#undef FP_POW10_22
#undef FP_POW10_27

// glibc's internal entry points; grouping is ignored in the C locale.
float __strtof_internal(const char *s, char **end, int group) {
  (void)group;
  return strtof(s, end);
}
double __strtod_internal(const char *s, char **end, int group) {
  (void)group;
  return strtod(s, end);
}
long double __strtold_internal(const char *s, char **end, int group) {
  (void)group;
  return strtold(s, end);
}

// C17 7.22.4.2: atexit registers f, called without arguments when the
// program ends normally; at least 32 registrations must succeed. glibc takes
// any number, here 32, and a 33rd fails. on_exit (glibc) puts g on the same
// list, called with the exit status and arg. ir calls __vereda_atexit_run
// before each exit and at each return of the entry function (7.22.4.4p3,
// 5.1.2.2.3); it calls them last first, and one a handler registers runs
// next, as glibc.
static struct {
  void (*f)(void);
  void (*g)(int, void *);
  void *arg;
} exit_handlers[32];
static unsigned exit_count;

int atexit(void (*f)(void)) {
  if (exit_count == 32)
    return -1;
  exit_handlers[exit_count].f = f;
  exit_handlers[exit_count++].g = 0;
  return 0;
}

int on_exit(void (*g)(int, void *), void *arg) {
  if (exit_count == 32)
    return -1;
  exit_handlers[exit_count].g = g;
  exit_handlers[exit_count++].arg = arg;
  return 0;
}

void __vereda_atexit_run(int status) {
  while (exit_count) {
    --exit_count;
    if (exit_handlers[exit_count].g)
      exit_handlers[exit_count].g(status, exit_handlers[exit_count].arg);
    else
      exit_handlers[exit_count].f();
  }
}

// C17 7.22.4.3 and 7.22.4.7: quick_exit calls what at_quick_exit registered,
// last first, and nothing atexit did. ir puts the run before each quick_exit.
static void (*quick_handlers[32])(void);
static unsigned quick_count;

int at_quick_exit(void (*f)(void)) {
  if (quick_count == 32)
    return -1;
  quick_handlers[quick_count++] = f;
  return 0;
}

void __vereda_quick_exit_run(void) {
  while (quick_count)
    quick_handlers[--quick_count]();
}

unsigned long __strtoul_internal(const char *s, char **end, int base, int group) {
  // The supported C locale has no thousands separator or digit grouping.
  (void)group;
  return strtoul(s, end, base);
}

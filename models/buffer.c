// Bounded string outputs. Text is abstract; only the output contracts are kept.
#include <arpa/inet.h>
#include <errno.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
int __VERIFIER_nondet_int(void);
unsigned long __VERIFIER_nondet_ulong(void);
char __VERIFIER_nondet_char(void);
void __VERIFIER_assume(int);

// Havoc only the supplied range, preserving adjacent caller data.
static void bytes(char *b, size_t n) {
  for (size_t i = 0; i < n; ++i) b[i] = __VERIFIER_nondet_char();
}
static size_t terminated(char *b, size_t n) {
  size_t k = __VERIFIER_nondet_ulong();
  __VERIFIER_assume(k < n);
  bytes(b, k);
  b[k] = 0;
  return k;
}
const char *inet_ntop(int af, const void *src, char *dst, socklen_t n) {
  errno = __VERIFIER_nondet_int();
  if (af != AF_INET && af != AF_INET6) { errno = EAFNOSUPPORT; return NULL; }
  for (size_t i = 0; i < (af == AF_INET ? 4 : 16); ++i)
    (void)((const volatile char *)src)[i];
  // The text is "0.0.0.0" to "255.255.255.255", or "::" to a full IPv6 form,
  // under INET_ADDRSTRLEN or INET6_ADDRSTRLEN; it fails with ENOSPC exactly
  // when the text and its zero do not fit.
  size_t k = __VERIFIER_nondet_ulong();
  __VERIFIER_assume(af == AF_INET ? k >= 7 && k < INET_ADDRSTRLEN
                                  : k >= 2 && k < INET6_ADDRSTRLEN);
  if (k >= n) { errno = ENOSPC; return NULL; }
  bytes(dst, k);
  dst[k] = 0;
  return dst;
}
size_t strftime(char *s, size_t n, const char *fmt, const struct tm *tm) {
  errno = __VERIFIER_nondet_int();
  (void)strlen(fmt);
  (void)*(const volatile struct tm *)tm;
  if (!n) return 0;
  if (__VERIFIER_nondet_int()) { bytes(s, n); return 0; }
  return terminated(s, n);
}
// Default glibc headers redirect the XSI declaration to __xpg_strerror_r.
int strerror_r(int err, char *buf, size_t n) {
  errno = __VERIFIER_nondet_int();
  if (!n || __VERIFIER_nondet_int()) {
    bytes(buf, n);
    return __VERIFIER_nondet_int() ? EINVAL : ERANGE;
  }
  terminated(buf, n);
  return 0;
}
// POSIX's truncated gethostname need not terminate; glibc reports that
// case as ENAMETOOLONG, rather than returning a successful truncation.
int gethostname(char *buf, size_t n) {
  errno = __VERIFIER_nondet_int();
  if (!n || __VERIFIER_nondet_int()) {
    bytes(buf, n); errno = __VERIFIER_nondet_int(); return -1;
  }
  terminated(buf, n);
  return 0;
}
static int name_r(char *buf, size_t n) {
  errno = __VERIFIER_nondet_int();
  if (!n || __VERIFIER_nondet_int()) {
    bytes(buf, n);
    int e = __VERIFIER_nondet_int();
    __VERIFIER_assume(e > 0); return e;
  }
  terminated(buf, n);
  return 0;
}
int ttyname_r(int fd, char *buf, size_t n) { return name_r(buf, n); }
int getlogin_r(char *buf, size_t n) { return name_r(buf, n); }
size_t confstr(int name, char *buf, size_t n) {
  size_t r = __VERIFIER_nondet_ulong();
  if (!r) { if (__VERIFIER_nondet_int()) errno = EINVAL; return 0; }
  errno = __VERIFIER_nondet_int();
  if (buf && n) {
    size_t k = r <= n ? r - 1 : n - 1;
    bytes(buf, k); buf[k] = 0;
  }
  return r;
}

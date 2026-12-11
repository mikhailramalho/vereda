// Bounded string outputs. Text is abstract; only the output contracts are kept.
#include <arpa/inet.h>
#include <errno.h>
#include <string.h>
#include <sys/utsname.h>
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
// glibc writes a piece only while it and the final zero fit, so a failure
// may leave the first n - 1 bytes changed but never touches s[n - 1].
size_t strftime(char *s, size_t n, const char *fmt, const struct tm *tm) {
  errno = __VERIFIER_nondet_int();
  (void)strlen(fmt);
  (void)*(const volatile struct tm *)tm;
  if (!n) return 0;
  if (__VERIFIER_nondet_int()) { bytes(s, n - 1); return 0; }
  return terminated(s, n);
}
// Default glibc headers redirect the XSI declaration to __xpg_strerror_r,
// which copies the text truncated and terminated whenever n > 0: EINVAL for
// an unknown number (the snprintf'd "Unknown error N"), ERANGE when the
// known text did not fit, so then it fills all n bytes.
int strerror_r(int err, char *buf, size_t n) {
  errno = __VERIFIER_nondet_int();
  if (!n) return __VERIFIER_nondet_int() ? EINVAL : ERANGE;
  size_t k = terminated(buf, n);
  int r = __VERIFIER_nondet_int();
  __VERIFIER_assume(r == 0 || r == EINVAL || (r == ERANGE && k == n - 1));
  return r;
}
// With _GNU_SOURCE, strerror_r returns a static text for a known number and
// writes nothing, else snprintf's "Unknown error N" into buf and returns it.
char *gnu_strerror_r(int err, char *buf, size_t n) __asm__("strerror_r");
char *gnu_strerror_r(int err, char *buf, size_t n) {
  if (__VERIFIER_nondet_int()) return strerror(err);
  if (n) terminated(buf, n);
  return buf;
}
// glibc copies utsname's nodename, at most 64 bytes and its zero; when they
// do not fit it copies the first n bytes, unterminated, and fails with
// ENAMETOOLONG.
int gethostname(char *buf, size_t n) {
  errno = __VERIFIER_nondet_int();
  size_t k = __VERIFIER_nondet_ulong();
  __VERIFIER_assume(k < sizeof ((struct utsname *)0)->nodename);
  if (k >= n) { bytes(buf, n); errno = ENAMETOOLONG; return -1; }
  bytes(buf, k);
  buf[k] = 0;
  return 0;
}
// getlogin_r copies the name only once it knows it fits; every failure leaves
// the buffer alone.
int getlogin_r(char *buf, size_t n) {
  errno = __VERIFIER_nondet_int();
  if (!n || __VERIFIER_nondet_int()) {
    int e = __VERIFIER_nondet_int();
    __VERIFIER_assume(e > 0); return e;
  }
  terminated(buf, n);
  return 0;
}
// ttyname_r fails without writing on a null buffer (EINVAL), below
// sizeof "/dev/pts/" (ERANGE), and on a bad descriptor or one that is not a
// tty; a later failure (no matching /dev entry) leaves what readlink and the
// /dev scan wrote, always terminated within n.
int ttyname_r(int fd, char *buf, size_t n) {
  errno = __VERIFIER_nondet_int();
  if (!buf) return EINVAL;
  if (n < sizeof "/dev/pts/") return ERANGE;
  int e = __VERIFIER_nondet_int();
  __VERIFIER_assume(e >= 0);
  if (e && __VERIFIER_nondet_int()) return e;
  if (e) bytes(buf, n);
  terminated(buf, n);
  return e;
}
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

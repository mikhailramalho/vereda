// mkstemp, mkostemp, mkstemps, mkostemps, mkdtemp, mktemp, tmpnam and
// tmpnam_r as glibc's __gen_tempname makes them: a template whose six bytes
// before the suffix are not XXXXXX fails with EINVAL and stays as it was;
// otherwise those six become characters of [A-Za-z0-9], also when every
// name tried fails, and the rest, terminator included, stays. The
// descriptor or directory is not modelled.
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
char __VERIFIER_nondet_char(void);
int __VERIFIER_nondet_int(void);
void __VERIFIER_assume(int);

static int tempname(char *t, int suffix) {
  size_t len = strlen(t);
  if (suffix < 0 || len < 6 + (size_t)suffix || memcmp(t + len - suffix - 6, "XXXXXX", 6)) {
    errno = EINVAL;
    return -1;
  }
  // An index, not a pointer compared with the end: that would capture the
  // address, so later bodyless calls could change the template.
  for (size_t i = len - suffix - 6; i < len - suffix; ++i) {
    char c = __VERIFIER_nondet_char();
    __VERIFIER_assume((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9'));
    t[i] = c;
  }
  errno = __VERIFIER_nondet_int();
  int fd = __VERIFIER_nondet_int();
  __VERIFIER_assume(fd >= -1);
  return fd;
}
int mkstemp(char *t) { return tempname(t, 0); }
int mkostemp(char *t, int flags) { return tempname(t, 0); }
int mkstemps(char *t, int suffix) { return tempname(t, suffix); }
int mkostemps(char *t, int suffix, int flags) { return tempname(t, suffix); }
char *mkdtemp(char *t) { return tempname(t, 0) < 0 ? NULL : t; }
// glibc's mktemp empties the template on any failure.
char *mktemp(char *t) {
  if (tempname(t, 0) < 0)
    t[0] = 0;
  return t;
}
// tmpnam and tmpnam_r name /tmp/fileXXXXXX; finding /tmp may fail first,
// leaving the buffer alone. tmpnam makes the name in its own buffer and
// copies all L_tmpnam bytes of it only when it succeeds.
char *tmpnam_r(char *s) {
  if (!s || __VERIFIER_nondet_int())
    return NULL;
  memcpy(s, "/tmp/fileXXXXXX", sizeof "/tmp/fileXXXXXX");
  return tempname(s, 0) < 0 ? NULL : s;
}
char *tmpnam(char *s) {
  static char own[L_tmpnam];
  char name[L_tmpnam];
  if (!tmpnam_r(name))
    return NULL;
  return memcpy(s ? s : own, name, L_tmpnam);
}

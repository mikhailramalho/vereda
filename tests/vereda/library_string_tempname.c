// RUN: --property-file %S/properties/valid-memsafety.prp
// RUN: --property-file %S/properties/unreach-call.prp
// EXPECT: ^TRUE$
// mkstemp and the others replace only the six X before the suffix, with
// letters and digits, and keep the terminator, so the template is still a
// string for unlink and puts. One without the six X fails with EINVAL and
// stays as it was; mktemp empties it then. tmpnam names /tmp/fileXXXXXX.
#define _GNU_SOURCE
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
extern void abort(void);
void reach_error(void) { abort(); }

static void name(const char *t, size_t at) {
  for (size_t i = at; i < at + 6; ++i)
    if (!(t[i] >= 'a' && t[i] <= 'z') && !(t[i] >= 'A' && t[i] <= 'Z') &&
        !(t[i] >= '0' && t[i] <= '9'))
      reach_error();
}

int main(void) {
  char t[] = "/tmp/vrXXXXXX";
  int fd = mkstemp(t);
  name(t, 7);
  if (strlen(t) != 13 || memcmp(t, "/tmp/vr", 7))
    reach_error();
  if (fd >= 0) {
    close(fd);
    unlink(t);
  }
  char s[] = "/tmp/vrXXXXXX.c";
  fd = mkstemps(s, 2);
  name(s, 7);
  if (strcmp(s + 13, ".c"))
    reach_error();
  if (fd >= 0) {
    close(fd);
    unlink(s);
  }
  char d[] = "/tmp/vrXXXXXX";
  if (mkdtemp(d))
    rmdir(d);
  name(d, 7);
  char m[] = "/tmp/vrXXXXXX";
  if (mktemp(m)[0])
    name(m, 7);
  puts(m);
  char n[L_tmpnam];
  if (tmpnam(n)) {
    name(n, 9);
    if (strlen(n) != 15 || memcmp(n, "/tmp/file", 9))
      reach_error();
    unlink(n);
  }
  char bad[] = "/tmp/vrXXXXX";
  if (mkstemp(bad) != -1 || errno != EINVAL || strcmp(bad, "/tmp/vrXXXXX"))
    reach_error();
  if (mkostemps(t, 1, 0) != -1 || mktemp(bad)[0])
    reach_error();
  return 0;
}

// RUN: --unwind 2 -DCASE=1
// RUN: --unwind 2 -DCASE=2
// RUN: --unwind 2 -DCASE=3
// RUN: --unwind 2 -DCASE=4
// RUN: --unwind 2 -DCASE=5
// RUN: --unwind 2 -DCASE=6
// RUN: --unwind 2 -DCASE=7
// RUN: --unwind 2 -DCASE=8
// RUN: --unwind 2 -DCASE=9
// RUN: --unwind 2 -DCASE=10
// RUN: --unwind 2 -DCASE=11
// RUN: --unwind 2 -DCASE=12
// RUN: --unwind 2 -DCASE=13
// RUN: --unwind 2 -DCASE=14
// RUN: --unwind 2 -DCASE=15
// RUN: --unwind 2 -DCASE=16
// RUN: --unwind 2 -DCASE=17
// RUN: --unwind 2 -DCASE=18
// RUN: --unwind 2 -DCASE=19
// RUN: --unwind 2 -DCASE=20
// RUN: --unwind 2 -DCASE=21
// RUN: --unwind 2 -DCASE=22
// RUN: --unwind 2 -DCASE=23
// EXPECT: ^VERIFICATION FAILED$
// EXPECT: FAILED +\[\w+\.array-bounds-violated\.1\]
// A library call that C or POSIX says takes a string reads it through its
// end, so one with no zero byte in its object is read past it (#1436),
// whether the call is bodyless or its model ignores the string. Each case
// passes s where one of the calls needs a string; '#' keeps the command of
// system a comment when the test runs natively.
#include <err.h>
#include <fcntl.h>
#include <fnmatch.h>
#include <locale.h>
#include <netdb.h>
#include <pwd.h>
#include <regex.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <syslog.h>
#include <time.h>
#include <unistd.h>

static void vlog(const char *f, ...) {
  va_list ap;
  va_start(ap, f);
#if CASE == 12
  vsyslog(LOG_DEBUG, f, ap);
#else
  vwarnx(f, ap);
#endif
  va_end(ap);
}

int main(void) {
  char s[1] = {'#'};
#if CASE == 1
  FILE *f = fopen(s, "r");
  if (f)
    fclose(f);
#elif CASE == 2
  // The mode, of a model that ignores both strings.
  FILE *f = fopen("/nonexistent-vereda", s);
  if (f)
    fclose(f);
#elif CASE == 3
  int fd = open(s, O_RDONLY);
  if (fd >= 0)
    close(fd);
#elif CASE == 4
  int fd = openat(AT_FDCWD, s, O_RDONLY);
  if (fd >= 0)
    close(fd);
#elif CASE == 5
  rename("/nonexistent-vereda", s);
#elif CASE == 6
  getenv(s);
#elif CASE == 7
  setenv("VEREDA_1436", s, 1);
#elif CASE == 8
  system(s);
#elif CASE == 9
  // An argument of execl's list, before its null pointer.
  execl("/nonexistent-vereda", "x", s, (char *)0);
#elif CASE == 10
  syslog(LOG_DEBUG, s);
#elif CASE == 11
  // A %s of a constant format, as of printf.
  syslog(LOG_DEBUG, "%s", s);
#elif CASE == 12 || CASE == 13
  vlog(s);
#elif CASE == 14
  warn(s);
#elif CASE == 15
  err(0, "%d %s", 1, s);
#elif CASE == 16
  setlocale(LC_ALL, s);
#elif CASE == 17
  char out[8];
  struct tm tm;
  memset(&tm, 0, sizeof tm);
  strftime(out, sizeof out, s, &tm);
#elif CASE == 18
  getpwnam(s);
#elif CASE == 19
  // A numeric host needs no lookup when the test runs natively.
  struct addrinfo hints, *r;
  memset(&hints, 0, sizeof hints);
  hints.ai_flags = AI_NUMERICHOST;
  if (!getaddrinfo(s, NULL, &hints, &r))
    freeaddrinfo(r);
#elif CASE == 20
  regex_t re;
  if (!regcomp(&re, s, 0))
    regfree(&re);
#elif CASE == 21
  fnmatch("*", s, 0);
#elif CASE == 22
  // A format that is not a constant.
  printf(s);
#else
  int x;
  sscanf(s, "%d", &x);
#endif
  return 0;
}

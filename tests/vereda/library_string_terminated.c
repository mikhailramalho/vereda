// RUN: --unwind 2
// EXPECT: ^VERIFICATION SUCCESSFUL$
// The calls of library_string_unterminated_false.c with a string that ends
// in its object. Each only reads the string, so none leaves it without its
// end for the next. getaddrinfo is left out: its model takes seconds to
// solve.
#include <err.h>
#include <fcntl.h>
#include <fnmatch.h>
#include <locale.h>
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
  vsyslog(LOG_DEBUG, f, ap);
  va_end(ap);
  va_start(ap, f);
  vwarnx(f, ap);
  va_end(ap);
}

int main(void) {
  char s[2] = {'#', 0};
  int fd = open(s, O_RDONLY);
  if (fd >= 0)
    close(fd);
  fd = openat(AT_FDCWD, s, O_RDONLY);
  if (fd >= 0)
    close(fd);
  rename("/nonexistent-vereda", s);
  getenv(s);
  setenv("VEREDA_1436", s, 1);
  system(s);
  execl("/nonexistent-vereda", "x", s, (char *)0);
  syslog(LOG_DEBUG, s);
  syslog(LOG_DEBUG, "%s %.1s", s, s);
  vlog(s);
  warn(s);
  // The %.1s reads one byte of a string with none after it.
  char u[1] = {'#'};
  warnx("%d %.1s", 1, u);
  setlocale(LC_ALL, s);
  char out[2];
  struct tm tm;
  memset(&tm, 0, sizeof tm);
  strftime(out, sizeof out, s, &tm);
  getpwnam(s);
  fnmatch("*", s, 0);
  printf(s);
  int x;
  sscanf(s, "%d", &x);
  regex_t re;
  if (!regcomp(&re, s, 0))
    regfree(&re);
  // The calls that free come last: after a free a string may go unchecked.
  FILE *f = fopen(s, "r");
  if (f)
    fclose(f);
  f = fopen("/nonexistent-vereda", s);
  if (f)
    fclose(f);
  err(0, "%s", s);
}

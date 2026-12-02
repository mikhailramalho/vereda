// gmtime, gmtime_r and timegm around leap days, before 1970 and at the
// years an int holds (C17 7.27.3.3, POSIX gmtime_r and timegm). The times go
// through volatile locals so that clang cannot fold the calls; only the
// distance to the last valid second is nondet.
// EXPECT: ^VERIFICATION SUCCESSFUL$
#include <errno.h>
#include <limits.h>
#include <time.h>
extern void __VERIFIER_assert(int);
extern void __VERIFIER_assume(int);
extern int __VERIFIER_nondet_int(void);

int main(void) {
  struct tm b;

  // 2000-02-29 23:59:59, a Tuesday, then 2000-03-01, a Wednesday.
  volatile time_t t = 951868799;
  time_t x = t;
  __VERIFIER_assert(gmtime_r(&x, &b) == &b);
  __VERIFIER_assert(b.tm_year == 100 && b.tm_mon == 1 && b.tm_mday == 29);
  __VERIFIER_assert(b.tm_hour == 23 && b.tm_min == 59 && b.tm_sec == 59);
  __VERIFIER_assert(b.tm_wday == 2 && b.tm_yday == 59 && b.tm_isdst == 0);
  t = 951868800;
  x = t;
  struct tm *g = gmtime(&x);
  __VERIFIER_assert(g != &b && g == gmtime(&x));
  __VERIFIER_assert(g->tm_year == 100 && g->tm_mon == 2 && g->tm_mday == 1);
  __VERIFIER_assert(g->tm_hour == 0 && g->tm_min == 0 && g->tm_sec == 0);
  __VERIFIER_assert(g->tm_wday == 3 && g->tm_yday == 60);

  // 1900 is not a leap year: 1900-03-01, a Thursday, is day 59.
  t = -2203891200;
  x = t;
  __VERIFIER_assert(gmtime_r(&x, &b) == &b);
  __VERIFIER_assert(b.tm_year == 0 && b.tm_mon == 2 && b.tm_mday == 1);
  __VERIFIER_assert(b.tm_wday == 4 && b.tm_yday == 59);

  // -86401 is 1969-12-30 23:59:59, a Tuesday.
  t = -86401;
  x = t;
  __VERIFIER_assert(gmtime_r(&x, &b) == &b);
  __VERIFIER_assert(b.tm_year == 69 && b.tm_mon == 11 && b.tm_mday == 30);
  __VERIFIER_assert(b.tm_hour == 23 && b.tm_min == 59 && b.tm_sec == 59);
  __VERIFIER_assert(b.tm_wday == 2 && b.tm_yday == 363);

  // 67768036191676799 is the last second of tm_year INT_MAX and
  // -67768040609740800 the first of tm_year INT_MIN; a second further,
  // the year does not fit and gmtime_r returns null.
  int j = __VERIFIER_nondet_int();
  __VERIFIER_assume(j >= -2 && j <= 1);
  x = 67768036191676799 + j;
  __VERIFIER_assert((gmtime_r(&x, &b) == 0) == (j == 1));
  if (j == 0) {
    __VERIFIER_assert(b.tm_year == INT_MAX && b.tm_mon == 11 && b.tm_mday == 31);
    __VERIFIER_assert(b.tm_hour == 23 && b.tm_sec == 59 && b.tm_wday == 3);
  }
  x = -67768040609740800 + j;
  __VERIFIER_assert((gmtime_r(&x, &b) == 0) == (j < 0));
  if (j == 0) {
    __VERIFIER_assert(b.tm_year == INT_MIN && b.tm_mon == 0 && b.tm_mday == 1);
    __VERIFIER_assert(b.tm_hour == 0 && b.tm_sec == 0 && b.tm_wday == 4);
  }

  // timegm carries out-of-range fields into the date, sets every field and
  // clears tm_isdst: 2000-02-29 plus 86400 seconds is 2000-03-01.
  struct tm u = {0};
  u.tm_year = 100;
  u.tm_mon = 1;
  u.tm_mday = 29;
  u.tm_sec = 86400;
  u.tm_isdst = 1;
  __VERIFIER_assert(timegm(&u) == 951868800);
  __VERIFIER_assert(u.tm_mon == 2 && u.tm_mday == 1 && u.tm_sec == 0);
  __VERIFIER_assert(u.tm_wday == 3 && u.tm_yday == 60 && u.tm_isdst == 0);

  // 2100-02-29 does not exist: it is 2100-03-01, a Monday.
  struct tm v = {0};
  v.tm_year = 200;
  v.tm_mon = 1;
  v.tm_mday = 29;
  __VERIFIER_assert(timegm(&v) == 4107542400);
  __VERIFIER_assert(v.tm_mon == 2 && v.tm_mday == 1 && v.tm_wday == 1 && v.tm_yday == 59);

  // A month before January is in the year before.
  struct tm w = {0};
  w.tm_year = 70;
  w.tm_mon = -1;
  w.tm_mday = 31;
  __VERIFIER_assert(timegm(&w) == -86400);
  __VERIFIER_assert(w.tm_year == 69 && w.tm_mon == 11 && w.tm_mday == 31);

  // Past tm_year INT_MAX timegm fails: -1, EOVERFLOW, only tm_isdst cleared.
  struct tm o = {0};
  o.tm_year = INT_MAX;
  o.tm_mon = 12;
  o.tm_mday = 1;
  o.tm_isdst = 1;
  errno = 0;
  __VERIFIER_assert(timegm(&o) == -1 && errno == EOVERFLOW);
  __VERIFIER_assert(o.tm_year == INT_MAX && o.tm_mon == 12 && o.tm_isdst == 0);
  return 0;
}

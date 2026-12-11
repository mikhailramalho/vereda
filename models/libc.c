// Models of glibc internals and small <time.h>, <errno.h> and
// <arpa/inet.h> functions.
//
// glibc's <ctype.h> macros index the tables that __ctype_b_loc,
// __ctype_tolower_loc and __ctype_toupper_loc point to with any value from
// -128 to 255 (EOF included). Only the C locale is modelled: bytes outside
// ASCII belong to no class and map to themselves. glibc keeps each class
// bit byte-swapped on little-endian targets (_ISbit in <ctype.h>).

// glibc's <time.h> declares timespec_get's argument nonnull. The
// definition would take that over, and the dereference checks make no null
// claim on a pointer known nonnull; an empty __nonnull, which glibc lets a
// file define, keeps the claim.
#define __nonnull(params)
#include <arpa/inet.h>
#include <errno.h>
#include <fenv.h>
#include <limits.h>
#include <stdint.h>
#include <sys/time.h>
#include <time.h>

#define BIT(b) ((b) < 8 ? (1 << (b)) << 8 : (1 << (b)) >> 8)
#define UPPER(c) ((c) >= 'A' && (c) <= 'Z')
#define LOWER(c) ((c) >= 'a' && (c) <= 'z')
#define DIGIT(c) ((c) >= '0' && (c) <= '9')
#define ALPHA(c) (UPPER(c) || LOWER(c))
#define XDIGIT(c) (DIGIT(c) || ((c) >= 'a' && (c) <= 'f') || ((c) >= 'A' && (c) <= 'F'))
#define SPACE(c) ((c) == ' ' || ((c) >= '\t' && (c) <= '\r'))
#define PRINT(c) ((c) >= ' ' && (c) <= '~')
#define GRAPH(c) ((c) > ' ' && (c) <= '~')
#define BLANK(c) ((c) == ' ' || (c) == '\t')
#define CNTRL(c) (((c) >= 0 && (c) < ' ') || (c) == 127)
#define PUNCT(c) (GRAPH(c) && !ALPHA(c) && !DIGIT(c))
#define CLASSES(c)                                                                         \
  ((UPPER(c) ? BIT(0) : 0) | (LOWER(c) ? BIT(1) : 0) | (ALPHA(c) ? BIT(2) : 0) |         \
   (DIGIT(c) ? BIT(3) : 0) | (XDIGIT(c) ? BIT(4) : 0) | (SPACE(c) ? BIT(5) : 0) |        \
   (PRINT(c) ? BIT(6) : 0) | (GRAPH(c) ? BIT(7) : 0) | (BLANK(c) ? BIT(8) : 0) |         \
   (CNTRL(c) ? BIT(9) : 0) | (PUNCT(c) ? BIT(10) : 0) | (ALPHA(c) || DIGIT(c) ? BIT(11) : 0))
// One entry per value from -128 to 255, built at compile time.
#define R4(f, c) f(c), f((c) + 1), f((c) + 2), f((c) + 3)
#define R16(f, c) R4(f, c), R4(f, (c) + 4), R4(f, (c) + 8), R4(f, (c) + 12)
#define R64(f, c) R16(f, c), R16(f, (c) + 16), R16(f, (c) + 32), R16(f, (c) + 48)
#define TABLE(f) {R64(f, -128), R64(f, -64), R64(f, 0), R64(f, 64), R64(f, 128), R64(f, 192)}
#define CLASS(c) ((c) >= 0 && (c) < 128 ? CLASSES(c) : 0)
// glibc's case tables hold, for -128 to -2, the entries of the same bytes
// as unsigned char: a negative char other than EOF maps to itself plus 256.
#define BYTE(c) ((c) < -1 ? (c) + 256 : (c))
#define TOLOWER(c) (UPPER(c) ? (c) + 32 : BYTE(c))
#define TOUPPER(c) (LOWER(c) ? (c) - 32 : BYTE(c))

static const unsigned short ctype_b[384] = TABLE(CLASS);
static const int32_t ctype_tolower[384] = TABLE(TOLOWER);
static const int32_t ctype_toupper[384] = TABLE(TOUPPER);

const unsigned short **__ctype_b_loc(void) {
  static const unsigned short *table = ctype_b + 128;
  return &table;
}

const int32_t **__ctype_tolower_loc(void) {
  static const int32_t *table = ctype_tolower + 128;
  return &table;
}

const int32_t **__ctype_toupper_loc(void) {
  static const int32_t *table = ctype_toupper + 128;
  return &table;
}

int tolower(int c) { return c >= -128 && c < 256 ? ctype_tolower[c + 128] : c; }
int toupper(int c) { return c >= -128 && c < 256 ? ctype_toupper[c + 128] : c; }

// The classification functions, for calls that bypass the macros: the
// class formulas themselves, cheaper for the solver than a table read.
int isalnum(int c) { return ALPHA(c) || DIGIT(c); }
int isalpha(int c) { return ALPHA(c); }
int isblank(int c) { return BLANK(c); }
int iscntrl(int c) { return CNTRL(c); }
int isdigit(int c) { return DIGIT(c); }
int isgraph(int c) { return GRAPH(c); }
int islower(int c) { return LOWER(c); }
int isprint(int c) { return PRINT(c); }
int ispunct(int c) { return PUNCT(c); }
int isspace(int c) { return SPACE(c); }
int isupper(int c) { return UPPER(c); }
int isxdigit(int c) { return XDIGIT(c); }

// errno, zero at program start (C17 7.5p3). The walker finds it by name: a
// call without a body may set it.
int __vereda_errno;
int *__errno_location(void) { return &__vereda_errno; }

long __VERIFIER_nondet_long(void);
int __VERIFIER_nondet_int(void);
void __VERIFIER_assume(int);

// Linux rejects negative CLOCK_REALTIME settings (timespec64_valid).
// Keep -1 for time's failure result, including time_t overflow on ILP32.
// Do not bound the clock by the date on the verification host.
time_t time(time_t *t) {
  time_t now = __VERIFIER_nondet_long();
  __VERIFIER_assume(now >= -1);
  if (t)
    *t = now;
  return now;
}

// One extra signed bit holds the exact difference of any two time_t values.
double difftime(time_t time1, time_t time0) {
#pragma STDC FENV_ACCESS ON
  typedef signed _BitInt(sizeof(time_t) * CHAR_BIT + 1) difference_t;
  if (fegetround() == FE_DOWNWARD && time1 == time0)
    return -0.0;
  return (double)((difference_t)time1 - time0);
}

// C17 7.27.2.5: any time, with the nanoseconds below a second. glibc's
// reads clock base - 1, so TIME_UTC, the realtime clock, always succeeds;
// another base may fail, which returns 0 and leaves ts alone.
int timespec_get(struct timespec *ts, int base) {
  if (base != TIME_UTC && __VERIFIER_nondet_int())
    return 0;
  ts->tv_sec = __VERIFIER_nondet_long();
  if (base == TIME_UTC)
    __VERIFIER_assume(ts->tv_sec >= 0);
  long ns = __VERIFIER_nondet_long();
  __VERIFIER_assume(ns >= 0 && ns < 1000000000);
  ts->tv_nsec = ns;
  return base;
}

// A failed call leaves the output as it was. EFAULT, a copy that faults
// partway, needs a pointer the program cannot write through, which the
// success path's stores already report.
int gettimeofday(struct timeval *tv, void *tz) {
  int error = __VERIFIER_nondet_int() ? EFAULT : 0;
  if (sizeof(time_t) == 4 && __VERIFIER_nondet_int())
    error = EOVERFLOW;
  if (tz) {
    // glibc clears the obsolete timezone or ignores it. Include partial
    // clearing too: the x86-64 syscall fallback clears only its first byte.
    unsigned char *p = tz;
    for (unsigned i = 0; i < sizeof(struct timezone); ++i)
      if (__VERIFIER_nondet_int())
        p[i] = 0;
  }
  long sec = __VERIFIER_nondet_long(), us = __VERIFIER_nondet_long();
  __VERIFIER_assume(sec >= 0 && us >= 0 && us < 1000000);
  if (error) {
    errno = error;
    return -1;
  }
  tv->tv_sec = sec;
  tv->tv_usec = us;
  return 0;
}

int clock_gettime(clockid_t clock, struct timespec *ts) {
  int error = __VERIFIER_nondet_int()
                  ? (__VERIFIER_nondet_int() ? EINVAL : EFAULT) : 0;
  if (sizeof(time_t) == 4 && __VERIFIER_nondet_int())
    error = EOVERFLOW;
  long sec = __VERIFIER_nondet_long(), ns = __VERIFIER_nondet_long();
  __VERIFIER_assume(ns >= 0 && ns < 1000000000);
  switch (clock) {
  case CLOCK_REALTIME:
  case CLOCK_REALTIME_COARSE:
  case CLOCK_MONOTONIC:
  case CLOCK_MONOTONIC_RAW:
  case CLOCK_MONOTONIC_COARSE:
  case CLOCK_BOOTTIME:
  case CLOCK_PROCESS_CPUTIME_ID:
  case CLOCK_THREAD_CPUTIME_ID:
    __VERIFIER_assume(sec >= 0);
    break;
  default:
    // A deleted leap second takes the TAI offset below 0, and the realtime
    // clock may then be set to 1970, so TAI may be negative. Other
    // unlisted clocks, including device clocks, may have signed seconds too.
    // Dynamic clocks can also fail with ENODEV, ENOTSUP, or driver errors.
    if (clock != CLOCK_TAI && error) {
      error = __VERIFIER_nondet_int();
      __VERIFIER_assume(error > 0);
    }
    break;
  }
  if (error) {
    errno = error;
    return -1;
  }
  ts->tv_sec = sec;
  ts->tv_nsec = ns;
  return 0;
}

static const char wday_name[7][3] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};
static const char mon_name[12][3] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun",
                                     "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
static char asctime_buf[26];
static struct tm gmtime_buf;

// C17 7.27.3.1 and POSIX asctime_r: formats tm into the 26-byte buffer as
// "Www Mmm dd hh:mm:ss yyyy\n\0". Out-of-range fields are wrapped so the
// model writes 25 non-NUL bytes and a NUL without an internal bounds failure.
char *asctime_r(const struct tm *tm, char *buf) {
  unsigned wday = (unsigned)tm->tm_wday < 7 ? (unsigned)tm->tm_wday : 0;
  unsigned mon = (unsigned)tm->tm_mon < 12 ? (unsigned)tm->tm_mon : 0;
  unsigned mday = (unsigned)tm->tm_mday % 100;
  unsigned hour = (unsigned)tm->tm_hour % 100;
  unsigned min = (unsigned)tm->tm_min % 100;
  unsigned sec = (unsigned)tm->tm_sec % 100;
  unsigned year = (unsigned)(1900 + tm->tm_year) % 10000;

  buf[0] = wday_name[wday][0];
  buf[1] = wday_name[wday][1];
  buf[2] = wday_name[wday][2];
  buf[3] = ' ';
  buf[4] = mon_name[mon][0];
  buf[5] = mon_name[mon][1];
  buf[6] = mon_name[mon][2];
  buf[7] = ' ';
  buf[8] = mday >= 10 ? (char)('0' + mday / 10) : ' ';
  buf[9] = (char)('0' + mday % 10);
  buf[10] = ' ';
  buf[11] = (char)('0' + hour / 10);
  buf[12] = (char)('0' + hour % 10);
  buf[13] = ':';
  buf[14] = (char)('0' + min / 10);
  buf[15] = (char)('0' + min % 10);
  buf[16] = ':';
  buf[17] = (char)('0' + sec / 10);
  buf[18] = (char)('0' + sec % 10);
  buf[19] = ' ';
  buf[20] = (char)('0' + year / 1000);
  buf[21] = (char)('0' + (year / 100) % 10);
  buf[22] = (char)('0' + (year / 10) % 10);
  buf[23] = (char)('0' + year % 10);
  buf[24] = '\n';
  buf[25] = '\0';
  return buf;
}

char *asctime(const struct tm *tm) { return asctime_r(tm, asctime_buf); }

// Days from 1970-01-01 to y-m-d in the proleptic Gregorian calendar
// (Hinnant's days-from-civil formula), with no loop to unroll.
static long long days_from_civil(long long y, unsigned m, unsigned d) {
  y -= m <= 2;
  long long era = (y >= 0 ? y : y - 399) / 400;
  unsigned long long yoe = (unsigned long long)(y - era * 400);
  unsigned long long doy = (153 * (m > 2 ? m - 3 : m + 9) + 2) / 5 + d - 1;
  unsigned long long doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  return era * 146097 + (long long)doe - 719468;
}

// gmtime_r on a long long, which timegm also needs for sums a 32-bit time_t
// does not hold. Days split into 400-year eras as in Hinnant's
// civil-from-days, then Neri and Schneider's century, year and month steps
// (Euclidean affine functions) in 32 bits from the day of the era: each
// field's bounds follow from its operands' bounds, which a solver settles at
// once, where the cancelling terms of Hinnant's year of the era it does not.
static struct tm *breakdown(long long t, struct tm *tm) {
  long long days = t / 86400;
  long long secs = t % 86400;
  if (secs < 0) {
    secs += 86400;
    --days;
  }
  unsigned rem = (unsigned)secs;
  long long z = days + 719468;
  long long era = (z >= 0 ? z : z - 146096) / 146097;
  unsigned doe = (unsigned)(z - era * 146097);
  unsigned n1 = 4 * doe + 3;
  unsigned cen = n1 / 146097;
  unsigned nc = n1 % 146097 / 4;
  unsigned long long p2 = 2939745ull * (4 * nc + 3);
  unsigned yoc = (unsigned)(p2 >> 32);
  unsigned doy = (unsigned)p2 / 2939745 / 4;
  unsigned n3 = 2141 * doy + 197913;
  unsigned jan = doy >= 306;
  long long year = era * 400 + 100 * cen + yoc + jan;
  if (year - 1900 < INT_MIN || year - 1900 > INT_MAX) {
    errno = EOVERFLOW;
    return NULL;
  }
  tm->tm_sec = (int)(rem % 60);
  tm->tm_min = (int)(rem / 60 % 60);
  tm->tm_hour = (int)(rem / 3600);
  tm->tm_mday = (int)((n3 & 0xffff) / 2141 + 1);
  tm->tm_mon = (int)((n3 >> 16) - (jan ? 13 : 1));
  tm->tm_year = (int)(year - 1900);
  // An era is 146097 days, a multiple of 7, and starts on a Wednesday.
  tm->tm_wday = (int)((doe + 3) % 7);
  // The year counted here starts on 1 March: January and February are its
  // days from 306 on, and March to December follow the calendar year's 59 or
  // 60 days of January and February.
  unsigned leap = yoc % 4 == 0 && (yoc != 0 || cen == 0);
  tm->tm_yday = (int)(jan ? doy - 306 : doy + 59 + leap);
  tm->tm_isdst = 0;
  tm->tm_gmtoff = 0;
  tm->tm_zone = "GMT";
  return tm;
}

// POSIX gmtime_r: *timer as UTC fields of *tm, as glibc's (tm_zone "GMT").
// A year past tm_year's int range gives null and EOVERFLOW, *tm untouched.
struct tm *gmtime_r(const time_t *timer, struct tm *tm) { return breakdown(*timer, tm); }

// C17 7.27.3.3: gmtime_r into one static object.
struct tm *gmtime(const time_t *timer) { return gmtime_r(timer, &gmtime_buf); }

// POSIX timegm: the time of *tm's fields read as UTC, each may be out of
// range, and *tm set to that time's fields, as gmtime_r gives them. As
// glibc's, on failure (-1 and EOVERFLOW) a year past tm_year's int range
// still clears tm_isdst, and a time past a 32-bit time_t changes nothing.
time_t timegm(struct tm *tm) {
  long long year = tm->tm_year + 1900LL + tm->tm_mon / 12;
  int mon = tm->tm_mon % 12;
  if (mon < 0) {
    mon += 12;
    --year;
  }
  long long t = (days_from_civil(year, mon + 1, 1) + tm->tm_mday - 1) * 86400 +
                tm->tm_hour * 3600LL + tm->tm_min * 60LL + tm->tm_sec;
  struct tm r;
  if (!breakdown(t, &r)) {
    tm->tm_isdst = 0;
    return -1;
  }
  if ((time_t)t != t) {
    errno = EOVERFLOW;
    return -1;
  }
  *tm = r;
  return t;
}

// C17 7.27.3.2 and POSIX ctime_r: formats *timer in UTC (the C locale's
// timezone) as asctime_r does; null when gmtime_r fails, as glibc's.
char *ctime_r(const time_t *timer, char *buf) {
  struct tm tm;
  return gmtime_r(timer, &tm) ? asctime_r(&tm, buf) : NULL;
}

char *ctime(const time_t *timer) { return ctime_r(timer, asctime_buf); }

// POSIX ntohl, ntohs, htonl and htons: byte order is big-endian on the
// network and little-endian on Vereda's targets, so each swaps the bytes.
// Without a body each call returned its own nondet value, and two calls on
// the same value disagreed (#756). glibc may define them as macros.
#undef ntohl
#undef ntohs
#undef htonl
#undef htons
uint32_t ntohl(uint32_t x) { return __builtin_bswap32(x); }
uint16_t ntohs(uint16_t x) { return __builtin_bswap16(x); }
uint32_t htonl(uint32_t x) { return __builtin_bswap32(x); }
uint16_t htons(uint16_t x) { return __builtin_bswap16(x); }

// glibc's setlogmask: a zero mask leaves the mask as it is, and each call
// returns the one before; every priority starts allowed. The walker reads
// this to skip the format of a bodyless syslog or vsyslog whose priority
// the mask excludes, as glibc returns before reading it.
volatile int __vereda_log_mask = 0xff;

int setlogmask(int mask) {
  int old = __vereda_log_mask;
  if (mask)
    __vereda_log_mask = mask;
  return old;
}

#include <fenv.h>
#include <limits.h>

// Models of <math.h> classification functions, for calls that bypass the
// macros (a call without <math.h> passes a double). C17 7.12.3.
int isnan(double x) { return x != x; }
int isinf(double x) { return x == __builtin_inf() || x == -__builtin_inf(); }
int isfinite(double x) { return !isnan(x) && !isinf(x); }
int signbit(double x) { return __builtin_signbit(x); }

// glibc's classification helpers, which the isnan, isinf, signbit and
// fpclassify macros of an older glibc call: __isinf gives -1 for -inf, and
// __fpclassify glibc's FP_NAN 0, FP_INFINITE 1, FP_ZERO 2, FP_SUBNORMAL 3
// and FP_NORMAL 4.
int __isnan(double x) { return x != x; }
int __isnanf(float x) { return x != x; }
int __isinf(double x) { return x == __builtin_inf() ? 1 : x == -__builtin_inf() ? -1 : 0; }
int __isinff(float x) { return x == __builtin_inff() ? 1 : x == -__builtin_inff() ? -1 : 0; }
int __signbit(double x) { return __builtin_signbit(x); }
int __signbitf(float x) { return __builtin_signbitf(x); }
int __fpclassify(double x) {
  double a = __builtin_fabs(x);
  return x != x ? 0 : a == __builtin_inf() ? 1 : a == 0 ? 2 : a < 0x1p-1022 ? 3 : 4;
}
int __fpclassifyf(float x) {
  float a = __builtin_fabsf(x);
  return x != x ? 0 : a == __builtin_inff() ? 1 : a == 0 ? 2 : a < 0x1p-126f ? 3 : 4;
}
int __fpclassifyl(long double x) {
  long double a = __builtin_fabsl(x);
  return x != x ? 0 : a == __builtin_infl() ? 1 : a == 0 ? 2 : a < 0x1p-16382L ? 3 : 4;
}

// The bits of each format, for the models that read or step them; long
// double is the x87 format, whose mantissa m keeps an explicit integer bit.
union dbits {
  double f;
  unsigned long long i;
};
union fbits {
  float f;
  unsigned i;
};
union lbits {
  long double f;
  struct {
    unsigned long long m;
    unsigned short se;
  } i;
};

// atan as ESBMC's model computes it (Cody and Waite's rational
// approximation, C17 7.12.4.3); a zero and a NaN come back as they are
// and an infinity gives pi/2 with its sign (F.10.1.3). atanf and atanl
// compute it in double.
static const double atanBase[] = {0, 3.14159265358979323846 / 6, 3.14159265358979323846 / 2,
                                  3.14159265358979323846 / 3};
double atan(double x) {
  if (x == 0)
    return x;
  double f = __builtin_fabs(x);
  int n = 0;
  if (f > 1) {
    f = 1 / f;
    n = 2;
  }
  if (f > 0.26794919243112270) {
    f = (((0.73205080756887729 * f - 0.5) - 0.5) + f) / (1.7320508075688772 + f);
    n++;
  }
  if (__builtin_fabs(f) > 0x1p-28) {
    double g = f * f;
    double q = (((g + 0.150240011600285761e2) * g + 0.595784361425973445e2) * g +
                0.861573495971302425e2) * g + 0.410663066825757813e2;
    double r = (((-0.837582993681500593e0 * g - 0.849462403513206835e1) * g -
                 0.205058551958616520e2) * g - 0.136887688941919269e2) * g / q;
    f += f * r;
  }
  if (n > 1)
    f = -f;
  f += atanBase[n];
  return x < 0 ? -f : f;
}
float atanf(float x) { return atan(x); }
long double atanl(long double x) { return atan(x); }

// atan2 (C17 7.12.4.4, Annex F.10.1.4): NaN if either argument is NaN;
// the infinity, zero, and quadrant cases return the corresponding signed
// constant; otherwise atan(y / x) adjusted by ±π.
static const double pi = 3.14159265358979323846;
static const double pi_2 = pi / 2;
static const double pi_4 = pi / 4;
static const double three_pi_4 = 3 * pi / 4;

double atan2(double y, double x) {
  if (isnan(y) || isnan(x))
    return __builtin_nan("");
  if (isinf(y)) {
    if (isinf(x))
      return __builtin_copysign(x < 0 ? three_pi_4 : pi_4, y);
    return y < 0 ? -pi_2 : pi_2;
  }
  if (isinf(x) || y == 0)
    return __builtin_signbit(x) ? __builtin_copysign(pi, y) : __builtin_copysign(0.0, y);
  if (x == 0)
    return y < 0 ? -pi_2 : pi_2;
  double r = atan(y / x);
  if (x < 0 && y >= 0)
    r += pi;
  if (x < 0 && y < 0)
    r -= pi;
  return r;
}
float atan2f(float y, float x) { return (float)atan2(y, x); }
long double atan2l(long double y, long double x) { return (double)atan2(y, x); }

// asin (C17 7.12.4.2, Annex F.10.1.2): ±0 for ±0; NaN for |x| > 1 or NaN;
// ±π/2 for ±1; otherwise atan(x / sqrt(1 − x*x)).
double asin(double x) {
  if (x == 0)
    return x;
  double f = __builtin_fabs(x);
  if (f > 1 || isnan(x))
    return __builtin_nan("");
  if (f == 1)
    return x < 0 ? -pi_2 : pi_2;
  return atan(x / __builtin_sqrt(1 - x * x));
}
float asinf(float x) { return (float)asin(x); }
long double asinl(long double x) { return (double)asin(x); }

// acos (C17 7.12.4.1, Annex F.10.1.1): +0 for 1; π for −1; NaN for |x| > 1
// or NaN; otherwise π/2 − asin(x).
double acos(double x) {
  if (x == 1)
    return 0.0;
  if (x == -1)
    return pi;
  double f = __builtin_fabs(x);
  if (f > 1 || isnan(x))
    return __builtin_nan("");
  return pi_2 - asin(x);
}
float acosf(float x) { return (float)acos(x); }
long double acosl(long double x) { return (double)acos(x); }

// frexp splits x into m·2^e with 0.5 <= |m| < 1 (C17 7.12.6.4, F.10.3.4);
// a zero, an infinity and a NaN come back as they are, with e = 0.
double frexp(double x, int *e) {
  union dbits u;
  u.f = x;
  unsigned long long field = (u.i >> 52) & 0x7ff;

  if (x == 0 || __builtin_isnan(x) || __builtin_isinf(x)) {
    *e = 0;
    return x;
  }

  int k = 0;
  if (field == 0) {
    u.f = x * 0x1p52;
    field = (u.i >> 52) & 0x7ff;
    k = -52;
  }

  *e = (int)field - 1022 + k;
  u.i = (u.i & 0x8000000000000000ULL) | (u.i & 0x000FFFFFFFFFFFFFULL) |
        ((unsigned long long)1022ULL << 52);
  return u.f;
}
float frexpf(float x, int *e) {
  union fbits u;
  u.f = x;
  unsigned field = (u.i >> 23) & 0xff;

  if (x == 0 || __builtin_isnan(x) || __builtin_isinf(x)) {
    *e = 0;
    return x;
  }

  int k = 0;
  if (field == 0) {
    u.f = x * 0x1p25f;
    field = (u.i >> 23) & 0xff;
    k = -25;
  }

  *e = (int)field - 126 + k;
  u.i = (u.i & 0x80000000U) | (u.i & 0x007FFFFFU) | ((unsigned)126 << 23);
  return u.f;
}
long double frexpl(long double x, int *e) {
  union lbits u;
  u.f = x;
  unsigned field = u.i.se & 0x7fff;

  if (x == 0 || __builtin_isnan(x) || __builtin_isinf(x)) {
    *e = 0;
    return x;
  }

  if (field == 0) {
    u.f = x * 0x1p16383L;
    field = u.i.se & 0x7fff;
    *e = (int)field - 32765;
    u.i.se = (unsigned short)((u.i.se & 0x8000) | 16382);
    return u.f;
  }

  *e = (int)field - 16382;
  u.i.se = (unsigned short)((u.i.se & 0x8000) | 16382);
  return u.f;
}

// ilogb is x's unbiased exponent, a subnormal's as if normalised
// (C17 7.12.6.5); FP_ILOGB0 and FP_ILOGBNAN are INT_MIN, as on glibc/x86.
int ilogb(double x) {
  union dbits u;
  u.f = x;
  unsigned long long field = (u.i >> 52) & 0x7ff;

  if (x == 0 || __builtin_isnan(x))
    return INT_MIN;
  if (field == 0x7ff)
    return INT_MAX;

  if (field == 0) {
    u.f = x * 0x1p52;
    field = (u.i >> 52) & 0x7ff;
    return (int)field - 1023 - 52;
  }

  return (int)field - 1023;
}
int ilogbf(float x) {
  union fbits u;
  u.f = x;
  unsigned field = (u.i >> 23) & 0xff;

  if (x == 0 || __builtin_isnan(x))
    return INT_MIN;
  if (field == 0xff)
    return INT_MAX;

  if (field == 0) {
    u.f = x * 0x1p25f;
    field = (u.i >> 23) & 0xff;
    return (int)field - 127 - 25;
  }

  return (int)field - 127;
}
int ilogbl(long double x) {
  union lbits u;
  u.f = x;
  unsigned field = u.i.se & 0x7fff;

  if (x == 0 || __builtin_isnan(x))
    return INT_MIN;
  if (field == 0x7fff)
    return INT_MAX;

  if (field == 0) {
    u.f = x * 0x1p64L;
    field = u.i.se & 0x7fff;
    return (int)field - 16383 - 64;
  }

  return (int)field - 16383;
}

// logb is the same exponent as a floating value (C17 7.12.6.11,
// F.10.3.11): -inf for a zero, +inf for an infinity, a NaN as it is.
double logb(double x) {
  if (x == 0.0)
    return -__builtin_inf();
  if (__builtin_isinf(x))
    return __builtin_inf();
  if (__builtin_isnan(x))
    return x;
  return ilogb(x);
}
float logbf(float x) {
  if (x == 0.0f)
    return -__builtin_inf();
  if (__builtin_isinf(x))
    return __builtin_inf();
  if (__builtin_isnan(x))
    return x;
  return ilogbf(x);
}
long double logbl(long double x) {
  if (x == 0.0L)
    return -__builtin_inf();
  if (__builtin_isinf(x))
    return __builtin_inf();
  if (__builtin_isnan(x))
    return x;
  return (long double)ilogbl(x);
}

// scalbn is x·2^n correctly rounded (C17 7.12.6.13), as musl computes it:
// at most two scalings that cannot round, then one exact power of two.
double scalbn(double x, int n) {
  double y = x;
  if (n > 1023) {
    y *= 0x1p1023;
    n -= 1023;
    if (n > 1023) {
      y *= 0x1p1023;
      n -= 1023;
      if (n > 1023)
        n = 1023;
    }
  } else if (n < -1022) {
    y *= 0x1p-1022 * 0x1p53;
    n += 1022 - 53;
    if (n < -1022) {
      y *= 0x1p-1022 * 0x1p53;
      n += 1022 - 53;
      if (n < -1022)
        n = -1022;
    }
  }
  union dbits u;
  u.i = (unsigned long long)(0x3ff + n) << 52;
  return y * u.f;
}
float scalbnf(float x, int n) {
  float y = x;
  if (n > 127) {
    y *= 0x1p127f;
    n -= 127;
    if (n > 127) {
      y *= 0x1p127f;
      n -= 127;
      if (n > 127)
        n = 127;
    }
  } else if (n < -126) {
    y *= 0x1p-126f * 0x1p24f;
    n += 126 - 24;
    if (n < -126) {
      y *= 0x1p-126f * 0x1p24f;
      n += 126 - 24;
      if (n < -126)
        n = -126;
    }
  }
  union fbits u;
  u.i = (unsigned)(0x7f + n) << 23;
  return y * u.f;
}
long double scalbnl(long double x, int n) {
  long double y = x;
  if (n > 16383) {
    y *= 0x1p16383L;
    n -= 16383;
    if (n > 16383) {
      y *= 0x1p16383L;
      n -= 16383;
      if (n > 16383)
        n = 16383;
    }
  } else if (n < -16382) {
    y *= 0x1p-16382L * 0x1p113L;
    n += 16382 - 113;
    if (n < -16382) {
      y *= 0x1p-16382L * 0x1p113L;
      n += 16382 - 113;
      if (n < -16382)
        n = -16382;
    }
  }
  union lbits u;
  u.i.m = 1ULL << 63;
  u.i.se = (unsigned short)(0x3fff + n);
  return y * u.f;
}

// ldexp is scalbn (C17 7.12.6.6).
double ldexp(double x, int n) { return scalbn(x, n); }
float ldexpf(float x, int n) { return scalbnf(x, n); }
long double ldexpl(long double x, int n) { return scalbnl(x, n); }

// scalbln is scalbn with a long n (C17 7.12.6.13); clamping n changes
// nothing, since 2^65536 overflows and 2^-65536 underflows every format.
double scalbln(double x, long n) {
  return scalbn(x, (int)(n > 65536 ? 65536 : n < -65536 ? -65536 : n));
}
float scalblnf(float x, long n) {
  return scalbnf(x, (int)(n > 65536 ? 65536 : n < -65536 ? -65536 : n));
}
long double scalblnl(long double x, long n) {
  return scalbnl(x, (int)(n > 65536 ? 65536 : n < -65536 ? -65536 : n));
}

// remainder is x - n*y for n the integer nearest x/y, ties to even, which is
// exact (C17 7.12.10.2, F.10.7.2); remquo also gives the low three bits of n
// with the sign of x/y (7.12.10.3). From fmod's exact x - t*y, t truncated:
// the low bits of t come from exact subtractions of 4|y|, 2|y| and |y| from
// fmod(|x|, 8|y|), and r moves by |y| when more than half of |y| is left, or
// exactly half and t is odd. The float forms compute in double, exactly.
double remquo(double x, double y, int *q) {
  *q = 0;
  if (__builtin_isnan(x) || __builtin_isnan(y))
    return x + y;
  if (__builtin_isinf(x) || y == 0)
    return __builtin_nan("");
  if (__builtin_isinf(y))
    return x;
  double b = __builtin_fabs(y), a8 = __builtin_fabs(x);
  if (!__builtin_isinf(8 * b))
    a8 = __builtin_fmod(a8, 8 * b);
  int n = 0;
  if (a8 >= 4 * b) {
    a8 -= 4 * b;
    n += 4;
  }
  if (a8 >= 2 * b) {
    a8 -= 2 * b;
    n += 2;
  }
  if (a8 >= b)
    n += 1;
  double r = __builtin_fmod(x, y), a = __builtin_fabs(r);
  if (a > b - a || (a == b - a && (n & 1))) {
    r -= __builtin_copysign(b, r);
    n += 1;
  }
  n &= 7;
  *q = __builtin_signbit(x) != __builtin_signbit(y) ? -n : n;
  return r;
}
float remquof(float x, float y, int *q) { return remquo(x, y, q); }
long double remquol(long double x, long double y, int *q) {
  *q = 0;
  if (__builtin_isnan(x) || __builtin_isnan(y))
    return x + y;
  if (__builtin_isinf(x) || y == 0)
    return __builtin_nanl("");
  if (__builtin_isinf(y))
    return x;
  long double b = __builtin_fabsl(y), a8 = __builtin_fabsl(x);
  if (!__builtin_isinf(8 * b))
    a8 = __builtin_fmodl(a8, 8 * b);
  int n = 0;
  if (a8 >= 4 * b) {
    a8 -= 4 * b;
    n += 4;
  }
  if (a8 >= 2 * b) {
    a8 -= 2 * b;
    n += 2;
  }
  if (a8 >= b)
    n += 1;
  long double r = __builtin_fmodl(x, y), a = __builtin_fabsl(r);
  if (a > b - a || (a == b - a && (n & 1))) {
    r -= __builtin_copysignl(b, r);
    n += 1;
  }
  n &= 7;
  *q = __builtin_signbit(x) != __builtin_signbit(y) ? -n : n;
  return r;
}
double remainder(double x, double y) {
  int q;
  return remquo(x, y, &q);
}
float remainderf(float x, float y) { return remainder(x, y); }
long double remainderl(long double x, long double y) {
  int q;
  return remquol(x, y, &q);
}

// nextafter is the next value after x towards y in x's type, y itself when
// they are equal, and NaN when either is (C17 7.12.11.3, F.10.8.3);
// nexttoward takes y as a long double and compares in it (7.12.11.4). The
// step is one on the bits, the sign bit apart: past the largest finite value
// it gives infinity, from infinity the largest finite value, and from the
// smallest subnormal a zero of x's sign.
static double stepd(double x, int up) {
  if (x == 0)
    return up ? 0x1p-1074 : -0x1p-1074;
  union dbits u = {x};
  u.i += (x > 0) == up ? 1 : -1;
  return u.f;
}
static float stepf(float x, int up) {
  if (x == 0)
    return up ? 0x1p-149f : -0x1p-149f;
  union fbits u = {x};
  u.i += (x > 0) == up ? 1 : -1;
  return u.f;
}
// On the x87 format the integer bit moves with the exponent: it is set from
// the smallest normal value up, and an exponent field of zero clears it.
static long double stepl(long double x, int up) {
  if (x == 0)
    return up ? 0x1p-16445L : -0x1p-16445L;
  union lbits u = {x};
  unsigned e = u.i.se & 0x7fff;
  if ((x > 0) == up) {
    u.i.m++;
    if (u.i.m == 0) {
      u.i.m = 1ULL << 63;
      u.i.se++;
    } else if (e == 0 && u.i.m == 1ULL << 63) {
      u.i.se++;
    }
  } else if (e != 0 && u.i.m == 1ULL << 63) {
    u.i.se--;
    u.i.m = e == 1 ? (1ULL << 63) - 1 : ~0ULL;
  } else {
    u.i.m--;
  }
  return u.f;
}
double nextafter(double x, double y) {
  if (__builtin_isnan(x) || __builtin_isnan(y))
    return x + y;
  return x == y ? y : stepd(x, x < y);
}
float nextafterf(float x, float y) {
  if (__builtin_isnan(x) || __builtin_isnan(y))
    return x + y;
  return x == y ? y : stepf(x, x < y);
}
long double nextafterl(long double x, long double y) {
  if (__builtin_isnan(x) || __builtin_isnan(y))
    return x + y;
  return x == y ? y : stepl(x, x < y);
}
double nexttoward(double x, long double y) {
  if (__builtin_isnan(x) || __builtin_isnan(y))
    return x + y;
  return x == y ? y : stepd(x, x < y);
}
float nexttowardf(float x, long double y) {
  if (__builtin_isnan(x) || __builtin_isnan(y))
    return x + y;
  return x == y ? y : stepf(x, x < y);
}
long double nexttowardl(long double x, long double y) { return nextafterl(x, y); }
// cbrt is the real cube root (C17 7.12.7.1, F.10.4.1): x scaled by a power
// of 8 into [1, 8), seven Newton steps in long double, then scaled back
// exactly; zeros, infinities and NaN come back as they are. cbrtf computes
// in double.
double cbrt(double x) {
  if (x == 0 || !__builtin_isfinite(x))
    return x;
  union dbits u = {__builtin_fabs(x)};
  int k = 0;
  if ((u.i >> 52) == 0) { u.f *= 0x1p54; k = -18; }
  int e = (int)(u.i >> 52) - 1023;
  int q = e >= 0 ? e / 3 : -((2 - e) / 3);
  int r = e - 3 * q;
  u.i = (u.i & 0x000fffffffffffffULL) | ((unsigned long long)(1023 + r) << 52);
  long double m = u.f, y = 0.6L + 0.2L * m;
  y = (2 * y + m / (y * y)) / 3;
  y = (2 * y + m / (y * y)) / 3;
  y = (2 * y + m / (y * y)) / 3;
  y = (2 * y + m / (y * y)) / 3;
  y = (2 * y + m / (y * y)) / 3;
  y = (2 * y + m / (y * y)) / 3;
  y = (2 * y + m / (y * y)) / 3;
  union dbits p;
  p.i = (unsigned long long)(1023 + q + k) << 52;
  return __builtin_copysign((double)y * p.f, x);
}
float cbrtf(float x) { return (float)cbrt(x); }
long double cbrtl(long double x) {
  if (x == 0 || !__builtin_isfinite(x))
    return x;
  union lbits u = {__builtin_fabsl(x)};
  int k = 0;
  if ((u.i.se & 0x7fff) == 0) { u.f *= 0x1p66L; k = -22; }
  int e = (u.i.se & 0x7fff) - 16383;
  int q = e >= 0 ? e / 3 : -((2 - e) / 3);
  int r = e - 3 * q;
  u.i.se = 16383 + r;
  long double m = u.f, y = 0.6L + 0.2L * m;
  y = (2 * y + m / (y * y)) / 3;
  y = (2 * y + m / (y * y)) / 3;
  y = (2 * y + m / (y * y)) / 3;
  y = (2 * y + m / (y * y)) / 3;
  y = (2 * y + m / (y * y)) / 3;
  y = (2 * y + m / (y * y)) / 3;
  y = (2 * y + m / (y * y)) / 3;
  union lbits p;
  p.i.m = 1ULL << 63;
  p.i.se = 16383 + q + k;
  return __builtin_copysignl(y * p.f, x);
}

// hypot is sqrt(x^2 + y^2) without undue overflow or underflow (C17
// 7.12.7.3, F.10.4.3): the larger magnitude is scaled by a power of 2 near 1
// and the result scaled back; an infinity wins over a NaN. hypotf computes
// in double, hypotl in long double.
double hypot(double x, double y) {
  if (__builtin_isinf(x) || __builtin_isinf(y))
    return __builtin_inf();
  if (__builtin_isnan(x) || __builtin_isnan(y))
    return x + y;
  double a = __builtin_fabs(x), b = __builtin_fabs(y);
  if (a < b) { double t = a; a = b; b = t; }
  if (b == 0)
    return a;
  double s = 1;
  if (a > 0x1p500) { a *= 0x1p-600; b *= 0x1p-600; s = 0x1p600; }
  else if (a < 0x1p-500) { a *= 0x1p600; b *= 0x1p600; s = 0x1p-600; }
  return s * __builtin_sqrt(a * a + b * b);
}
float hypotf(float x, float y) { return hypot(x, y); }
long double hypotl(long double x, long double y) {
  if (__builtin_isinf(x) || __builtin_isinf(y))
    return __builtin_inf();
  if (__builtin_isnan(x) || __builtin_isnan(y))
    return x + y;
  long double a = __builtin_fabsl(x), b = __builtin_fabsl(y);
  if (a < b) { long double t = a; a = b; b = t; }
  if (b == 0)
    return a;
  long double s = 1.0L;
  if (a > 0x1p8000L) { a *= 0x1p-9000L; b *= 0x1p-9000L; s = 0x1p9000L; }
  else if (a < 0x1p-9000L) { a *= 0x1p9000L; b *= 0x1p9000L; s = 0x1p-9000L; }
  return s * __builtin_sqrtl(a * a + b * b);
}

// pow (C17 7.12.7.4) gives the special values of F.10.4.4. For an integer y
// below 2^32 it squares and multiplies x over y's bits, left to right: every
// intermediate is x^k for some k <= |y|, so the result is exact whenever x^y
// is representable; otherwise the error grows with |y| (some 20 ulp at |y| =
// 100, far more for x near 1). A normal power of two goes through scalbn, so
// it is correctly rounded for any integer y (a subnormal one is exact
// through the steps). A non-integer y, or an integer |y| >= 2^32, gives only
// a nondet result bounded by 1 on the side x and y select, and a negative y
// whose positive power overflows a nondet value below the smallest normal
// one. The steps are written out, not looped, so that no unwinding bound
// cuts them. powf computes in double, powl the same in long double.
double __VERIFIER_nondet_double(void);
long double __VERIFIER_nondet_long_double(void);
void __VERIFIER_assume(int);
static double between(double lo, double hi) {
  double r = __VERIFIER_nondet_double();
  __VERIFIER_assume(r >= lo && r <= hi);
  return r;
}
static long double betweenl(long double lo, long double hi) {
  long double r = __VERIFIER_nondet_long_double();
  __VERIFIER_assume(r >= lo && r <= hi);
  return r;
}
#define POW_STEP(i)                                                            \
  p *= p;                                                                      \
  if (n >> (i) & 1)                                                            \
    p = n >> (i) >> 1 ? p * x : x;
#define POW_STEP8(i)                                                           \
  POW_STEP(i + 7) POW_STEP(i + 6) POW_STEP(i + 5) POW_STEP(i + 4)              \
  POW_STEP(i + 3) POW_STEP(i + 2) POW_STEP(i + 1) POW_STEP(i)
double pow(double x, double y) {
  if (y == 0 || x == 1)
    return 1;
  if (__builtin_isnan(x) || __builtin_isnan(y))
    return x + y;
  double ax = __builtin_fabs(x), ay = __builtin_fabs(y), r;
  if (__builtin_isinf(y))
    return ax == 1 ? 1 : (ax > 1) == (y > 0) ? __builtin_inf() : 0;
  int integer = __builtin_trunc(y) == y;
  int odd = integer && ay < 0x1p53 && ((unsigned long long)ay & 1);
  union dbits u = {ax};
  if (ax == 0 || __builtin_isinf(x)) {
    r = (ax == 0) == (y < 0) ? __builtin_inf() : 0;
  } else if (!integer) {
    if (x < 0)
      return __builtin_nan("");
    r = (ax > 1) == (y > 0) ? between(1, __builtin_inf()) : between(0, 1);
  } else if (u.i << 12 == 0) {
    int e = (int)(u.i >> 52) - 1023;
    r = scalbn(1, e * (int)(ay < 4096 ? y : y < 0 ? -4096 : 4096));
  } else if (ay >= 0x1p32) {
    r = (ax > 1) == (y > 0) ? between(1, __builtin_inf()) : between(0, 1);
  } else {
    unsigned n = ay;
    double p = 1;
    POW_STEP8(24) POW_STEP8(16) POW_STEP8(8) POW_STEP8(0)
    r = y >= 0 ? p : __builtin_isinf(p) ? between(0, 0x1p-1022) : 1 / p;
  }
  return odd ? __builtin_copysign(r, x) : r;
}
float powf(float x, float y) { return pow(x, y); }
long double powl(long double x, long double y) {
  if (y == 0 || x == 1)
    return 1;
  if (__builtin_isnan(x) || __builtin_isnan(y))
    return x + y;
  long double ax = __builtin_fabsl(x), ay = __builtin_fabsl(y), r;
  if (__builtin_isinf(y))
    return ax == 1 ? 1 : (ax > 1) == (y > 0) ? __builtin_infl() : 0;
  int integer = __builtin_truncl(y) == y;
  int odd = integer && ay < 0x1p64L && ((unsigned long long)ay & 1);
  union lbits u = {ax};
  if (ax == 0 || __builtin_isinf(x)) {
    r = (ax == 0) == (y < 0) ? __builtin_infl() : 0;
  } else if (!integer) {
    if (x < 0)
      return __builtin_nanl("");
    r = (ax > 1) == (y > 0) ? betweenl(1, __builtin_infl()) : betweenl(0, 1);
  } else if (u.i.m << 1 == 0) {
    int e = (u.i.se & 0x7fff) - 16383;
    r = scalbnl(1, e * (int)(ay < 32768 ? y : y < 0 ? -32768 : 32768));
  } else if (ay >= 0x1p32L) {
    r = (ax > 1) == (y > 0) ? betweenl(1, __builtin_infl()) : betweenl(0, 1);
  } else {
    unsigned n = ay;
    long double p = 1;
    POW_STEP8(24) POW_STEP8(16) POW_STEP8(8) POW_STEP8(0)
    r = y >= 0 ? p : __builtin_isinf(p) ? betweenl(0, 0x1p-16382L) : 1 / p;
  }
  return odd ? __builtin_copysignl(r, x) : r;
}
#undef POW_STEP8
#undef POW_STEP

// fdim is x - y when x > y and +0 otherwise, a NaN when either argument
// is one (C17 7.12.12.1, F.10.9.1); nan is a quiet NaN whatever its tag,
// which it never reads (7.12.11.2). lround rounds halfway cases away from
// zero (7.12.9.7) and lrint in the rounding mode fesetround last set
// (7.12.9.5, models/fenv.c); a NaN or a result outside long gives LONG_MIN,
// as glibc on x86 does.
double fdim(double x, double y) { return x <= y ? 0.0 : x - y; }
double nan(const char *tagp) { return __builtin_nan(""); }
long lround(double x) {
  double r = __builtin_round(x);
  return r >= (double)LONG_MIN && r < -(double)LONG_MIN ? (long)r : LONG_MIN;
}
extern int __vereda_rounding;
long lrint(double x) {
  double r = __vereda_rounding == FE_DOWNWARD     ? __builtin_floor(x)
             : __vereda_rounding == FE_UPWARD     ? __builtin_ceil(x)
             : __vereda_rounding == FE_TOWARDZERO ? __builtin_trunc(x)
                                                  : __builtin_rint(x);
  return r >= (double)LONG_MIN && r < -(double)LONG_MIN ? (long)r : LONG_MIN;
}

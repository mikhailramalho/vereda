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

// Keep approximation kernels nearest-rounded and narrow their signed
// result in the caller's mode. A separate function confines the pragma
// to this conversion, rather than changing the kernel's arithmetic.
static __attribute__((noinline)) float libm_float_result(double value) {
#pragma STDC FENV_ACCESS ON
  return value;
}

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
float acosf(float x) { return libm_float_result(acos(x)); }
long double acosl(long double x) { return (double)acos(x); }

#define DBL_FIELD(u) (((u).i >> 52) & 0x7ff)
#define FLT_FIELD(u) (((u).i >> 23) & 0xff)
#define LDBL_FIELD(u) ((u).i.se & 0x7fff)

// frexp splits x into m·2^e with 0.5 <= |m| < 1 (C17 7.12.6.4, F.10.3.4);
// a zero, an infinity and a NaN come back as they are, with e = 0.
#define DEFINE_FREXP(Name, T, Bits, Word, Shift, Field, Half, Scale, Lift)     \
  T Name(T x, int *e) {                                                        \
    union Bits u;                                                              \
    u.f = x;                                                                   \
    Word field = Field(u);                                                     \
    if (x == 0 || __builtin_isnan(x) || __builtin_isinf(x)) {                  \
      *e = 0;                                                                  \
      return x;                                                                \
    }                                                                          \
    int k = 0;                                                                 \
    if (field == 0) {                                                          \
      u.f = x * Scale;                                                         \
      field = Field(u);                                                        \
      k = -Lift;                                                               \
    }                                                                          \
    *e = (int)field - Half + k;                                                \
    u.i = (u.i & ((Word)1 << (sizeof(Word) * CHAR_BIT - 1))) |                 \
          (u.i & (((Word)1 << Shift) - 1)) | ((Word)Half << Shift);            \
    return u.f;                                                                \
  }
DEFINE_FREXP(frexp, double, dbits, unsigned long long, 52, DBL_FIELD, 1022,
             0x1p52, 52)
DEFINE_FREXP(frexpf, float, fbits, unsigned, 23, FLT_FIELD, 126, 0x1p25f, 25)
#undef DEFINE_FREXP

// The x87 exponent occupies its own word alongside the sign.
long double frexpl(long double x, int *e) {
  union lbits u;
  u.f = x;
  unsigned field = LDBL_FIELD(u);

  if (x == 0 || __builtin_isnan(x) || __builtin_isinf(x)) {
    *e = 0;
    return x;
  }

  if (field == 0) {
    u.f = x * 0x1p16383L;
    field = LDBL_FIELD(u);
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
#define DEFINE_ILOGB(Name, T, Bits, Word, Field, Mask, Bias, Scale, Lift)      \
  int Name(T x) {                                                              \
    union Bits u;                                                              \
    u.f = x;                                                                   \
    Word field = Field(u);                                                     \
    if (x == 0 || __builtin_isnan(x))                                          \
      return INT_MIN;                                                          \
    if (field == Mask)                                                         \
      return INT_MAX;                                                          \
    if (field == 0) {                                                          \
      u.f = x * Scale;                                                         \
      field = Field(u);                                                        \
      return (int)field - Bias - Lift;                                         \
    }                                                                          \
    return (int)field - Bias;                                                  \
  }
DEFINE_ILOGB(ilogb, double, dbits, unsigned long long, DBL_FIELD, 0x7ff,
             1023, 0x1p52, 52)
DEFINE_ILOGB(ilogbf, float, fbits, unsigned, FLT_FIELD, 0xff, 127, 0x1p25f, 25)
DEFINE_ILOGB(ilogbl, long double, lbits, unsigned, LDBL_FIELD, 0x7fff,
             16383, 0x1p64L, 64)
#undef DEFINE_ILOGB
#undef DBL_FIELD
#undef FLT_FIELD
#undef LDBL_FIELD

// logb is the same exponent as a floating value (C17 7.12.6.11,
// F.10.3.11): -inf for a zero, +inf for an infinity, a NaN as it is.
#define DEFINE_LOGB(Name, T, Ilogb)                                            \
  T Name(T x) {                                                                \
    if (x == 0)                                                                \
      return -__builtin_inf();                                                 \
    if (__builtin_isinf(x))                                                    \
      return __builtin_inf();                                                  \
    if (__builtin_isnan(x))                                                    \
      return x;                                                                \
    return Ilogb(x);                                                           \
  }
DEFINE_LOGB(logb, double, ilogb)
DEFINE_LOGB(logbf, float, ilogbf)
DEFINE_LOGB(logbl, long double, ilogbl)
#undef DEFINE_LOGB

// scalbn is x·2^n correctly rounded (C17 7.12.6.13), as musl computes it:
// at most two scalings that cannot round, then one exact power of two. It
// rounds an overflow or underflow in the current mode, as glibc's does:
// under FENV_ACCESS ON clang emits each operation as a constrained one,
// which rounds as fesetround set (models/fenv.c).
#define SCALE_EXPONENT(y, n, Max, MinMag, Shift, Large, Small) {               \
  if (n > Max) {                                                               \
    y *= Large;                                                                \
    n -= Max;                                                                  \
    if (n > Max) {                                                             \
      y *= Large;                                                              \
      n -= Max;                                                                \
      if (n > Max)                                                             \
        n = Max;                                                               \
    }                                                                          \
  } else if (n < -MinMag) {                                                    \
    y *= Small;                                                                \
    n += MinMag - Shift;                                                       \
    if (n < -MinMag) {                                                         \
      y *= Small;                                                              \
      n += MinMag - Shift;                                                     \
      if (n < -MinMag)                                                         \
        n = -MinMag;                                                           \
    }                                                                          \
  }                                                                            \
}
double scalbn(double x, int n) {
#pragma STDC FENV_ACCESS ON
  double y = x;
  SCALE_EXPONENT(y, n, 1023, 1022, 53, 0x1p1023, 0x1p-1022 * 0x1p53);
  union dbits u;
  u.i = (unsigned long long)(0x3ff + n) << 52;
  return y * u.f;
}
float scalbnf(float x, int n) {
#pragma STDC FENV_ACCESS ON
  float y = x;
  SCALE_EXPONENT(y, n, 127, 126, 24, 0x1p127f, 0x1p-126f * 0x1p24f);
  union fbits u;
  u.i = (unsigned)(0x7f + n) << 23;
  return y * u.f;
}
long double scalbnl(long double x, int n) {
#pragma STDC FENV_ACCESS ON
  long double y = x;
  SCALE_EXPONENT(y, n, 16383, 16382, 113, 0x1p16383L, 0x1p-16382L * 0x1p113L);
  union lbits u;
  u.i.m = 1ULL << 63;
  u.i.se = (unsigned short)(0x3fff + n);
  return y * u.f;
}
#undef SCALE_EXPONENT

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
#define DEFINE_REMQUO(T, S)                                                    \
  T remquo##S(T x, T y, int *q) {                                              \
    *q = 0;                                                                    \
    if (__builtin_isnan(x) || __builtin_isnan(y))                              \
      return x + y;                                                            \
    if (__builtin_isinf(x) || y == 0)                                          \
      return __builtin_nan##S("");                                             \
    if (__builtin_isinf(y))                                                    \
      return x;                                                                \
    T b = __builtin_fabs##S(y), a8 = __builtin_fabs##S(x);                     \
    if (!__builtin_isinf(8 * b))                                               \
      a8 = __builtin_fmod##S(a8, 8 * b);                                       \
    int n = 0;                                                                 \
    if (a8 >= 4 * b) {                                                         \
      a8 -= 4 * b;                                                             \
      n += 4;                                                                  \
    }                                                                          \
    if (a8 >= 2 * b) {                                                         \
      a8 -= 2 * b;                                                             \
      n += 2;                                                                  \
    }                                                                          \
    if (a8 >= b)                                                               \
      n += 1;                                                                  \
    T r = __builtin_fmod##S(x, y), a = __builtin_fabs##S(r);                   \
    if (a > b - a || (a == b - a && (n & 1))) {                                \
      r -= __builtin_copysign##S(b, r);                                        \
      n += 1;                                                                  \
    }                                                                          \
    n &= 7;                                                                    \
    *q = __builtin_signbit(x) != __builtin_signbit(y) ? -n : n;                \
    return r;                                                                  \
  }
DEFINE_REMQUO(double, /* no suffix */)
float remquof(float x, float y, int *q) { return remquo(x, y, q); }
DEFINE_REMQUO(long double, l)
#undef DEFINE_REMQUO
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
#define DEFINE_NEXT(Name, T, Target, Step)                                     \
  T Name(T x, Target y) {                                                      \
    if (__builtin_isnan(x) || __builtin_isnan(y))                              \
      return x + y;                                                            \
    return x == y ? y : Step(x, x < y);                                        \
  }
DEFINE_NEXT(nextafter, double, double, stepd)
DEFINE_NEXT(nextafterf, float, float, stepf)
DEFINE_NEXT(nextafterl, long double, long double, stepl)
DEFINE_NEXT(nexttoward, double, long double, stepd)
DEFINE_NEXT(nexttowardf, float, long double, stepf)
#undef DEFINE_NEXT
long double nexttowardl(long double x, long double y) { return nextafterl(x, y); }

// cbrt is the real cube root (C17 7.12.7.1, F.10.4.1): x scaled by a power
// of 8 into [1, 8), seven Newton steps in long double, then scaled back
// exactly; zeros, infinities and NaN come back as they are. cbrtf computes
// in double.
#define CBRT_NEWTON(y, m) {                                                    \
  y = 0.6L + 0.2L * m;                                                         \
  y = (2 * y + m / (y * y)) / 3;                                               \
  y = (2 * y + m / (y * y)) / 3;                                               \
  y = (2 * y + m / (y * y)) / 3;                                               \
  y = (2 * y + m / (y * y)) / 3;                                               \
  y = (2 * y + m / (y * y)) / 3;                                               \
  y = (2 * y + m / (y * y)) / 3;                                               \
  y = (2 * y + m / (y * y)) / 3;                                               \
}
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
  long double m = u.f, y;
  CBRT_NEWTON(y, m);
  union dbits p;
  p.i = (unsigned long long)(1023 + q + k) << 52;
  return __builtin_copysign((double)y * p.f, x);
}
float cbrtf(float x) { return libm_float_result(cbrt(x)); }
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
  long double m = u.f, y;
  CBRT_NEWTON(y, m);
  union lbits p;
  p.i.m = 1ULL << 63;
  p.i.se = 16383 + q + k;
  return __builtin_copysignl(y * p.f, x);
}
#undef CBRT_NEWTON

// hypot is sqrt(x^2 + y^2) without undue overflow or underflow (C17
// 7.12.7.3, F.10.4.3): the larger magnitude is scaled by a power of 2 near 1
// and the result scaled back; an infinity wins over a NaN. hypotf computes
// in double, hypotl in long double.
#define DEFINE_HYPOT(T, S, High, Low, Down, Up)                                \
  T hypot##S(T x, T y) {                                                       \
    if (__builtin_isinf(x) || __builtin_isinf(y))                              \
      return __builtin_inf();                                                  \
    if (__builtin_isnan(x) || __builtin_isnan(y))                              \
      return x + y;                                                            \
    T a = __builtin_fabs##S(x), b = __builtin_fabs##S(y);                      \
    if (a < b) { T t = a; a = b; b = t; }                                      \
    if (b == 0)                                                                \
      return a;                                                                \
    T s = 1;                                                                   \
    if (a > High) { a *= Down; b *= Down; s = Up; }                            \
    else if (a < Low) { a *= Up; b *= Up; s = Down; }                          \
    return s * __builtin_sqrt##S(a * a + b * b);                               \
  }
DEFINE_HYPOT(double, /* no suffix */, 0x1p500, 0x1p-500, 0x1p-600, 0x1p600)
float hypotf(float x, float y) { return hypot(x, y); }
DEFINE_HYPOT(long double, l, 0x1p8000L, 0x1p-9000L, 0x1p-9000L, 0x1p9000L)
#undef DEFINE_HYPOT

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
// PowerOfTwo and Exponent read the magnitude bits in u. The x87 test
// drops the explicit integer bit as well as the sign and exponent.
#define DEFINE_POW(T, S, Bits, OddLimit, PowerOfTwo, Exponent, Cap, MinNormal) \
  T pow##S(T x, T y) {                                                         \
    if (y == 0 || x == 1)                                                      \
      return 1;                                                                \
    if (__builtin_isnan(x) || __builtin_isnan(y))                              \
      return x + y;                                                            \
    T ax = __builtin_fabs##S(x), ay = __builtin_fabs##S(y), r;                 \
    if (__builtin_isinf(y))                                                    \
      return ax == 1 ? 1 : (ax > 1) == (y > 0) ? __builtin_inf##S() : 0;       \
    int integer = __builtin_trunc##S(y) == y;                                  \
    int odd = integer && ay < OddLimit && ((unsigned long long)ay & 1);        \
    union Bits u = {ax};                                                       \
    if (ax == 0 || __builtin_isinf(x)) {                                       \
      r = (ax == 0) == (y < 0) ? __builtin_inf##S() : 0;                       \
    } else if (!integer) {                                                     \
      if (x < 0)                                                               \
        return __builtin_nan##S("");                                           \
      r = (ax > 1) == (y > 0)                                                  \
              ? between##S(1, __builtin_inf##S()) : between##S(0, 1);          \
    } else if (PowerOfTwo) {                                                   \
      int e = Exponent;                                                        \
      r = scalbn##S(1, e * (int)(ay < Cap ? y : y < 0 ? -Cap : Cap));          \
    } else if (ay >= (T)0x1p32) {                                              \
      r = (ax > 1) == (y > 0)                                                  \
              ? between##S(1, __builtin_inf##S()) : between##S(0, 1);          \
    } else {                                                                   \
      unsigned n = ay;                                                         \
      T p = 1;                                                                 \
      POW_STEP8(24) POW_STEP8(16) POW_STEP8(8) POW_STEP8(0)                    \
      r = y >= 0 ? p : __builtin_isinf(p)                                      \
            ? between##S(0, MinNormal) : 1 / p;                                \
    }                                                                          \
    return odd ? __builtin_copysign##S(r, x) : r;                              \
  }
DEFINE_POW(double, /* no suffix */, dbits, 0x1p53, u.i << 12 == 0,
           (int)(u.i >> 52) - 1023, 4096, 0x1p-1022)
float powf(float x, float y) { return pow(x, y); }
DEFINE_POW(long double, l, lbits, 0x1p64L, u.i.m << 1 == 0,
           (u.i.se & 0x7fff) - 16383, 32768, 0x1p-16382L)
#undef DEFINE_POW
#undef POW_STEP8
#undef POW_STEP

// fdim is x - y when x > y and +0 otherwise, a NaN when either argument
// is one (C17 7.12.12.1, F.10.9.1); nan is a quiet NaN whatever its tag,
// which it never reads (7.12.11.2). lround rounds halfway cases away from
// zero (7.12.9.7) and lrint in the rounding mode fesetround last set
// (7.12.9.5, models/fenv.c); a NaN or a result outside long gives LONG_MIN,
// as glibc on x86 does.
double fdim(double x, double y) {
#pragma STDC FENV_ACCESS ON
  return x <= y ? 0.0 : x - y;
}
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

// The models below compute in double through fdlibm's code, ported from
// musl (which takes it from FreeBSD's msun), and round once to float, which
// keeps each one within one ulp of glibc on every float. fdlibm's notice:
// ====================================================
// Copyright (C) 1993 by Sun Microsystems, Inc. All rights reserved.
//
// Developed at SunPro, a Sun Microsystems, Inc. business.
// Permission to use, copy, modify, and distribute this
// software is freely granted, provided that this notice
// is preserved.
// ====================================================
static const double
ln2_hi      = 6.93147180369123816490e-01, /* 0x3fe62e42, 0xfee00000 */
ln2_lo      = 1.90821492927058770002e-10, /* 0x3dea39ef, 0x35793c76 */
invln2      = 1.44269504088896338700e+00, /* 0x3ff71547, 0x652b82fe */
Q1 = -3.33333333333331316428e-02, /* BFA11111 111110F4 */
Q2 =  1.58730158725481460165e-03, /* 3F5A01A0 19FE5585 */
Q3 = -7.93650757867487942473e-05, /* BF14CE19 9EAADBB7 */
Q4 =  4.00821782732936239552e-06, /* 3ED0CFCA 86E65239 */
Q5 = -2.01099218183624371326e-07, /* BE8AFDB7 6E09C32D */
Lg1 = 6.666666666666735130e-01,  /* 3FE55555 55555593 */
Lg2 = 3.999999999940941908e-01,  /* 3FD99999 9997FA04 */
Lg3 = 2.857142874366239149e-01,  /* 3FD24924 94229359 */
Lg4 = 2.222219843214978396e-01,  /* 3FCC71C5 1D8E78AF */
Lg5 = 1.818357216161805012e-01,  /* 3FC74664 96CB03DE */
Lg6 = 1.531383769920937332e-01,  /* 3FC39A09 D078C69F */
Lg7 = 1.479819860511658591e-01;  /* 3FC2F112 DF3E5244 */

static const double
erx  = 8.45062911510467529297e-01, /* 0x3FEB0AC1, 0x60000000 */
efx8 =  1.02703333676410069053e+00, /* 0x3FF06EBA, 0x8214DB69 */
pp0  =  1.28379167095512558561e-01, /* 0x3FC06EBA, 0x8214DB68 */
pp1  = -3.25042107247001499370e-01, /* 0xBFD4CD7D, 0x691CB913 */
pp2  = -2.84817495755985104766e-02, /* 0xBF9D2A51, 0xDBD7194F */
pp3  = -5.77027029648944159157e-03, /* 0xBF77A291, 0x236668E4 */
pp4  = -2.37630166566501626084e-05, /* 0xBEF8EAD6, 0x120016AC */
qq1  =  3.97917223959155352819e-01, /* 0x3FD97779, 0xCDDADC09 */
qq2  =  6.50222499887672944485e-02, /* 0x3FB0A54C, 0x5536CEBA */
qq3  =  5.08130628187576562776e-03, /* 0x3F74D022, 0xC4D36B0F */
qq4  =  1.32494738004321644526e-04, /* 0x3F215DC9, 0x221C1A10 */
qq5  = -3.96022827877536812320e-06, /* 0xBED09C43, 0x42A26120 */
pa0  = -2.36211856075265944077e-03, /* 0xBF6359B8, 0xBEF77538 */
pa1  =  4.14856118683748331666e-01, /* 0x3FDA8D00, 0xAD92B34D */
pa2  = -3.72207876035701323847e-01, /* 0xBFD7D240, 0xFBB8C3F1 */
pa3  =  3.18346619901161753674e-01, /* 0x3FD45FCA, 0x805120E4 */
pa4  = -1.10894694282396677476e-01, /* 0xBFBC6398, 0x3D3E28EC */
pa5  =  3.54783043256182359371e-02, /* 0x3FA22A36, 0x599795EB */
pa6  = -2.16637559486879084300e-03, /* 0xBF61BF38, 0x0A96073F */
qa1  =  1.06420880400844228286e-01, /* 0x3FBB3E66, 0x18EEE323 */
qa2  =  5.40397917702171048937e-01, /* 0x3FE14AF0, 0x92EB6F33 */
qa3  =  7.18286544141962662868e-02, /* 0x3FB2635C, 0xD99FE9A7 */
qa4  =  1.26171219808761642112e-01, /* 0x3FC02660, 0xE763351F */
qa5  =  1.36370839120290507362e-02, /* 0x3F8BEDC2, 0x6B51DD1C */
qa6  =  1.19844998467991074170e-02, /* 0x3F888B54, 0x5735151D */
ra0  = -9.86494403484714822705e-03, /* 0xBF843412, 0x600D6435 */
ra1  = -6.93858572707181764372e-01, /* 0xBFE63416, 0xE4BA7360 */
ra2  = -1.05586262253232909814e+01, /* 0xC0251E04, 0x41B0E726 */
ra3  = -6.23753324503260060396e+01, /* 0xC04F300A, 0xE4CBA38D */
ra4  = -1.62396669462573470355e+02, /* 0xC0644CB1, 0x84282266 */
ra5  = -1.84605092906711035994e+02, /* 0xC067135C, 0xEBCCABB2 */
ra6  = -8.12874355063065934246e+01, /* 0xC0545265, 0x57E4D2F2 */
ra7  = -9.81432934416914548592e+00, /* 0xC023A0EF, 0xC69AC25C */
sa1  =  1.96512716674392571292e+01, /* 0x4033A6B9, 0xBD707687 */
sa2  =  1.37657754143519042600e+02, /* 0x4061350C, 0x526AE721 */
sa3  =  4.34565877475229228821e+02, /* 0x407B290D, 0xD58A1A71 */
sa4  =  6.45387271733267880336e+02, /* 0x40842B19, 0x21EC2868 */
sa5  =  4.29008140027567833386e+02, /* 0x407AD021, 0x57700314 */
sa6  =  1.08635005541779435134e+02, /* 0x405B28A3, 0xEE48AE2C */
sa7  =  6.57024977031928170135e+00, /* 0x401A47EF, 0x8E484A93 */
sa8  = -6.04244152148580987438e-02, /* 0xBFAEEFF2, 0xEE749A62 */
rb0  = -9.86494292470009928597e-03, /* 0xBF843412, 0x39E86F4A */
rb1  = -7.99283237680523006574e-01, /* 0xBFE993BA, 0x70C285DE */
rb2  = -1.77579549177547519889e+01, /* 0xC031C209, 0x555F995A */
rb3  = -1.60636384855821916062e+02, /* 0xC064145D, 0x43C5ED98 */
rb4  = -6.37566443368389627722e+02, /* 0xC083EC88, 0x1375F228 */
rb5  = -1.02509513161107724954e+03, /* 0xC0900461, 0x6A2E5992 */
rb6  = -4.83519191608651397019e+02, /* 0xC07E384E, 0x9BDC383F */
sb1  =  3.03380607434824582924e+01, /* 0x403E568B, 0x261D5190 */
sb2  =  3.25792512996573918826e+02, /* 0x40745CAE, 0x221B9F0A */
sb3  =  1.53672958608443695994e+03, /* 0x409802EB, 0x189D5118 */
sb4  =  3.19985821950859553908e+03, /* 0x40A8FFB7, 0x688C246A */
sb5  =  2.55305040643316442583e+03, /* 0x40A3F219, 0xCEDF3BE6 */
sb6  =  4.74528541206955367215e+02, /* 0x407DA874, 0xE79FE763 */
sb7  = -2.24409524465858183362e+01; /* 0xC03670E2, 0x42712D62 */

// e^r - 1 for |r| <= ln2/2: expm1's primary range, without reduction.
static double expm1_core(double r) {
  double hfx = 0.5 * r, hxs = r * hfx;
  double r1 = 1.0 + hxs * (Q1 + hxs * (Q2 + hxs * (Q3 + hxs * (Q4 + hxs * Q5))));
  double t = 3.0 - r1 * hfx, e = hxs * ((r1 - t) / (6.0 - r * t));
  return r - (r * e - hxs);
}

// Adding and subtracting toint rounds a double below 2^51 to an integer
// (round to nearest), as rint does, but in plain arithmetic, which the
// verifier folds when the argument is known.
static const double toint = 0x1.8p52;

// e^x for -800 < x < 700, as 2^k (1 + expm1_core(x - k ln2)).
static double exp_d(double x) {
  double t = x * invln2 + toint - toint;
  union dbits p;
  p.i = (unsigned long long)(0x3ff + (int)t) << 52;
  return (1 + expm1_core((x - t * ln2_hi) - t * ln2_lo)) * p.f;
}

// e^x - 1 for a finite x below 700; a tiny x, a zero's sign included, is
// its own result.
static double expm1_d(double x) {
  double a = __builtin_fabs(x);
  return a < 0x1p-54 ? x : a <= 0x1.62e42fefa39efp-2 ? expm1_core(x) : exp_d(x) - 1;
}

// log(1 + f) + k ln2 + c for f in [sqrt(2)/2 - 1, sqrt(2) - 1]: log1p's
// last step.
static double log_tail(double f, int k, double c) {
  double hfsq = 0.5 * f * f, s = f / (2.0 + f), z = s * s, w = z * z;
  double t1 = w * (Lg2 + w * (Lg4 + w * Lg6));
  double t2 = z * (Lg1 + w * (Lg3 + w * (Lg5 + w * Lg7)));
  double R = t2 + t1, dk = k;
  return s * (hfsq + R) + (dk * ln2_lo + c) - hfsq + f + dk * ln2_hi;
}

// log(1 + x) for a finite x > -1; c corrects for the rounding of 1 + x.
static double log1p_d(double x) {
  union dbits u = {x};
  unsigned hx = u.i >> 32;
  int k = 1;
  double c = 0, f = x;
  if (hx < 0x3fda827a || hx >> 31) {
    if (hx << 1 < 0x3ca00000u << 1)
      return x;
    if (hx <= 0xbfd2bec4)
      k = 0;
  }
  if (k) {
    u.f = 1 + x;
    unsigned hu = (unsigned)(u.i >> 32) + (0x3ff00000 - 0x3fe6a09e);
    k = (int)(hu >> 20) - 0x3ff;
    if (k < 54)
      c = (k >= 2 ? 1 - (u.f - x) : x - (u.f - 1)) / u.f;
    hu = (hu & 0x000fffff) + 0x3fe6a09e;
    u.i = (unsigned long long)hu << 32 | (u.i & 0xffffffff);
    f = u.f - 1;
  }
  return log_tail(f, k, c);
}

// erf(a) for a >= 0, +inf included, on erf's four intervals; past 1.25 it
// is 1 - erfc, with erfc's two exponentials as one.
static double erf_d(double a) {
  union dbits u = {a};
  unsigned ix = u.i >> 32;
  if (ix < 0x3e300000)
    return 0.125 * (8 * a + efx8 * a);
  if (ix < 0x3feb0000) {
    double z = a * a;
    double r = pp0 + z * (pp1 + z * (pp2 + z * (pp3 + z * pp4)));
    double s = 1.0 + z * (qq1 + z * (qq2 + z * (qq3 + z * (qq4 + z * qq5))));
    return a + a * (r / s);
  }
  if (ix < 0x3ff40000) {
    double s = a - 1;
    double P = pa0 + s * (pa1 + s * (pa2 + s * (pa3 + s * (pa4 + s * (pa5 + s * pa6)))));
    double Q = 1 + s * (qa1 + s * (qa2 + s * (qa3 + s * (qa4 + s * (qa5 + s * qa6)))));
    return erx + P / Q;
  }
  if (ix >= 0x40180000)
    return 1;
  double s = 1 / (a * a), R, S;
  if (ix < 0x4006db6d) {
    R = ra0 + s * (ra1 + s * (ra2 + s * (ra3 + s * (ra4 + s * (ra5 + s * (ra6 + s * ra7))))));
    S = 1 + s * (sa1 + s * (sa2 + s * (sa3 + s * (sa4 + s * (sa5 + s * (sa6 + s * (sa7 +
                                                                        s * sa8)))))));
  } else {
    R = rb0 + s * (rb1 + s * (rb2 + s * (rb3 + s * (rb4 + s * (rb5 + s * rb6)))));
    S = 1 + s * (sb1 + s * (sb2 + s * (sb3 + s * (sb4 + s * (sb5 + s * (sb6 + s * sb7))))));
  }
  return 1 - exp_d(-a * a - 0.5625 + R / S) / a;
}

// expf, expm1f, logf, log1pf, tanhf, atanhf and erff (C17 7.12.6.1,
// 7.12.6.3, 7.12.6.7, 7.12.6.9, 7.12.5.6, 7.12.5.3, 7.12.8.1; F.10): the
// special values of Annex F first, then the double kernels. A final
// comparison keeps a bounded result inside its range (where it is anyway),
// which lets the solver prove such bounds without the polynomials; the odd
// ones take their sign from the argument at the end.

// expf computes as glibc's does (Arm's optimized routines, as musl's too):
// x*32/ln2 = k + r with |r| <= 1/2, and e^x = 2^(k/32) 2^(r/32), the table's
// 2^(k mod 32 / 32) with k/32 rounded down added to its exponent, times a
// cubic in r, in double and rounded once. That is five multiplications and
// no division, where exp_d takes a dozen and a division. Its result equals
// glibc 2.42's on every float on i386 and all but two on x86-64, which
// differ by one ulp.
static const unsigned long long exp2Tab[32] = {
    0x3ff0000000000000, 0x3ff059b0d3158574, 0x3ff0b5586cf9890f, 0x3ff11301d0125b51,
    0x3ff172b83c7d517b, 0x3ff1d4873168b9aa, 0x3ff2387a6e756238, 0x3ff29e9df51fdee1,
    0x3ff306fe0a31b715, 0x3ff371a7373aa9cb, 0x3ff3dea64c123422, 0x3ff44e086061892d,
    0x3ff4bfdad5362a27, 0x3ff5342b569d4f82, 0x3ff5ab07dd485429, 0x3ff6247eb03a5585,
    0x3ff6a09e667f3bcd, 0x3ff71f75e8ec5f74, 0x3ff7a11473eb0187, 0x3ff82589994cce13,
    0x3ff8ace5422aa0db, 0x3ff93737b0cdc5e5, 0x3ff9c49182a3f090, 0x3ffa5503b23e255d,
    0x3ffae89f995ad3ad, 0x3ffb7f76f2fb5e47, 0x3ffc199bdd85529c, 0x3ffcb720dcef9069,
    0x3ffd5818dcfba487, 0x3ffdfc97337b9b5f, 0x3ffea4afa2a490da, 0x3fff50765b6e4540};
float expf(float x) {
  if (x != x)
    return x + x;
  if (x > 0x1.62e42ep6f)
    return __builtin_inff();
  if (x < -0x1.9fe368p6f)
    return 0;
  double z = 0x1.71547652b82fep+0 * 32 * x;
  union dbits k = {z + toint}, s;
  double r = z - (k.f - toint);
  s.i = exp2Tab[k.i % 32] + (k.i >> 5 << 52);
  double y = (0x1.c6af84b912394p-5 / 32 / 32 / 32 * r + 0x1.ebfce50fac4f3p-3 / 32 / 32) * (r * r) +
             (0x1.62e42ff0c52d6p-1 / 32 * r + 1);
  float e = y * s.f;
  return e >= 0 ? e : 0;
}

float expm1f(float x) {
  if (x != x)
    return x + x;
  if (x > 89)
    return __builtin_inff();
  if (x < -104)
    return -1;
  float r = expm1_d(x);
  return r >= -1 ? r : -1;
}

// Adapted from Arm optimized-routines math/logf.c and math/logf_data.c,
// commit 04884bd04eac4b251da4026900010ea7d8850edc (MIT):
// https://github.com/ARM-software/optimized-routines/tree/
// 04884bd04eac4b251da4026900010ea7d8850edc/math
// Copyright (c) 2017-2018, Arm Limited.
//
// Permission is hereby granted, free of charge, to any person obtaining a copy
// of this software and associated documentation files (the "Software"), to deal
// in the Software without restriction, including without limitation the rights
// to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
// copies of the Software, and to permit persons to whom the Software is
// furnished to do so, subject to the following conditions:
// The above copyright notice and this permission notice shall be included in
// all copies or substantial portions of the Software.
// THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
// IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
// FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
// AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
// LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
// OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
// THE SOFTWARE.
//
// logf uses Arm's 16-interval reduction and fourth-degree polynomial,
// as glibc does: x = 2^k z, r = z/c - 1, then log1p(r) + log(c) + k*ln2.
// The interval reciprocals and coefficients are glibc's logf data; the
// polynomial arithmetic is double, without contraction, rounded to float.
// Balanced constant choices keep the lookup out of the byte-array memory
// encoding while retaining the same 16 interval values and arithmetic.
static double logfInvc(unsigned i) {
  if (i & 8) {
    if (i & 4)
      return i & 2 ? (i & 1 ? 0x1.767dcf5534862p-1 : 0x1.886e6037841edp-1)
                   : (i & 1 ? 0x1.9c2d163a1aa2dp-1 : 0x1.b2036576afce6p-1);
    return i & 2 ? (i & 1 ? 0x1.ca4b31f026aap-1 : 0x1.e608cfd9a47acp-1)
                 : (i & 1 ? 0x1p+0 : 0x1.0953f419900a7p+0);
  }
  if (i & 4)
    return i & 2 ? (i & 1 ? 0x1.12358f08ae5bap+0 : 0x1.1bb4a4a1a343fp+0)
                 : (i & 1 ? 0x1.25e227b0b8eap+0 : 0x1.30d190c8864a5p+0);
  return i & 2 ? (i & 1 ? 0x1.3c995b0b80385p+0 : 0x1.49539f0f010bp+0)
               : (i & 1 ? 0x1.571ed4aaf883dp+0 : 0x1.661ec79f8f3bep+0);
}

static double logfLogc(unsigned i) {
  if (i & 8) {
    if (i & 4)
      return i & 2 ? (i & 1 ? 0x1.4043057b6ee09p-2 : 0x1.1058bc8a07ee1p-2)
                   : (i & 1 ? 0x1.bc2860d22477p-3 : 0x1.526e57720db08p-3);
    return i & 2 ? (i & 1 ? 0x1.c5e53aa362eb4p-4 : 0x1.aa5aa5df25984p-5)
                 : (i & 1 ? 0x0p+0 : -0x1.252f438e10c1ep-5);
  }
  if (i & 4)
    return i & 2 ? (i & 1 ? -0x1.1973c5a611cccp-4 : -0x1.a4e76ce8c0e5ep-4)
                 : (i & 1 ? -0x1.1aa2bc79c81p-3 : -0x1.6574f0ac07758p-3);
  return i & 2 ? (i & 1 ? -0x1.b31d8a68224e9p-3 : -0x1.01eae7f513a67p-2)
               : (i & 1 ? -0x1.2bef0a7c06ddbp-2 : -0x1.57bf7808caadep-2);
}

float logf(float x) {
  if (x != x)
    return x + x;
  if (x < 0)
    return __builtin_nanf("");
  if (x == 0)
    return -__builtin_inff();
  if (x == __builtin_inff())
    return x;
  if (x == 1)
    return 0;
  union fbits input = {x};
  // Adjusted exponents can have NaN-shaped bits; keep them out of FP PHIs.
  unsigned ix = input.i;
  if (ix < 0x00800000) {
    union fbits normal = {x * 0x1p23f};
    ix = normal.i - (23U << 23);
  }
  unsigned t = ix - 0x3f330000U;
  unsigned i = (t >> 19) & 15;
  int k = (int)t >> 23;
  union fbits v = {.i = ix - (t & (0x1ffU << 23))};
  double r = (double)v.f * logfInvc(i) - 1;
  double y0 = logfLogc(i) + k * 0x1.62e42fefa39efp-1;
  double r2 = r * r;
  double y = 0x1.5575b0be00b6ap-2 * r - 0x1.ffffef20a4123p-2;
  y = -0x1.00ea348b88334p-2 * r2 + y;
  return libm_float_result(y * r2 + (y0 + r));
}

float log1pf(float x) {
  if (x != x)
    return x + x;
  if (x < -1)
    return __builtin_nanf("");
  if (x == -1)
    return -__builtin_inff();
  if (x == __builtin_inff())
    return x;
  return log1p_d(x);
}

float tanhf(float x) {
  if (x != x)
    return x + x;
  double a = __builtin_fabs(x);
  float t = 1;
  if (a <= 10) {
    double e = expm1_d(2 * a);
    t = e / (e + 2);
  }
  t = t >= 0 ? (t <= 1 ? t : 1) : 0;
  return __builtin_signbit(x) ? -t : t;
}

float atanhf(float x) {
  if (x != x)
    return x + x;
  double a = __builtin_fabs(x);
  if (a > 1)
    return __builtin_nanf("");
  float t = a == 1 ? __builtin_inff() : 0.5 * log1p_d(2 * a / (1 - a));
  return __builtin_signbit(x) ? -t : t;
}

float erff(float x) {
  if (x != x)
    return x + x;
  float t = erf_d(__builtin_fabs(x));
  t = t >= 0 ? (t <= 1 ? t : 1) : 0;
  return __builtin_signbit(x) ? -t : t;
}

// sin, cos, sinf and cosf (C17 7.12.4.6, 7.12.4.5, F.10.1) through
// fdlibm's kernels, from musl, in double. sin and cos reduce their argument
// as fdlibm does up to 2^20 pi/2 and give only a nondet value in [-1, 1]
// past it; sinf and cosf reduce exactly against 224 bits of 2/pi. As above,
// the sign comes from the argument at the end and a final comparison keeps
// the result in [-1, 1].

// ksin, kcos kernels (degree 13/14 polynomials on [-pi/4, pi/4]).
static const double
S1 = -1.66666666666666324348e-01, /* 0xBFC55555, 0x55555549 */
S2 =  8.33333333332248946124e-03, /* 0x3F811111, 0x1110F8A6 */
S3 = -1.98412698298579493134e-04, /* 0xBF2A01A0, 0x19C161D5 */
S4 =  2.75573137070700676789e-06, /* 0x3EC71DE3, 0x57B1FE7D */
S5 = -2.50507602534068634195e-08, /* 0xBE5AE5E6, 0x8A2B9CEB */
S6 =  1.58969099521155010221e-10; /* 0x3DE5D93A, 0x5ACFD57C */

static const double
C1 =  4.16666666666666019037e-02, /* 0x3FA55555, 0x5555554C */
C2 = -1.38888888888741095749e-03, /* 0xBF56C16C, 0x16C15177 */
C3 =  2.48015872894767294178e-05, /* 0x3EFA01A0, 0x19CB1590 */
C4 = -2.75573143513906633035e-07, /* 0xBE927E4F, 0x809C52AD */
C5 =  2.08757232129817482790e-09, /* 0x3E21EE9E, 0xBDB4B1C4 */
C6 = -1.13596475577881948265e-11; /* 0xBDA8FAE9, 0xBE8838D4 */

static double ksin(double x, double y, int iy) {
  double z, r, v, w;
  z = x * x;
  w = z * z;
  r = S2 + z * (S3 + z * S4) + z * w * (S5 + z * S6);
  v = z * x;
  if (iy == 0)
    return x + v * (S1 + z * r);
  return x - ((z * (0.5 * y - v * r) - y) - v * S1);
}

static double kcos(double x, double y) {
  double z, r, w, hz;
  z = x * x;
  w = z * z;
  r = z * (C1 + z * (C2 + z * C3)) + w * w * (C4 + z * (C5 + z * C6));
  hz = 0.5 * z;
  w = 1.0 - hz;
  return w + (((1.0 - w) - hz) + (z * r - x * y));
}

// rem_pio2 for pi/4 < a < 2^20*pi/2, a positive: medium case from musl
// __rem_pio2, from fn = rint(x * invpio2) onward.
static const double
invpio2 = 6.36619772367581382433e-01,
pio2_1 = 1.57079632673412561417e+00,
pio2_1t = 6.07710050650619224932e-11,
pio2_2 = 6.07710050630396597660e-11,
pio2_2t = 2.02226624879595063154e-21,
pio2_3 = 2.02226624871116645580e-21,
pio2_3t = 8.47842766036889956997e-32;

static int rem_pio2(double a, double *y) {
  union dbits u = {a};
  double r, w, t, fn;
  unsigned long long ix = u.i >> 32 & 0x7fffffff;
  int n;
  fn = a * invpio2 + toint - toint;
  n = (int)fn;
  r = a - fn * pio2_1;
  w = fn * pio2_1t;
  y[0] = r - w;
  u.f = y[0];
  int ey = (int)(u.i >> 52 & 0x7ff);
  int ex = (int)(ix >> 20);
  if (ex - ey > 16) {
    t = r;
    w = fn * pio2_2;
    r = t - w;
    w = fn * pio2_2t - ((t - r) - w);
    y[0] = r - w;
    u.f = y[0];
    ey = (int)(u.i >> 52 & 0x7ff);
    if (ex - ey > 49) {
      t = r;
      w = fn * pio2_3;
      r = t - w;
      w = fn * pio2_3t - ((t - r) - w);
      y[0] = r - w;
    }
  }
  y[1] = (r - y[0]) - w;
  return n;
}

// The bits of 2/pi after the point, 32 to a word, after a word of zeros
// that the windows of arguments below 2^25 start in.
static const unsigned twoOverPi[] = {0,          0xa2f9836e, 0x4e441529, 0xfc2757d1,
                                     0xf534ddc0, 0xdb629599, 0x3c439041, 0xfe5163ab};
// For a finite float a >= pi/4: n and r with a = n*pi/2 + r, |r| <= pi/4,
// returning n mod 4. a = m*2^e, and m times the 96 bits of 2/pi from the
// weight 2^-e/2 on, taken mod 2^96, is a*2/pi mod 4 in units of 2^-94.
static int reduce_pio2f(float a, double *r) {
  union fbits u = {a};
  unsigned m = (u.i & 0x7fffff) | 0x800000;
  int p = (int)(u.i >> 23) - 150 + 30, k = p >> 5, s = p & 31;
  const unsigned *t = twoOverPi + k;
  unsigned w0 = (((unsigned long long)t[0] << 32) | t[1]) >> (32 - s);
  unsigned w1 = (((unsigned long long)t[1] << 32) | t[2]) >> (32 - s);
  unsigned w2 = (((unsigned long long)t[2] << 32) | t[3]) >> (32 - s);
  unsigned long long q0 = (unsigned long long)m * w2;
  unsigned long long q1 = (unsigned long long)m * w1 + (q0 >> 32);
  unsigned q2 = (unsigned)((unsigned long long)m * w0 + (q1 >> 32));
  long long f = (long long)(((unsigned long long)q2 << 34) | ((q1 & 0xffffffff) << 2) |
                            ((q0 & 0xffffffff) >> 30));
  *r = ((double)f + (double)(q0 & 0x3fffffff) * 0x1p-30) * 0x1.921fb54442d18p-64;
  return (int)((q2 >> 30) + (f < 0)) & 3;
}

// The quadrant n of a reduced argument y[0] + y[1] picks the kernel and
// sign: sin is ksin, kcos, -ksin, -kcos and cos the same one step on.
static double quadrant(int n, double y0, double y1) {
  switch (n & 3) {
  case 0:
    return ksin(y0, y1, 1);
  case 1:
    return kcos(y0, y1);
  case 2:
    return -ksin(y0, y1, 1);
  default:
    return -kcos(y0, y1);
  }
}

double sin(double x) {
  if (x != x)
    return x + x;
  double a = __builtin_fabs(x), t, y[2];
  if (a == __builtin_inf())
    return __builtin_nan("");
  if (a >= 0x1.921fb54442d18p20)
    return between(-1, 1);
  if (a < 0x1p-26)
    t = a;
  else if (a <= 0x1.921fb54442d18p-1)
    t = ksin(a, 0, 0);
  else
    t = quadrant(rem_pio2(a, y), y[0], y[1]);
  t = t >= -1 ? (t <= 1 ? t : 1) : -1;
  return __builtin_signbit(x) ? -t : t;
}

double cos(double x) {
  if (x != x)
    return x + x;
  double a = __builtin_fabs(x), t, y[2];
  if (a == __builtin_inf())
    return __builtin_nan("");
  if (a >= 0x1.921fb54442d18p20)
    return between(-1, 1);
  if (a < 0x1.6a09ep-27)
    t = 1;
  else if (a <= 0x1.921fb54442d18p-1)
    t = kcos(a, 0);
  else
    t = quadrant(rem_pio2(a, y) + 1, y[0], y[1]);
  return t >= -1 ? (t <= 1 ? t : 1) : -1;
}

float sinf(float x) {
  if (x != x)
    return x + x;
  float a = __builtin_fabsf(x);
  if (a == __builtin_inff())
    return __builtin_nanf("");
  double r = a;
  int n = a < 0x1.921fb6p-1f ? 0 : reduce_pio2f(a, &r);
  float t = quadrant(n, r, 0);
  t = t >= -1 ? (t <= 1 ? t : 1) : -1;
  return __builtin_signbit(x) ? -t : t;
}

float cosf(float x) {
  if (x != x)
    return x + x;
  float a = __builtin_fabsf(x);
  if (a == __builtin_inff())
    return __builtin_nanf("");
  double r = a;
  int n = a < 0x1.921fb6p-1f ? 0 : reduce_pio2f(a, &r);
  float t = quadrant(n + 1, r, 0);
  return t >= -1 ? (t <= 1 ? t : 1) : -1;
}

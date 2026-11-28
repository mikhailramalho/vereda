// Models of <math.h> classification functions, for calls that bypass the
// macros (a call without <math.h> passes a double). C17 7.12.3.
int isnan(double x) { return x != x; }
int isinf(double x) { return x == __builtin_inf() || x == -__builtin_inf(); }
int isfinite(double x) { return !isnan(x) && !isinf(x); }
int signbit(double x) { return __builtin_signbit(x); }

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

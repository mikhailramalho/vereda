// Models of <complex.h> functions, written from the C standard (C17 7.3) as
// glibc computes them, on the libm models of models/math.c. They are kept
// out of math.c, whose every function tests/libm_fold.py calls on real
// constants.
double hypot(double, double);
float hypotf(float, float);
long double hypotl(long double, long double);
double atan2(double, double);
float atan2f(float, float);
long double atan2l(long double, long double);

// cabs is hypot of the real and imaginary parts (C17 7.3.8.1) and carg is
// atan2 of the imaginary and real parts (C17 7.3.9.1), as glibc's.
double cabs(double _Complex z) { return hypot(__real__ z, __imag__ z); }
float cabsf(float _Complex z) { return hypotf(__real__ z, __imag__ z); }
long double cabsl(long double _Complex z) { return hypotl(__real__ z, __imag__ z); }
double carg(double _Complex z) { return atan2(__imag__ z, __real__ z); }
float cargf(float _Complex z) { return atan2f(__imag__ z, __real__ z); }
long double cargl(long double _Complex z) { return atan2l(__imag__ z, __real__ z); }

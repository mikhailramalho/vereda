// Nested floating-point loops whose exit tests and checks all fold finish at
// bound 1 in the base case instead of cutting the callee's inner loop and
// entering the inductive step (#1350, fixed by #1356).
// RUN: --property-file %S/properties/unreach-call.prp -m32 --incremental-bmc --k-induction
// RUN: --property-file %S/properties/unreach-call.prp -m64 --incremental-bmc --k-induction
// EXPECT: Checking bound k = 1$
// EXPECT-NOT: Solving inductive step
// EXPECT: Proved by base case \(complete unwinding\) at bound 1
// EXPECT: ^VERIFICATION SUCCESSFUL$

extern void reach_error(void);

static const double eps = 1e-6;

static double inv_sqrt_householder(double x) {
  double xn = x <= 1.0 ? 1.0 : 1.0 / x;
  double xnp1 = xn;
  double residu = 2.0 * eps * (xn + xnp1);
  double lsup = eps * (xn + xnp1);
  double linf = -lsup;
  int cond = (residu > lsup) || (residu < linf);
  while (cond) {
    xnp1 = xn * (15.0 + x * xn * xn * (-10.0 + 3.0 * x * xn * xn)) / 8.0;
    residu = 2.0 * (xnp1 - xn);
    xn = xnp1;
    lsup = eps * (xn + xnp1);
    linf = -lsup;
    cond = (residu > lsup) || (residu < linf);
  }
  return 1.0 / xnp1;
}

int main(void) {
  for (double d = 1.0; d <= 20.0; d += 1.0) {
    double r = inv_sqrt_householder(d);
    if (!(r >= 1.0 && r <= 5.0))
      reach_error();
  }
  return 0;
}

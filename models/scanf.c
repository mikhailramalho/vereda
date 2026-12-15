// Exact single %d conversion for sscanf in the C locale (C17 7.21.6.2).
// The IR stage selects this body only for the complete format "%d".
// Reads and the successful assignment remain ordinary memory accesses.
#include <limits.h>
#include <stdio.h>

int __vereda_c_locale(void);
int __vereda_c_numeric_locale(void);
void __vereda_scan_unsupported(void);
int __VERIFIER_nondet_int(void);
void __VERIFIER_assume(int);

static int space(unsigned char c) {
  return c == ' ' || (c >= '\t' && c <= '\r');
}

int __vereda_sscanf_d(const char *s, const char *format, int *out) {
  // Preserve the existing conservative summary outside the exact locale
  // domain. Locale-specific input items need a separate parsing model.
  if (!__vereda_c_locale() || !__vereda_c_numeric_locale()) {
    int result = __VERIFIER_nondet_int();
    __VERIFIER_assume(result >= -1 && result <= 1);
    if (result == 1)
      *out = __VERIFIER_nondet_int();
    return result;
  }
  while (space((unsigned char)*s))
    ++s;
  if (!*s)
    return EOF;
  int negative = *s == '-';
  if (negative || *s == '+')
    ++s;
  if (*s < '0' || *s > '9')
    return 0;
  unsigned value = 0;
  unsigned limit = negative ? (unsigned)INT_MAX + 1u : (unsigned)INT_MAX;
  do {
    unsigned digit = (unsigned)(*s - '0');
    // An unrepresentable scanf result has undefined behaviour. Do not
    // silently wrap it or discard the path: report an unsupported call.
    if (value > (limit - digit) / 10u)
      __vereda_scan_unsupported();
    value = value * 10u + digit;
    ++s;
  } while (*s >= '0' && *s <= '9');
  *out = negative && value ? -(int)(value - 1u) - 1 : (int)value;
  return 1;
}

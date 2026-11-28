// A 2x3 times 3x8 quantized product, with a separate dot-product check.
#include <stddef.h>
#define ROWS 2
#define INNER 3
#ifndef COLS
#define COLS 8
#endif
#ifndef MATRIX_INPUT
#define MATRIX_INPUT unsigned char
#endif
static MATRIX_INPUT a[ROWS * INNER], b[INNER * COLS];
static unsigned c[ROWS * COLS];
extern void __VERIFIER_nondet_memory(void *, unsigned long);
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assert(int);

static void multiply(void) {
  for (size_t i = 0; i < ROWS; ++i)
    for (size_t j = 0; j < COLS; ++j) {
      unsigned sum = 0;
#ifdef INNER_PRAGMA
#pragma unroll 2
#endif
      for (size_t k = 0; k < INNER; ++k)
        sum += a[i * INNER + k] * b[k * COLS + j];
      c[i * COLS + j] = sum;
    }
}

static unsigned expected(unsigned row, unsigned col) {
  return a[row * INNER] * b[col] + a[row * INNER + 1] * b[COLS + col] +
         a[row * INNER + 2] * b[2 * COLS + col];
}

static void inputs(void) {
  __VERIFIER_nondet_memory(a, sizeof a);
  __VERIFIER_nondet_memory(b, sizeof b);
}

static void check_product(void) {
#pragma unroll 16
  for (size_t row = 0; row < ROWS; ++row) {
#pragma unroll 16
    for (size_t col = 0; col < COLS; ++col)
      __VERIFIER_assert(c[row * COLS + col] == expected(row, col));
  }
}

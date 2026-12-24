// Clang's syntax tree of the dead branch takes gigabytes, since each line is
// indented by its depth. Finding what the loop can name must not print it,
// nor run out of stack on a long run of case labels, which
// nest too.
// RUN: --k-induction --max-k-step 4 --property unreach-call --witness - --no-scalar-reachability
// EXPECT: Proved by k-induction
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: value: "\(s == 0ULL\)"
// EXPECT: function: "count"
#define TIMES8(x) x x x x x x x x
#define NEST8(x) if (s) { if (s) { if (s) { if (s) { \
                 if (s) { if (s) { if (s) { if (s) { x } } } } } } } }
#define NEST64(x) NEST8(NEST8(NEST8(NEST8(NEST8(NEST8(NEST8(NEST8(x))))))))
#define CASES1 case __COUNTER__:
#define CASES8 CASES1 CASES1 CASES1 CASES1 CASES1 CASES1 CASES1 CASES1
#define CASES64 CASES8 CASES8 CASES8 CASES8 CASES8 CASES8 CASES8 CASES8
#define CASES512 CASES64 CASES64 CASES64 CASES64 CASES64 CASES64 CASES64 CASES64
#define CASES4096 CASES512 CASES512 CASES512 CASES512 CASES512 CASES512 CASES512 CASES512
#define CASES32768 CASES4096 CASES4096 CASES4096 CASES4096 CASES4096 CASES4096 CASES4096 CASES4096
extern unsigned __VERIFIER_nondet_uint(void);
extern void reach_error(void);
extern unsigned s;
static void count(void) {
  while (__VERIFIER_nondet_uint()) {
    if (0) {
      NEST64(NEST64(NEST64(NEST64(NEST64(NEST64(TIMES8(TIMES8(TIMES8(TIMES8(TIMES8(++s;)))))))))))
      switch (s) {
        CASES32768 CASES4096 CASES4096
        ++s;
      }
    }
    if (s != 0)
      ++s;
    if (s != 0)
      reach_error();
  }
}
unsigned s;
int main(void) { count(); }

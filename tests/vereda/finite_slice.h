// A single straight-line block longer than the first instruction slice.
extern void reach_error(void);
extern unsigned __VERIFIER_nondet_uint(void);
static volatile unsigned scratch;
#define FOUR(x) x x x x
#define SIXTEEN(x) FOUR(FOUR(x))
#define FULL(x) SIXTEEN(SIXTEEN(x))
__attribute__((noinline)) static void expensive(void) {
  FOUR(FULL(scratch++; scratch++;))
}

// Only assertion reachability is checked. tty is uninitialized, and
// pointer checks are disabled. Whatever the store changes, the next
// signed remainder is less than three.
extern void abort(void);
void reach_error() {}
void __VERIFIER_assert(int c) { if (!c) { ERROR: { reach_error(); abort(); } } }

struct tty
{
  int *termios;
};

void ext(struct tty *);

int calls;

void init(struct tty *tty)
{
  ext(tty);
  int *termios = tty->termios;
  *termios = 0;
  calls = (calls + 1) % 3;
}

int main()
{
  struct tty *tty;
  for (;;)
  {
    init(tty);
    __VERIFIER_assert(calls < 3);
  }
}
// Imported from ESBMC regression/k-induction/pointer_write_unconstrained_load
// RUN: --k-induction --max-k-step 12 --ub-pointer-check=false --runtime-checks=false --sanitizer-checks=false --error-call=reach_error
// MODE: CORE
// EXPECT: ^VERIFICATION SUCCESSFUL$
// Vereda: verdict SUCCESSFUL

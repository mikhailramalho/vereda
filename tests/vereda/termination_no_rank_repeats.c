// RUN: --property termination
// EXPECT: ^VERIFICATION FAILED$
// Five nodes toggle a mode bit each and count rounds in a byte that jumps
// from 255 back to 2. No linear rank exists from an arbitrary state, and
// refuting the ranks must not keep the walk from deciding the loop.
extern _Bool __VERIFIER_nondet_bool(void);
extern signed char __VERIFIER_nondet_char(void);

#define NODE(n)                                                                \
  _Bool mode##n, link##n;                      \
  unsigned char round##n = 0;                                                  \
  signed char best##n;                             \
  signed char sent##n = -1, got##n = -1, state##n = 0;

#define STEP(n, from)                                                          \
  if (mode##n) {                                                               \
    if (round##n == 255)                                                       \
      round##n = 1;                                                            \
    round##n = round##n + 1;                                                   \
    if (link##n && got##from > best##n)                                        \
      best##n = got##from;                                                     \
    got##from = -1;                                                            \
    if (round##n == 3)                                                         \
      state##n = 1;                                                            \
    mode##n = 0;                                                               \
  } else {                                                                     \
    if (round##n < 2 && best##n != -1 && sent##n == -1)                        \
      sent##n = best##n;                                                       \
    mode##n = 1;                                                               \
  }

#define SEND(n)                                                                \
  got##n = sent##n;                                                            \
  sent##n = -1;

  NODE(1)
  NODE(2)
  NODE(3)
  NODE(4)
  NODE(5)
int main(void) {
  link5 = __VERIFIER_nondet_bool();
  best5 = __VERIFIER_nondet_char();
  link4 = __VERIFIER_nondet_bool();
  best4 = __VERIFIER_nondet_char();
  link3 = __VERIFIER_nondet_bool();
  best3 = __VERIFIER_nondet_char();
  link2 = __VERIFIER_nondet_bool();
  best2 = __VERIFIER_nondet_char();
  link1 = __VERIFIER_nondet_bool();
  best1 = __VERIFIER_nondet_char();
  while (1) {
    STEP(1, 2)
    STEP(2, 3)
    STEP(3, 4)
    STEP(4, 5)
    STEP(5, 1)
    SEND(1)
    SEND(2)
    SEND(3)
    SEND(4)
    SEND(5)
    if (state1 + state2 + state3 + state4 + state5 == 5)
      round1 = round2 = round3 = round4 = round5 = 2;
  }
}

// RUN: -m32 --unsigned-overflow-check --dump-ir-too --unwind 8
// RUN: -m64 --unsigned-overflow-check --dump-ir-too --unwind 8
// EXPECT: ^VERIFICATION SUCCESSFUL$
// EXPECT: call .*@llvm.umul.with.overflow.i32.*!dbg
// EXPECT: call void @llvm.ubsantrap\(i8 12\).* !dbg
extern unsigned short __VERIFIER_nondet_ushort(void);
extern unsigned __VERIFIER_nondet_uint(void);
extern void __VERIFIER_assume(int);

static unsigned short calculate(unsigned short seed, unsigned count) {
  unsigned value = seed;
  for (unsigned i = 0; i < count; ++i)
    value = value * 13u + 7u;
  return value;
}
int main(void) {
  unsigned short seed = __VERIFIER_nondet_ushort();
  unsigned count = __VERIFIER_nondet_uint() & 7u;
  __VERIFIER_assume(seed <= 1);
  return calculate(seed, count);
}

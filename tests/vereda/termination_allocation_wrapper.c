// RUN: --unwind 3 --termination --prune-const-writes
// EXPECT: Recurrent register audit refused ptrtoint .*function allocate
// EXPECT: Allocation outside the entry function: malloc in allocate with nonconstant size
// EXPECT: ^(?:VERIFICATION UNKNOWN.*|FAILED CHECK: unwinding)$
// The size is constant at the caller but not inside the wrapper.
extern void *malloc(__SIZE_TYPE__);
extern int __VERIFIER_nondet_int(void);

static __UINTPTR_TYPE__ allocate(__SIZE_TYPE__ size) {
  return (__UINTPTR_TYPE__)malloc(size);
}

int main(void) {
  __UINTPTR_TYPE__ p = allocate(8);
  while (__VERIFIER_nondet_int()) {
  }
  return p != 0;
}

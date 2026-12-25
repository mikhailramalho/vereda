; The same with a pointer that never names the panic.
; EXPECT: ^VERIFICATION SUCCESSFUL$
target triple = "x86_64-unknown-linux-gnu"
declare i32 @__VERIFIER_nondet_int()

define internal void @_RNvNtCs8uuN1nrGffB_4core9panicking5panic() noreturn {
  br label %spin
spin:
  br label %spin
}

define internal void @quiet() {
  ret void
}

define i32 @main() {
  %x = call i32 @__VERIFIER_nondet_int()
  %r = and i32 %x, 3
  %c = icmp eq i32 %r, 4
  %f = select i1 %c, ptr @_RNvNtCs8uuN1nrGffB_4core9panicking5panic, ptr @quiet
  call void %f()
  ret i32 0
}

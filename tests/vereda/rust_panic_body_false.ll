; A panic whose body is in the module is still an assertion failure.
; EXPECT: Rust panic
; EXPECT: ^VERIFICATION FAILED$
target triple = "x86_64-unknown-linux-gnu"
declare i32 @__VERIFIER_nondet_int()
@message = private constant [2 x i8] c"no"

define internal void @_RNvNtCs8uuN1nrGffB_4core9panicking5panic() noreturn {
  %c = load volatile i8, ptr @message
  br label %spin
spin:
  br label %spin
}

define i32 @main() {
  %x = call i32 @__VERIFIER_nondet_int()
  %r = and i32 %x, 3
  %bad = icmp eq i32 %r, 3
  br i1 %bad, label %panic, label %done
panic:
  call void @_RNvNtCs8uuN1nrGffB_4core9panicking5panic()
  unreachable
done:
  ret i32 0
}

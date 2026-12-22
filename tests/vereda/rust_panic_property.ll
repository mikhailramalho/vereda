; An assertion panic is not an overflow violation.
; RUN: --runtime-checks=false --ub-pointer-check=false --prune-const-writes
; EXPECT: ^VERIFICATION SUCCESSFUL$
; EXPECT: ^VERIFICATION SUCCESSFUL$
declare void @_RNvNtCs8uuN1nrGffB_4core9panicking5panic() noreturn
define i32 @main() {
  call void @_RNvNtCs8uuN1nrGffB_4core9panicking5panic()
  unreachable
}

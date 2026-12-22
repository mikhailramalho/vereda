; Rust's checked addition is a no-overflow property violation.
; RUN: --runtime-checks=false --ub-pointer-check=false --prune-const-writes
; EXPECT: arithmetic overflow
; EXPECT: \[main\.arithmetic-overflow\.1\]
; EXPECT: ^FAILED CHECK: (?:arithmetic-overflow|shift-undefined-behavior)$
declare void @_ZN4core9panicking11panic_const24panic_const_add_overflow17h1234567890abcdefE() noreturn
define i32 @main() {
  call void @_ZN4core9panicking11panic_const24panic_const_add_overflow17h1234567890abcdefE()
  unreachable
}

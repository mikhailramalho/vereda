; Same bytes under Intel syntax do not name the GNU-as instruction.
; RUN: --unwind 1
; EXPECT: ^VERIFICATION UNKNOWN: unsupported: inline asm that may (write memory|call or jump into the program)
target triple = "x86_64-unknown-linux-gnu"
define i32 @main() {
  %r = call { i64, i64, i64, i64 } asm sideeffect inteldialect "inl (%dx)", "={ax},={cx},={dx},={bx},0,1,2,3,~{memory},~{dirflag},~{fpsr},~{flags}"(i64 1164733807, i64 1, i64 22128, i64 8)
  ret i32 0
}

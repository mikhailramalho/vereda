; RUN: --dump-ir-only
; EXPECT: ^  store ptr %\d+, ptr @slot,
; Module assembly may read any global by name, so the slot needs the choice.
module asm ".globl get"
module asm "get: movq slot(%rip), %rax"
module asm "ret"
@w = extern_weak global i32
@slot = internal global ptr @w
@llvm.compiler.used = appending global [1 x ptr] [ptr @slot], section "llvm.metadata"
define i32 @main() {
  ret i32 0
}

; RUN: --dump-ir-only
; EXPECT: ^  store ptr %\d+, ptr @exported,
; EXPECT: ^  store ptr %\d+, ptr @linker,
; EXPECT: ^  store ptr %\d+, ptr @named,
; EXPECT: ^  store ptr %\d+, ptr @inner,
; EXPECT: ^  store ptr %\d+, ptr @startup,
; Each of these can be read without a use in a function, so each needs the
; choice stored at entry: one another module sees, one the linker keeps, one
; inline assembly names, one in a constructor section, and one a private table
; holds for an exported alias.
@w = extern_weak global i32
@exported = global ptr @w
@linker = internal global ptr @w
@named = internal global ptr @w
@startup = internal global ptr @w, section "kernel.ctors"
@inner = internal global ptr @w
@table = internal global [1 x ptr] [ptr @inner]
@view = alias [1 x ptr], ptr @table
@llvm.used = appending global [1 x ptr] [ptr @linker], section "llvm.metadata"
@llvm.compiler.used = appending global [3 x ptr] [ptr @named, ptr @startup, ptr @table], section "llvm.metadata"
define i32 @main() {
  call void asm sideeffect "incq named(%rip)", "~{memory}"()
  ret i32 0
}

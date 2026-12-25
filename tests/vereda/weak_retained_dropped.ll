; RUN: --dump-ir-only
; EXPECT: ^@nested = internal constant
; EXPECT: ^@direct = internal global ptr @w$
; EXPECT-NOT: ^  store
; Only the retention list and private globals nobody reads hold these.
@w = extern_weak global i32
@direct = internal global ptr @w
@nested = internal constant { i32, [1 x ptr] } { i32 1, [1 x ptr] [ptr @w] }
@holder = internal constant [2 x ptr] [ptr @nested, ptr @direct]
@llvm.compiler.used = appending global [2 x ptr] [ptr @holder, ptr @nested], section "llvm.metadata"
define i32 @main() {
  ret i32 0
}

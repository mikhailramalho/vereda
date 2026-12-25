; RUN: --property unreach-call
; EXPECT: ^FALSE_REACH$
; LLVM shares a constant array between the compiler list and a runtime table.
; The only direct user of @slot is the array, but the table exposes it.
@w = extern_weak global i32
@slot = internal constant ptr @w
@llvm.compiler.used = appending global [1 x ptr] [ptr @slot], section "llvm.metadata"
@table = global [1 x ptr] [ptr @slot]
declare void @reach_error()
define i32 @main() {
  %p = load volatile ptr, ptr @table
  %q = load ptr, ptr %p
  %missing = icmp eq ptr %q, null
  br i1 %missing, label %bad, label %done
bad:
  call void @reach_error()
  br label %done
done:
  ret i32 0
}

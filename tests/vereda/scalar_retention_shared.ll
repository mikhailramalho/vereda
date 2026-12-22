; RUN: --runtime-checks=false --sanitizer-checks=false --ub-pointer-check=false --error-call=reach_error --prune-const-writes
; EXPECT: ^VERIFICATION FAILED$
; LLVM shares this initializer between the retention list and a runtime table.
@slot = internal global i32 0
@llvm.compiler.used = appending global [1 x ptr] [ptr @slot], section "llvm.metadata"
@table = global [1 x ptr] [ptr @slot]

declare ptr @__VERIFIER_nondet_pointer()
declare void @reach_error()

define i32 @main() {
  %q = load volatile ptr, ptr @table
  %p = call ptr @__VERIFIER_nondet_pointer()
  store i32 42, ptr %p
  %v = load i32, ptr %q
  %hit = icmp eq i32 %v, 42
  br i1 %hit, label %bad, label %done
bad:
  call void @reach_error()
  br label %done
done:
  ret i32 0
}

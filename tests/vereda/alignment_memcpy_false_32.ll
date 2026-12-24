; Every memcpy needs the alignment it claims for each side, whichever compiler
; made it: rustc's copies of a struct have no other check (#2599). Offset 1
; misaligns the source of one copy and the destination of the other.
; RUN: --ub-alignment-check --multi-property
; EXPECT: ^Properties: 2 checked, 0 passed, 2 failed
; EXPECT: ^VERIFICATION FAILED$
target datalayout = "e-m:e-p:32:32-i64:64-n8:16:32-S128"

@buf = global [32 x i8] zeroinitializer, align 8

define i32 @main() {
  %s = alloca [8 x i8], align 4
  %p = getelementptr i8, ptr @buf, i32 1
  call void @llvm.memcpy.p0.p0.i32(ptr align 4 %s, ptr align 4 %p, i32 8, i1 false)
  %q = getelementptr i8, ptr @buf, i32 17
  call void @llvm.memcpy.p0.p0.i32(ptr align 4 %q, ptr align 4 %s, i32 8, i1 false)
  ret i32 0
}

declare void @llvm.memcpy.p0.p0.i32(ptr, ptr, i32, i1)

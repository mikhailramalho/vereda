; Every memcpy needs the alignment it claims for each side, whichever compiler
; made it: rustc's copies of a struct have no other check (#2599). Offset 4
; keeps both copies aligned, and the one at offset 1 claims no alignment.
; RUN: --ub-alignment-check
; EXPECT: ^VERIFICATION SUCCESSFUL$
target datalayout = "e-m:e-i64:64-n8:16:32:64-S128"

@buf = global [32 x i8] zeroinitializer, align 8

define i32 @main() {
  %s = alloca [8 x i8], align 4
  %p = getelementptr i8, ptr @buf, i64 4
  call void @llvm.memcpy.p0.p0.i64(ptr align 4 %s, ptr align 4 %p, i64 8, i1 false)
  %q = getelementptr i8, ptr @buf, i64 20
  call void @llvm.memcpy.p0.p0.i64(ptr align 4 %q, ptr align 4 %s, i64 8, i1 false)
  %o = getelementptr i8, ptr @buf, i64 1
  call void @llvm.memcpy.p0.p0.i64(ptr align 1 %o, ptr align 4 %s, i64 8, i1 false)
  ret i32 0
}

declare void @llvm.memcpy.p0.p0.i64(ptr, ptr, i64, i1)

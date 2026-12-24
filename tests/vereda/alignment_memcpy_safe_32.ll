; Every memcpy needs the alignment it claims for each side, whichever compiler
; made it: rustc's copies of a struct have no other check (#2599). Offset 4
; keeps both copies aligned, and the one at offset 1 claims no alignment.
; RUN: --ub-alignment-check
; EXPECT: ^VERIFICATION SUCCESSFUL$
target datalayout = "e-m:e-p:32:32-i64:64-n8:16:32-S128"

@buf = global [32 x i8] zeroinitializer, align 8

define i32 @main() {
  %s = alloca [8 x i8], align 4
  %p = getelementptr i8, ptr @buf, i32 4
  call void @llvm.memcpy.p0.p0.i32(ptr align 4 %s, ptr align 4 %p, i32 8, i1 false)
  %q = getelementptr i8, ptr @buf, i32 20
  call void @llvm.memcpy.p0.p0.i32(ptr align 4 %q, ptr align 4 %s, i32 8, i1 false)
  %o = getelementptr i8, ptr @buf, i32 1
  call void @llvm.memcpy.p0.p0.i32(ptr align 1 %o, ptr align 4 %s, i32 8, i1 false)
  ret i32 0
}

declare void @llvm.memcpy.p0.p0.i32(ptr, ptr, i32, i1)

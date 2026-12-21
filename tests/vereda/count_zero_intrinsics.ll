; RUN: --property-file %S/properties/unreach-call.prp
; EXPECT: ^VERIFICATION SUCCESSFUL$
declare i8 @llvm.ctlz.i8(i8, i1 immarg)
declare i8 @llvm.cttz.i8(i8, i1 immarg)
declare i16 @llvm.ctlz.i16(i16, i1 immarg)
declare i16 @llvm.cttz.i16(i16, i1 immarg)
declare i32 @llvm.ctlz.i32(i32, i1 immarg)
declare i32 @llvm.cttz.i32(i32, i1 immarg)
declare i64 @llvm.ctlz.i64(i64, i1 immarg)
declare i64 @llvm.cttz.i64(i64, i1 immarg)
declare i64 @__VERIFIER_nondet_ulong()
declare void @__VERIFIER_assume(i1)
declare void @reach_error()
define i32 @main() {
entry:
  %input8 = call i64 @__VERIFIER_nondet_ulong()
  %x8 = trunc i64 %input8 to i8
  %high8 = icmp eq i8 %x8, 128
  call void @__VERIFIER_assume(i1 %high8)
  %input16 = call i64 @__VERIFIER_nondet_ulong()
  %x16 = trunc i64 %input16 to i16
  %high16 = icmp eq i16 %x16, 32768
  call void @__VERIFIER_assume(i1 %high16)
  %input32 = call i64 @__VERIFIER_nondet_ulong()
  %x32 = trunc i64 %input32 to i32
  %high32 = icmp eq i32 %x32, 2147483648
  call void @__VERIFIER_assume(i1 %high32)
  %input64 = call i64 @__VERIFIER_nondet_ulong()
  %x64 = add i64 %input64, 0
  %high64 = icmp eq i64 %x64, 9223372036854775808
  call void @__VERIFIER_assume(i1 %high64)
  %zin8 = call i64 @__VERIFIER_nondet_ulong()
  %z8 = trunc i64 %zin8 to i8
  %zero8 = icmp eq i8 %z8, 0
  call void @__VERIFIER_assume(i1 %zero8)
  %zin16 = call i64 @__VERIFIER_nondet_ulong()
  %z16 = trunc i64 %zin16 to i16
  %zero16 = icmp eq i16 %z16, 0
  call void @__VERIFIER_assume(i1 %zero16)
  %zin32 = call i64 @__VERIFIER_nondet_ulong()
  %z32 = trunc i64 %zin32 to i32
  %zero32 = icmp eq i32 %z32, 0
  call void @__VERIFIER_assume(i1 %zero32)
  %zin64 = call i64 @__VERIFIER_nondet_ulong()
  %z64 = add i64 %zin64, 0
  %zero64 = icmp eq i64 %z64, 0
  call void @__VERIFIER_assume(i1 %zero64)
  %pctlz8 = call i8 @llvm.ctlz.i8(i8 %z8, i1 true)
  %fpctlz8 = freeze i8 %pctlz8
  %spctlz8 = alloca i8
  store volatile i8 %fpctlz8, ptr %spctlz8
  %pcttz8 = call i8 @llvm.cttz.i8(i8 %z8, i1 true)
  %fpcttz8 = freeze i8 %pcttz8
  %spcttz8 = alloca i8
  store volatile i8 %fpcttz8, ptr %spcttz8
  %pctlz16 = call i16 @llvm.ctlz.i16(i16 %z16, i1 true)
  %fpctlz16 = freeze i16 %pctlz16
  %spctlz16 = alloca i16
  store volatile i16 %fpctlz16, ptr %spctlz16
  %pcttz16 = call i16 @llvm.cttz.i16(i16 %z16, i1 true)
  %fpcttz16 = freeze i16 %pcttz16
  %spcttz16 = alloca i16
  store volatile i16 %fpcttz16, ptr %spcttz16
  %pctlz32 = call i32 @llvm.ctlz.i32(i32 %z32, i1 true)
  %fpctlz32 = freeze i32 %pctlz32
  %spctlz32 = alloca i32
  store volatile i32 %fpctlz32, ptr %spctlz32
  %pcttz32 = call i32 @llvm.cttz.i32(i32 %z32, i1 true)
  %fpcttz32 = freeze i32 %pcttz32
  %spcttz32 = alloca i32
  store volatile i32 %fpcttz32, ptr %spcttz32
  %pctlz64 = call i64 @llvm.ctlz.i64(i64 %z64, i1 true)
  %fpctlz64 = freeze i64 %pctlz64
  %spctlz64 = alloca i64
  store volatile i64 %fpctlz64, ptr %spctlz64
  %pcttz64 = call i64 @llvm.cttz.i64(i64 %z64, i1 true)
  %fpcttz64 = freeze i64 %pcttz64
  %spcttz64 = alloca i64
  store volatile i64 %fpcttz64, ptr %spcttz64
  %r1 = call i8 @llvm.ctlz.i8(i8 %z8, i1 false)
  %c1 = icmp eq i8 %r1, 8
  %r2 = call i8 @llvm.ctlz.i8(i8 %x8, i1 false)
  %c2 = icmp eq i8 %r2, 0
  %r3 = call i8 @llvm.ctlz.i8(i8 %x8, i1 true)
  %c3 = icmp eq i8 %r3, 0
  %r4 = call i8 @llvm.ctlz.i8(i8 1, i1 true)
  %c4 = icmp eq i8 %r4, 7
  %r5 = call i8 @llvm.cttz.i8(i8 %z8, i1 false)
  %c5 = icmp eq i8 %r5, 8
  %r6 = call i8 @llvm.cttz.i8(i8 %x8, i1 false)
  %c6 = icmp eq i8 %r6, 7
  %r7 = call i8 @llvm.cttz.i8(i8 %x8, i1 true)
  %c7 = icmp eq i8 %r7, 7
  %r8 = call i8 @llvm.cttz.i8(i8 1, i1 true)
  %c8 = icmp eq i8 %r8, 0
  %r9 = call i16 @llvm.ctlz.i16(i16 %z16, i1 false)
  %c9 = icmp eq i16 %r9, 16
  %r10 = call i16 @llvm.ctlz.i16(i16 %x16, i1 false)
  %c10 = icmp eq i16 %r10, 0
  %r11 = call i16 @llvm.ctlz.i16(i16 %x16, i1 true)
  %c11 = icmp eq i16 %r11, 0
  %r12 = call i16 @llvm.ctlz.i16(i16 1, i1 true)
  %c12 = icmp eq i16 %r12, 15
  %r13 = call i16 @llvm.cttz.i16(i16 %z16, i1 false)
  %c13 = icmp eq i16 %r13, 16
  %r14 = call i16 @llvm.cttz.i16(i16 %x16, i1 false)
  %c14 = icmp eq i16 %r14, 15
  %r15 = call i16 @llvm.cttz.i16(i16 %x16, i1 true)
  %c15 = icmp eq i16 %r15, 15
  %r16 = call i16 @llvm.cttz.i16(i16 1, i1 true)
  %c16 = icmp eq i16 %r16, 0
  %r17 = call i32 @llvm.ctlz.i32(i32 %z32, i1 false)
  %c17 = icmp eq i32 %r17, 32
  %r18 = call i32 @llvm.ctlz.i32(i32 %x32, i1 false)
  %c18 = icmp eq i32 %r18, 0
  %r19 = call i32 @llvm.ctlz.i32(i32 %x32, i1 true)
  %c19 = icmp eq i32 %r19, 0
  %r20 = call i32 @llvm.ctlz.i32(i32 1, i1 true)
  %c20 = icmp eq i32 %r20, 31
  %r21 = call i32 @llvm.cttz.i32(i32 %z32, i1 false)
  %c21 = icmp eq i32 %r21, 32
  %r22 = call i32 @llvm.cttz.i32(i32 %x32, i1 false)
  %c22 = icmp eq i32 %r22, 31
  %r23 = call i32 @llvm.cttz.i32(i32 %x32, i1 true)
  %c23 = icmp eq i32 %r23, 31
  %r24 = call i32 @llvm.cttz.i32(i32 1, i1 true)
  %c24 = icmp eq i32 %r24, 0
  %r25 = call i64 @llvm.ctlz.i64(i64 %z64, i1 false)
  %c25 = icmp eq i64 %r25, 64
  %r26 = call i64 @llvm.ctlz.i64(i64 %x64, i1 false)
  %c26 = icmp eq i64 %r26, 0
  %r27 = call i64 @llvm.ctlz.i64(i64 %x64, i1 true)
  %c27 = icmp eq i64 %r27, 0
  %r28 = call i64 @llvm.ctlz.i64(i64 1, i1 true)
  %c28 = icmp eq i64 %r28, 63
  %r29 = call i64 @llvm.cttz.i64(i64 %z64, i1 false)
  %c29 = icmp eq i64 %r29, 64
  %r30 = call i64 @llvm.cttz.i64(i64 %x64, i1 false)
  %c30 = icmp eq i64 %r30, 63
  %r31 = call i64 @llvm.cttz.i64(i64 %x64, i1 true)
  %c31 = icmp eq i64 %r31, 63
  %r32 = call i64 @llvm.cttz.i64(i64 1, i1 true)
  %c32 = icmp eq i64 %r32, 0
  %and0 = and i1 %c1, %c2
  %and1 = and i1 %and0, %c3
  %and2 = and i1 %and1, %c4
  %and3 = and i1 %and2, %c5
  %and4 = and i1 %and3, %c6
  %and5 = and i1 %and4, %c7
  %and6 = and i1 %and5, %c8
  %and7 = and i1 %and6, %c9
  %and8 = and i1 %and7, %c10
  %and9 = and i1 %and8, %c11
  %and10 = and i1 %and9, %c12
  %and11 = and i1 %and10, %c13
  %and12 = and i1 %and11, %c14
  %and13 = and i1 %and12, %c15
  %and14 = and i1 %and13, %c16
  %and15 = and i1 %and14, %c17
  %and16 = and i1 %and15, %c18
  %and17 = and i1 %and16, %c19
  %and18 = and i1 %and17, %c20
  %and19 = and i1 %and18, %c21
  %and20 = and i1 %and19, %c22
  %and21 = and i1 %and20, %c23
  %and22 = and i1 %and21, %c24
  %and23 = and i1 %and22, %c25
  %and24 = and i1 %and23, %c26
  %and25 = and i1 %and24, %c27
  %and26 = and i1 %and25, %c28
  %and27 = and i1 %and26, %c29
  %and28 = and i1 %and27, %c30
  %and29 = and i1 %and28, %c31
  %and30 = and i1 %and29, %c32
  br i1 %and30, label %ok, label %bad
ok:
  ret i32 0
bad:
  call void @reach_error()
  ret i32 1
}

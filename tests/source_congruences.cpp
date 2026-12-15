// Exact modular proof obligations before the optimiser erases the recurrence.
#undef NDEBUG
#include "analysis/source_invariant.h"
#include <llvm/AsmParser/Parser.h>
#include <llvm/IR/LLVMContext.h>
#include <llvm/IR/Module.h>
#include <llvm/IR/Verifier.h>
#include <llvm/Support/SourceMgr.h>
#include <cassert>

using namespace llvm;

static void check(StringRef entry, StringRef update, bool expected,
                  StringRef encoding = "DW_ATE_unsigned",
                  StringRef rightStride = "-6", StringRef modulus = "2",
                  unsigned width = 32, StringRef initial = "0") {
  LLVMContext ctx;
  std::string text = R"(
define i32 @main(i1 %choose, i32 %input) !dbg !4 {
entry:
 br i1 %choose, label %a, label %b
a:
 br label %header
b:
 br label %header
header:
 %x = phi i32 [ FIRST, %a ], [ ENTRY, %b ], [ %next, %left ], [ %other, %right ]
 #dbg_value(i32 %x, !8, !DIExpression(), !9)
 br i1 %choose, label %body, label %exit, !dbg !9
body:
 br i1 %choose, label %left, label %right
left:
 %next = UPDATE
 br label %header, !llvm.loop !12
right:
 %other = add i32 %x, RIGHT
 br label %header, !llvm.loop !12
exit:
 ret i32 %x
}
!llvm.dbg.cu = !{!0}
!llvm.module.flags = !{!3}
!0 = distinct !DICompileUnit(language: DW_LANG_C11, file: !1, producer: "test", isOptimized: false, runtimeVersion: 0, emissionKind: FullDebug)
!1 = !DIFile(filename: "proof.c", directory: "")
!3 = !{i32 2, !"Debug Info Version", i32 3}
!4 = distinct !DISubprogram(name: "main", scope: !1, file: !1, line: 1, type: !5, scopeLine: 1, spFlags: DISPFlagDefinition, unit: !0)
!5 = !DISubroutineType(types: !6)
!6 = !{!7}
!7 = !DIBasicType(name: "unsigned", size: 32, encoding: ENCODING)
!8 = !DILocalVariable(name: "x", scope: !4, file: !1, line: 2, type: !7)
!9 = !DILocation(line: 3, column: 3, scope: !4)
!12 = distinct !{!12, !9}
)";
  auto replace = [&](StringRef key, StringRef value) {
    text.replace(text.find(key.str()), key.size(), value.str());
  };
  replace("ENTRY", entry);
  replace("UPDATE", update);
  replace("ENCODING", encoding);
  replace("RIGHT", rightStride);
  replace("FIRST", initial);
  if (width != 32) {
    replace("size: 32", "size: " + std::to_string(width));
    size_t pos = 0;
    while ((pos = text.find("i32", pos)) < text.find("!llvm.dbg.cu")) {
      std::string type = "i" + std::to_string(width);
      text.replace(pos, 3, type);
      pos += type.size();
    }
  }
  SMDiagnostic error;
  auto module = parseAssemblyString(text, error, ctx);
  if (!module) error.print("source-congruences", errs());
  assert(module && !verifyModule(*module, &errs()));
  auto proved = vereda::analysis::checkedSourceCongruences(*module);
  assert(proved.size() == unsigned(expected));
  if (expected) {
    assert(proved.front().expression.find(("% " + modulus + "ULL").str()) != std::string::npos);
    assert(proved.front().location.line == 3);
    if (initial == "3")
      assert(proved.front().expression.find(" - 1ULL") != std::string::npos);
    assert(proved.front().header);
    module.reset();
    assert(!proved.front().header);
  }
}

int main() {
  check("4", "add i32 %x, 2", true); // All entries and both backedges.
  check("4294967294", "add i32 %x, 2", true); // Wraparound residue.
  check("4", "add i32 2, %x", true); // Commuted addition.
  check("4", "sub i32 %x, 2", true); // Negative stride before InstCombine.
  check("4", "sub i32 2, %x", false); // Subtraction cannot be commuted.
  check("4", "add i32 %x, 0", true); // Identity update.
  check("2", "add i32 %x, 4", true, "DW_ATE_unsigned", "8"); // Entry residues reduce the modulus.
  check("4", "add i32 %x, 4", true, "DW_ATE_unsigned", "-8", "4");
  for (unsigned width : {8u, 16u, 64u})
    check("4", "add i32 %x, 2", true, "DW_ATE_unsigned", "-6", "2", width);
  check("7", "add i32 %x, 2", true, "DW_ATE_unsigned", "-6", "2", 64, "3");
  check("1", "add i32 %x, 2", false); // One bad outside edge.
  check("undef", "add i32 %x, 2", false);
  check("poison", "add i32 %x, 2", false);
  check("%input", "add i32 %x, 2", false); // No guessed entry value.
  check("4", "add i32 %x, 1", false); // One bad backedge.
  check("4", "add i32 %x, %input", false);
  check("4", "mul i32 %x, 2", false); // Outside the additive proof domain.
  check("4", "add i32 %x, 2", false, "DW_ATE_signed");
}

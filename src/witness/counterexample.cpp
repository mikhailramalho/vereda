#include "witness/counterexample.h"

#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <llvm/ADT/APFloat.h>
#include <llvm/ADT/SmallString.h>
#include <llvm/ADT/StringExtras.h>
#include <llvm/ADT/StringMap.h>
#include <llvm/Demangle/Demangle.h>
#include <llvm/Support/MathExtras.h>
#include <llvm/Support/WithColor.h>

// glibc before 2.41 declares its *f128 functions for GCC only (clang counts
// as GCC 4.2); the function is there all the same.
#if !__HAVE_FLOAT128
extern "C" int strfromf128(char *, size_t, const char *, __float128);
#endif

using namespace llvm;

namespace vereda::witness {

namespace {
// Last printed value of a variable, keyed by what makes the printed statement
// identical: checking this before formatting avoids string allocations on
// unchanged values at merge points and loop headers.
struct LastValue {
  enum Kind : uint8_t { Unset, Unknown, Bool, Int64, UInt64, Wide, Float, Pointer,
                        HeapPointer } kind = Unset;
  const void *termId = nullptr;
  bool isUnsigned = false;
  uint64_t val = 0;
  uint32_t frame = 0;
  std::string wide; // the bits when kind is Wide (binary) or Float (hex), else
                    // the C expression when Pointer
};
} // namespace

static void writeGroupedBits(raw_ostream &os, const APInt &v) {
  unsigned w = v.getBitWidth();
  char buf[144]; // at most 128 bits + 15 spaces
  size_t len = 0;
  for (unsigned i = w; i-- > 0;) {
    if (len && (i + 1) % 8 == 0)
      buf[len++] = ' ';
    buf[len++] = v[i] ? '1' : '0';
  }
  WithColor(os, raw_ostream::BRIGHT_BLACK) << " // " << StringRef(buf, len);
}

// A half, float, double, x86 long double or fp128 as ESBMC prints a float,
// as a C constant: %.6e with the exponent unpadded, a suffix (f for a float,
// L for a long double, Q for an fp128 as GCC and clang read __float128, none
// for a half), +INFINITY, -NAN and so on. Every format converts exactly to
// binary128, which glibc's strfromf128 rounds exactly (APFloat's toString
// truncates before it rounds to the digits asked for and gets the last digit
// wrong now and then).
static void writeFloat(raw_ostream &os, const APInt &v) {
  unsigned w = v.getBitWidth();
  APFloat f(w == 16   ? APFloat::IEEEhalf()
            : w == 32 ? APFloat::IEEEsingle()
            : w == 64 ? APFloat::IEEEdouble()
            : w == 80 ? APFloat::x87DoubleExtended()
                      : APFloat::IEEEquad(),
            v);
  const char *sign = f.isNegative() ? "-" : "+";
  if (f.isInfinity() || f.isNaN()) {
    os << sign << (f.isNaN() ? "NAN" : "INFINITY");
    return;
  }
  bool lost;
  f.convert(APFloat::IEEEquad(), APFloat::rmNearestTiesToEven, &lost);
  APInt bits = f.bitcastToAPInt();
  __float128 q;
  std::memcpy(&q, bits.getRawData(), sizeof q);
  char buf[48];
  strfromf128(buf, sizeof buf, "%.6e", q);
  auto [digits, exponent] = StringRef(buf).split('e');
  int e = std::atoi(exponent.data());
  os << digits << 'e' << (e < 0 ? '-' : '+') << std::abs(e)
     << (w == 32 ? "f" : w == 80 ? "L" : w == 128 ? "Q" : "");
}

// A pointer's value as C writes it where fn runs: null, an address outside
// the program, or the address of a function or of a named object in scope
// there (or a subobject of it whose type is target, what the pointer points
// to; null for void * or unknown). None for an object without a name in
// scope there, such as a heap object, or no subobject of type target.
static std::optional<std::string> pointerExpr(const walker::Trace &trace, const APInt &v,
                                              const DIType *target, StringRef fn) {
  unsigned bits = trace.pointerBits;
  uint64_t object = v.extractBitsAsZExtValue(v.getBitWidth() - bits, bits);
  uint64_t offset = v.extractBitsAsZExtValue(bits, 0);
  if (!object)
    return offset ? "(void *)0x" + utohexstr(offset, /*LowerCase=*/true) : "NULL";
  const walker::ObjectName *name = trace.objectName(object);
  if (!name || (!name->function.empty() && name->function != fn))
    return std::nullopt;
  if (name->isFunction)
    return offset ? std::nullopt : std::optional<std::string>(name->name);
  std::optional<std::string> path = ir::addressPath(name->type, offset, target);
  if (path)
    return "&" + name->name + *path;
  // A void * into padding or a bitfield's unit.
  if (!target)
    return "(char *)&" + name->name + " + " + std::to_string(offset);
  return std::nullopt;
}

size_t firstViolation(solver::Model &model, const walker::Trace &trace,
                      const checks::Checks &checks, size_t solved) {
  bool unwinding = checks[solved].isUnwinding();
  for (const walker::Step &step : trace) {
    if (step.kind != walker::Step::Check)
      continue;
    if (step.check == solved) {
      if (model.reaches(step.guard))
        return solved;
      continue;
    }
    // The claim's own term first: it is cached per claim, and most claims a
    // model does not violate. A trace step's guard alone is not enough: a
    // deferred leak's step keeps its arrival, the claim the exit's graph.
    const checks::Check &c = checks[step.check];
    if (c.baseCandidate == SIZE_MAX && c.isUnwinding() == unwinding &&
        model.reaches(c.violated) && model.reaches(step.guard))
      return step.check;
  }
  return solved;
}

// The walker proved a straight-line entry and a single checked addition
// on every backedge. Validate the finite domain and the actual failure in
// this model before exposing any part of the symbolic iteration.
static std::optional<APInt> firstOverflow(solver::Model &model, const walker::Trace &trace,
                                          const checks::Check &claim, unsigned violated) {
  using walker::Step;
  if (!trace.scalarReplay || claim.property != checks::Property::ArithmeticOverflow ||
      !trace.summaryRanges().empty())
    return std::nullopt;
  const auto &r = *trace.scalarReplay;
  if (!model.reaches(trace[r.marker].guard))
    return std::nullopt;
  const APInt *start = model.value(r.start), *stride = model.value(r.stride);
  const APInt *count = model.value(r.count), *trips = model.value(r.trips);
  if (!start || !stride || stride->isZero() || !count || count->isNegative() || !trips)
    return std::nullopt;

  // count >= 0 includes the trip from zero to -1. Even INT_MAX + 1
  // fits as an unsigned count. Compare before narrowing the index.
  unsigned width = start->getBitWidth();
  unsigned wide = std::max({width, count->getBitWidth(), trips->getBitWidth()}) + 1;
  APInt domain = count->zext(wide) + unsigned(r.inclusive);
  if (domain != trips->zext(wide))
    return std::nullopt;

  // The quotient counts successful additions. Both the full signed
  // span and abs(INT_MIN) are representable after widening.
  APInt distance = stride->isNegative()
                       ? start->sext(wide) - APInt::getSignedMinValue(width).sext(wide)
                       : APInt::getSignedMaxValue(width).sext(wide) - start->sext(wide);
  APInt k = distance.udiv(stride->sext(wide).abs());
  if (k.uge(domain))
    return std::nullopt;
  k = k.trunc(r.index.width());
  auto at = [&](encode::Term term) { return model.atIteration(term, r.index, k); };
  const APInt *acc = model.value(at(r.accumulatorAtIndex));
  const APInt *counter = model.value(at(r.counterAtIndex));
  if (!acc || *acc != *start + *stride * k.zextOrTrunc(width) ||
      !counter || *counter != *count - k.zextOrTrunc(count->getBitWidth()))
    return std::nullopt;
  bool found = false;
  // The trap block is outside LoopInfo's backedge region. Check the
  // entire trace for its unique claim, but replay only body assignments.
  for (size_t i = 0; i < trace.size(); ++i) {
    const auto &step = trace[i];
    if (i == r.marker)
      continue;
    if (step.kind == Step::Check) {
      if (i < r.marker || found || step.check != violated ||
          !model.reaches(at(step.guard)) || !model.reaches(at(claim.violated)))
        return std::nullopt;
      found = true;
    } else if (step.kind != Step::Assignment && step.kind != Step::Branch) {
      return std::nullopt;
    }
  }
  return found ? std::optional<APInt>(k) : std::nullopt;
}

void printCounterexample(solver::Model &model, const walker::Trace &trace,
                         const checks::Checks &checks, unsigned violated, raw_ostream &os,
                         bool showLibraryStates) {
  os << "\n";
  WithColor(os, raw_ostream::RED, /*Bold=*/true) << "[COUNTEREXAMPLE]";
  os << "\n";
  unsigned n = 0;
  StringMap<std::string> demangled;
  auto demangleFn = [&](StringRef fn) -> StringRef {
    auto [it, fresh] = demangled.try_emplace(fn);
    if (fresh)
      it->second = llvm::demangle(fn);
    return it->second;
  };
  auto writeLoc = [&](const ir::SourceLoc &loc) {
    StringRef fn = demangleFn(loc.function);
    if (loc.file.empty() || loc.file == "<unknown>") {
      os << "function " << fn;
      return;
    }
    os << "file " << loc.file << " line " << loc.line;
    if (loc.col)
      os << " column " << loc.col;
    os << " function " << fn;
  };

  // Merge points (loop heads, joins) repeat a variable's value under their
  // own debug record; print a variable only when its value changes.
  // This also hides a source assignment of the same value.
  StringMap<LastValue> last;
  struct Holder {
    APInt value;
    const DIType *target;
    const ir::SourceLoc *loc;
  };
  struct HolderFrame {
    uint32_t invocation;
    StringMap<Holder> bindings;
  };
  std::vector<HolderFrame> holderStack;
  // The last value of each variable, by function, for the length of a VLA
  // dimension the debug info names by its variable (__vla_expr1).
  StringMap<uint64_t> lengths;
  SmallString<128> keyBuf;
  std::string textBuf;
  bool abstractSuffix = false;
  auto iteration = firstOverflow(model, trace, checks[violated], violated);
  for (size_t pos = 0; pos < trace.size(); ++pos) {
    const auto &original = trace[pos];
    walker::Step replay;
    if (iteration && pos >= trace.scalarReplay->marker) {
      const auto &r = *trace.scalarReplay;
      if (pos == r.marker) {
        os << "\n[SCALAR REPLAY] First overflow at iteration "
           << toString(*iteration, 10, false) << " (zero-based)\n";
        continue;
      }
      if (original.kind == walker::Step::Check || pos >= r.end)
        break;
      if (original.kind != walker::Step::Assignment)
        continue;
      replay = original;
      replay.guard = model.atIteration(original.guard, r.index, *iteration);
      replay.value = model.atIteration(original.value, r.index, *iteration);
    }
    const walker::Step &step = replay.guard ? replay : original;
    if (step.kind == walker::Step::ScalarSummary) {
      const APInt *entered = model.value(step.guard);
      if (!abstractSuffix && (!entered || !entered->isZero())) {
        abstractSuffix = true;
        os << "\n[ABSTRACT SUMMARY]\n  ";
        writeLoc(trace.loc(step));
        os << "\n  This scalar loop was not replayed; later variable states and "
              "assumptions are omitted.\n";
      }
      continue;
    }
    if (step.kind == walker::Step::Call || step.kind == walker::Step::Branch ||
        (step.kind == walker::Step::Check && step.check != violated))
      continue;
    if (abstractSuffix && step.kind != walker::Step::Check)
      continue;
    if (!model.reaches(step.guard))
      continue;
    if (step.kind == walker::Step::Check)
      break;
    // A known invocation either enters a callee or resumes a saved caller.
    // Steps without an invocation (such as memory stores) leave the stack alone.
    if (trace.heapAliases && step.frame) {
      auto frame = llvm::find_if(holderStack, [&](const HolderFrame &f) {
        return f.invocation == step.frame;
      });
      if (frame == holderStack.end())
        holderStack.push_back({step.frame, {}});
      else
        holderStack.erase(frame + 1, holderStack.end());
    }
    const ir::SourceLoc &loc = trace.loc(step);
    StringRef file = loc.file;
    if (!showLibraryStates && file.consume_front("/rustc/")) {
      auto [hash, rest] = file.split('/');
      if (!hash.empty() && rest.starts_with("library/"))
        continue;
    }
    if (step.kind == walker::Step::Assumption) {
      // Library models have no source location; do not print their constraints.
      if (loc.file.empty() || loc.file == "<unknown>" || !loc.line)
        continue;
      os << "\nAssumption ";
      writeLoc(loc);
      os << " thread 0\n  " << trace.text(step) << "\n";
      continue;
    }
    StringRef text = trace.text(step);
    bool isUnsigned = step.isUnsigned;
    const DIType *valueType = step.valueType;
    if (step.type) { // a store into memory: name the element or member written
      const APInt *off = model.value(step.offset);
      std::optional<std::string> path;
      auto known = [&](const DIVariable *var) -> std::optional<uint64_t> {
        auto it = lengths.find((loc.function + "::" + var->getName()).str());
        return it == lengths.end() ? std::nullopt : std::optional<uint64_t>(it->second);
      };
      // A length the trace has no value for, as when the passes fold a
      // pinned length into the allocation (#573), follows from the object's
      // size when it is the only one missing: the size over the element's
      // and the other lengths' product, if that divides it.
      auto length = [&](const DIVariable *var) -> std::optional<uint64_t> {
        if (std::optional<uint64_t> n = known(var))
          return n;
        auto *c = dyn_cast<DICompositeType>(ir::stripTypedefs(step.type));
        if (!step.size || !c || !c->getBaseType())
          return std::nullopt;
        uint64_t rest = ir::stripTypedefs(c->getBaseType())->getSizeInBits() / 8;
        bool found = false;
        for (DINode *d : c->getElements())
          if (auto *r = dyn_cast<DISubrange>(d)) {
            auto *count = dyn_cast_if_present<ConstantInt *>(r->getCount());
            auto *other = dyn_cast_if_present<DIVariable *>(r->getCount());
            if (other == var) {
              found = true;
              continue;
            }
            std::optional<uint64_t> n = count   ? count->getZExtValue()
                                        : other ? known(other)
                                                : std::nullopt;
            if (!n)
              return std::nullopt;
            rest = SaturatingMultiply(rest, *n);
          }
        if (!found || !rest || step.size % rest)
          return std::nullopt;
        return step.size / rest;
      };
      unsigned bytes = (step.isPointer ? trace.pointerBits : step.value.width()) / 8;
      if (off)
        path = ir::memberPath(step.type, off->getZExtValue(), bytes, isUnsigned, length,
                              &valueType);
      if (!path) // no single scalar to name (a bitfield's unit, a partial write)
        continue;
      textBuf.assign(text.data(), text.size());
      textBuf += *path;
      text = textBuf;
    }
    keyBuf.clear();
    keyBuf.append(loc.function);
    keyBuf.append("::");
    keyBuf.append(text);
    LastValue &prev = last[keyBuf];
    // Record bindings even when the assignment itself has no printable value.
    // A newly allocated object first acquires its name in this way. Remove the
    // old binding before searching, so a reassignment never prints p = p.
    bool heapLocal = trace.heapAliases && step.frame && step.pointerLocal &&
                     step.isPointer && !step.type && !step.isArtificial;
    std::optional<std::string> holder;
    const APInt *pointerValue = nullptr;
    if (heapLocal) {
      auto &holders = holderStack.back().bindings;
      holders.erase(text);
      pointerValue = model.value(step.value);
      if (pointerValue && pointerValue->getBitWidth() > trace.pointerBits) {
        unsigned bits = trace.pointerBits;
        uint64_t object = pointerValue->extractBitsAsZExtValue(
            pointerValue->getBitWidth() - bits, bits);
        uint64_t offset = pointerValue->extractBitsAsZExtValue(bits, 0);
        if (trace.isHeapObject(object) && !offset) {
          const DIType *target = ir::pointee(valueType);
          for (const auto &entry : holders) {
            const Holder &h = entry.second;
            const ir::SourceLoc &at = *h.loc;
            if (h.value == *pointerValue && h.target == target &&
                at.file == loc.file && at.line < loc.line &&
                (!holder || entry.first() < *holder))
              holder = entry.first().str();
          }
          holders.try_emplace(text, Holder{*pointerValue, target, &loc});
        }
      }
    }
    if (prev.kind != LastValue::Unset && prev.termId == step.value.id() &&
        prev.isUnsigned == isUnsigned &&
        (prev.kind != LastValue::HeapPointer || prev.frame == step.frame))
      continue;

    const APInt *v = model.value(step.value);
    // A variable's value, which may be a VLA's length. A step skipped above
    // has the term of the last one under this key, whose value lengths holds.
    if (!step.type && !step.isPointer && v && v->getActiveBits() <= 64)
      lengths[keyBuf] = v->getZExtValue();
    if (step.isArtificial) // ESBMC shows no state for it
      continue;
    LastValue::Kind kind;
    uint64_t val = 0;
    std::string wideBits;
    if (!v) {
      kind = LastValue::Unknown;
    } else if (step.isPointer) {
      std::optional<std::string> expr =
          pointerExpr(trace, *v, ir::pointee(valueType), loc.function);
      if (!expr && holder) {
        kind = LastValue::HeapPointer;
        val = v->extractBitsAsZExtValue(v->getBitWidth() - trace.pointerBits,
                                      trace.pointerBits);
        wideBits = std::move(*holder);
      } else if (!expr) { // no C expression names it here
        if (prev.kind == LastValue::HeapPointer)
          prev = LastValue{};
        continue;
      } else {
        kind = LastValue::Pointer;
        wideBits = std::move(*expr);
      }
    } else if (step.value.isBool()) {
      kind = LastValue::Bool;
      val = v->isOne();
    } else if (step.isFloat && (v->getBitWidth() == 16 || v->getBitWidth() == 32 ||
                                v->getBitWidth() == 64 || v->getBitWidth() == 80 ||
                                v->getBitWidth() == 128)) {
      kind = LastValue::Float;
      wideBits = toString(*v, 16, false);
    } else if (v->getBitWidth() > 64) {
      kind = LastValue::Wide;
      wideBits.reserve(v->getBitWidth());
      for (unsigned i = v->getBitWidth(); i-- > 0;)
        wideBits += (*v)[i] ? '1' : '0';
    } else if (isUnsigned) {
      uint64_t u = v->getZExtValue();
      kind = u > INT64_MAX ? LastValue::UInt64 : LastValue::Int64;
      val = u;
    } else {
      kind = LastValue::Int64;
      val = static_cast<uint64_t>(v->getSExtValue());
    }

    bool wide = kind == LastValue::Wide || kind == LastValue::Float ||
                kind == LastValue::Pointer || kind == LastValue::HeapPointer;
    bool same = prev.kind == kind && (wide ? prev.wide == wideBits : prev.val == val) &&
                (kind != LastValue::HeapPointer ||
                 (prev.frame == step.frame && prev.val == val));
    if (same) {
      prev.termId = step.value.id();
      prev.isUnsigned = isUnsigned;
      continue;
    }
    prev.kind = kind;
    prev.termId = step.value.id();
    prev.isUnsigned = isUnsigned;
    prev.val = val;
    prev.frame = step.frame;
    if (wide)
      prev.wide = std::move(wideBits);
    else
      prev.wide.clear();

    os << "\nState " << ++n << " ";
    writeLoc(loc);
    os << " thread 0\n  ";
    switch (kind) {
    case LastValue::Unknown:
      os << text << " = ?";
      break;
    case LastValue::Bool:
      os << text << " = " << (val ? "true;" : "false;");
      break;
    case LastValue::Float:
      os << text << " = ";
      writeFloat(os, *v);
      os << ";";
      writeGroupedBits(os, *v);
      break;
    case LastValue::Wide:
      os << text << " = 0b" << prev.wide;
      break;
    case LastValue::Pointer:
    case LastValue::HeapPointer:
      os << text << " = " << prev.wide << ";";
      break;
    case LastValue::UInt64:
      // An unsuffixed decimal constant past LLONG_MAX has no type.
      os << text << " = " << val << "u;";
      writeGroupedBits(os, *v);
      break;
    case LastValue::Int64: {
      int64_t i = static_cast<int64_t>(val);
      // -9223372036854775808 negates a constant that has no type.
      if (i == INT64_MIN)
        os << text << " = -9223372036854775807 - 1;";
      else
        os << text << " = " << i << ";";
      writeGroupedBits(os, *v);
      break;
    }
    case LastValue::Unset:
      break;
    }
    os << "\n";
  }
  const checks::Check &c = checks[violated];
  os << "\nViolated property:\n  ";
  writeLoc(c.loc);
  os << "\n  " << c.comment << "\n";
  if (!c.expr.empty())
    os << "  " << c.expr << "\n";
}

} // namespace vereda::witness

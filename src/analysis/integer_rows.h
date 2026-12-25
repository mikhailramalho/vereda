// Stage analysis: exact integer row arithmetic and saturated relation lattices.
#pragma once
#include <algorithm>
#include <llvm/ADT/APInt.h>
#include <llvm/ADT/STLExtras.h>
#include <llvm/ADT/StringExtras.h>
#include <map>
#include <string>
#include <vector>

namespace vereda::analysis::integer_rows {
using llvm::APInt;
inline APInt compact(APInt x) {
  return x.sextOrTrunc(std::max(2u, x.getSignificantBits()));
}
inline APInt negative(const APInt &x) {
  return compact(-x.sext(x.getBitWidth() + 1));
}
inline APInt product(const APInt &a, const APInt &b) {
  if (a.isZero() || b.isZero())
    return APInt(2, 0);
  unsigned w = a.getBitWidth() + b.getBitWidth();
  return compact(a.sext(w) * b.sext(w));
}
inline APInt sum(const APInt &a, const APInt &b) {
  if (a.isZero())
    return b;
  if (b.isZero())
    return a;
  unsigned w = std::max(a.getBitWidth(), b.getBitWidth()) + 1;
  return compact(a.sext(w) + b.sext(w));
}
template <class Range> void primitive(Range &&row) {
  unsigned w = 2;
  for (const APInt &x : row)
    w = std::max(w, x.getBitWidth() + 1);
  APInt gcd(w, 0);
  for (const APInt &x : row) {
    if (x.isZero())
      continue;
    gcd = llvm::APIntOps::GreatestCommonDivisor(gcd, x.sext(w).abs());
    if (gcd.isOne())
      break;
  }
  if (gcd.isZero())
    return;
  for (APInt &x : row)
    x = gcd.isOne() ? compact(x) : compact(x.sext(w).sdiv(gcd));
}

inline APInt quotient(const APInt &x, const APInt &y) {
  unsigned width = std::max(x.getBitWidth(), y.getBitWidth()) + 1;
  return compact(x.sext(width).sdiv(y.sext(width)));
}

inline void subtractMultiple(std::vector<APInt> &row, const std::vector<APInt> &other,
                             const APInt &factor) {
  if (!factor.isZero())
    for (unsigned j = 0; j < row.size(); ++j)
      if (!other[j].isZero())
        row[j] = sum(row[j], negative(product(factor, other[j])));
}

// Row Hermite reduction with rightmost pivots among the leading columns.
// Every relation has to involve one of those. Reduce each later row to a
// centered residue in the pivot column. Swaps, sign changes and integer shears
// preserve the full relation lattice.
inline void reduceBasis(std::vector<std::vector<APInt>> &basis, unsigned leading) {
  unsigned end = basis.size();
  for (unsigned col = leading; end && col-- > 0;) {
    unsigned p = end - 1;
    for (unsigned i = 0; i < p; ++i)
      while (!basis[i][col].isZero()) {
        subtractMultiple(basis[p], basis[i], quotient(basis[p][col], basis[i][col]));
        std::swap(basis[p], basis[i]);
      }
    if (basis[p][col].isZero())
      continue;
    if (basis[p][col].isNegative())
      for (auto &x : basis[p])
        x = negative(x);
    const APInt &pivot = basis[p][col];
    for (unsigned i = end; i < basis.size(); ++i) {
      const APInt &x = basis[i][col];
      if (x.isZero())
        continue;
      // floor((x + floor(pivot/2)) / pivot), including negative x.
      APInt shifted = sum(x, pivot.lshr(1));
      if (shifted.isNegative())
        shifted = sum(shifted, sum(negative(pivot), APInt(2, 1)));
      subtractMultiple(basis[i], basis[p], quotient(shifted, pivot));
    }
    --end;
  }
}

// Several rows can give their pivots the same expression over other leading
// columns. Keep the first and subtract it from the rest, which leaves plain
// differences of pivots and spans the same lattice. Rows that already are
// differences stay.
inline void shareTails(std::vector<std::vector<APInt>> &basis, unsigned leading) {
  std::map<std::string, unsigned> first;
  for (unsigned i = 0; i < basis.size(); ++i) {
    unsigned pivot = leading;
    while (pivot && basis[i][pivot - 1].isZero())
      --pivot;
    if (!pivot)
      continue;
    std::string tail = llvm::toString(basis[i][pivot - 1], 16, true);
    unsigned terms = 0;
    bool plain = true;
    for (unsigned j = 0; j + 1 < pivot; ++j)
      if (!basis[i][j].isZero()) {
        tail += " " + std::to_string(j) + ":" + llvm::toString(basis[i][j], 16, true);
        plain = plain && terms++ == 0 && sum(basis[i][j], basis[i][pivot - 1]).isZero();
      }
    if (plain)
      continue;
    auto [it, fresh] = first.try_emplace(std::move(tail), i);
    if (!fresh)
      subtractMultiple(basis[i], basis[it->second], APInt(2, 1));
  }
}

// Restrict Z^columns by each equation in turn. Euclidean column operations
// are unimodular: they preserve the entire integer lattice, rather than just
// its rational span. Once the coefficient vector is (g,0,...), discarding
// its first basis vector gives exactly the integer solutions of that equation.
inline std::vector<std::vector<APInt>>
kernel(const std::vector<std::vector<APInt>> &rows, unsigned columns, unsigned leading) {
  std::vector<std::vector<APInt>> basis;
  for (unsigned j = 0; j < columns; ++j) {
    std::vector<APInt> v(columns, APInt(2, 0));
    v[j] = APInt(2, 1);
    basis.push_back(std::move(v));
  }
  for (const auto &row : rows) {
    std::vector<APInt> coefficients;
    for (const auto &v : basis) {
      APInt c(2, 0);
      for (unsigned j = 0; j < columns; ++j)
        if (!row[j].isZero() && !v[j].isZero())
          c = sum(c, product(row[j], v[j]));
      coefficients.push_back(std::move(c));
    }
    auto first =
        llvm::find_if(coefficients, [](const APInt &c) { return !c.isZero(); });
    if (first == coefficients.end())
      continue;
    unsigned p = first - coefficients.begin();
    for (unsigned i = p + 1; i < basis.size(); ++i) {
      while (!coefficients[i].isZero()) {
        APInt q = quotient(coefficients[p], coefficients[i]);
        coefficients[p] =
            sum(coefficients[p], negative(product(q, coefficients[i])));
        subtractMultiple(basis[p], basis[i], q);
        std::swap(coefficients[p], coefficients[i]);
        std::swap(basis[p], basis[i]);
      }
    }
    basis.erase(basis.begin() + p);
  }
  reduceBasis(basis, leading);
  shareTails(basis, leading);
  for (auto &v : basis) {
    auto first = llvm::find_if(v, [](const APInt &x) { return !x.isZero(); });
    if (first != v.end() && first->isNegative())
      for (auto &x : v)
        x = negative(x);
  }
  return basis;
}
} // namespace vereda::analysis::integer_rows

// Stage analysis: exact integer row arithmetic and saturated relation lattices.
#pragma once
#include <algorithm>
#include <llvm/ADT/APInt.h>
#include <llvm/ADT/STLExtras.h>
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
inline void primitive(std::vector<APInt> &row) {
  unsigned w = 2;
  for (const APInt &x : row)
    w = std::max(w, x.getBitWidth() + 1);
  APInt gcd(w, 0);
  for (const APInt &x : row)
    gcd = llvm::APIntOps::GreatestCommonDivisor(gcd, x.sext(w).abs());
  if (gcd.isZero())
    return;
  for (APInt &x : row)
    x = compact(x.sext(w).sdiv(gcd));
}

// The capped path-equality producer historically selects small primitive
// rational generators. Keep its ordering: a different lattice basis can have
// large coefficients even when small useful equalities exist in the module.
// Affine hulls instead use the complete integer kernel below.
inline std::vector<std::vector<APInt>>
rationalKernel(std::vector<std::vector<APInt>> rows, unsigned columns) {
  std::vector<unsigned> pivots;
  for (unsigned col = 0; col < columns && pivots.size() < rows.size(); ++col) {
    unsigned p = pivots.size(), r = p;
    while (r < rows.size() && rows[r][col].isZero())
      ++r;
    if (r == rows.size())
      continue;
    std::swap(rows[p], rows[r]);
    primitive(rows[p]);
    for (r = p + 1; r < rows.size(); ++r) {
      APInt factor = rows[r][col];
      for (unsigned j = col; j < columns; ++j)
        rows[r][j] = sum(product(rows[r][j], rows[p][col]),
                         negative(product(rows[p][j], factor)));
      primitive(rows[r]);
    }
    pivots.push_back(col);
  }
  std::vector<std::vector<APInt>> out;
  for (unsigned free = 0; free < columns; ++free) {
    if (llvm::is_contained(pivots, free))
      continue;
    std::vector<APInt> v(columns, APInt(2, 0));
    v[free] = APInt(2, 1);
    for (unsigned i = pivots.size(); i-- > 0;) {
      unsigned p = pivots[i];
      APInt right(2, 0);
      for (unsigned j = p + 1; j < columns; ++j)
        right = sum(right, product(rows[i][j], v[j]));
      for (APInt &x : v)
        x = product(x, rows[i][p]);
      v[p] = negative(right);
      primitive(v);
    }
    auto first = llvm::find_if(v, [](const APInt &x) { return !x.isZero(); });
    if (first != v.end() && first->isNegative())
      for (APInt &x : v)
        x = negative(x);
    out.push_back(std::move(v));
  }
  return out;
}

// Restrict Z^columns by each equation in turn. Euclidean column operations
// are unimodular: they preserve the entire integer lattice, rather than just
// its rational span. Once the coefficient vector is (g,0,...), discarding
// its first basis vector gives exactly the integer solutions of that equation.
inline std::vector<std::vector<APInt>>
kernel(const std::vector<std::vector<APInt>> &rows, unsigned columns) {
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
        unsigned w = std::max(coefficients[p].getBitWidth(),
                              coefficients[i].getBitWidth()) +
                     1;
        APInt q =
            compact(coefficients[p].sext(w).sdiv(coefficients[i].sext(w)));
        coefficients[p] =
            sum(coefficients[p], negative(product(q, coefficients[i])));
        for (unsigned j = 0; j < columns; ++j)
          if (!basis[i][j].isZero())
            basis[p][j] = sum(basis[p][j], negative(product(q, basis[i][j])));
        std::swap(coefficients[p], coefficients[i]);
        std::swap(basis[p], basis[i]);
      }
    }
    basis.erase(basis.begin() + p);
  }
  for (auto &v : basis) {
    auto first = llvm::find_if(v, [](const APInt &x) { return !x.isZero(); });
    if (first != v.end() && first->isNegative())
      for (auto &x : v)
        x = negative(x);
  }
  return basis;
}
} // namespace vereda::analysis::integer_rows

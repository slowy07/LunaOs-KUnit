#include "luna_kunit/assertion.hpp"

#include <iostream>
#include <string>

namespace luna_kunit {
namespace {

int& FailureCountStorage() {
  static int failure_count = 0;
  return failure_count;
}

}  // namespace

void ReportFailure(const char* file, int line, const char* expression) {
  std::cerr << file << ':' << line << ": Failure: " << expression << '\n';
  ++FailureCountStorage();
}

void ExpectTrue(const char* file, int line, const char* expression, bool value) {
  if (!value) {
    ReportFailure(file, line, expression);
  }
}

void ReportComparisonFailure(const char* file, int line, const char* lhs_expression,
                             const char* rhs_expression) {
  std::cerr << file << ':' << line << ": Failure: " << lhs_expression << " != " << rhs_expression
            << '\n';
  ++FailureCountStorage();
}

void ResetFailureCount() { FailureCountStorage() = 0; }

int FailureCount() { return FailureCountStorage(); }

}  // namespace luna_kunit

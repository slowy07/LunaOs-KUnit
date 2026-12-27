#include "luna_kunit/test_runner.hpp"

#include <iostream>

#include "luna_kunit/assertion.hpp"
#include "luna_kunit/test_registry.hpp"

namespace luna_kunit {

TestSummary RunAllTests() {
  TestSummary summary;
  for (const TestCase& test_case : TestRegistry::Instance().Cases()) {
    ++summary.total;
    ResetFailureCount();
    test_case.function();
    const int failures = FailureCount();
    std::cout << (failures == 0 ? "[PASS] " : "[FAIL] ") << test_case.suite_name << '.'
              << test_case.test_name;
    if (failures > 0) {
      std::cout << " (" << failures << " failure(s))";
      ++summary.failed;
    } else {
      ++summary.passed;
    }
    std::cout << '\n';
  }
  return summary;
}

}  // namespace luna_kunit

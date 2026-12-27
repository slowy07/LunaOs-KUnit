#include "luna_kunit/test_registry.hpp"

namespace luna_kunit {

TestRegistry& TestRegistry::Instance() {
  static TestRegistry registry;
  return registry;
}

void TestRegistry::Add(const TestCase& test_case) { cases_.push_back(test_case); }

const std::vector<TestCase>& TestRegistry::Cases() const { return cases_; }

void RegisterTest(const char* suite_name, const char* test_name, TestFunction function) {
  TestRegistry::Instance().Add(
      TestCase{.suite_name = suite_name, .test_name = test_name, .function = function});
}

TestRegistrar::TestRegistrar(const char* suite_name, const char* test_name,
                             TestFunction function) noexcept {
  RegisterTest(suite_name, test_name, function);
}

}  // namespace luna_kunit

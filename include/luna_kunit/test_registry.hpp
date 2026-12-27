#pragma once

#include <vector>

#include "luna_kunit/test_case.hpp"

namespace luna_kunit {

class TestRegistry {
 public:
  static TestRegistry& Instance();

  void Add(const TestCase& test_case);
  [[nodiscard]] const std::vector<TestCase>& Cases() const;

 private:
  std::vector<TestCase> cases_;
};

void RegisterTest(const char* suite_name, const char* test_name, TestFunction function);

}  // namespace luna_kunit

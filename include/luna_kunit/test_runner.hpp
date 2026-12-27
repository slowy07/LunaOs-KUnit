#pragma once

namespace luna_kunit {

struct TestSummary {
  int total = 0;
  int passed = 0;
  int failed = 0;
};

TestSummary RunAllTests();

}  // namespace luna_kunit

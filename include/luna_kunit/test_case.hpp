#pragma once

namespace luna_kunit {

using TestFunction = void (*)();

struct TestCase {
  const char* suite_name;
  const char* test_name;
  TestFunction function;
};

class TestRegistrar {
 public:
  TestRegistrar(const char* suite_name, const char* test_name, TestFunction function) noexcept;
};

}  // namespace luna_kunit

#define LUNA_KUNIT_TEST(suite, name)                                                           \
  void LunaKUnitTest_##suite##_##name();                                                       \
  namespace {                                                                                  \
  [[maybe_unused]] const ::luna_kunit::TestRegistrar kLunaKUnitTestRegistrar_##suite##_##name( \
      #suite, #name, &LunaKUnitTest_##suite##_##name);                                         \
  }                                                                                            \
  void LunaKUnitTest_##suite##_##name()

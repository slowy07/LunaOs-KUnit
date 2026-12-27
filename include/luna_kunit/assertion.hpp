#pragma once

namespace luna_kunit {

void ReportFailure(const char* file, int line, const char* expression);
void ExpectTrue(const char* file, int line, const char* expression, bool value);
void ReportComparisonFailure(const char* file, int line, const char* lhs_expression,
                             const char* rhs_expression);
void ResetFailureCount();
int FailureCount();

namespace internal {

template <typename Left, typename Right>
void ExpectEq(const char* file, int line, const char* lhs_expression, const char* rhs_expression,
              const Left& lhs, const Right& rhs) {
  if (!(lhs == rhs)) {
    ReportComparisonFailure(file, line, lhs_expression, rhs_expression);
  }
}

template <typename Left, typename Right>
void ExpectNe(const char* file, int line, const char* lhs_expression, const char* rhs_expression,
              const Left& lhs, const Right& rhs) {
  if (!(lhs != rhs)) {
    ReportComparisonFailure(file, line, lhs_expression, rhs_expression);
  }
}

}  // namespace internal
}  // namespace luna_kunit

#define LUNA_KUNIT_EXPECT_TRUE(expression) \
  ::luna_kunit::ExpectTrue(__FILE__, __LINE__, #expression, static_cast<bool>(expression))

#define LUNA_KUNIT_EXPECT_FALSE(expression) \
  ::luna_kunit::ExpectTrue(__FILE__, __LINE__, "!(" #expression ")", !(expression))

#define LUNA_KUNIT_EXPECT_EQ(actual, expected) \
  ::luna_kunit::internal::ExpectEq(__FILE__, __LINE__, #actual, #expected, (actual), (expected))

#define LUNA_KUNIT_EXPECT_NE(actual, expected) \
  ::luna_kunit::internal::ExpectNe(__FILE__, __LINE__, #actual, #expected, (actual), (expected))

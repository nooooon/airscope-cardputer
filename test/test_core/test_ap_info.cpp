#include <unity.h>

#include "core/ap_info.h"
#include "test_helpers.h"

using namespace airscope;

static void test_security_labels() {
  TEST_ASSERT_EQUAL_STRING("OPEN", securityLabel(Security::Open));
  TEST_ASSERT_EQUAL_STRING("WPA2", securityLabel(Security::Wpa2));
  TEST_ASSERT_EQUAL_STRING("W2/3", securityLabel(Security::Wpa2Wpa3));
  TEST_ASSERT_EQUAL_STRING("ENT", securityLabel(Security::Enterprise));
  TEST_ASSERT_EQUAL_STRING("?", securityLabel(Security::Unknown));
}

static void test_standard_label_prefers_newest() {
  ApInfo ap = makeAp(1, 1, -50);
  TEST_ASSERT_EQUAL_STRING("-", standardLabel(ap));
  ap.phyB = true;
  TEST_ASSERT_EQUAL_STRING("b", standardLabel(ap));
  ap.phyG = true;
  TEST_ASSERT_EQUAL_STRING("g", standardLabel(ap));
  ap.phyN = true;
  TEST_ASSERT_EQUAL_STRING("n", standardLabel(ap));
}

void runApInfoTests() {
  RUN_TEST(test_security_labels);
  RUN_TEST(test_standard_label_prefers_newest);
}

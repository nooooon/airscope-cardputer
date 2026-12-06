#include "display_math.h"

#include <cstdio>
#include <initializer_list>

#include "params.h"

namespace airscope {

uint32_t stepDwellMs(uint32_t current, int step) {
  const int last = static_cast<int>(params::kDwellOptionCount) - 1;
  int index = last;
  for (int i = 0; i <= last; ++i) {
    if (params::kDwellOptionsMs[i] >= current) {
      index = i;
      break;
    }
  }
  index += step;
  if (index < 0) index = 0;
  if (index > last) index = last;
  return params::kDwellOptionsMs[index];
}

uint32_t niceScaleMax(float value, uint32_t minimum) {
  uint32_t decade = 1;
  for (;;) {
    for (uint32_t m : {1u, 2u, 5u}) {
      const uint32_t candidate = m * decade;
      if (candidate >= minimum && static_cast<float>(candidate) >= value) return candidate;
    }
    if (decade > 100000000u) return 1000000000u;  // あり得ない大きさのときの上限
    decade *= 10;
  }
}

void formatCompact(float value, char* out, size_t size) {
  if (value < 0.0f) value = 0.0f;
  const unsigned rounded = static_cast<unsigned>(value + 0.5f);
  if (rounded < 1000) {
    snprintf(out, size, "%u", rounded);
  } else if (rounded < 9950) {
    snprintf(out, size, "%.1fk", static_cast<double>(value) / 1000.0);
  } else {
    snprintf(out, size, "%uk", static_cast<unsigned>((value + 500.0f) / 1000.0f));
  }
}

}  // namespace airscope

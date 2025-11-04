#include <stdint.h>
#include <string.h>

#include "ieee754_clf.h"


float_class_t classify(double x) {
  uint64_t a;
  memcpy(&a, &x, sizeof(a));
  uint64_t num = a;
  int sign = num >> 63;
  uint64_t exp = (num >> 52) & 2047ull;
  uint64_t fractional = num & 0x000FFFFFFFFFFFFFull;
  if (exp == 0) {
    if (fractional == 0) {
      return sign == 0 ? Zero : MinusZero;
    }
    return sign == 0 ? Denormal : MinusDenormal;
  }
  if (exp < (0x0000000000000800ull - 1)) {
    return sign == 0 ? Regular : MinusRegular;
  }

  if (fractional == 0) {
    return sign == 0 ? Inf : MinusInf;
  }
  return NaN;
}

/* Test-only replacement for calls to calloc in the generated test module.
 * Library/runtime allocations are unaffected. No production failure switch.
 */
#include <stdint.h>
#include <stdlib.h>
#ifndef D5_FAIL_ALLOCATION
#define D5_FAIL_ALLOCATION 1
#endif
void *_top_d5_test_calloc(uint64_t count, uint64_t size) {
  static unsigned calls;
  if (++calls == D5_FAIL_ALLOCATION) return NULL;
  return calloc((size_t)count, (size_t)size);
}

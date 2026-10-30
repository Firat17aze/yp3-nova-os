/* Minimal test harness: no dependencies, works on host and on bare metal with printf. */
#ifndef NOVA_TEST_H
#define NOVA_TEST_H
#include <stdio.h>

static int nova_test_failures, nova_test_checks;

#define CHECK(c) do { nova_test_checks++; if (!(c)) { nova_test_failures++; \
	printf("  FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)
#define CHECK_EQ(a, b) do { long long _a = (long long)(a), _b = (long long)(b); \
	nova_test_checks++; if (_a != _b) { nova_test_failures++; \
	printf("  FAIL %s:%d: %s == %s (%lld != %lld)\n", __FILE__, __LINE__, #a, #b, _a, _b); } } while (0)
#define RUN(fn) do { int _f = nova_test_failures; fn(); \
	printf("%s %s\n", nova_test_failures == _f ? "ok  " : "FAIL", #fn); } while (0)

static int nova_test_report(void) {
	printf("%d checks, %d failures\n", nova_test_checks, nova_test_failures);
	return nova_test_failures != 0;
}
#endif

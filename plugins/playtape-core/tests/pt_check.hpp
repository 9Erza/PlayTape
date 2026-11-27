#pragma once

// PlayTape test check macro.
//
// Unlike assert(), PT_CHECK is NOT removed by NDEBUG (RelWithDebInfo / Release
// builds), so the condition is always evaluated and a failure is always counted.
// main() returns non-zero when pt_failures() > 0.

#include <iostream>

namespace playtape::tests {
inline int &pt_failures()
{
	static int failures = 0;
	return failures;
}
} // namespace playtape::tests

#define PT_CHECK(cond)                                                                      \
	do {                                                                                \
		if (!(cond)) {                                                              \
			++::playtape::tests::pt_failures();                                 \
			std::cerr << "FAIL " << __FILE__ << ":" << __LINE__ << ": " #cond "\n"; \
		}                                                                           \
	} while (0)

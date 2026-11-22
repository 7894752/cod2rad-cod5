/*
===========================================================================
cod2rad (Call of Duty: World at War) - source reconstruction.
===========================================================================
*/
#ifndef ASSERTIVE_H
#define ASSERTIVE_H

// Renderer code uses the C++-linkage handler; older shared code uses the
// C-linkage CoreAssert_Handler.
int CoreAssert_Handler(
	const char *filename,
	int line,
	int type,
	const char *format,
	...);

void MyAssertHandler(
	const char *filename,
	int line,
	int type,
	const char *format,
	...);

extern "C" void Assert_MyHandler(
	const char *filename,
	int line,
	int type,
	const char *format,
	...);

#define ASSERT_TYPE_ASSERT 0
#define ASSERT_TYPE_SANITY 1
#define ASSERT_TYPE_STACKTRACE 2

#if defined(_DEBUG) || defined(RELEASE_ASSERTS)
#define iassert(expression)                                             \
	do                                                                  \
	{                                                                   \
		if (!(expression))                                              \
			Assert_MyHandler(__FILE__, __LINE__, ASSERT_TYPE_ASSERT, "%s", #expression); \
	} while (0)
#define vassert(expression, fmt, ...)                                                       \
	do                                                                                    \
	{                                                                                     \
		if (!(expression))                                                                \
			Assert_MyHandler(__FILE__, __LINE__, ASSERT_TYPE_ASSERT, "%s\n\t" fmt, #expression, __VA_ARGS__); \
	} while (0)
#define assertMsg(expression, ...)                                                   \
	do                                                                               \
	{                                                                                \
		if (!(expression))                                                           \
			Assert_MyHandler(__FILE__, __LINE__, ASSERT_TYPE_ASSERT, #expression "\n\t" __VA_ARGS__); \
	} while (0)
#define bcassert(index, size)                                                       \
	do                                                                          \
	{                                                                           \
		if ((unsigned)(index) >= (unsigned)(size))                              \
			Assert_MyHandler(__FILE__, __LINE__, ASSERT_TYPE_ASSERT,            \
			                 #index " doesn't index " #size "\n\t%i not in [0, %i)", \
			                 index, size);                                      \
	} while (0)
#else
#define iassert(expression) __noop(expression)
#define vassert(expression, fmt, ...) __noop(expression)
#define assertMsg(expression, ...) __assume(expression)
#define bcassert(index, size) __noop(index, size)
#endif

#endif

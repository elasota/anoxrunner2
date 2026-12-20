#pragma once

#include "CoreDefs.h"

namespace rkit
{
	struct IAssertHandler
	{
		virtual void AssertionFailure(const char *exprStr, const char *file, unsigned int line) = 0;

		static void StaticAssertionFailure(const char *exprStr, const char *file, unsigned int line, IAssertHandler *handler);
	};
}

#if !RKIT_ENABLE_ASSERTS
#define RKIT_ASSERTS_ONLY(n)
#define RKIT_ASSERT(n) ((void)0)
#define RKIT_VERIFY(n)	((void)!!(n))

#define RKIT_ASSERT_WITH_HANDLER(expr, handler)	RKIT_ASSERT(expr)
#define RKIT_VERIFY_WITH_HANDLER(expr, handler)	RKIT_VERIFY(expr)

#else

namespace rkit::priv
{
	struct DefaultAssertHandler
	{
		static void RKIT_CORELIB_API StaticAssertionFailure(const char *exprStr, const char *file, unsigned int line, const DefaultAssertHandler *handler);
	};

	template<class THandlerType>
	inline void AssertionCheckFunc(bool expr, const char *exprStr, const char *file, unsigned int line, THandlerType *handler)
	{
		if (expr)
			return;

		THandlerType::StaticAssertionFailure(exprStr, file, line, handler);
	}
}

#define RKIT_ASSERTS_ONLY(n) n

#define RKIT_ASSERT(expr)	(::rkit::priv::AssertionCheckFunc<::rkit::priv::DefaultAssertHandler>(!!(expr), #expr, __FILE__, __LINE__, nullptr))
#define RKIT_VERIFY(expr)	(::rkit::priv::AssertionCheckFunc<::rkit::priv::DefaultAssertHandler>(!!(expr), #expr, __FILE__, __LINE__, nullptr))

#define RKIT_ASSERT_WITH_HANDLER(expr, handler)	(::rkit::priv::AssertionCheckFunc(!!(expr), #expr, __FILE__, __LINE__, (handler)))
#define RKIT_VERIFY_WITH_HANDLER(expr, handler)	RKIT_ASSERT_WITH_HANDLER(expr, handler)

inline void rkit::IAssertHandler::StaticAssertionFailure(const char *exprStr, const char *file, unsigned int line, IAssertHandler *handler)
{
	if (handler)
		handler->AssertionFailure(exprStr, file, line);
}

#endif

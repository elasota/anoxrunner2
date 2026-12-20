#include "Console.h"
#include "CIString.h"

#include <rkit/Core/NewDelete.h>
#include <rkit/Core/HashTable.h>

namespace rgame
{
	class ConsoleImpl final : public rkit::OpaqueImplementation<Console>
	{
	public:

	private:
		enum class ConsoleFuncType
		{
			Async,
			Sync,
			StaticAsync,
			StaticSync,
		};

		union FuncRef
		{
			Console::AsyncConsoleFunc_t m_async;
			Console::ConsoleFunc_t m_sync;
			Console::StaticAsyncConsoleFunc_t m_staticAsync;
			Console::StaticConsoleFunc_t m_staticSync;
		};

		struct RegisteredFunc
		{
			FuncRef m_funcRef;
			void *m_userdata;
		};

		rkit::HashMap<CIString, RegisteredFunc> m_funcs;
	};

	rkit::UniquePtr<Console> Console::Create()
	{
		return rkit::New<Console>();
	}
}

RKIT_OPAQUE_IMPLEMENT_DESTRUCTOR(rgame::ConsoleImpl)

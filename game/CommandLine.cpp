#include "CommandLine.h"

#include <rkit/Core/HashTable.h>
#include <rkit/Core/Optional.h>
#include <rkit/Core/String.h>
#include <rkit/Core/Span.h>
#include <rkit/Core/Vector.h>

namespace rgame
{
	class CommandLineImpl final : public rkit::OpaqueImplementation<CommandLine>
	{
	public:
		void SetKeyedArg(rkit::String key, rkit::String value);
		void AddUnkeyedArg(rkit::String arg);

		rkit::Optional<rkit::StringView> GetKeyedArg(rkit::StringView key);
		rkit::CallbackSpan<rkit::StringView, void *> GetUnkeyedArgs();

	private:
		static rkit::StringView GetUnkeyedArgCB(void *const & self, size_t index);

		rkit::HashMap<rkit::String, rkit::String> m_keyedValues;
		rkit::Vector<rkit::String> m_unkeyedArgs;
	};

	void CommandLineImpl::SetKeyedArg(rkit::String key, rkit::String value)
	{
		m_keyedValues.Set(std::move(key), std::move(value));
	}

	void CommandLineImpl::AddUnkeyedArg(rkit::String arg)
	{
		m_unkeyedArgs.Append(std::move(arg));
	}

	rkit::Optional<rkit::StringView> CommandLineImpl::GetKeyedArg(rkit::StringView key)
	{
		const rkit::HashMap<rkit::String, rkit::String>::ConstIterator_t it = m_keyedValues.Find(key);
		if (it == m_keyedValues.end())
			return rkit::Optional<rkit::StringView>();

		return rkit::StringView(it.Value());
	}

	rkit::CallbackSpan<rkit::StringView, void *> CommandLineImpl::GetUnkeyedArgs()
	{
		return rkit::CallbackSpan<rkit::StringView, void *>(GetUnkeyedArgCB, this, m_unkeyedArgs.Count());
	}

	rkit::StringView CommandLineImpl::GetUnkeyedArgCB(void *const &self, size_t index)
	{
		return static_cast<CommandLineImpl *>(self)->m_unkeyedArgs[index];
	}

	void CommandLine::Parse(rkit::Span<const rkit::StringView> args)
	{
		size_t i = 0;
		if (args.Count() >= 2)
		{
			while (i < args.Count() - 1)
			{
				const rkit::StringView keyArg = args[i];
				if (keyArg.Length() > 0 && keyArg[0] == u8'-')
				{
					const rkit::StringView valueArg = args[i + 1];

					rkit::String key;
					key.Set(keyArg.SubString(1));

					rkit::String value;
					value.Set(args[i + 1]);

					Impl().SetKeyedArg(std::move(key), std::move(value));

					i += 2;
				}
				else
					break;
			}
		}

		while (i < args.Count())
		{
			rkit::String arg;
			arg.Set(args[i]);

			Impl().AddUnkeyedArg(std::move(arg));
			i++;
		}
	}

	rkit::Optional<rkit::StringView> CommandLine::GetKeyedArg(rkit::StringView key)
	{
		return Impl().GetKeyedArg(key);
	}

	rkit::CallbackSpan<rkit::StringView, void *> CommandLine::GetUnkeyedArgs()
	{
		return Impl().GetUnkeyedArgs();
	}

	rkit::UniquePtr<CommandLine> CommandLine::Create()
	{
		return rkit::New<CommandLine>();
	}
}

RKIT_OPAQUE_IMPLEMENT_DESTRUCTOR(rgame::CommandLineImpl)

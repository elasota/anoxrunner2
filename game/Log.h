#pragma once

#include "SingletonManager.h"

#include <rkit/Core/CoreProtos.h>
#include <rkit/Core/Opaque.h>
#include <rkit/Core/Format.h>

namespace rgame
{
	class LogManagerImpl;

	struct LogWriter : public rkit::IFormatStringWriter<rkit::Utf8Char_t>
	{
		virtual ~LogWriter() {}

		rkit::CharacterEncoding GetEncoding() const override final;
		virtual void Flush() = 0;
	};

	class LogManager final : public rkit::Opaque<LogManagerImpl>, public RegisteredSingleton<LogManager>
	{
	public:
		void RegisterDependencies() override;
		void Initialize() override;

		LogWriter &GetErrorWriter();
		LogWriter &GetInfoWriter();

		static rkit::UniquePtr<LogManager> Create();
	};

	void LogInfo(rkit::StringView str);
	void LogError(rkit::StringView str);

	template<class... TArgs>
	void LogInfoFmt(rkit::StringView fmt, const TArgs &...args);
	template<class... TArgs>
	void LogErrorFmt(rkit::StringView fmt, const TArgs &...args);

	void LogInfoVFmt(rkit::StringView fmt, const rkit::FormatParameterList<rkit::Utf8Char_t> &formatParams);
	void LogErrorVFmt(rkit::StringView fmt, const rkit::FormatParameterList<rkit::Utf8Char_t> &formatParams);
}

namespace rgame
{
	inline rkit::CharacterEncoding LogWriter::GetEncoding() const
	{
		return rkit::CharacterEncoding::kUTF8;
	}

	inline void LogInfo(rkit::StringView str)
	{
		LogWriter &writer = LogManager::GetInstance().GetInfoWriter();
		writer.WriteChars(str.ToSpan());
		writer.Flush();
	}

	inline void LogError(rkit::StringView str)
	{
		LogWriter &writer = LogManager::GetInstance().GetErrorWriter();
		writer.WriteChars(str.ToSpan());
		writer.Flush();
	}

	template<class... TArgs>
	inline void LogInfoFmt(rkit::StringView fmt, const TArgs &...args)
	{
		LogInfoVFmt(fmt, rkit::CreateFormatParameterList<rkit::Utf8Char_t, TArgs...>(args...));
	}

	template<class... TArgs>
	inline void LogErrorFmt(rkit::StringView fmt, const TArgs &...args)
	{
		LogErrorVFmt(fmt, rkit::CreateFormatParameterList<rkit::Utf8Char_t, TArgs...>(args...));
	}

	inline void LogVInfo(rkit::StringView fmt, const rkit::FormatParameterList<rkit::Utf8Char_t> &formatParams)
	{
		LogWriter &writer = LogManager::GetInstance().GetInfoWriter();
		rkit::FormatString(writer, fmt, formatParams);
		writer.Flush();
	}

	inline void LogVError(rkit::StringView fmt, const rkit::FormatParameterList<rkit::Utf8Char_t> &formatParams)
	{
		LogWriter &writer = LogManager::GetInstance().GetInfoWriter();
		rkit::FormatString(writer, fmt, formatParams);
		writer.Flush();
	}
}

#include "Log.h"

#include <rkit/Core/StaticArray.h>
#include <rkit/Core/UniquePtr.h>
#include <rkit/Core/Vector.h>

namespace rgame
{
	class LogFileWriter final : public LogWriter
	{
	public:
		LogFileWriter(FILE *f, bool closeOnDestroy, bool noFlush);
		~LogFileWriter();

		void WriteChars(const rkit::Span<const rkit::Utf8Char_t> &chars) override;
		void Flush() override;

	private:
		FILE *m_f = nullptr;
		bool m_closeOnDestroy = false;
		bool m_noFlush = false;
	};

	class LogMulticaster final : public LogWriter
	{
	public:
		void AddOutput(rkit::UniquePtr<LogWriter> output);

		void WriteChars(const rkit::Span<const rkit::Utf8Char_t> &chars) override;
		void Flush() override;

	private:
		void FlushBufferedChars();

		rkit::StaticArray<rkit::Utf8Char_t, 1024> m_buffer;
		size_t m_bufferedChars = 0;

		rkit::Vector<rkit::UniquePtr<LogWriter>> m_outputs;
	};

	class LogManagerImpl final : public rkit::OpaqueImplementation<LogManager>
	{
	public:
		friend class LogManager;

	private:
		rkit::UniquePtr<LogMulticaster> m_error;
		rkit::UniquePtr<LogMulticaster> m_info;
	};
}

namespace rgame
{
	LogFileWriter::LogFileWriter(FILE *f, bool closeOnDestroy, bool noFlush)
		: m_f(f)
		, m_closeOnDestroy(closeOnDestroy)
		, m_noFlush(noFlush)
	{
	}

	LogFileWriter::~LogFileWriter()
	{
		if (m_closeOnDestroy)
			fclose(m_f);
	}

	void LogFileWriter::WriteChars(const rkit::Span<const rkit::Utf8Char_t> &chars)
	{
		fwrite(chars.Ptr(), 1, chars.Count(), m_f);
	}

	void LogFileWriter::Flush()
	{
		if (!m_noFlush)
			fflush(m_f);
	}

	void LogMulticaster::AddOutput(rkit::UniquePtr<LogWriter> output)
	{
		m_outputs.Append(std::move(output));
	}

	void LogMulticaster::WriteChars(const rkit::Span<const rkit::Utf8Char_t> &charsRef)
	{
		rkit::Span<const rkit::Utf8Char_t> chars = charsRef;

		while (chars.Count() > 0)
		{
			size_t charsToConsume = m_buffer.Count() - m_bufferedChars;
			if (charsToConsume > chars.Count())
				charsToConsume = chars.Count();

			rkit::CopySpanNonOverlapping(m_buffer.ToSpan().SubSpan(m_bufferedChars, charsToConsume), chars.SubSpan(0, charsToConsume));
			chars = chars.SubSpan(charsToConsume);
			m_bufferedChars += charsToConsume;

			if (m_bufferedChars == m_buffer.Count())
				FlushBufferedChars();
		}
	}

	void LogMulticaster::FlushBufferedChars()
	{
		if (m_bufferedChars > 0)
		{
			const rkit::ConstSpan<rkit::Utf8Char_t> spanToWrite = m_buffer.ToSpan().SubSpan(0, m_bufferedChars);

			for (const rkit::UniquePtr<LogWriter> &output : m_outputs)
				output->WriteChars(spanToWrite);

			m_bufferedChars = 0;
		}
	}

	void LogMulticaster::Flush()
	{
		FlushBufferedChars();

		for (const rkit::UniquePtr<LogWriter> &output : m_outputs)
			output->Flush();
	}

	void LogManager::RegisterDependencies()
	{
	}

	void LogManager::Initialize()
	{
		Impl().m_error = rkit::New<LogMulticaster>();
		Impl().m_info = rkit::New<LogMulticaster>();

		Impl().m_error->AddOutput(rkit::New<LogFileWriter>(stderr, false, true));
		Impl().m_info->AddOutput(rkit::New<LogFileWriter>(stdout, false, true));
	}

	LogWriter &LogManager::GetErrorWriter()
	{
		return *Impl().m_error;
	}

	LogWriter &LogManager::GetInfoWriter()
	{
		return *Impl().m_info;
	}

	rkit::UniquePtr<LogManager> LogManager::Create()
	{
		return rkit::New<LogManager>();
	}
}

RKIT_OPAQUE_IMPLEMENT_DESTRUCTOR(rgame::LogManagerImpl)

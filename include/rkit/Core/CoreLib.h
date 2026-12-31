#pragma once

#include <rkit/Core/CoreDefs.h>
#include <rkit/Core/CoreProtos.h>
#include <rkit/Core/CharacterEncoding.h>
#include <rkit/Core/HashValue.h>

namespace rkit::math
{
	RKIT_NODISCARD RKIT_CORELIB_API float SoftwareSqrtf(float f);
	RKIT_NODISCARD RKIT_CORELIB_API double SoftwareSqrt(double f);
}

namespace rkit
{
	RKIT_CORELIB_API bool InitCoreLib(IAssertHandler *assertHandler);
	RKIT_CORELIB_API void ShutdownCoreLib();

	RKIT_NODISCARD RKIT_CORELIB_API UniqueThreadRef CreateThreadWithPriority(ICallbackMemAllocator &alloc, CBUniquePtr<IThreadContext> &&threadContextRef, ThreadPriority priority, const StringView &threadName);
	RKIT_NODISCARD RKIT_CORELIB_API CBUniquePtr<IMutex> CreateMutex(ICallbackMemAllocator &memAlloc);
	RKIT_NODISCARD RKIT_CORELIB_API CBUniquePtr<IEvent> CreateEvent(ICallbackMemAllocator &memAlloc, bool autoReset, bool startSignaled);

	RKIT_NODISCARD RKIT_CORELIB_API IAssertHandler *GetDefaultAssertHandler();
}

namespace rkit::io
{
	RKIT_NODISCARD RKIT_CORELIB_API CBUniquePtr<IMutexProtectedReadStream> CreateMutexProtectedReadStream(ICallbackMemAllocator &memAlloc, CBUniquePtr<ISeekableReadStream> stream);
	RKIT_NODISCARD RKIT_CORELIB_API CBUniquePtr<IMutexProtectedWriteStream> CreateMutexProtectedWriteStream(ICallbackMemAllocator &memAlloc, CBUniquePtr<ISeekableReadWriteStream> stream);
	RKIT_NODISCARD RKIT_CORELIB_API CBUniquePtr<IMutexProtectedReadWriteStream> CreateMutexProtectedReadWriteStream(ICallbackMemAllocator &memAlloc, CBUniquePtr<ISeekableReadWriteStream> stream);
	RKIT_NODISCARD RKIT_CORELIB_API CBUniquePtr<ISeekableReadStream> CreateRangeLimitedReadStream(ICallbackMemAllocator &memAlloc, CBUniquePtr<ISeekableReadStream> stream, FilePos_t startPos, FilePos_t length);
	RKIT_NODISCARD RKIT_CORELIB_API CBUniquePtr<ISeekableReadStream> CreateMemoryReadStream(ICallbackMemAllocator &memAlloc, rkit::Span<const uint8_t> contents);
	RKIT_NODISCARD RKIT_CORELIB_API CBUniquePtr<ISeekableReadWriteStream> CreateMemoryReadWriteStream(ICallbackMemAllocator &memAlloc, rkit::Span<uint8_t> contents);
}

namespace rkit::text::formatters
{
	RKIT_CORELIB_API void FormatSizedUtf8String(IFormatStringWriter<Utf8Char_t> &writer, const Utf8Char_t *strChars, size_t numStrChars, const FormatParameter<Utf8Char_t> *formatParameters, size_t numFormatParameters);
	RKIT_CORELIB_API void FormatSignedInt(IFormatStringWriter<Utf8Char_t> &writer, intmax_t value);
	RKIT_CORELIB_API void FormatUnsignedInt(IFormatStringWriter<Utf8Char_t> &writer, uintmax_t value);
	RKIT_CORELIB_API void FormatFloat(IFormatStringWriter<Utf8Char_t> &writer, float f);
	RKIT_CORELIB_API void FormatDouble(IFormatStringWriter<Utf8Char_t> &writer, double f);
	RKIT_CORELIB_API void FormatUtf8String(IFormatStringWriter<Utf8Char_t> &writer, const Utf8Char_t *str);
	RKIT_CORELIB_API void FormatCString(IFormatStringWriter<char> &writer, const char *str);
}

namespace rkit::text
{
	enum class UnknownCharBehavior
	{
		kSkipInvalid,
		kReplaceInvalid,
		kFail,
	};

	RKIT_CORELIB_API uint32_t GetDefaultUnknownCharForEncoding(CharacterEncoding outEncoding);

	// Converts or measures output space for encoded characters
	// If outputChars is nullptr, then this outputs no characters, but can be used to measure required output capacity.
	// In such a scenario, outMaxChars still needs to be set.
	// If decode fails, the function returns 0.
	// If conversion succeeds, then the function returns the number of consumed characters.
	//
	// If decode fails, then the output contents are undefined.
	// The output and input buffers must not overlap.
	RKIT_NODISCARD RKIT_CORELIB_API size_t ConvertText(void *outputChars, CharacterEncoding outEncoding, size_t outMaxChars, size_t &outCharsEmitted,
		const void *inputChars, CharacterEncoding inEncoding, size_t inCharCount, UnknownCharBehavior unknownCharBehavior, uint32_t unknownReplacementChar, bool inputMayBeInvalid);

	RKIT_CORELIB_API void FormatUtf8String(IFormatStringWriter<Utf8Char_t> &writer, const Utf8Char_t *fmtChars, size_t numFmtChars, const FormatParameter<Utf8Char_t> *fmtParameters, size_t numFmtParameters);
	RKIT_CORELIB_API void FormatByteString(IFormatStringWriter<uint8_t> &writer, const uint8_t *fmtChars, size_t numFmtChars, const FormatParameter<uint8_t> *fmtParameters, size_t numFmtParameters);
}


namespace rkit::utils
{
	RKIT_NODISCARD RKIT_CORELIB_API bool CharsToFloat(float &f, const uint8_t *chars, size_t &inOutLen);
	RKIT_NODISCARD RKIT_CORELIB_API bool CharsToDouble(double &f, const uint8_t *chars, size_t &inOutLen);
	RKIT_NODISCARD RKIT_CORELIB_API bool WCharsToFloat(float &f, const wchar_t *chars, size_t &inOutLen);
	RKIT_NODISCARD RKIT_CORELIB_API bool WCharsToDouble(double &f, const wchar_t *chars, size_t &inOutLen);

	RKIT_NODISCARD RKIT_CORELIB_API bool CharsToFloatDynamic(float &f, void *state, bool (*getOneCharCb)(void *state, int32_t &outChar), void (*unGetCharCb)(void *state));
	RKIT_NODISCARD RKIT_CORELIB_API bool CharsToDoubleDynamic(double &f, void *state, bool (*getOneCharCb)(void *state, int32_t &outChar), void (*unGetCharCb)(void *state));

	RKIT_NODISCARD RKIT_CORELIB_API bool CharsToUInt64(uint64_t &i, uint8_t radix, const uint8_t *chars, size_t &inOutLen);
	RKIT_NODISCARD RKIT_CORELIB_API bool CharsToInt64(int64_t &i, uint8_t radix, const uint8_t *chars, size_t &inOutLen);

	RKIT_NODISCARD RKIT_CORELIB_API bool CharsToInt64Dynamic(int64_t &i, uint8_t radix, void *state, bool (*getOneCharCb)(void *state, int32_t &outChar), void (*unGetCharCb)(void *state));
	RKIT_NODISCARD RKIT_CORELIB_API bool CharsToUInt64Dynamic(uint64_t &i, uint8_t radix, void *state, bool (*getOneCharCb)(void *state, int32_t &outChar), void (*unGetCharCb)(void *state));

	RKIT_NODISCARD RKIT_CORELIB_API ::rkit::HashValue_t ComputeHash(::rkit::HashValue_t baseHash, const void *data, size_t size);

	RKIT_NODISCARD RKIT_CORELIB_API CBUniquePtr<ICoroThread> CreateCoroThread(ICallbackMemAllocator &alloc, size_t stackSize, rkit::coro::CoroThreadStackOverflowCallback_t stackOverflowCB
#if !!RKIT_ENABLE_ASSERTS
		, nullptr_t assertHandler
#else
		, IAssertHandler *assertHandler
#endif
	);

	RKIT_NODISCARD RKIT_CORELIB_API CoroThreadBlocker CreateFutureBlocker(const FutureBase &future);
	RKIT_NODISCARD RKIT_CORELIB_API CoroThreadBlocker CreateNotActuallyBlockedBlocker();
}

#pragma once

#include "CoreDefs.h"

#include <type_traits>
#include <cstdint>
#include <cstddef>

namespace rkit
{
	enum class CharacterEncoding : uint8_t;
	typedef uint64_t FilePos_t;
	typedef int64_t FileOffset_t;

	template<class T>
	class Optional;

	class CallbackDeleter;
	struct CallbackDeleterMemPtr;
	class DefaultDeleter;
	class DefaultMemAllocator;
	struct ICallbackMemAllocator;

	template<class T, class TDeleter = DefaultDeleter>
	class UniquePtr;

	template<class T>
	using CBUniquePtr = UniquePtr<T, CallbackDeleter>;

	template<class TChars, CharacterEncoding TEncoding>
	class BaseStringView;

	template<class TChars, CharacterEncoding TEncoding, size_t TStaticSize>
	class BaseString;

	template<class TChar>
	class BaseStringConstructionBuffer;

	template<class TChar>
	struct FormatParameter;

	template<class T>
	class Span;

	template<class T>
	struct ISpan;

	template<class T, class TUserdata = void*, class TUserdataParam =
		std::conditional_t<
			std::is_pointer_v<TUserdata> || std::is_arithmetic_v<TUserdata> || std::is_enum_v<TUserdata>,
			TUserdata,
			const TUserdata &
		>
	>
	class CallbackSpan;

	template<class T>
	class SpanIterator;

	struct IBaseStream;
	struct ISeekableStream;
	struct IReadStream;
	struct IWriteStream;
	struct IReadWriteStream;
	struct ISeekableReadStream;
	struct ISeekableWriteStream;
	struct ISeekableReadWriteStream;
	struct IMutexProtectedReadStream;
	struct IMutexProtectedWriteStream;
	struct IMutexProtectedReadWriteStream;

	template<class TChar>
	struct IFormatStringWriter;

	struct IEvent;
	struct IMutex;
	struct IThread;
	struct IThreadContext;
	enum class ThreadPriority;
	class UniqueThreadRef;

	template<class TImpl>
	class Opaque;

	template<class T>
	class OpaqueImplementation;

	class OpaqueConstructor;

	class RefCounted;
	class RefCountedTracker;
	class WeakRefTracker;
	template<class T>
	class RCPtr;

	struct IAssertHandler;
	class ExceptionHandle;

	class FutureBase;
	template<class T>
	class Future;

	template<class T>
	class Vector;

	template<class T, size_t TSize>
	class StaticArray;

	template<class... TTypes>
	class Tuple;

	template<class TFirst, class TSecond>
	class Pair;
}

namespace rkit::endian
{
	template<class T>
	class BigEndianHelper;

	template<class T>
	class LittleEndianHelper;

	template<class THelper>
	struct SwappableNumber;

	typedef SwappableNumber<BigEndianHelper<uint64_t> > BigUInt64_t;
	typedef SwappableNumber<BigEndianHelper<int64_t> > BigInt64_t;
	typedef SwappableNumber<BigEndianHelper<uint32_t> > BigUInt32_t;
	typedef SwappableNumber<BigEndianHelper<int32_t> > BigInt32_t;
	typedef SwappableNumber<BigEndianHelper<uint16_t> > BigUInt16_t;
	typedef SwappableNumber<BigEndianHelper<int16_t> > BigInt16_t;
	typedef SwappableNumber<BigEndianHelper<double> > BigFloat64_t;
	typedef SwappableNumber<BigEndianHelper<float> > BigFloat32_t;

	typedef SwappableNumber<LittleEndianHelper<uint64_t> > LittleUInt64_t;
	typedef SwappableNumber<LittleEndianHelper<int64_t> > LittleInt64_t;
	typedef SwappableNumber<LittleEndianHelper<uint32_t> > LittleUInt32_t;
	typedef SwappableNumber<LittleEndianHelper<int32_t> > LittleInt32_t;
	typedef SwappableNumber<LittleEndianHelper<uint16_t> > LittleUInt16_t;
	typedef SwappableNumber<LittleEndianHelper<int16_t> > LittleInt16_t;
	typedef SwappableNumber<LittleEndianHelper<double> > LittleFloat64_t;
	typedef SwappableNumber<LittleEndianHelper<float> > LittleFloat32_t;
}

namespace rkit::coro
{
	template<class TReturnType>
	class Coroutine;

	struct CoroFinalizer;

	typedef void (*CoroThreadStackOverflowCallback_t)();
}

namespace rkit::coro::priv
{
	template<class TReturnType>
	class Promise;
}

namespace rkit
{
	struct ICoroThread;

	using VoidCoroutine = rkit::coro::Coroutine<void>;

	struct CoroThreadResumer;
	struct CoroThreadBlocker;
	class CoroThreadBlockerAwaiter;

	enum class CoroThreadState
	{
		kInactive,
		kSuspended,
		kBlocked,
	};
}

namespace rkit::math
{
	template<class TComponent, size_t TSize>
	class Vec;

	typedef Vec<float, 2> Vec2;
	typedef Vec<float, 3> Vec3;
	typedef Vec<float, 4> Vec4;

	typedef Vec<double, 2> DVec2;
	typedef Vec<double, 3> DVec3;
	typedef Vec<double, 4> DVec4;
}


#include "CharacterEncoding.h"

namespace rkit
{
	static constexpr size_t kStringDefaultStaticSize = 16;


	typedef BaseStringView<char, CharacterEncoding::kASCII> AsciiStringView;
	typedef BaseString<char, CharacterEncoding::kASCII, kStringDefaultStaticSize> AsciiString;
	typedef BaseStringConstructionBuffer<char> AsciiStringConstructionBuffer;

	typedef BaseStringView<Utf8Char_t, CharacterEncoding::kUTF8> StringView;
	typedef BaseString<Utf8Char_t, CharacterEncoding::kUTF8, kStringDefaultStaticSize> String;
	typedef BaseStringConstructionBuffer<Utf8Char_t> StringConstructionBuffer;

	typedef BaseStringView<uint8_t, CharacterEncoding::kByte> ByteStringView;
	typedef BaseString<uint8_t, CharacterEncoding::kByte, kStringDefaultStaticSize> ByteString;
	typedef BaseStringConstructionBuffer<uint8_t> ByteStringConstructionBuffer;

	typedef BaseStringView<Utf16Char_t, CharacterEncoding::kUTF16> Utf16StringView;
	typedef BaseString<Utf16Char_t, CharacterEncoding::kUTF16, kStringDefaultStaticSize> Utf16String;
	typedef BaseStringConstructionBuffer<Utf16Char_t> Utf16StringConstructionBuffer;

	template<class TChar>
	using FormatParameterList = Span<const FormatParameter<TChar>>;

	template<class T>
	using ConstSpan = Span<const T>;
}

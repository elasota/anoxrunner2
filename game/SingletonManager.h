#pragma once

#include <rkit/Core/CoreProtos.h>
#include <rkit/Core/UniquePtr.h>

namespace rgame
{
	class SingletonManager;
	template<class T>
	class RegisteredSingleton;

	struct IRegisteredSingleton
	{
		virtual ~IRegisteredSingleton() {}

		virtual void RegisterDependencies() {}
		virtual void Initialize() {}

	private:
		friend class SingletonManager;
		template<class T>
		friend class RegisteredSingleton;

		rkit::UniquePtr<IRegisteredSingleton> m_nextSingleton;
	};

	template<class T>
	class RegisteredSingleton : public IRegisteredSingleton
	{
	public:
		static rkit::UniquePtr<T> Create();
		static void Register();

		static T &GetInstance();

	private:
		friend class SingletonManager;

		static rkit::UniquePtr<IRegisteredSingleton> ms_unregisteredInstance;
		static T *ms_instance;
	};

	class SingletonManager
	{
	public:
		void RegisterSingleton(rkit::UniquePtr<IRegisteredSingleton> singleton);

		void Shutdown();

	private:
		template<class T>
		friend class RegisteredSingleton;

		static rkit::UniquePtr<IRegisteredSingleton> ms_firstSingleton;
	};
}

#include <rkit/Core/NewDelete.h>
#include <rkit/Core/RKitAssert.h>

namespace rgame
{
	template<class T>
	void RegisteredSingleton<T>::Register()
	{
		static_assert(std::is_base_of_v<RegisteredSingleton<T>, T>, "Singleton base is the wrong type");

		IRegisteredSingleton *registeredSingleton = RegisteredSingleton<T>::ms_unregisteredInstance.Get();
		if (registeredSingleton)
			return;

		if (RegisteredSingleton<T>::ms_instance != nullptr)
			return;

		RegisteredSingleton<T>::ms_unregisteredInstance = T::Create();
		registeredSingleton = RegisteredSingleton<T>::ms_unregisteredInstance.Get();

		registeredSingleton->RegisterDependencies();

		registeredSingleton->m_nextSingleton = std::move(SingletonManager::ms_firstSingleton);
		SingletonManager::ms_firstSingleton = std::move(RegisteredSingleton<T>::ms_unregisteredInstance);

		RegisteredSingleton<T>::ms_instance = static_cast<T *>(registeredSingleton);

		registeredSingleton->Initialize();
	}

	template<class T>
	T &RegisteredSingleton<T>::GetInstance()
	{
		RKIT_ASSERT(ms_instance != nullptr);
		return *ms_instance;
	}

	template<class T>
	rkit::UniquePtr<IRegisteredSingleton> RegisteredSingleton<T>::ms_unregisteredInstance;

	template<class T>
	T *RegisteredSingleton<T>::ms_instance;
}

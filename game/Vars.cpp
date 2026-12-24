#include "Vars.h"

#include "Console.h"

#include <rkit/Core/HashTable.h>

namespace rgame
{
	class CVarImpl final : public rkit::OpaqueImplementation<CVar>
	{
	private:
	};

	class VarsManagerImpl final : public rkit::OpaqueImplementation<VarsManager>
	{
	public:
		void RegisterVar(rkit::ByteStringView name);
		CVar *FindVar(rkit::ByteStringView name) const;

	private:
		rkit::HashMap<CIString, rkit::UniquePtr<CVar>> m_vars;
	};

	void VarsManagerImpl::RegisterVar(rkit::ByteStringView name)
	{
		m_vars.Set(CIString(name), rkit::New<CVar>());
	}

	CVar *VarsManagerImpl::FindVar(rkit::ByteStringView name) const
	{
		rkit::HashMap<CIString, rkit::UniquePtr<CVar>>::ConstIterator_t it = m_vars.Find(CIStringView(name));
		if (it == m_vars.end())
			return nullptr;
		else
			return it.Value().Get();
	}


	void VarsManager::RegisterDependencies()
	{
		Console::Register();
	}

	void VarsManager::Initialize()
	{
	}

	void VarsManager::RegisterVar(rkit::ByteStringView name)
	{
		Impl().RegisterVar(name);
	}

	CVar *VarsManager::FindVar(rkit::ByteStringView name)
	{
		return Impl().FindVar(name);
	}

	rkit::UniquePtr<VarsManager> VarsManager::Create()
	{
		return rkit::New<VarsManager>();
	}
}

RKIT_OPAQUE_IMPLEMENT_DESTRUCTOR(rgame::VarsManagerImpl)
RKIT_OPAQUE_IMPLEMENT_DESTRUCTOR(rgame::CVarImpl)

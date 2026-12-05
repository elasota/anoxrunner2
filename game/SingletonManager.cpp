#include "SingletonManager.h"

namespace rgame
{
	rkit::UniquePtr<IRegisteredSingleton> SingletonManager::ms_firstSingleton;
}

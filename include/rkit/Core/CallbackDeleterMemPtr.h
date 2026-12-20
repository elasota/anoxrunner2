#pragma once

namespace rkit
{
	struct CallbackDeleterMemPtr
	{
		typedef void (*DeleteMemCallback_t)(void *mem);

		void *m_mem = nullptr;
		DeleteMemCallback_t m_cb = nullptr;
	};
}

#include "AsyncFileLoader.h"

#include <rkit/Core/Event.h>
#include <rkit/Core/Future.h>
#include <rkit/Core/HashTable.h>
#include <rkit/Core/Mutex.h>
#include <rkit/Core/MutexLock.h>
#include <rkit/Core/String.h>
#include <rkit/Core/Thread.h>
#include <rkit/Core/ThreadPriority.h>
#include <rkit/Core/Vector.h>
#include <rkit/Core/RefCounted.h>

#include "CIString.h"
#include "FileBlob.h"
#include "FileSystem.h"
#include "Log.h"

namespace rgame
{
	class AsyncFileLoaderThreadContext final : public rkit::IThreadContext
	{
	public:
		struct LoadTask
		{
			CIString m_path;
			rkit::RCPtr<rkit::FutureContainer<rkit::RCPtr<FileBlob>>> m_contents;
		};

		explicit AsyncFileLoaderThreadContext(rkit::IEvent &wakeEvent, rkit::IMutex &tasksMutex);

		void Run() override;

		void AddTask(LoadTask task);

		void SetTerminating();

	private:
		rkit::IEvent &m_wakeEvent;
		rkit::IMutex &m_tasksMutex;
		rkit::Vector<LoadTask> m_tasks;

		bool m_terminating = false;
	};

	class AsyncFileLoaderImpl final : public rkit::OpaqueImplementation<AsyncFileLoader>
	{
	public:
		friend class AsyncFileLoader;

		AsyncFileLoaderImpl();
		~AsyncFileLoaderImpl();

	private:
		AsyncFileLoaderThreadContext *m_context = nullptr;;
		rkit::CBUniquePtr<rkit::IEvent> m_wakeEvent;
		rkit::CBUniquePtr<rkit::IMutex> m_tasksMutex;
		rkit::UniqueThreadRef m_thread;
	};

	AsyncFileLoaderThreadContext::AsyncFileLoaderThreadContext(rkit::IEvent &wakeEvent, rkit::IMutex &tasksMutex)
		: m_wakeEvent(wakeEvent)
		, m_tasksMutex(tasksMutex)
	{
	}

	void AsyncFileLoaderThreadContext::Run()
	{
		for (;;)
		{
			m_wakeEvent.Wait();

			rkit::Vector<LoadTask> loadTasks;

			{
				rkit::MutexLock lock(m_tasksMutex);
				if (m_terminating)
					return;

				loadTasks = std::move(m_tasks);
			}

			for (LoadTask &loadTask : loadTasks)
			{
				rkit::CBUniquePtr<rkit::ISeekableReadStream> stream = IFileSystem::GetInstance().OpenFileRead(loadTask.m_path);
				if (!stream.IsValid())
					loadTask.m_contents->Fail();
				else
				{
					rkit::FilePos_t fileSize = stream->GetSize();
					if (fileSize > std::numeric_limits<size_t>::max())
						loadTask.m_contents->Fail();
					else
					{
						rkit::Vector<uint8_t> contents;
						contents.Resize(static_cast<size_t>(fileSize));

						if (!stream->ReadAllSpan(contents.ToSpan()))
							loadTask.m_contents->Fail();
						else
						{
							rkit::RCPtr<FileBlob> blob = rkit::NewRC<FileBlob>(std::move(contents));
							loadTask.m_contents->Complete(std::move(blob));
						}
					}
				}
			}
		}
	}

	void AsyncFileLoaderThreadContext::AddTask(LoadTask task)
	{
		rkit::MutexLock lock(m_tasksMutex);
		m_tasks.Append(std::move(task));
	}

	void AsyncFileLoaderThreadContext::SetTerminating()
	{
		rkit::MutexLock lock(m_tasksMutex);
		m_terminating = true;
	}

	AsyncFileLoaderImpl::AsyncFileLoaderImpl()
	{
		m_wakeEvent = rkit::CreateEvent(rkit::DefaultMemAllocator::GetCBInstance(), true, false);
		m_tasksMutex = rkit::CreateMutex(rkit::DefaultMemAllocator::GetCBInstance());

		rkit::UniquePtr<AsyncFileLoaderThreadContext> context = rkit::New<AsyncFileLoaderThreadContext>(*m_wakeEvent, *m_tasksMutex);
		m_context = context.Get();

		m_thread = rkit::CreateThreadWithPriority(rkit::DefaultMemAllocator::GetCBInstance(),
			std::move(context), rkit::ThreadPriority::kNormal, u8"AsyncFileLoader");
	}

	AsyncFileLoaderImpl::~AsyncFileLoaderImpl()
	{
		if (m_thread.IsValid())
		{
			m_context->SetTerminating();
			m_wakeEvent->Signal();
		}
	}

	rkit::Future<rkit::RCPtr<FileBlob>> AsyncFileLoader::LoadEntireFileInternal(rkit::ByteStringView path) const
	{
		rkit::RCPtr<rkit::FutureContainer<rkit::RCPtr<FileBlob>>> futureContainer;
		futureContainer = rkit::NewRC<rkit::FutureContainer<rkit::RCPtr<FileBlob>>>();

		AsyncFileLoaderThreadContext::LoadTask loadTask;
		loadTask.m_path = path;
		loadTask.m_contents = futureContainer;

		Impl().m_context->AddTask(std::move(loadTask));
		Impl().m_wakeEvent->Signal();

		return rkit::Future<rkit::RCPtr<FileBlob>>(std::move(futureContainer));
	}

	rkit::UniquePtr<AsyncFileLoader> AsyncFileLoader::Create()
	{
		return rkit::New<AsyncFileLoader>();
	}
}

RKIT_OPAQUE_IMPLEMENT_DESTRUCTOR(rgame::AsyncFileLoaderImpl)

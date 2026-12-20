#include "GraphicsSubsystem.h"

#include <rkit/Core/NewDelete.h>

#include "Error.h"

#include <SDL3/SDL.h>

namespace rgame
{
	class GraphicsSubsystem_SDL : public IGraphicsSubsystem
	{
	public:
		~GraphicsSubsystem_SDL();

		void CreateWindow() override;
		void Initialize() override;

	private:
		SDL_Window *m_window = nullptr;
		SDL_Renderer *m_renderer = nullptr;
	};

	GraphicsSubsystem_SDL::~GraphicsSubsystem_SDL()
	{
		if (m_renderer)
			SDL_DestroyRenderer(m_renderer);
		if (m_window)
			SDL_DestroyWindow(m_window);
	}

	void GraphicsSubsystem_SDL::Initialize()
	{
	}

	void GraphicsSubsystem_SDL::CreateWindow()
	{
		SDL_WindowFlags flags = 0;
		flags |= SDL_WINDOW_RESIZABLE;

		SDL_SetHint(SDL_HINT_RENDER_DRIVER, "gpu");

		if (!SDL_CreateWindowAndRenderer("Game window", 640, 480, flags, &m_window, &m_renderer))
			FatalError(u8"Failed to create game window");
	}

	rkit::UniquePtr<IGraphicsSubsystem> IGraphicsSubsystem::Create()
	{
		return rkit::New<GraphicsSubsystem_SDL>();
	}
}

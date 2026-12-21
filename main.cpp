#include <windows.h>
#include <stdlib.h>
#include <stdio.h>
#include <time.h>
#include <memory.h>
#include <ctime>

#include <SDL.h>
//#include <SDL_image.h>
#include <SDL_timer.h>
#include <functional>

#include "predef.h"
#include "math.h"
#include "renderer.h"
#include "asciiraster.h"

#pragma comment (lib,"SDL2.lib")
#pragma comment (lib,"SDL2main.lib")

const int SCREEN_FPS = 60;
const int SCREEN_TICKS_PER_FRAME = 1000 / SCREEN_FPS;

class LTimer
{
public:
	LTimer();

	void start();
	void stop();
	void pause();
	void unpause();

	Uint32 getTicks();

	bool isStarted();
	bool isPaused();

private:
	Uint32 mStartTicks;
	Uint32 mPausedTicks;
	bool mPaused;
	bool mStarted;
};

LTimer::LTimer()
{
	mStartTicks = 0;
	mPausedTicks = 0;

	mPaused = false;
	mStarted = false;
}

void LTimer::start()
{
	mStarted = true;
	mPaused = false;
	mStartTicks = SDL_GetTicks();
	mPausedTicks = 0;
}

void LTimer::stop()
{
	mStarted = false;
	mPaused = false;
	mStartTicks = 0;
	mPausedTicks = 0;
}

void LTimer::pause()
{
	if (mStarted && !mPaused)
	{
		mPaused = true;
		mPausedTicks = SDL_GetTicks() - mStartTicks;
		mStartTicks = 0;
	}
}

void LTimer::unpause()
{
	if (mStarted && mPaused)
	{
		mPaused = false;
		mStartTicks = SDL_GetTicks() - mPausedTicks;
		mPausedTicks = 0;
	}
}

Uint32 LTimer::getTicks()
{
	Uint32 time = 0;
	if (mStarted)
	{
		if (mPaused)
		{
			time = mPausedTicks;
		}
		else
		{
			time = SDL_GetTicks() - mStartTicks;
		}
	}

	return time;
}

bool LTimer::isStarted()
{
	return mStarted;
}

bool LTimer::isPaused()
{
	return mPaused && mStarted;
}

////////////////////////////////////////////////////////////////////////

#ifdef ASCII_RENDER_ONLY

int main(int argc, char* argv[])
{
#ifdef ASCII_FORCE_CONHOST
	if (AsciiRaster::relaunchInConhost())
		return 0;
#endif

	Renderer renderer;
	renderer.init();

	AsciiRaster ascii;
	ascii.init();

	while (1) 
	{
		renderer.clearscreen();
		renderer.render();

		ascii.render(renderer.getscreenbuffer());
	}

	return 0;
}

#else

int main(int argc, char* argv[])
{
#if defined(ASCII_RENDER) && defined(ASCII_FORCE_CONHOST)
	if (AsciiRaster::relaunchInConhost())
		return 0;
#endif

	srand((unsigned)time(NULL));

	SDL_Init(SDL_INIT_VIDEO);

	SDL_Window* window = SDL_CreateWindow(AppName,
		300,300,
		//SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
		SCREEN_XSIZE, SCREEN_YSIZE, 0);
		//SDL_WINDOW_RESIZABLE);

	SDL_Renderer* sdl_renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_ACCELERATED);

	SDL_RenderSetLogicalSize(sdl_renderer, SCREEN_XSIZE, SCREEN_YSIZE);
	SDL_RenderSetIntegerScale(sdl_renderer, SDL_TRUE);

	SDL_Texture* screen_texture = SDL_CreateTexture(sdl_renderer,
		SDL_PIXELFORMAT_RGBA8888, SDL_TEXTUREACCESS_STREAMING,
		SCREEN_XSIZE, SCREEN_YSIZE);

	LTimer capTimer;

	////////////////////////////////////////////////////////////////////////

	Renderer renderer;
	renderer.init();

#ifdef ASCII_RENDER
	AsciiRaster ascii;
	ascii.init();
#endif

	while (1)
	{
		capTimer.start();

		SDL_Event event;
		while (SDL_PollEvent(&event))
		{
			if (event.type == SDL_QUIT) exit(0);

			switch (event.type) 
			{
				case SDL_KEYDOWN:
					switch (event.key.keysym.sym) 
					{
					case SDLK_UP:

						break;

					case SDLK_DOWN:
						break;

					case SDLK_LEFT:
						break;

					case SDLK_RIGHT:
						break;

					case SDLK_SPACE:
						break;

					default:
						break;
					}
					break;

				case SDL_KEYUP:
					renderer.toggle();
					break;

				default:
					break;
			}
		}

		renderer.clearscreen();
		renderer.render();

		SDL_RenderClear(sdl_renderer);
		SDL_UpdateTexture(screen_texture, NULL, renderer.getscreenbuffer(), SCREEN_XSIZE * 4);
		SDL_RenderCopy(sdl_renderer, screen_texture, NULL, NULL);
		SDL_RenderPresent(sdl_renderer);

#ifdef ASCII_RENDER
		ascii.render(renderer.getscreenbuffer());
#endif
		int frameTicks = capTimer.getTicks();
		if (frameTicks < SCREEN_TICKS_PER_FRAME)
		{
			SDL_Delay(SCREEN_TICKS_PER_FRAME - frameTicks);
		}
	}

	return 0;
}

#endif
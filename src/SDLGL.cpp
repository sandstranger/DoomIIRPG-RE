
#include <atomic>
#include <stdexcept>

#include "SDLGL.h"
#include "GLAstc.h"
#include "App.h"
#if ANDROID
#include "AngleShaderCache.h"
#include "SwappyController.h"
#include "CAppContainer.h"

static std::atomic<bool> g_useGLES2_0(false);	// (set on the java side's thread)
#endif

SDLResVidModes sdlResVideoModes[18] = {
	{480, 320},
	{640, 480},
	{720, 400},
	{720, 480},
	{720, 576},
	{800, 600},
	{832, 624},
	{960, 640},
	{1024, 768},
	{1152, 864},
	{1152, 872},
	{1280, 720},
	{1280, 800},
	{1280, 1024},
	{1440, 900},
	{1600, 1000},
	{1680, 1050},
	{1920, 1080}
};

SDLGL::SDLGL() {
	initialized = false;
}

SDLGL::~SDLGL() {
	this->shutdown();
}

void SDLGL::shutdown() {
		if (initialized) {
			if (this->window) {
				SDL_SetWindowFullscreen(this->window, 0);
			}
			SDL_GL_DeleteContext(glcontext);
			SDL_DestroyWindow(window);
			SDL_Quit();
			this->glcontext = nullptr;
			this->window = nullptr;
			this->initialized = false;
		}
}

#ifdef ANDROID
extern "C" {
__attribute__((used)) __attribute__((visibility("default")))
void setUseGLES2_0State(const int useGLES2_0) {   // (an int: JNA passes a java 'boolean' as a 32 bit int)
    g_useGLES2_0 = (useGLES2_0 != 0);
}
}

static int SDLCALL AndroidLifeCycleEventFilter(void*, SDL_Event* event)
{
	CAppContainer *appContainer = CAppContainer::getInstance();
	if (appContainer == nullptr){
		return 1;
	}
	switch (event->type)
	{
		case SDL_APP_WILLENTERBACKGROUND:
			appContainer->suspendOpenAL();
			break;
		case SDL_APP_DIDENTERFOREGROUND:
			appContainer->resumeOpenAL();
			break;
	}
	return 1;
}
#endif

bool SDLGL::Initialize() {
	Uint32 flags;

	if (!this->initialized) {

        SDL_SetHint(SDL_HINT_NO_SIGNAL_HANDLERS, "1");
		if (SDL_Init(SDL_INIT_EVERYTHING) < 0) {
			printf("Could not initialize SDL: %s", SDL_GetError());
		}
#ifdef ANDROID
		SDL_AddEventWatch(AndroidLifeCycleEventFilter, nullptr);
#endif
		flags = SDL_WINDOW_OPENGL | SDL_WINDOW_SHOWN /* | SDL_WINDOW_RESIZABLE*/;
		// Set the highdpi flags - this makes a big difference on Macs with
		// retina displays, especially when using small window sizes.
		flags |= SDL_WINDOW_ALLOW_HIGHDPI;

		this->oldResolutionIndex = -1;
		this->resolutionIndex = 0;
		this->winVidWidth = sdlResVideoModes[this->resolutionIndex].width;//Applet::IOS_WIDTH*2;
		this->winVidHeight = sdlResVideoModes[this->resolutionIndex].height;//Applet::IOS_HEIGHT*2;

		//this->winVidWidth = 1440;
		//this->winVidHeight = 900;

#ifdef ANDROID
        flags |= SDL_WINDOW_FULLSCREEN_DESKTOP;

        SDL_Log(g_useGLES2_0 ? "Legacy OpenGL ES 2.0 is using for rendering" :
                "OpenGL ES 3.1 is using for rendering");
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, g_useGLES2_0 ? 2 : 3);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, g_useGLES2_0 ? 0 : 2);				
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_NO_ERROR, 1);
        // [TBDR] A window without depth and stencil buffers: nothing draws with them (the depth test is off
        // everywhere), and a tile GPU writes them out to memory every frame its work is flushed before the swap (Swappy's
        // fence). Here: Android picks the window's EGL config when it makes the window.
        SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 0);
        SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE, 0);

        SDL_DisplayMode displayMode;
        SDL_GetDesktopDisplayMode(0, &displayMode);

        this->window = SDL_CreateWindow("Doom II RPG By [GEC] Version 0.1", SDL_WINDOWPOS_UNDEFINED, SDL_WINDOWPOS_UNDEFINED, displayMode.w, displayMode.h, flags);
		if (!this->window) {
			printf("Could not set %dx%d video mode: %s", winVidWidth, winVidHeight, SDL_GetError());
		}
        SDL_SetWindowFullscreen(window, SDL_WINDOW_FULLSCREEN);
        SDL_SetWindowPosition(this->window, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);
        SDL_SetWindowBordered(this->window, SDL_FALSE);
        int winVidWidth, winVidHeight;
        SDL_GL_GetDrawableSize(this->window, &winVidWidth, &winVidHeight);
        this->updateWinVid(winVidWidth, winVidHeight);
#else
        this->window = SDL_CreateWindow("Doom II RPG By [GEC] Version 0.1", SDL_WINDOWPOS_UNDEFINED, SDL_WINDOWPOS_UNDEFINED, winVidWidth, winVidHeight, flags);
		if (!this->window) {
			printf("Could not set %dx%d video mode: %s", winVidWidth, winVidHeight, SDL_GetError());
		}
#endif
		this->vidWidth = Applet::IOS_WIDTH;
		this->vidHeight = Applet::IOS_HEIGHT;
		this->oldWindowMode = -1;
		this->windowMode = 0;
		this->oldVSync = false;
		this->vSync = true;

		//SDL_SetHint(SDL_HINT_RENDER_DRIVER, "opengles2");
		//SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "nearest");
		//SDL_SetHint(SDL_HINT_RENDER_VSYNC, "1");//sdlVideo.vSync ? "1" : "0");
		this->updateVideo();

		this->glcontext = SDL_GL_CreateContext(window);

#if ANDROID
		SDL_GL_MakeCurrent(window, this->glcontext );
		angle_blobcache_install("doom_2_rpg_re");
		if (!gladLoadGLLoader((GLADloadproc)SDL_GL_GetProcAddress)) {
			SDL_GL_DeleteContext(this->glcontext);
			SDL_DestroyWindow(window);
			SDL_Quit();
			return false;
		}
		// [ASTC] ASTC textures on the OpenGL ES 3.2 path (NG-GL4ES), when its driver decodes them (GLAstc.h)
		GLAstc::Init(g_useGLES2_0);
#endif

		// now you can make GL calls.
		glClearColor(0, 0, 0, 1);
		// the textures' pixels are packed tight (16 bit ones at widths of 1, 3, ...): at the default alignment of 4
		// GL read their rows padded, past the end of the buffers
		glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
		glClear(GL_COLOR_BUFFER_BIT);
#ifdef ANDROID
		if (!SwappySwapBuffers()) {
			SDL_GL_SwapWindow(this->window);
		}
#else
		SDL_GL_SwapWindow(this->window);
#endif
		// Check for joysticks
		SDL_SetHint(SDL_HINT_JOYSTICK_RAWINPUT, "0");
		this->initialized = true;
	}

	return this->initialized;
}


#include <stdarg.h> //va_list|va_start|va_end

void SDLGL::Error(const char* fmt, ...)
{
	char errMsg[256];
	va_list ap;
	va_start(ap, fmt);
#ifdef _WIN32
	vsprintf_s(errMsg, sizeof(errMsg), fmt, ap);
#else
	vsnprintf(errMsg, sizeof(errMsg), fmt, ap);
#endif
	va_end(ap);

	printf("%s", errMsg);

	const SDL_MessageBoxButtonData buttons[] = {
		{ /* .flags, .buttonid, .text */        0, 0, "Ok" },
	};
	const SDL_MessageBoxColorScheme colorScheme = {
		{ /* .colors (.r, .g, .b) */
			/* [SDL_MESSAGEBOX_COLOR_BACKGROUND] */
			{ 255,   0,   0 },
			/* [SDL_MESSAGEBOX_COLOR_TEXT] */
			{   0, 255,   0 },
			/* [SDL_MESSAGEBOX_COLOR_BUTTON_BORDER] */
			{ 255, 255,   0 },
			/* [SDL_MESSAGEBOX_COLOR_BUTTON_BACKGROUND] */
			{   0,   0, 255 },
			/* [SDL_MESSAGEBOX_COLOR_BUTTON_SELECTED] */
			{ 255,   0, 255 }
		}
	};
	const SDL_MessageBoxData messageboxdata = {
		SDL_MESSAGEBOX_ERROR, /* .flags */
		NULL, /* .window */
		"Doom II RPG Error", /* .title */
		errMsg, /* .message */
		SDL_arraysize(buttons), /* .numbuttons */
		buttons, /* .buttons */
		&colorScheme /* .colorScheme */
	};

	SDL_ShowMessageBox(&messageboxdata, NULL);
	//closeZipFile(&zipFile);
	//DoomRPG_FreeAppData(doomRpg);
	//SDL_CloseAudio();
	//SDL_Close();
	this->shutdown();	// (it destroyed itself here, then CAppContainer's exit-time destructor did again)
	exit(0);
}


void SDLGL::transformCoord2f(float* x, float* y) {
	int w, h;
	SDL_GL_GetDrawableSize(this->window, &w, &h);
	*x *= (float)w / (float)Applet::IOS_WIDTH;
	*y *= (float)h / (float)Applet::IOS_HEIGHT;
}

void SDLGL::centerMouse(int x, int y) {
	float X = (float)((Applet::IOS_WIDTH / 2) + x);
	float Y = (float)((Applet::IOS_HEIGHT / 2) + y);
	this->transformCoord2f(&X, &Y);
	SDL_WarpMouseInWindow(this->window, (int)X, (int)Y);
}

void SDLGL::updateWinVid(int w, int h) {
	this->winVidWidth = w;
	this->winVidHeight = h;
}

void SDLGL::updateVideo() {
	if (this->vSync != this->oldVSync) {
#ifdef ANDROID
		SDL_GL_SetSwapInterval(1);	// (Android: always 1, the app's frame pacing (Swappy) sets the rate; the menu's
									// vsync switch is the desktop's)
#else
		SDL_GL_SetSwapInterval(this->vSync ? SDL_TRUE : SDL_FALSE);
#endif
		this->oldVSync = this->vSync;
	}
#if !ANDROID
	if (this->windowMode != this->oldWindowMode) {
		SDL_SetWindowFullscreen(this->window, 0);
		SDL_SetWindowBordered(this->window, SDL_TRUE);

		if (this->windowMode == 1) {
			SDL_SetWindowBordered(this->window, SDL_FALSE);
		}
		else if (this->windowMode == 2) {
			SDL_SetWindowFullscreen(this->window, SDL_WINDOW_FULLSCREEN);
		}
		this->oldWindowMode = this->windowMode;
	}

	if (this->resolutionIndex != this->oldResolutionIndex) {
		SDL_SetWindowSize(this->window, sdlResVideoModes[this->resolutionIndex].width, sdlResVideoModes[this->resolutionIndex].height);
		SDL_SetWindowPosition(this->window, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);
		this->updateWinVid(sdlResVideoModes[this->resolutionIndex].width, sdlResVideoModes[this->resolutionIndex].height);
		this->oldResolutionIndex = this->resolutionIndex;
	}

	int winVidWidth, winVidHeight;
	SDL_GL_GetDrawableSize(this->window, &winVidWidth, &winVidHeight);
	this->updateWinVid(winVidWidth, winVidHeight);
#else
	// (nothing to change here, but restore() goes back to these: left at -1 the video menu read before its table, and the
	// config kept it)
	this->oldWindowMode = this->windowMode;
	this->oldResolutionIndex = this->resolutionIndex;
#endif
}

void SDLGL::restore() {
	if (this->vSync != this->oldVSync) {
		this->vSync = this->oldVSync;
	}

	if (this->windowMode != this->oldWindowMode) {
		this->windowMode = this->oldWindowMode;
	}

	if (this->resolutionIndex != this->oldResolutionIndex) {
		this->resolutionIndex = this->oldResolutionIndex;
	}
}
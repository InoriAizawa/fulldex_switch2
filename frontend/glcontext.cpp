// See glcontext.h.
#include "glcontext.h"
#include "frontend/glad/glad.h"
#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <thread>
#ifdef __APPLE__
#include <SDL.h>
#else
#include <SDL2/SDL.h>
#endif

#ifndef EGL_PLATFORM_SURFACELESS_MESA
#define EGL_PLATFORM_SURFACELESS_MESA 0x31DD
#endif

// Android: OpenGL ES 3.2 (there is no desktop OpenGL on a phone); elsewhere desktop OpenGL.
#ifdef __ANDROID__
static const EGLenum OurApi = EGL_OPENGL_ES_API;
static const EGLint OurRenderable = 0x0040; // EGL_OPENGL_ES3_BIT
#else
static const EGLenum OurApi = EGL_OPENGL_API;
static const EGLint OurRenderable = EGL_OPENGL_BIT;
#endif

// A context per thread. The DS-resolution 3D renderer creates one on the service
// (main) thread; the widescreen world's OpenGL worker creates another on its own
// thread. They must not share one EGL context: a context can be current on one
// thread at a time, and the worker keeps its context current for its lifetime.
struct GLThreadState
{
    EGLDisplay Display = EGL_NO_DISPLAY;
    EGLContext Context = EGL_NO_CONTEXT;
    EGLSurface Surface = EGL_NO_SURFACE;
    EGLDisplay PrevDisplay = EGL_NO_DISPLAY;
    EGLSurface PrevDraw = EGL_NO_SURFACE, PrevRead = EGL_NO_SURFACE;
    EGLContext PrevContext = EGL_NO_CONTEXT;
    EGLenum PrevApi = EGL_OPENGL_ES_API;
    bool Created = false;
};
#ifdef __SWITCH2__
static thread_local GLThreadState Tls;
#else
static GLThreadState Tls;
#endif

static SDL_Window* SdlWindow = nullptr;
static SDL_GLContext SdlContext = nullptr;
#ifdef __SWITCH2__
static std::thread::id SdlThreadId;

// The first SsrCreateGLContext loads the OpenGL entry points; later ones on other
// threads reuse them. (The same Mesa dispatch serves every context.)
static std::mutex GladMutex;
static bool GladLoaded = false;
// Serialises display/config/context creation. Each thread still makes its own
// context current after this returns.
static std::mutex CreateMutex;
#endif

void* SsrGLGetProc(const char* name)
{
    return (void*)eglGetProcAddress(name);
}

void SsrSetSdlContext(void* window, void* context)
{
    SdlWindow = static_cast<SDL_Window*>(window);
    SdlContext = static_cast<SDL_GLContext>(context);
#ifdef __SWITCH2__
    SdlThreadId = std::this_thread::get_id();
#endif
}

static void SavePrevious()
{
    Tls.PrevApi = eglQueryAPI();
    Tls.PrevDisplay = eglGetCurrentDisplay();
    Tls.PrevDraw = eglGetCurrentSurface(EGL_DRAW);
    Tls.PrevRead = eglGetCurrentSurface(EGL_READ);
    Tls.PrevContext = eglGetCurrentContext();
}

void SsrEnterGLContext()
{
    SavePrevious();
    eglBindAPI(OurApi);
    eglMakeCurrent(Tls.Display, Tls.Surface, Tls.Surface, Tls.Context);
}

void SsrLeaveGLContext()
{
    // A rejected context has no GL entry points yet. Leave still restores the API/context
    // captured before creation, so the software renderer can take over safely.
    if (Tls.Context != EGL_NO_CONTEXT && eglGetCurrentContext() == Tls.Context)
    {
        if (glad_glFlush) glFlush();
        eglMakeCurrent(Tls.Display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
    }
    // Only the thread that owns SDL's window/context may restore it. The widescreen
    // OpenGL worker has its own context and must not touch SDL.
    if (SdlWindow && SdlContext
#ifdef __SWITCH2__
        && std::this_thread::get_id() == SdlThreadId
#endif
    )
    {
        // SDL thinks its context never stopped being current and would skip making it current
        // again, so it is let go of first.
        SDL_GL_MakeCurrent(SdlWindow, nullptr);
        SDL_GL_MakeCurrent(SdlWindow, SdlContext);
    }
    else
    {
        eglBindAPI(Tls.PrevApi);
        if (Tls.PrevContext != EGL_NO_CONTEXT)
            eglMakeCurrent(Tls.PrevDisplay, Tls.PrevDraw, Tls.PrevRead, Tls.PrevContext);
    }
}

void SsrReleaseGLContext()
{
#ifdef __SWITCH2__
    if (Tls.Context != EGL_NO_CONTEXT)
    {
        if (eglGetCurrentContext() == Tls.Context)
        {
            if (glad_glFlush) glFlush();
            eglMakeCurrent(Tls.Display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
        }
        eglDestroyContext(Tls.Display, Tls.Context);
        Tls.Context = EGL_NO_CONTEXT;
        if (Tls.Surface != EGL_NO_SURFACE)
        {
            eglDestroySurface(Tls.Display, Tls.Surface);
            Tls.Surface = EGL_NO_SURFACE;
        }
        Tls.Created = false;
    }
#else
    if (Tls.Context != EGL_NO_CONTEXT && eglGetCurrentContext() == Tls.Context)
    {
        if (glad_glFlush) glFlush();
        eglMakeCurrent(Tls.Display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
    }
#endif
}

static std::string EglError(const char* what)
{
    char buf[96];
    snprintf(buf, sizeof(buf), "%s failed (EGL error 0x%x)", what, (unsigned)eglGetError());
    return buf;
}

bool SsrCreateGLContext(std::string& info)
{
#ifdef __SWITCH2__
    std::lock_guard<std::mutex> createLock(CreateMutex);

    if (Tls.Created)
    {
        // Already made on this thread (the worker keeps its context current, so this is only
        // a re-entry): make it current again and report it.
        eglBindAPI(OurApi);
        if (!eglMakeCurrent(Tls.Display, Tls.Surface, Tls.Surface, Tls.Context))
        {
            info = EglError("eglMakeCurrent(existing)");
            return false;
        }
        const char* renderer = (const char*)glGetString(GL_RENDERER);
        const char* version = (const char*)glGetString(GL_VERSION);
        info = std::string(renderer ? renderer : "?") + ", OpenGL " + (version ? version : "?");
        return true;
    }
#endif

    // A display without a window: Mesa's surfaceless platform where there is one (a PC
    // without a desktop, as in the headless tests), otherwise the default display.
    EGLDisplay display = EGL_NO_DISPLAY;
#ifndef __SWITCH__
    auto getPlatformDisplay = (PFNEGLGETPLATFORMDISPLAYEXTPROC)eglGetProcAddress("eglGetPlatformDisplayEXT");
    const char* clientExt = eglQueryString(EGL_NO_DISPLAY, EGL_EXTENSIONS);
    if (getPlatformDisplay && clientExt && strstr(clientExt, "EGL_MESA_platform_surfaceless"))
        display = getPlatformDisplay(EGL_PLATFORM_SURFACELESS_MESA, EGL_DEFAULT_DISPLAY, nullptr);
#endif
    if (display == EGL_NO_DISPLAY) display = eglGetDisplay(EGL_DEFAULT_DISPLAY);
    if (display == EGL_NO_DISPLAY)
    {
        info = "no EGL display";
        return false;
    }
    // (On the Switch SDL has already initialised this display for its own drawing; doing it
    // again only counts it.)
    if (!eglInitialize(display, nullptr, nullptr))
    {
        info = EglError("eglInitialize");
        return false;
    }
    SavePrevious();
    if (!eglBindAPI(OurApi))
    {
        info = EglError("eglBindAPI(OpenGL)");
        return false;
    }
    // A configuration that can draw desktop OpenGL. Its kind of surface is not asked for: the
    // Switch's driver only has ones for windows (asking for off-screen ones found none, and
    // the context then failed with EGL_BAD_CONFIG); the drawing goes into the renderer's own
    // framebuffers anyway. (devkitPro's OpenGL example asks for the same.)
    const EGLint configLists[][16] = {
        { EGL_RENDERABLE_TYPE, OurRenderable, EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8,
          EGL_ALPHA_SIZE, 8, EGL_DEPTH_SIZE, 24, EGL_STENCIL_SIZE, 8, EGL_NONE },
        { EGL_RENDERABLE_TYPE, OurRenderable, EGL_NONE },
    };
    EGLConfig config = nullptr;
    EGLint count = 0;
    for (const EGLint* attrs : configLists)
        if (eglChooseConfig(display, attrs, &config, 1, &count) && count > 0) break;
    if (count < 1) config = nullptr;
    // OpenGL 4.3 core (as devkitPro's example), else 3.3 core, which melonDS's renderer needs.
#ifdef __ANDROID__
    const EGLint contextLists[][8] = {
        { EGL_CONTEXT_MAJOR_VERSION, 3, EGL_CONTEXT_MINOR_VERSION, 2, EGL_NONE },
        { EGL_CONTEXT_MAJOR_VERSION, 3, EGL_CONTEXT_MINOR_VERSION, 1, EGL_NONE },
    };
#else
    const EGLint contextLists[][8] = {
        { EGL_CONTEXT_OPENGL_PROFILE_MASK, EGL_CONTEXT_OPENGL_CORE_PROFILE_BIT,
          EGL_CONTEXT_MAJOR_VERSION, 4, EGL_CONTEXT_MINOR_VERSION, 3, EGL_NONE },
        { EGL_CONTEXT_OPENGL_PROFILE_MASK, EGL_CONTEXT_OPENGL_CORE_PROFILE_BIT,
          EGL_CONTEXT_MAJOR_VERSION, 3, EGL_CONTEXT_MINOR_VERSION, 3, EGL_NONE },
    };
#endif
    EGLContext context = EGL_NO_CONTEXT;
    std::string tried;
    for (const EGLint* attrs : contextLists)
    {
        context = eglCreateContext(display, config, EGL_NO_CONTEXT, attrs);
        if (context != EGL_NO_CONTEXT) break;
        #ifdef __ANDROID__
        tried += EglError(attrs[3] == 2 ? "eglCreateContext(ES 3.2)" : "eglCreateContext(ES 3.1)") + "; ";
#else
        tried += EglError(attrs[3] == 4 ? "eglCreateContext(4.3 core)" : "eglCreateContext(3.3 core)") + "; ";
#endif
    }
    if (context == EGL_NO_CONTEXT)
    {
        // What the driver has, for the log.
        EGLint all = 0;
        eglGetConfigs(display, nullptr, 0, &all);
        const char* ext = eglQueryString(display, EGL_EXTENSIONS);
        char buf[96];
        snprintf(buf, sizeof(buf), "%d OpenGL configs of %d; ", (int)count, (int)all);
        info = tried + buf + "EGL extensions: " + (ext ? ext : "?");
        return false;
    }
    // Drawing goes into the renderer's own framebuffers, so no surface is needed where EGL
    // allows that (EGL_KHR_surfaceless_context); otherwise a small off-screen one.
    Tls.Display = display;
    Tls.Context = context;
    Tls.Surface = EGL_NO_SURFACE;
    if (!eglMakeCurrent(display, EGL_NO_SURFACE, EGL_NO_SURFACE, context))
    {
        const std::string surfacelessError = EglError("eglMakeCurrent without a surface");
        EGLSurface surface = EGL_NO_SURFACE;
        const EGLint pbufferConfigAttrs[] = { EGL_SURFACE_TYPE, EGL_PBUFFER_BIT, EGL_RENDERABLE_TYPE, OurRenderable, EGL_NONE };
        EGLConfig pconfig = nullptr;
        EGLint pcount = 0;
        if (eglChooseConfig(display, pbufferConfigAttrs, &pconfig, 1, &pcount) && pcount > 0)
        {
            const EGLint pbufferAttrs[] = { EGL_WIDTH, 16, EGL_HEIGHT, 16, EGL_NONE };
            surface = eglCreatePbufferSurface(display, pconfig, pbufferAttrs);
        }
        if (surface == EGL_NO_SURFACE || !eglMakeCurrent(display, surface, surface, context))
        {
            const char* ext = eglQueryString(display, EGL_EXTENSIONS);
            info = surfacelessError + "; " + (surface == EGL_NO_SURFACE ? std::string("no off-screen surface") : EglError("eglMakeCurrent(off-screen)"))
                + "; EGL extensions: " + (ext ? ext : "?");
            eglDestroyContext(display, context);
            Tls.Context = EGL_NO_CONTEXT;
            return false;
        }
        Tls.Surface = surface;
    }
#ifdef __SWITCH2__
    {
        std::lock_guard<std::mutex> gladLock(GladMutex);
        if (!GladLoaded)
        {
            if (!gladLoadGLLoader((GLADloadproc)eglGetProcAddress))
            {
                info = "the OpenGL functions could not be loaded";
                return false;
            }
            GladLoaded = true;
        }
    }
    Tls.Created = true;
#else
    if (!gladLoadGLLoader((GLADloadproc)eglGetProcAddress))
    {
        info = "the OpenGL functions could not be loaded";
        return false;
    }
#endif
    const char* renderer = (const char*)glGetString(GL_RENDERER);
    const char* version = (const char*)glGetString(GL_VERSION);
    info = std::string(renderer ? renderer : "?") + ", OpenGL " + (version ? version : "?");
    return true;
}

#include "platform/Window.h"

#ifdef __SWITCH__
#include <switch.h>
#include <EGL/egl.h>
#include <EGL/eglext.h>

#include "core/Log.h"

namespace encore {

Window::~Window() {
  if (display_ != EGL_NO_DISPLAY) {
    eglMakeCurrent(display_, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
    if (context_ != EGL_NO_CONTEXT) {
      eglDestroyContext(display_, context_);
      context_ = EGL_NO_CONTEXT;
    }
    if (surface_ != EGL_NO_SURFACE) {
      eglDestroySurface(display_, surface_);
      surface_ = EGL_NO_SURFACE;
    }
    eglTerminate(display_);
    display_ = EGL_NO_DISPLAY;
  }
}

bool Window::create(const std::string&, int, int) {
  display_ = eglGetDisplay(EGL_DEFAULT_DISPLAY);
  if (!display_) {
    log::error("eglGetDisplay failed: " + std::to_string(eglGetError()));
    return false;
  }
  EGLint major = 0, minor = 0;
  if (!eglInitialize(display_, &major, &minor)) {
    log::error("eglInitialize failed: " + std::to_string(eglGetError()));
    return false;
  }
  if (eglBindAPI(EGL_OPENGL_ES_API) == EGL_FALSE) {
    log::error("eglBindAPI(EGL_OPENGL_ES_API) failed: " + std::to_string(eglGetError()));
    return false;
  }
  EGLConfig config = nullptr;
  EGLint numConfigs = 0;
  static const EGLint framebufferAttributes[] = {
      EGL_RENDERABLE_TYPE, EGL_OPENGL_ES3_BIT,
      EGL_RED_SIZE, 8,
      EGL_GREEN_SIZE, 8,
      EGL_BLUE_SIZE, 8,
      EGL_ALPHA_SIZE, 8,
      EGL_DEPTH_SIZE, 24,
      EGL_STENCIL_SIZE, 8,
      EGL_NONE};
  if (!eglChooseConfig(display_, framebufferAttributes, &config, 1, &numConfigs) || numConfigs == 0) {
    log::error("eglChooseConfig failed: " + std::to_string(eglGetError()));
    return false;
  }
  surface_ = eglCreateWindowSurface(display_, config, nwindowGetDefault(), nullptr);
  if (!surface_) {
    log::error("eglCreateWindowSurface failed: " + std::to_string(eglGetError()));
    return false;
  }
  auto makeContext = [&](int maj, int min) -> EGLContext {
    EGLint contextAttributes[] = {
        EGL_CONTEXT_MAJOR_VERSION, maj,
        EGL_CONTEXT_MINOR_VERSION, min,
        EGL_NONE};
    return eglCreateContext(display_, config, EGL_NO_CONTEXT, contextAttributes);
  };
  context_ = makeContext(3, 2);
  if (!context_) context_ = makeContext(3, 1);
  if (!context_) context_ = makeContext(3, 0);
  if (!context_) {
    log::error("eglCreateContext failed: " + std::to_string(eglGetError()));
    return false;
  }
  if (!eglMakeCurrent(display_, surface_, surface_, context_)) {
    log::error("eglMakeCurrent failed: " + std::to_string(eglGetError()));
    return false;
  }
  eglSwapInterval(display_, 1);
  fullscreen_ = true;
  log::info("EGL initialized: " + std::to_string(major) + "." + std::to_string(minor));
  return true;
}

void Window::swap() { eglSwapBuffers(display_, surface_); }

void Window::setFullscreen(bool on) { fullscreen_ = on; }

void Window::setPlaying(bool) {}

void Window::hidePointer(bool) {}

void Window::drawableSize(int& w, int& h) const {
  NWindow* win = nwindowGetDefault();
  if (!win) {
    w = 1280;
    h = 720;
    return;
  }
  u32 width = 0, height = 0;
  if (R_SUCCEEDED(nwindowGetDimensions(win, &width, &height))) {
    w = static_cast<int>(width);
    h = static_cast<int>(height);
  } else {
    w = 1280;
    h = 720;
  }
}

}  // namespace encore

#else

#include "core/Log.h"
#include "platform/AppIcon.h"
#ifdef __APPLE__
#include "platform/MacMenu.h"
#include "platform/MacPointer.h"
#endif

namespace encore {

Window::~Window() {
  if (context_) SDL_GL_DestroyContext(context_);
  if (window_) SDL_DestroyWindow(window_);
}

bool Window::create(const std::string& title, int width, int height) {
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 4);
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 1);
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
  SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
  window_ = SDL_CreateWindow(title.c_str(), width, height,
                             SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY);
  if (!window_) {
    log::error(std::string("SDL_CreateWindow: ") + SDL_GetError());
    return false;
  }
#ifndef __APPLE__
  // The window's icon, for the taskbar and the window list. Windows also carries one as a
  // resource for Explorer to show on the .exe; macOS takes it from the bundle, at every size,
  // which a 128-pixel one set here would replace in the Dock.
  if (SDL_Surface* icon = SDL_CreateSurfaceFrom(kAppIconSize, kAppIconSize, SDL_PIXELFORMAT_RGBA32,
                                                const_cast<std::uint8_t*>(kAppIcon), kAppIconSize * 4)) {
    SDL_SetWindowIcon(window_, icon);
    SDL_DestroySurface(icon);
  }
#else
  plainWindowMenu();
#endif
  context_ = SDL_GL_CreateContext(window_);
  if (!context_) {
    log::error(std::string("SDL_GL_CreateContext: ") + SDL_GetError());
    return false;
  }
  SDL_GL_MakeCurrent(window_, context_);
  // Each frame shown at the screen's refresh (vsync), or, where the driver will not, at the
  // refresh unless it is late (adaptive); a driver's own setting can still override either.
  // What it came to is said, with the screen's refresh rate, for when the scrolling stutters.
  if (!SDL_GL_SetSwapInterval(1) && !SDL_GL_SetSwapInterval(-1))
    log::error(std::string("the screen's refresh could not be waited for (vsync): ") + SDL_GetError());
  int interval = 0;
  SDL_GL_GetSwapInterval(&interval);
  const SDL_DisplayMode* mode = SDL_GetCurrentDisplayMode(SDL_GetDisplayForWindow(window_));
  log::info("vsync " + std::string(interval == 1 ? "on" : interval == -1 ? "adaptive" : "off") +
            (mode ? ", the screen at " + std::to_string(static_cast<int>(mode->refresh_rate + 0.5f)) + " Hz" : std::string()));
  return true;
}

void Window::swap() { SDL_GL_SwapWindow(window_); }

void Window::setFullscreen(bool on) {
  fullscreen_ = on;
  SDL_SetWindowFullscreen(window_, on);
  // Fullscreen, the keys go to the game rather than to the system: no window switching on
  // Alt-Tab, no menu on the Windows or Super key. Alt-Tab still works, so nobody is trapped,
  // and in a window the system keeps its shortcuts, where the player expects them, but while
  // a ball is in play.
  SDL_SetWindowKeyboardGrab(window_, on || playing_);
  // Fullscreen there is nothing else on the screen for the pointer to do.
  if (on) hidePointer(true);
}

void Window::setPlaying(bool on) {
  if (on == playing_) return;
  playing_ = on;
  SDL_SetWindowKeyboardGrab(window_, fullscreen_ || on);
}

void Window::hidePointer(bool hide) {
#ifdef __APPLE__
  macHidePointer(hide);
#else
  if (hide)
    SDL_HideCursor();
  else
    SDL_ShowCursor();
#endif
}

void Window::drawableSize(int& w, int& h) const { SDL_GetWindowSizeInPixels(window_, &w, &h); }

}  // namespace encore
#endif

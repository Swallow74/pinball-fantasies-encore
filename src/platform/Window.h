#pragma once
#include <string>
#ifdef __SWITCH__
#include <switch.h>
#include <EGL/egl.h>
#include <EGL/eglext.h>
#else
#include <SDL3/SDL.h>
#endif

namespace encore {
/// Window with an OpenGL 4.1 core context.
class Window {
 public:
  Window() = default;
  ~Window();
  Window(const Window&) = delete;
  Window& operator=(const Window&) = delete;
  bool create(const std::string& title, int width, int height);
  void swap();
  void setFullscreen(bool on);
  bool fullscreen() const { return fullscreen_; }
  /// While a ball is in play the keys go to the game, in a window too (see setFullscreen).
  void setPlaying(bool on);
  /// The pointer out of the way over the game (nothing in it is played with the mouse), or back.
  void hidePointer(bool hide);
  void drawableSize(int& w, int& h) const;
#ifndef __SWITCH__
  SDL_Window* handle() const { return window_; }
#endif
 private:
#ifdef __SWITCH__
  EGLDisplay display_ = EGL_NO_DISPLAY;
  EGLContext context_ = EGL_NO_CONTEXT;
  EGLSurface surface_ = EGL_NO_SURFACE;
#else
  SDL_Window* window_ = nullptr;
  SDL_GLContext context_ = nullptr;
#endif
  bool fullscreen_ = false;
  bool playing_ = false;
};
}  // namespace encore

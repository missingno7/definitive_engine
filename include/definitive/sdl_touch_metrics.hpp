#pragma once

#include <SDL3/SDL.h>
#include <algorithm>
#include <bit>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#elif defined(__ANDROID__)
#include <jni.h>
#endif

namespace def::sdl {
// SDL content scale expresses a UI preference, not the physical pixel pitch.
inline double touch_pixels_per_mm(SDL_Window* window) {
    if (!window) return 0;
#ifdef _WIN32
    const auto hwnd = static_cast<HWND>(
        SDL_GetPointerProperty(SDL_GetWindowProperties(window), SDL_PROP_WINDOW_WIN32_HWND_POINTER, nullptr));
    if (!hwnd) return 0;
    const HMONITOR monitor = MonitorFromWindow(hwnd, MONITOR_DEFAULTTONULL);
    if (!monitor) return 0;
    const auto library = LoadLibraryExW(L"shcore.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (!library) return 0;
    // MDT_RAW_DPI requests the monitor's density without desktop text scaling.
    using RawDpi = HRESULT (WINAPI*)(HMONITOR, int, UINT*, UINT*);
    const auto query = std::bit_cast<RawDpi>(GetProcAddress(library, "GetDpiForMonitor"));
    UINT x = 0, y = 0;
    const bool known = query && SUCCEEDED(query(monitor, 2, &x, &y));
    FreeLibrary(library);
    if (known && x && y) return std::max(x, y) / 25.4;
#elif defined(__ANDROID__)
    auto* env = static_cast<JNIEnv*>(SDL_GetAndroidJNIEnv());
    if (!env) return 0;
    if (env->PushLocalFrame(12) < 0) {
        env->ExceptionClear();
        return 0;
    }
    const auto call = [&](jobject object, const char* method, const char* sig) -> jobject {
        if (!object || env->ExceptionCheck()) return nullptr;
        const auto id = env->GetMethodID(env->GetObjectClass(object), method, sig);
        return id ? env->CallObjectMethod(object, id) : nullptr;
    };
    auto activity = static_cast<jobject>(SDL_GetAndroidActivity());
    auto resources = call(activity, "getResources", "()Landroid/content/res/Resources;");
    auto metrics = call(resources, "getDisplayMetrics", "()Landroid/util/DisplayMetrics;");
    float dpi = 0;
    if (metrics && !env->ExceptionCheck()) {
        auto type = env->GetObjectClass(metrics);
        auto x = env->GetFieldID(type, "xdpi", "F");
        auto y = x ? env->GetFieldID(type, "ydpi", "F") : nullptr;
        if (x && y) dpi = std::max(env->GetFloatField(metrics, x), env->GetFloatField(metrics, y));
    }
    if (env->ExceptionCheck()) env->ExceptionClear();
    env->PopLocalFrame(nullptr);
    if (dpi > 0) return dpi / 25.4;
#endif
    return 0;
}
} // namespace def::sdl

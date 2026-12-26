// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Tommy McLeroy. Part of spelunkomp; from cps2recomp's port/shading.cpp.

#include "shading.h"

#include "backdrop.h"

#ifdef __ANDROID__
#include <dlfcn.h>

#include <filesystem>
#endif

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <type_traits>
#include <vector>

#define LIBRA_RUNTIME_OPENGL
#include "../third_party/librashader.h"

namespace port {

namespace {
    // librashader's functions, from the library beside the program (opened once, the first time a shader is asked for)
    struct Library {
        PFN_libra_instance_abi_version abi_version;
        PFN_libra_preset_create preset_create;
        PFN_libra_preset_free preset_free;
        PFN_libra_gl_filter_chain_create chain_create;
        PFN_libra_gl_filter_chain_frame chain_frame;
        PFN_libra_gl_filter_chain_free chain_free;
        PFN_libra_error_write error_write;
        PFN_libra_error_free_string error_free_string;
        PFN_libra_error_free error_free;
        // (the preset's parameters, for the Shader settings page: none in a librashader without them)
        PFN_libra_preset_get_runtime_params params_get;
        PFN_libra_preset_free_runtime_params params_free;
        PFN_libra_gl_filter_chain_set_param chain_set_param;
        PFN_libra_gl_filter_chain_get_param chain_get_param;
    };
    const Library *TheLibrary(std::string &error) {
        static Library library;
        static std::string why;
        static const bool opened = [] {
#if defined(_WIN32)
            const char *name = "librashader.dll";
#elif defined(__APPLE__)
            const char *name = "librashader.dylib";
#else
            const char *name = "librashader.so";
#endif
            // (beside the program; in a macOS app, its Frameworks folder; else wherever the system finds it)
            std::vector<std::string> paths;
#ifdef __ANDROID__
            // (on Android, beside the game's own library: the app's folder of them)
            Dl_info self;
            if (dladdr(reinterpret_cast<void *>(&Shading::Available), &self) && self.dli_fname) {
                paths.push_back((std::filesystem::path(self.dli_fname).parent_path() / name).string());
            }
#else
            if (const char *base = SDL_GetBasePath()) {
                paths.push_back(std::string(base) + name);
                paths.push_back(std::string(base) + "../Frameworks/" + name);
            }
#endif
            paths.push_back(name);
            SDL_SharedObject *object = nullptr;
            std::string failed; // (why the first place, beside the game, did not do)
            for (const std::string &path : paths) {
                if ((object = SDL_LoadObject(path.c_str()))) {
                    break;
                }
                if (failed.empty()) {
                    failed = SDL_GetError();
                }
            }
            if (!object) {
                why = std::string("no ") + name + " beside the game (" + failed + ")";
                return false;
            }
            bool all = true;
            auto take = [&](auto &function, const char *symbol) {
                function = reinterpret_cast<std::remove_reference_t<decltype(function)>>(SDL_LoadFunction(object, symbol));
                all = all && function != nullptr;
            };
            take(library.abi_version, "libra_instance_abi_version");
            take(library.preset_create, "libra_preset_create");
            take(library.preset_free, "libra_preset_free");
            take(library.chain_create, "libra_gl_filter_chain_create");
            take(library.chain_frame, "libra_gl_filter_chain_frame");
            take(library.chain_free, "libra_gl_filter_chain_free");
            take(library.error_write, "libra_error_write");
            take(library.error_free_string, "libra_error_free_string");
            take(library.error_free, "libra_error_free");
            const bool needed = all;
            take(library.params_get, "libra_preset_get_runtime_params");
            take(library.params_free, "libra_preset_free_runtime_params");
            take(library.chain_set_param, "libra_gl_filter_chain_set_param");
            take(library.chain_get_param, "libra_gl_filter_chain_get_param");
            if (!all) {
                library.params_get = nullptr; // (all four, or none)
            }
            all = needed;
            if (!all || library.abi_version() != LIBRASHADER_CURRENT_ABI) {
                why = std::string(name) + " is not the version the game was made for (or has no OpenGL)";
                SDL_UnloadObject(object);
                return false;
            }
            return true;
        }();
        error = why;
        return opened ? &library : nullptr;
    }
    // A librashader error's message (and the error freed); "" for none
    std::string Message(const Library &library, libra_error_t error) {
        if (!error) {
            return "";
        }
        char *text = nullptr;
        std::string message = library.error_write(error, &text) == 0 && text ? text : "librashader failed";
        if (text) {
            library.error_free_string(&text);
        }
        library.error_free(&error);
        return message;
    }

    // The few OpenGL functions drawn with here (librashader finds its own the same way: SDL_GL_GetProcAddress)
#ifdef _WIN32
#define GL_CALL __stdcall
#else
#define GL_CALL
#endif
    using GLuint = unsigned int;
    using GLenum = unsigned int;
    using GLint = int;
    using GLsizei = int;
    enum : GLenum {
        GL_TEXTURE_2D = 0x0DE1, GL_RGBA = 0x1908, GL_RGBA8 = 0x8058, GL_UNSIGNED_BYTE = 0x1401,
        GL_TEXTURE_MAG_FILTER = 0x2800, GL_TEXTURE_MIN_FILTER = 0x2801, GL_TEXTURE_WRAP_S = 0x2802, GL_TEXTURE_WRAP_T = 0x2803,
        GL_NEAREST = 0x2600, GL_LINEAR = 0x2601, GL_CLAMP_TO_EDGE = 0x812F, GL_TEXTURE_SWIZZLE_A = 0x8E45, GL_ONE = 1,
        GL_TEXTURE_MAX_LEVEL = 0x813D,
        GL_UNPACK_ALIGNMENT = 0x0CF5, GL_UNPACK_ROW_LENGTH = 0x0CF2, GL_SCISSOR_TEST = 0x0C11,
        GL_READ_FRAMEBUFFER = 0x8CA8, GL_DRAW_FRAMEBUFFER = 0x8CA9, GL_COLOR_ATTACHMENT0 = 0x8CE0, GL_COLOR_BUFFER_BIT = 0x4000,
        GL_PACK_ALIGNMENT = 0x0D05,
        GL_VERTEX_SHADER = 0x8B31, GL_FRAGMENT_SHADER = 0x8B30, GL_BLEND = 0x0BE2, GL_ONE_MINUS_SRC_ALPHA = 0x0303, GL_SRC_ALPHA = 0x0302,
        GL_TRIANGLES = 0x0004, GL_TEXTURE0 = 0x84C0, GL_FRAMEBUFFER = 0x8D40,
    };
    struct Gl {
        void(GL_CALL *GenTextures)(GLsizei, GLuint *);
        void(GL_CALL *DeleteTextures)(GLsizei, const GLuint *);
        void(GL_CALL *BindTexture)(GLenum, GLuint);
        void(GL_CALL *TexImage2D)(GLenum, GLint, GLint, GLsizei, GLsizei, GLint, GLenum, GLenum, const void *);
        void(GL_CALL *TexSubImage2D)(GLenum, GLint, GLint, GLint, GLsizei, GLsizei, GLenum, GLenum, const void *);
        void(GL_CALL *TexParameteri)(GLenum, GLenum, GLint);
        void(GL_CALL *PixelStorei)(GLenum, GLint);
        void(GL_CALL *GenFramebuffers)(GLsizei, GLuint *);
        void(GL_CALL *DeleteFramebuffers)(GLsizei, const GLuint *);
        void(GL_CALL *BindFramebuffer)(GLenum, GLuint);
        void(GL_CALL *FramebufferTexture2D)(GLenum, GLenum, GLenum, GLuint, GLint);
        void(GL_CALL *ClearColor)(float, float, float, float);
        void(GL_CALL *Clear)(unsigned);
        void(GL_CALL *Disable)(GLenum);
        void(GL_CALL *ReadPixels)(GLint, GLint, GLsizei, GLsizei, GLenum, GLenum, void *);
        // (the overlay's: a texture drawn over the window, blended)
        GLuint(GL_CALL *CreateShader)(GLenum);
        void(GL_CALL *ShaderSource)(GLuint, GLsizei, const char *const *, const GLint *);
        void(GL_CALL *CompileShader)(GLuint);
        void(GL_CALL *DeleteShader)(GLuint);
        GLuint(GL_CALL *CreateProgram)();
        void(GL_CALL *AttachShader)(GLuint, GLuint);
        void(GL_CALL *LinkProgram)(GLuint);
        void(GL_CALL *DeleteProgram)(GLuint);
        void(GL_CALL *UseProgram)(GLuint);
        GLint(GL_CALL *GetUniformLocation)(GLuint, const char *);
        void(GL_CALL *Uniform1i)(GLint, GLint);
        void(GL_CALL *Uniform4f)(GLint, float, float, float, float);
        void(GL_CALL *GenVertexArrays)(GLsizei, GLuint *);
        void(GL_CALL *DeleteVertexArrays)(GLsizei, const GLuint *);
        void(GL_CALL *BindVertexArray)(GLuint);
        void(GL_CALL *DrawArrays)(GLenum, GLint, GLsizei);
        void(GL_CALL *Enable)(GLenum);
        void(GL_CALL *BlendFunc)(GLenum, GLenum);
        void(GL_CALL *ActiveTexture)(GLenum);
        void(GL_CALL *Viewport)(GLint, GLint, GLsizei, GLsizei);
        void(GL_CALL *Finish)();
        bool Load() {
            bool all = true;
            auto take = [&](auto &function, const char *symbol) {
                function = reinterpret_cast<std::remove_reference_t<decltype(function)>>(SDL_GL_GetProcAddress(symbol));
                all = all && function != nullptr;
            };
            take(GenTextures, "glGenTextures");
            take(DeleteTextures, "glDeleteTextures");
            take(BindTexture, "glBindTexture");
            take(TexImage2D, "glTexImage2D");
            take(TexSubImage2D, "glTexSubImage2D");
            take(TexParameteri, "glTexParameteri");
            take(PixelStorei, "glPixelStorei");
            take(GenFramebuffers, "glGenFramebuffers");
            take(DeleteFramebuffers, "glDeleteFramebuffers");
            take(BindFramebuffer, "glBindFramebuffer");
            take(FramebufferTexture2D, "glFramebufferTexture2D");
            take(ClearColor, "glClearColor");
            take(Clear, "glClear");
            take(Disable, "glDisable");
            take(ReadPixels, "glReadPixels");
            take(CreateShader, "glCreateShader");
            take(ShaderSource, "glShaderSource");
            take(CompileShader, "glCompileShader");
            take(DeleteShader, "glDeleteShader");
            take(CreateProgram, "glCreateProgram");
            take(AttachShader, "glAttachShader");
            take(LinkProgram, "glLinkProgram");
            take(DeleteProgram, "glDeleteProgram");
            take(UseProgram, "glUseProgram");
            take(GetUniformLocation, "glGetUniformLocation");
            take(Uniform1i, "glUniform1i");
            take(Uniform4f, "glUniform4f");
            take(GenVertexArrays, "glGenVertexArrays");
            take(DeleteVertexArrays, "glDeleteVertexArrays");
            take(BindVertexArray, "glBindVertexArray");
            take(DrawArrays, "glDrawArrays");
            take(Enable, "glEnable");
            take(BlendFunc, "glBlendFunc");
            take(ActiveTexture, "glActiveTexture");
            take(Viewport, "glViewport");
            take(Finish, "glFinish");
            return all;
        }
    } gl;

    // A texture of `width` x `height` with a framebuffer to read it or draw into it
    void MakeTexture(GLuint &texture, GLuint &frame, int width, int height, GLenum filter) {
        if (texture) {
            gl.DeleteTextures(1, &texture);
            gl.DeleteFramebuffers(1, &frame);
        }
        gl.GenTextures(1, &texture);
        gl.BindTexture(GL_TEXTURE_2D, texture);
        gl.TexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
        gl.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, filter);
        gl.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, filter);
        gl.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        gl.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        // (one level, complete for a sampler that would blend between levels: librashader's are)
        gl.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, 0);
        // (the picture's fourth byte is spare, not how opaque it is)
        gl.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_SWIZZLE_A, GL_ONE);
        gl.BindTexture(GL_TEXTURE_2D, 0);
        gl.GenFramebuffers(1, &frame);
        gl.BindFramebuffer(GL_READ_FRAMEBUFFER, frame);
        gl.FramebufferTexture2D(GL_READ_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, texture, 0);
        gl.BindFramebuffer(GL_READ_FRAMEBUFFER, 0);
    }
} // namespace

namespace {
    libra_gl_filter_chain_t *Chain(void *&chain) {
        return reinterpret_cast<libra_gl_filter_chain_t *>(&chain);
    }
} // namespace

bool Shading::Available(std::string &error) {
    return TheLibrary(error) != nullptr;
}

Shading::~Shading() {
    Close();
}

void Shading::Run() {
    std::unique_lock<std::mutex> hold(m_mutex);
    for (;;) {
        m_changed.wait(hold, [this] { return m_job || m_stop; });
        if (!m_job) {
            return;
        }
        hold.unlock();
        m_job();
        hold.lock();
        m_job = nullptr;
        m_changed.notify_all();
    }
}

void Shading::Wait() {
    if (m_thread.joinable()) {
        std::unique_lock<std::mutex> hold(m_mutex);
        m_changed.wait(hold, [this] { return !m_job; });
    }
}

void Shading::Give(std::function<void()> job) {
    if (!m_threaded) {
        job();
        return;
    }
    std::unique_lock<std::mutex> hold(m_mutex);
    if (!m_thread.joinable()) {
        m_thread = std::thread([this] { Run(); });
    }
    m_changed.wait(hold, [this] { return !m_job; });
    m_job = std::move(job);
    m_changed.notify_all();
}

void Shading::Do(const std::function<void()> &job) {
    Give(job);
    Wait();
}

bool Shading::Open(SDL_Window *window, std::string &error) {
    if (!Available(error)) {
        return false;
    }
    m_window = window;
#ifdef __ANDROID__
    // (OpenGL ES 3, which librashader draws with too: 3.2 where there is one, else 3.0; as cps2recomp's)
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 2);
    m_context = SDL_GL_CreateContext(window);
    if (!m_context) {
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
        m_context = SDL_GL_CreateContext(window);
    }
#else
    // (OpenGL 3.3's core, the least librashader takes: on macOS that gives its newest, 4.1)
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_FLAGS, SDL_GL_CONTEXT_FORWARD_COMPATIBLE_FLAG);
    m_context = SDL_GL_CreateContext(window);
#endif
    if (!m_context) {
        error = SDL_GetError();
        return false;
    }
    const bool loaded = gl.Load();
    SDL_GL_SetSwapInterval(0); // (a frame is shown when it is done, not held for the display: docs/LAG.md)
    m_vsync = false;
#if defined(__linux__) // (Android's too)
    const char *threaded = getenv("SPELUNK_SHADE_THREAD");
    m_threaded = !threaded || atoi(threaded) != 0;
    if (m_threaded) {
        SDL_GL_MakeCurrent(window, nullptr); // (the thread's from here: a context is current on one thread at a time)
#ifdef __ANDROID__
        m_away = false;
        SDL_AddEventWatch(AppEvent, this);
#endif
    }
#endif
    if (!loaded) {
        error = "the window's OpenGL is too old for shaders (3.3, or OpenGL ES 3, is needed)";
        Close();
        return false;
    }
    return true;
}

void Shading::SetVsync(bool on) {
    if (!m_context || on == m_vsync) {
        return;
    }
    m_vsync = on;
    Do([&] {
        MakeCurrent();
        SDL_GL_SetSwapInterval(on ? 1 : 0);
    });
}

void Shading::MakeCurrent() {
    // (SDL does nothing when this window and context are this thread's already: after an Android app comes back, its
    // context is let go first, so it takes the window's new surface; else its pictures go to the one let go, unseen)
    if (m_rebind.exchange(false)) {
        SDL_GL_MakeCurrent(m_window, nullptr);
    }
    SDL_GL_MakeCurrent(m_window, m_context);
}

bool SDLCALL Shading::AppEvent(void *self, SDL_Event *event) {
    // (on the system's thread, as the app is put aside or comes back: port/shading.h)
    Shading &shading = *static_cast<Shading *>(self);
    if (event->type == SDL_EVENT_WILL_ENTER_BACKGROUND) {
        {
            std::lock_guard<std::mutex> hold(shading.m_mutex);
            shading.m_away = true;
        }
        shading.Wait();
    } else if (event->type == SDL_EVENT_DID_ENTER_FOREGROUND) {
        std::lock_guard<std::mutex> hold(shading.m_mutex);
        shading.m_rebind = true;
        shading.m_away = false;
    }
    return true;
}

void Shading::Close() {
#ifdef __ANDROID__
    if (m_threaded) {
        SDL_RemoveEventWatch(AppEvent, this);
    }
#endif
    if (m_context) {
        Do([&] {
            MakeCurrent();
            std::string error;
            if (m_chain) {
                TheLibrary(error)->chain_free(Chain(m_chain));
            }
            if (m_program) {
                gl.DeleteProgram(m_program);
                gl.DeleteVertexArrays(1, &m_array);
            }
            for (GLuint *texture : {&m_picture, &m_drawn, &m_overlay, &m_layer}) {
                if (*texture) {
                    gl.DeleteTextures(1, texture);
                }
            }
            for (int i = 0; i < 4; i++) {
                if (m_bd[i]) {
                    gl.DeleteTextures(1, &m_bd[i]);
                    gl.DeleteFramebuffers(1, &m_bdFrame[i]);
                }
            }
            if (m_bdProgram) {
                gl.DeleteProgram(m_bdProgram);
            }
            for (GLuint *frame : {&m_pictureFrame, &m_drawnFrame}) {
                if (*frame) {
                    gl.DeleteFramebuffers(1, frame);
                }
            }
            if (m_threaded) {
                SDL_GL_MakeCurrent(m_window, nullptr);
            }
        });
        if (m_thread.joinable()) {
            {
                std::lock_guard<std::mutex> hold(m_mutex);
                m_stop = true;
            }
            m_changed.notify_all();
            m_thread.join();
            m_stop = false;
        }
        SDL_GL_DestroyContext(m_context);
    }
    m_threaded = false;
    m_chain = nullptr;
    m_context = nullptr;
    m_preset.clear();
    m_picture = m_drawn = m_pictureFrame = m_drawnFrame = 0;
    for (int i = 0; i < 4; i++) {
        m_bd[i] = m_bdFrame[i] = 0;
        m_bdW[i] = m_bdH[i] = 0;
    }
    m_bdProgram = 0;
    m_overlay = m_layer = m_program = m_array = 0;
    m_overlayWidth = m_overlayHeight = m_layerWidth = m_layerHeight = 0;
    m_width = m_height = m_drawnWidth = m_drawnHeight = 0;
    m_hasLast = false;
}

bool Shading::Load(const std::string &preset, std::string &error) {
    bool loaded = false;
    Do([&] { loaded = LoadNow(preset, error); });
    return loaded;
}

bool Shading::LoadNow(const std::string &preset, std::string &error) {
    const Library *library = TheLibrary(error);
    if (!library || !m_context) {
        return false;
    }
    MakeCurrent();
    libra_shader_preset_t made = nullptr;
    if ((error = Message(*library, library->preset_create(preset.c_str(), &made))) != "") {
        return false;
    }
    // (its parameters, before the chain uses the preset up: each once, the first pass's)
    std::vector<recomp::shaders::Parameter> parameters;
    if (library->params_get) {
        libra_preset_param_list_t list = {};
        if (Message(*library, library->params_get(&made, &list)).empty()) {
            for (uint64_t i = 0; i < list.length; i++) {
                const libra_preset_param_t &p = list.parameters[i];
                if (!p.name || std::any_of(parameters.begin(), parameters.end(), [&](const recomp::shaders::Parameter &had) { return had.name == p.name; })) {
                    continue;
                }
                parameters.push_back({p.name, p.description ? p.description : "", p.initial, p.minimum, p.maximum, p.step});
            }
            library->params_free(list);
        }
    }
    filter_chain_gl_opt_t options = {};
    options.version = LIBRASHADER_CURRENT_VERSION;
#ifdef __ANDROID__
    options.glsl_version = 0; // (the context's own: OpenGL ES 3's)
#else
    options.glsl_version = 410;
#endif
    options.disable_cache = true; // (the cache needs OpenGL 4.5, which macOS has not)
    libra_gl_filter_chain_t chain = nullptr;
    auto loader = [](const char *name) { return reinterpret_cast<const void *>(SDL_GL_GetProcAddress(name)); };
    // (the preset is used up by this, made into the chain or not)
    if ((error = Message(*library, library->chain_create(&made, loader, &options, &chain))) != "") {
        return false;
    }
    if (m_chain) {
        library->chain_free(Chain(m_chain));
    }
    m_chain = chain;
    m_preset = preset;
    m_frame = 0;
    // (each one's own value as the preset sets it, where the preset sets one: the chain's)
    for (recomp::shaders::Parameter &p : parameters) {
        float value = p.initial;
        if (Message(*library, library->chain_get_param(Chain(m_chain), p.name.c_str(), &value)).empty()) {
            p.initial = value;
        }
    }
    m_parameters = std::move(parameters);
    return true;
}

void Shading::SetParameter(const std::string &name, float value) {
    // (on the shader's thread where there is one, done when it returns: it is asked for only when the player changes a
    // row or a preset is loaded, never in the frame path)
    Do([&] {
        std::string error;
        const Library *library = TheLibrary(error);
        if (library && library->chain_set_param && m_chain) {
            const std::string failed = Message(*library, library->chain_set_param(Chain(m_chain), name.c_str(), value));
            if (!failed.empty()) {
                fprintf(stderr, "shader: %s = %g: %s\n", name.c_str(), static_cast<double>(value), failed.c_str());
            }
        }
    });
}

bool Shading::Away() {
    std::lock_guard<std::mutex> hold(m_mutex);
    return m_away;
}

void Shading::Show(const uint32_t *pixels, int width, int height, const SDL_FRect &where, bool shade, int turn, bool overlay) {
    Wait();
    if (Away()) {
        return;
    }
    SDL_GetWindowSizeInPixels(m_window, &m_windowWidth, &m_windowHeight);
    Do([&] { ShowNow(pixels, width, height, where, shade, turn, overlay); });
}

void Shading::ShowLater(std::function<const uint32_t *(int &, int &)> picture, const SDL_FRect &where, int turn) {
    Wait();
    if (Away()) {
        return;
    }
    SDL_GetWindowSizeInPixels(m_window, &m_windowWidth, &m_windowHeight);
    Give([this, picture = std::move(picture), where, turn] {
        int width = 0, height = 0;
        if (const uint32_t *pixels = picture(width, height)) {
            ShowNow(pixels, width, height, where, true, turn, true);
        }
    });
}

void Shading::ShowNow(const uint32_t *pixels, int width, int height, const SDL_FRect &where, bool shade, int turn, bool overlay) {
    std::string error;
    const Library *library = TheLibrary(error);
    if (!m_context || !library) {
        return;
    }
    MakeCurrent();
    turn &= 3;
    if (!m_picture || width != m_width || height != m_height) {
        MakeTexture(m_picture, m_pictureFrame, width, height, GL_LINEAR);
        m_width = width;
        m_height = height;
    }
    gl.PixelStorei(GL_UNPACK_ALIGNMENT, 4);
    gl.PixelStorei(GL_UNPACK_ROW_LENGTH, width);
    gl.BindTexture(GL_TEXTURE_2D, m_picture);
    gl.TexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
    gl.BindTexture(GL_TEXTURE_2D, 0);

    const int windowWidth = m_windowWidth, windowHeight = m_windowHeight;
    gl.Disable(GL_SCISSOR_TEST);
    gl.BindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);
    gl.Viewport(0, 0, windowWidth, windowHeight);
    gl.ClearColor(0, 0, 0, 1);
    gl.Clear(GL_COLOR_BUFFER_BIT);
    if (m_backdrop && where.w >= 1 && where.h >= 1) {
        Backdrop(where, turn, windowWidth, windowHeight);
        gl.Viewport(0, 0, windowWidth, windowHeight);
    }
    // (the window's rows count up from its foot, and the picture's first row is its top)
    const int left = static_cast<int>(std::lround(where.x)), right = static_cast<int>(std::lround(where.x + where.w));
    const int top = windowHeight - static_cast<int>(std::lround(where.y)), foot = windowHeight - static_cast<int>(std::lround(where.y + where.h));
    if (shade && m_chain) {
        // The preset draws the picture into a texture of `where`'s size (before it is turned: across and down
        // swapped for a quarter turn), which then goes to the window
        const int drawnWidth = turn & 1 ? top - foot : right - left, drawnHeight = turn & 1 ? right - left : top - foot;
        if (drawnWidth <= 0 || drawnHeight <= 0) {
            SDL_GL_SwapWindow(m_window);
            return;
        }
        if (!m_drawn || drawnWidth != m_drawnWidth || drawnHeight != m_drawnHeight) {
            MakeTexture(m_drawn, m_drawnFrame, drawnWidth, drawnHeight, GL_NEAREST);
            m_drawnWidth = drawnWidth;
            m_drawnHeight = drawnHeight;
        }
        const libra_image_gl_t in = {m_picture, GL_RGBA8, static_cast<uint32_t>(width), static_cast<uint32_t>(height)};
        const libra_image_gl_t out = {m_drawn, GL_RGBA8, static_cast<uint32_t>(drawnWidth), static_cast<uint32_t>(drawnHeight)};
        const libra_viewport_t viewport = {0, 0, static_cast<uint32_t>(drawnWidth), static_cast<uint32_t>(drawnHeight)};
        frame_gl_opt_t options = {};
        options.version = LIBRASHADER_CURRENT_VERSION;
        options.frame_direction = 1;
        options.total_subframes = options.current_subframe = 1;
        options.frames_per_second = framesPerSecond;
        options.frametime_delta = static_cast<uint32_t>(std::lround(1000.0f / framesPerSecond));
        options.brightness_nits = 200;
        const std::string failed = Message(*library, library->chain_frame(Chain(m_chain), m_frame++, in, out, &viewport, nullptr, &options));
        // (librashader leaves its own framebuffers and scissor as they were in its last pass)
        gl.Disable(GL_SCISSOR_TEST);
        gl.BindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);
        if (failed.empty()) {
            // (drawn, never blitted: a window the driver gives samples of its own (an antialiasing override in the
            // NVIDIA control panel) takes no glBlitFramebuffer of another size, GL_INVALID_OPERATION, and stayed black)
            Lay(m_drawn, left, foot, right - left, top - foot, turn, false);
        } else if (m_frame == 1) {
            fprintf(stderr, "shader: %s\n", failed.c_str());
        }
    } else {
        // (the menu, larger than the window's picture: drawn, as above, whatever the window's samples)
        Lay(m_picture, left, foot, right - left, top - foot, turn, false);
    }
    gl.BindFramebuffer(GL_READ_FRAMEBUFFER, 0);
    if (overlay && m_overlay) {
        Lay(m_overlay, left, foot, right - left, top - foot, 0, true);
    }
    if (m_layer) {
        Lay(m_layer, 0, 0, windowWidth, windowHeight, 0, true);
    }
    m_lastWhere = where;
    m_lastTurn = turn;
    m_lastShaded = shade && m_chain != nullptr && m_drawn != 0;
    m_lastOverlay = overlay;
    m_hasLast = true;
    if (keepLast) {
        Keep();
    }
    SDL_GL_SwapWindow(m_window);
}

void Shading::Repeat() {
    Wait();
    if (Away()) {
        return;
    }
    SDL_GetWindowSizeInPixels(m_window, &m_windowWidth, &m_windowHeight);
    Do([&] { RepeatNow(); });
}

void Shading::RepeatNow() {
    if (!m_context || !m_hasLast) {
        return;
    }
    MakeCurrent();
    const int windowWidth = m_windowWidth, windowHeight = m_windowHeight;
    gl.Disable(GL_SCISSOR_TEST);
    gl.BindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);
    gl.Viewport(0, 0, windowWidth, windowHeight);
    gl.ClearColor(0, 0, 0, 1);
    gl.Clear(GL_COLOR_BUFFER_BIT);
    if (m_backdrop && m_lastWhere.w >= 1 && m_lastWhere.h >= 1) {
        Backdrop(m_lastWhere, m_lastTurn, windowWidth, windowHeight);
        gl.Viewport(0, 0, windowWidth, windowHeight);
    }
    const int left = static_cast<int>(std::lround(m_lastWhere.x)), right = static_cast<int>(std::lround(m_lastWhere.x + m_lastWhere.w));
    const int top = windowHeight - static_cast<int>(std::lround(m_lastWhere.y)), foot = windowHeight - static_cast<int>(std::lround(m_lastWhere.y + m_lastWhere.h));
    if (m_lastShaded && m_drawn) {
        // (drawn, never blitted, as ShowNow's: a window with samples of the driver's own stays black)
        Lay(m_drawn, left, foot, right - left, top - foot, m_lastTurn, false);
    } else if (m_picture) {
        Lay(m_picture, left, foot, right - left, top - foot, m_lastTurn, false);
    }
    gl.BindFramebuffer(GL_READ_FRAMEBUFFER, 0);
    if (m_lastOverlay && m_overlay) {
        Lay(m_overlay, left, foot, right - left, top - foot, 0, true);
    }
    if (m_layer) {
        Lay(m_layer, 0, 0, windowWidth, windowHeight, 0, true);
    }
    SDL_GL_SwapWindow(m_window);
}

void Shading::ShowBlack(bool sync) {
    Wait();
    if (Away()) {
        return;
    }
    SDL_GetWindowSizeInPixels(m_window, &m_windowWidth, &m_windowHeight);
    Do([&] { ShowBlackNow(sync); });
}

void Shading::ShowBlackNow(bool) {
    if (!m_context) {
        return;
    }
    MakeCurrent();
    gl.Disable(GL_SCISSOR_TEST);
    gl.BindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);
    gl.Viewport(0, 0, m_windowWidth, m_windowHeight);
    gl.ClearColor(0, 0, 0, 1);
    gl.Clear(GL_COLOR_BUFFER_BIT);
    SDL_GL_SwapWindow(m_window);
}

void Shading::SetOverlay(const uint32_t *pixels, int width, int height) {
    // (sharp, as the GPU's window draws it: gpu_base.h)
    Texture(m_overlay, m_overlayWidth, m_overlayHeight, pixels, width, height, GL_NEAREST);
}

void Shading::SetWindowLayer(const uint32_t *pixels, int width, int height, bool sharp) {
    Texture(m_layer, m_layerWidth, m_layerHeight, pixels, width, height, sharp ? GL_NEAREST : GL_LINEAR);
}

void Shading::Texture(uint32_t &texture, int &haveWidth, int &haveHeight, const uint32_t *pixels, int width, int height, int filter) {
    if (m_context) {
        Do([&] { TextureNow(texture, haveWidth, haveHeight, pixels, width, height, filter); });
    }
}

void Shading::TextureNow(uint32_t &texture, int &haveWidth, int &haveHeight, const uint32_t *pixels, int width, int height, int filter) {
    MakeCurrent();
    if (!pixels) {
        if (texture) {
            gl.DeleteTextures(1, &texture);
        }
        texture = 0;
        haveWidth = haveHeight = 0;
        return;
    }
    if (!texture || width != haveWidth || height != haveHeight) {
        if (texture) {
            gl.DeleteTextures(1, &texture);
        }
        gl.GenTextures(1, &texture);
        gl.BindTexture(GL_TEXTURE_2D, texture);
        gl.TexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
        gl.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, filter);
        gl.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, filter);
        gl.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        gl.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        gl.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, 0);
        haveWidth = width;
        haveHeight = height;
    }
    gl.BindTexture(GL_TEXTURE_2D, texture);
    // (each time: one texture may be given pictures wanting either, the window layer's touch controls and gadgets)
    gl.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, filter);
    gl.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, filter);
    gl.PixelStorei(GL_UNPACK_ALIGNMENT, 4);
    gl.PixelStorei(GL_UNPACK_ROW_LENGTH, width);
    gl.TexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
    gl.BindTexture(GL_TEXTURE_2D, 0);
}

void Shading::Lay(uint32_t texture, int x, int y, int w, int h, int turn, bool blend) {
    if (!m_program) {
        // The whole rectangle from three corners, the texture's first row at its top, turned
#ifdef __ANDROID__
        const char *version = "#version 300 es\nprecision mediump float;\n";
#else
        const char *version = "#version 330 core\n";
#endif
        const char *vertex = "out vec2 uv;\n"
                             "void main() {\n"
                             "    vec2 at = vec2(float((gl_VertexID << 1) & 2), float(gl_VertexID & 2));\n"
                             "    uv = vec2(at.x, 1.0 - at.y);\n"
                             "    gl_Position = vec4(at * 2.0 - 1.0, 0.0, 1.0);\n"
                             "}\n";
        // (a quarter turn clockwise shows at the rectangle's (u, v), v from its top, the texture's (v, 1 - u): as
        // port/main.cpp's Turn turns the board's picture)
        const char *fragment = "in vec2 uv;\nuniform sampler2D picture;\nuniform int turn;\nout vec4 colour;\n"
                               "void main() {\n"
                               "    vec2 at = turn == 1 ? vec2(uv.y, 1.0 - uv.x) : turn == 2 ? vec2(1.0 - uv.x, 1.0 - uv.y)\n"
                               "            : turn == 3 ? vec2(1.0 - uv.y, uv.x) : uv;\n"
                               "    colour = texture(picture, at);\n"
                               "}\n";
        auto compile = [&](GLenum kind, const char *body) {
            const GLuint shader = gl.CreateShader(kind);
            const char *parts[] = {version, body};
            gl.ShaderSource(shader, 2, parts, nullptr);
            gl.CompileShader(shader);
            return shader;
        };
        const GLuint v = compile(GL_VERTEX_SHADER, vertex), f = compile(GL_FRAGMENT_SHADER, fragment);
        m_program = gl.CreateProgram();
        gl.AttachShader(m_program, v);
        gl.AttachShader(m_program, f);
        gl.LinkProgram(m_program);
        gl.DeleteShader(v);
        gl.DeleteShader(f);
        gl.GenVertexArrays(1, &m_array);
    }
    gl.BindFramebuffer(GL_FRAMEBUFFER, 0);
    gl.Viewport(x, y, w, h);
    gl.UseProgram(m_program);
    gl.BindVertexArray(m_array);
    gl.ActiveTexture(GL_TEXTURE0);
    gl.BindTexture(GL_TEXTURE_2D, texture);
    gl.Uniform1i(gl.GetUniformLocation(m_program, "picture"), 0);
    gl.Uniform1i(gl.GetUniformLocation(m_program, "turn"), turn);
    if (blend) {
        gl.Enable(GL_BLEND);
        gl.BlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    }
    gl.DrawArrays(GL_TRIANGLES, 0, 3);
    gl.Disable(GL_BLEND);
    gl.BindTexture(GL_TEXTURE_2D, 0);
    gl.BindVertexArray(0);
    gl.UseProgram(0);
}

// One pass of the backdrop's program from the texture `from` into m_bd[frameIndex] (its size w x h), or, frameIndex -1,
// into the window (w x h): across the picture `turn` quarter turns clockwise (as Lay), `map` the part of it drawn
// (port/backdrop.h's BackdropCover), the taps `stepX`, `stepY` apart in uv (none: a plain copy), `bright` how bright.
// The textures keep the picture's first row first: their passes read it upside down (what is drawn into a texture
// is stored from the foot up)
void Shading::BackdropPass(uint32_t from, int frameIndex, int w, int h, int turn, float stepX, float stepY, float bright, const float *map) {
    if (!m_bdProgram) {
#ifdef __ANDROID__
        const char *version = "#version 300 es\nprecision mediump float;\n";
#else
        const char *version = "#version 330 core\n";
#endif
        const char *vertex = "out vec2 uv;\n"
                             "void main() {\n"
                             "    vec2 at = vec2(float((gl_VertexID << 1) & 2), float(gl_VertexID & 2));\n"
                             "    uv = vec2(at.x, 1.0 - at.y);\n"
                             "    gl_Position = vec4(at * 2.0 - 1.0, 0.0, 1.0);\n"
                             "}\n";
        const char *fragment = "in vec2 uv;\nuniform sampler2D picture;\nuniform int turn;\nuniform int flip;\n"
                               "uniform vec4 blur;\nuniform vec4 map;\nout vec4 colour;\n"
                               "vec3 tap(vec2 d) {\n"
                               "    vec2 a = vec2(uv.x, flip == 1 ? 1.0 - uv.y : uv.y) * map.xy + map.zw + d;\n"
                               "    vec2 at = turn == 1 ? vec2(a.y, 1.0 - a.x) : turn == 2 ? vec2(1.0 - a.x, 1.0 - a.y)\n"
                               "            : turn == 3 ? vec2(1.0 - a.y, a.x) : a;\n"
                               "    return texture(picture, at).rgb;\n"
                               "}\n"
                               "void main() {\n"
                               "    vec3 c = tap(vec2(0.0));\n"
                               "    if (blur.x != 0.0 || blur.y != 0.0) {\n"
                               "        float w[5] = float[5](0.2270270270, 0.1945945946, 0.1216216216, 0.0540540541, 0.0162162162);\n"
                               "        c *= w[0];\n"
                               "        for (int i = 1; i < 5; i++) {\n"
                               "            vec2 d = blur.xy * float(i);\n"
                               "            c += (tap(d) + tap(-d)) * w[i];\n"
                               "        }\n"
                               "    }\n"
                               "    colour = vec4(c * blur.z, 1.0);\n"
                               "}\n";
        auto compile = [&](GLenum kind, const char *body) {
            const GLuint shader = gl.CreateShader(kind);
            const char *parts[] = {version, body};
            gl.ShaderSource(shader, 2, parts, nullptr);
            gl.CompileShader(shader);
            return shader;
        };
        const GLuint v = compile(GL_VERTEX_SHADER, vertex), f = compile(GL_FRAGMENT_SHADER, fragment);
        m_bdProgram = gl.CreateProgram();
        gl.AttachShader(m_bdProgram, v);
        gl.AttachShader(m_bdProgram, f);
        gl.LinkProgram(m_bdProgram);
        gl.DeleteShader(v);
        gl.DeleteShader(f);
        if (!m_array) {
            gl.GenVertexArrays(1, &m_array);
        }
    }
    gl.BindFramebuffer(GL_FRAMEBUFFER, frameIndex < 0 ? 0 : m_bdFrame[frameIndex]);
    gl.Viewport(0, 0, w, h);
    gl.UseProgram(m_bdProgram);
    gl.BindVertexArray(m_array);
    gl.ActiveTexture(GL_TEXTURE0);
    gl.BindTexture(GL_TEXTURE_2D, from);
    gl.Uniform1i(gl.GetUniformLocation(m_bdProgram, "picture"), 0);
    gl.Uniform1i(gl.GetUniformLocation(m_bdProgram, "turn"), turn);
    gl.Uniform1i(gl.GetUniformLocation(m_bdProgram, "flip"), frameIndex < 0 ? 0 : 1);
    gl.Uniform4f(gl.GetUniformLocation(m_bdProgram, "blur"), stepX, stepY, bright, 0);
    gl.Uniform4f(gl.GetUniformLocation(m_bdProgram, "map"), map[0], map[1], map[2], map[3]);
    gl.DrawArrays(GL_TRIANGLES, 0, 3);
    gl.BindTexture(GL_TEXTURE_2D, 0);
    gl.BindVertexArray(0);
    gl.UseProgram(0);
}

void Shading::Backdrop(const SDL_FRect &where, int turn, int windowWidth, int windowHeight) {
    // (a quarter, then the size Side art blur blurs at, blurred there: port/gpu_base.cpp's BuildBackdrop)
    const int at = port::BackdropDivisor(m_backdropStrength);
    const int div[4] = {4, std::min(8, at), at, at};
    int w[4], h[4];
    for (int i = 0; i < 4; i++) {
        w[i] = std::max(8, static_cast<int>(where.w / static_cast<float>(div[i])));
        h[i] = std::max(8, static_cast<int>(where.h / static_cast<float>(div[i])));
        if (!m_bd[i] || m_bdW[i] != w[i] || m_bdH[i] != h[i]) {
            MakeTexture(m_bd[i], m_bdFrame[i], w[i], h[i], GL_LINEAR);
            m_bdW[i] = w[i];
            m_bdH[i] = h[i];
        }
    }
    const float all[4] = {1, 1, 0, 0};
    BackdropPass(m_picture, 0, w[0], h[0], turn, 0, 0, 1, all);
    BackdropPass(m_bd[0], 1, w[1], h[1], 0, 0, 0, 1, all);
    BackdropPass(m_bd[1], 2, w[2], h[2], 0, 0, 0, 1, all);
    const float sx = 1.0f / static_cast<float>(w[2]), sy = 1.0f / static_cast<float>(h[2]);
    BackdropPass(m_bd[2], 3, w[3], h[3], 0, sx, 0, 1, all);
    BackdropPass(m_bd[3], 2, w[2], h[2], 0, 0, sy, 1, all);
    BackdropPass(m_bd[2], 3, w[3], h[3], 0, sx, 0, 1, all);
    BackdropPass(m_bd[3], 2, w[2], h[2], 0, 0, sy, 1, all);
    float map[4];
    port::BackdropCover(where.w, where.h, static_cast<float>(windowWidth), static_cast<float>(windowHeight), map);
    BackdropPass(m_bd[2], -1, windowWidth, windowHeight, 0, 0, 0, port::kBackdropBright, map);
}

void Shading::Keep() {
    const int width = m_windowWidth, height = m_windowHeight;
    std::vector<uint32_t> rows(static_cast<size_t>(width) * height);
    gl.BindFramebuffer(GL_READ_FRAMEBUFFER, 0);
    gl.PixelStorei(GL_PACK_ALIGNMENT, 4);
    gl.ReadPixels(0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, rows.data());
    m_last.resize(rows.size());
    for (int y = 0; y < height; y++) {
        std::copy_n(&rows[static_cast<size_t>(height - 1 - y) * width], width, &m_last[static_cast<size_t>(y) * width]);
    }
    m_lastWidth = width;
    m_lastHeight = height;
}

bool Shading::ReadBack(std::vector<uint32_t> &pixels, int &width, int &height) {
    Wait();
    pixels = m_last;
    width = m_lastWidth;
    height = m_lastHeight;
    return !m_last.empty();
}

} // namespace port

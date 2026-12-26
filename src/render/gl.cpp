#include "render/gl.h"

#include "core/log.h"

#include <glad/gl.h>

#include <string>

namespace p341 {

namespace {

constexpr float kClearGrey = 0.1f;

#ifndef NDEBUG
// `glad_glGetError` is the plain function: it does not run the two callbacks below.
void logGlError(const char *when, const char *function) {
    const GLenum error = glad_glGetError();
    if (error != GL_NO_ERROR) {
        logError("GL error " + std::to_string(error) + " " + when + " " + function);
    }
}

// An error before a call comes from code that does not use glad, such as the Dear ImGui backend.
// NOLINTNEXTLINE(modernize-avoid-variadic-functions): the type GLADprecallback is variadic
void beforeGlCall(const char *name, GLADapiproc /*function*/, int /*argCount*/, ...) {
    logGlError("before", name);
}

// NOLINTNEXTLINE(modernize-avoid-variadic-functions): the type GLADpostcallback is variadic
void afterGlCall(void * /*result*/, const char *name, GLADapiproc /*function*/, int /*argCount*/,
                 ...) {
    logGlError("in", name);
}
#endif

} // namespace

bool loadGl(GlLoader loader) {
    if (gladLoadGL(loader) == 0) {
        return false;
    }
#ifdef NDEBUG
    gladUninstallGLDebug();
#else
    gladSetGLPreCallback(beforeGlCall);
    gladSetGLPostCallback(afterGlCall);
#endif
    const GLubyte *version = glGetString(GL_VERSION);
    logInfo(std::string("OpenGL ") + reinterpret_cast<const char *>(version));
    return true;
}

void clearFrame(int width, int height) {
    glViewport(0, 0, width, height);
    glClearColor(kClearGrey, kClearGrey, kClearGrey, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
}

} // namespace p341

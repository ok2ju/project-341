#pragma once

namespace p341 {

// `app` owns the OpenGL context and gives its function loader to `render`, so no SDL header is
// needed here and no OpenGL header there.
using GlFunction = void (*)();
using GlLoader = GlFunction (*)(const char *name);

// Loads the OpenGL functions of the current context and logs its version. A debug build then logs
// each OpenGL error as a line that contains "GL error" (PLAN 2). Returns false when the loading
// fails.
bool loadGl(GlLoader loader);

// Clears the frame. The size is the drawable size of the window in pixels.
void clearFrame(int width, int height);

} // namespace p341

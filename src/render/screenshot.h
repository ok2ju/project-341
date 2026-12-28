#pragma once

#include <string_view>

namespace p341 {

// A frame of any size that no window shows. The context must be current from `begin` to the
// destruction, and loadGl must have returned true.
class ScreenshotTarget {
  public:
    ScreenshotTarget() = default;
    ScreenshotTarget(const ScreenshotTarget &) = delete;
    ScreenshotTarget &operator=(const ScreenshotTarget &) = delete;
    ScreenshotTarget(ScreenshotTarget &&) = delete;
    ScreenshotTarget &operator=(ScreenshotTarget &&) = delete;
    ~ScreenshotTarget();

    // Everything is drawn into this target from here until `save`. Returns false when OpenGL
    // cannot make a target of this size.
    bool begin(int width, int height);

    // Writes the frame as a PNG file and frees the target. `path` is UTF-8. Returns false when the
    // file cannot be written. Needs a begin that returned true.
    bool save(std::string_view path);

  private:
    using GlId = unsigned int; // an OpenGL object, 0 = none. No OpenGL header is needed here

    void free();

    GlId framebuffer = 0;
    GlId colorBuffer = 0;
    GlId depthBuffer = 0;
    int frameWidth = 0;
    int frameHeight = 0;
};

} // namespace p341

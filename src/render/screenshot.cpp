#include "render/screenshot.h"

#include "render/file.h"

#include <glad/gl.h>
#include <stb_image_write.h>

#include <cstddef>
#include <cstdint>
#include <fstream>
#include <ios>
#include <vector>

namespace p341 {

namespace {

constexpr int kChannels = 3; // red, green and blue

// The type is stbi_write_func. `context` is a std::ofstream.
void writeBytes(void *context, void *data, int size) {
    static_cast<std::ofstream *>(context)->write(static_cast<const char *>(data), size);
}

void createBuffer(GLuint &buffer, GLenum format, GLenum attachment, int width, int height) {
    glGenRenderbuffers(1, &buffer);
    glBindRenderbuffer(GL_RENDERBUFFER, buffer);
    glRenderbufferStorage(GL_RENDERBUFFER, format, width, height);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, attachment, GL_RENDERBUFFER, buffer);
}

} // namespace

ScreenshotTarget::~ScreenshotTarget() { free(); }

bool ScreenshotTarget::begin(int width, int height) {
    frameWidth = width;
    frameHeight = height;
    glGenFramebuffers(1, &framebuffer);
    glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);
    createBuffer(colorBuffer, GL_RGBA8, GL_COLOR_ATTACHMENT0, width, height);
    createBuffer(depthBuffer, GL_DEPTH_COMPONENT24, GL_DEPTH_ATTACHMENT, width, height);
    return glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
}

bool ScreenshotTarget::save(std::string_view path) {
    const int stride = frameWidth * kChannels;
    std::vector<uint8_t> pixels(static_cast<std::size_t>(stride) *
                                static_cast<std::size_t>(frameHeight));
    glPixelStorei(GL_PACK_ALIGNMENT, 1); // no gap between two rows
    glReadPixels(0, 0, frameWidth, frameHeight, GL_RGB, GL_UNSIGNED_BYTE, pixels.data());
    free();

    std::ofstream file(utf8Path(path), std::ios::binary);
    stbi_flip_vertically_on_write(1); // OpenGL reads the lowest row first
    const bool isEncoded = stbi_write_png_to_func(writeBytes, &file, frameWidth, frameHeight,
                                                  kChannels, pixels.data(), stride) != 0;
    file.close(); // the last bytes can fail here
    return isEncoded && file.good();
}

void ScreenshotTarget::free() {
    if (framebuffer == 0) {
        return;
    }
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glDeleteFramebuffers(1, &framebuffer);
    glDeleteRenderbuffers(1, &colorBuffer);
    glDeleteRenderbuffers(1, &depthBuffer);
    framebuffer = 0;
}

} // namespace p341

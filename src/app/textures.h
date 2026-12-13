// The pictures of your own that the program gives ImGui (the radar), made by whichever backend draws the frames: the console's (imterm), the
// window's (OpenGL) or the software one that makes a picture file (see soft_render.h). RGBA pixels, 4 bytes each, row after row.
#pragma once

#include "imgui.h"

namespace imw {

class TextureHost {
public:
    virtual ~TextureHost() = default;
    virtual ImTextureID create(const unsigned char* rgba, int width, int height) = 0;
    // Change a rectangle of it; rgba is that rectangle's pixels, tightly packed.
    virtual void update(ImTextureID texture, int x, int y, int width, int height, const unsigned char* rgba) = 0;
    virtual void destroy(ImTextureID texture) = 0;
};

}  // namespace imw

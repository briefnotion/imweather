// A renderer for ImGui's draw data that needs no window and no graphics card: it paints the triangles into a picture in memory, which can
// be written as a PNG. It is how the program is looked at (and tested) with no screen, and the same draw data goes to imterm and to OpenGL
// everywhere else. It is exact enough to judge a layout by, not a copy of what a graphics card does (no filtering of textures).
#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "app/textures.h"
#include "imgui.h"

namespace imw {

struct Picture {
    int width = 0, height = 0;
    std::vector<unsigned char> rgba;                 // width * height * 4
};

class SoftRenderer : public TextureHost {
public:
    // Paint the draw data over a picture of this size cleared to the colour. Handles the font's texture too.
    Picture render(ImDrawData* data, int width, int height, ImU32 clear);

    // Before the first frame, with ImGui's fonts added: with an ImGui older than 1.92 the font's picture is made and given its id now (newer
    // ones ask for it in the draw data).
    void prepare();

    ImTextureID create(const unsigned char* rgba, int width, int height) override;
    void update(ImTextureID texture, int x, int y, int width, int height, const unsigned char* rgba) override;
    void destroy(ImTextureID texture) override;

private:
    struct Texture {
        int width = 0, height = 0;
        std::vector<unsigned char> rgba;
    };
    void take_textures(ImDrawData* data);
    std::map<uintptr_t, Texture> textures_;
    static constexpr uintptr_t FONT_TEXTURE = 1;           // (the pictures made for others start after it)
    uintptr_t next_ = 1;
};

// A PNG of the picture, written uncompressed (a viewer does not mind). False if the file could not be written.
bool write_png(const std::string& path, const Picture& picture);

}  // namespace imw

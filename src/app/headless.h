// ImGui with no window and no console: the program's frames are made in memory and painted by SoftRenderer. For looking at the program
// with no screen (--snapshot) and for the tests, which can type, move the mouse and read the pixels.
#pragma once

#include <string>

#include "app/app.h"
#include "app/soft_render.h"
#include "imgui.h"

namespace imw {

// The look of the program's windows (the same for every way of running it).
void setup_imgui(float scale, bool antialias = true);

class Headless {
public:
    Headless(int width, int height, float scale = 1.0f, bool antialias = true);
    ~Headless();
    Headless(const Headless&) = delete;
    Headless& operator=(const Headless&) = delete;

    void type(const std::string& text);                        // characters as typed, for the next frame
    void key(ImGuiKey key);                                    // a key pressed and let go, for the next frame
    void mouse_to(float x, float y);
    void mouse_button(bool down);
    void wheel(float notches);
    void resize(int width, int height);

    void frame(App& app);                                      // one frame of the program (the app must outlive this, which takes back its textures)
    Picture paint();                                           // the last frame, painted

    SoftRenderer& renderer() { return soft_; }

private:
    int width_, height_;
    SoftRenderer soft_;
    ImGuiContext* context_ = nullptr;
    App* app_ = nullptr;
};

// The colour of one pixel of a picture, as 0xAABBGGRR (ImGui's own order).
ImU32 pixel_of(const Picture& picture, int x, int y);

}  // namespace imw

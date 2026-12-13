#include "app/headless.h"

#include "app/theme.h"
#include "app/ui_font.h"

namespace imw {

void setup_imgui(float scale, bool antialias) {
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;                                 // windows are put where the program puts them, every time
    constexpr float FONT_PIXELS = 16.0f;
#if IMGUI_VERSION_NUM >= 19200
    if (!add_ui_font(io, FONT_PIXELS)) io.Fonts->AddFontDefault();         // the size follows FontScaleMain, below
#else
    if (!add_ui_font(io, FONT_PIXELS * scale)) io.Fonts->AddFontDefault();    // an older ImGui makes the atlas once: at the size wanted
#endif
    ImGui::StyleColorsDark();
    ImGuiStyle& style = ImGui::GetStyle();
    style.WindowRounding = 6;
    style.FrameRounding = 4;
    style.WindowBorderSize = 1;
    style.Colors[ImGuiCol_WindowBg] = ImVec4(0.04f, 0.06f, 0.09f, 0.86f);
    style.ScaleAllSizes(scale);
    // Without antialiasing a line takes half the points, and every one of them is sent: for a slow link (ssh), or a big window
    style.AntiAliasedLines = antialias;
    style.AntiAliasedLinesUseTex = antialias;
    style.AntiAliasedFill = antialias;
#if IMGUI_VERSION_NUM >= 19200
    style.FontScaleMain = scale;
#endif
}

Headless::Headless(int width, int height, float scale, bool antialias) : width_(width), height_(height) {
    context_ = ImGui::CreateContext();
    setup_imgui(scale, antialias);
    ImGuiIO& io = ImGui::GetIO();
    io.DisplaySize = ImVec2((float)width, (float)height);
    io.DeltaTime = 1.0f / 60.0f;
    io.BackendFlags |= ImGuiBackendFlags_RendererHasVtxOffset;
#if IMGUI_VERSION_NUM >= 19200
    io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures;
#else
    unsigned char* pixels = nullptr;
    int atlas_w = 0, atlas_h = 0;
    io.Fonts->GetTexDataAsRGBA32(&pixels, &atlas_w, &atlas_h);
#endif
    soft_.prepare();
}

Headless::~Headless() {
    if (app_) app_->set_texture_host(nullptr);
    ImGui::DestroyContext(context_);
}

void Headless::type(const std::string& text) {
    for (const char c : text) ImGui::GetIO().AddInputCharacter((unsigned int)(unsigned char)c);
}
void Headless::key(ImGuiKey k) {
    ImGui::GetIO().AddKeyEvent(k, true);
    ImGui::GetIO().AddKeyEvent(k, false);
}
void Headless::mouse_to(float x, float y) { ImGui::GetIO().AddMousePosEvent(x, y); }
void Headless::mouse_button(bool down) { ImGui::GetIO().AddMouseButtonEvent(0, down); }
void Headless::wheel(float notches) { ImGui::GetIO().AddMouseWheelEvent(0, notches); }
void Headless::resize(int width, int height) {
    width_ = width;
    height_ = height;
    ImGui::GetIO().DisplaySize = ImVec2((float)width, (float)height);
}

void Headless::frame(App& app) {
    app_ = &app;
    app.set_texture_host(&soft_);
    ImGui::NewFrame();
    app.frame();
    ImGui::Render();
}

Picture Headless::paint() { return soft_.render(ImGui::GetDrawData(), width_, height_, COLOUR_WATER); }

ImU32 pixel_of(const Picture& picture, int x, int y) {
    if (x < 0 || y < 0 || x >= picture.width || y >= picture.height) return 0;
    const unsigned char* p = &picture.rgba[((size_t)y * picture.width + x) * 4];
    return IM_COL32(p[0], p[1], p[2], p[3]);
}

}  // namespace imw

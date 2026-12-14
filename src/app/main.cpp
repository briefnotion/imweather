// imweather: an overhead map of where you are, with the real-time rain on it, drawn with Dear ImGui. Run inside an imterm console it
// is drawn by imterm (the program runs where it was started, even over ssh, and only what ImGui drew is sent); run anywhere else it
// opens a window of its own.
//
//   imweather [--settings FILE] [--basemap FILE] [--offline] [--no-cache] [--stats] [--no-aa]
//             [--window] [--width N] [--height N] [--scale X] [--snapshot FILE [--frames N] [--keys TEXT]]
//
//   --window   a window of its own, even inside imterm        --scale X   bigger (or smaller) letters and buttons, 1 is the usual
//   --no-aa    lines without antialiasing: half the points to send, for a slow link
//   --stats    the size of the drawing and how long it took, on the view card (and in --snapshot, on stderr)
//
// Keys: + - zoom, w a s d or the arrows move, / go to a place, m save a place, f follow the car, h heading up, g grid, n city names,
// k the key to the rain, q quit. The mouse wheel zooms, a drag moves the map.
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <algorithm>
#include <cstring>
#include <string>

#include "app/app.h"
#include "app/headless.h"
#include "app/soft_render.h"
#include "app/theme.h"
#include "app/ui_font.h"
#include "imgui.h"
#include "imgui_impl_glfw.h"
#include "imgui_impl_imterm.h"
#include "imgui_impl_opengl3.h"
#include <GLFW/glfw3.h>

namespace {

using imw::App;
using imw::setup_imgui;

// The radar's picture in imterm's hands.
class ImtermTextures : public imw::TextureHost {
public:
    ImTextureID create(const unsigned char* rgba, int width, int height) override { return ImGui_ImplImterm_CreateTexture(rgba, width, height); }
    void update(ImTextureID texture, int x, int y, int width, int height, const unsigned char* rgba) override {
        ImGui_ImplImterm_UpdateTexture(texture, x, y, width, height, rgba);
    }
    void destroy(ImTextureID texture) override { ImGui_ImplImterm_DestroyTexture(texture); }
};

// ... and in OpenGL's, in a window of our own.
class GlTextures : public imw::TextureHost {
public:
    ImTextureID create(const unsigned char* rgba, int width, int height) override {
        GLuint id = 0;
        glGenTextures(1, &id);
        glBindTexture(GL_TEXTURE_2D, id);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
        return (ImTextureID)(intptr_t)id;
    }
    void update(ImTextureID texture, int x, int y, int width, int height, const unsigned char* rgba) override {
        glBindTexture(GL_TEXTURE_2D, (GLuint)(intptr_t)texture);
        glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
        glTexSubImage2D(GL_TEXTURE_2D, 0, x, y, width, height, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
    }
    void destroy(ImTextureID texture) override {
        const GLuint id = (GLuint)(intptr_t)texture;
        glDeleteTextures(1, &id);
    }
};

int run_inside(App& app, float scale, bool antialias) {
    ImGui::CreateContext();
    setup_imgui(scale, antialias);
    ImGui_ImplImterm_SetClearColor(imw::COLOUR_WATER);
    // The console hands down its look (rasfled's, in a car) and the library sets ImGui's style from it; what the program keeps of its own is
    // the antialiasing option (off for a slow link), and --scale, which now multiplies the console's text size (its font is drawn at
    // that size, as the font here is 16 pixels at a scale of 1).
    ImGui_ImplImterm_SetStyleHook([antialias, scale](ImGuiStyle& style) {
        if (!antialias) style.AntiAliasedLines = style.AntiAliasedLinesUseTex = style.AntiAliasedFill = false;
#if IMGUI_VERSION_NUM >= 19200
        const float host_pixels = ImGui_ImplImterm_Theme().FONT_SIZE;        // (0: the console gave none)
        if (host_pixels >= 8.0f && host_pixels <= 64.0f) style.FontScaleMain = scale * host_pixels / imw::FONT_PIXELS;
#else
        (void)style, (void)scale;           // (an older ImGui makes its font once, before the console has said anything: it keeps its size)
#endif
    });
    if (ImGui_ImplImterm_Init() == false) {
        ImGui::DestroyContext();
        return 1;
    }
    ImtermTextures textures;
    app.set_texture_host(&textures);
    while (ImGui_ImplImterm_QuitRequested() == false && app.quit_requested() == false) {
        ImGui_ImplImterm_NewFrame();
        ImGui_ImplImterm_SetClearColor(imw::ink(imw::COLOUR_WATER));       // (the water: it follows the screen's colours)
        ImGui::NewFrame();
        app.frame();
        ImGui::Render();
        ImGui_ImplImterm_RenderDrawData(ImGui::GetDrawData());
        ImGui_ImplImterm_WaitEvent(app.animating() ? 16 : 100);
    }
    app.shutdown();
    app.set_texture_host(nullptr);
    ImGui_ImplImterm_Shutdown();
    ImGui::DestroyContext();
    return 0;
}

// No window and no console: the frames are painted in memory, and the last is written as a PNG. For looking at the program with no
// screen (and for the tests): --snapshot FILE [--frames N] [--keys TEXT, typed before the first frame]
int run_snapshot(App& app, const std::string& file, int width, int height, float scale, bool antialias, int frames, const std::string& keys, bool stats) {
    imw::Headless headless(width, height, scale, antialias);
    headless.type(keys);
    for (int i = 0; i < frames; i++) {
        const auto start = std::chrono::steady_clock::now();
        headless.frame(app);
        if (stats) {                      // what the last frame was made of, and how long it took (imterm drops frames over its limits)
            const ImDrawData* data = ImGui::GetDrawData();
            int commands = 0;
            for (int n = 0; n < data->CmdListsCount; n++) commands += data->CmdLists[n]->CmdBuffer.Size;
            std::fprintf(stderr, "frame %d: %d vertices, %d indices, %d commands, %.1f ms\n", i + 1, data->TotalVtxCount, data->TotalIdxCount, commands,
                         std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count());
        }
    }
    app.shutdown();
    if (!imw::write_png(file, headless.paint())) {
        std::fprintf(stderr, "imweather: could not write %s\n", file.c_str());
        return 1;
    }
    return 0;
}

int run_window(App& app, int width, int height, float scale, bool antialias) {
    if (glfwInit() == 0) {
        std::fprintf(stderr, "imweather: no window could be opened (and this is not an imterm console)\n");
        return 1;
    }
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 0);
    GLFWwindow* window = glfwCreateWindow(width, height, "imweather", nullptr, nullptr);
    if (window == nullptr) {
        std::fprintf(stderr, "imweather: no window could be opened\n");
        glfwTerminate();
        return 1;
    }
    glfwMakeContextCurrent(window);
    glfwSwapInterval(1);

    ImGui::CreateContext();
    setup_imgui(scale, antialias);
    ImGui_ImplGlfw_InitForOpenGL(window, true);
    ImGui_ImplOpenGL3_Init("#version 130");
    GlTextures textures;
    app.set_texture_host(&textures);

    while (glfwWindowShouldClose(window) == 0 && app.quit_requested() == false) {
        if (app.animating()) glfwPollEvents();
        else glfwWaitEventsTimeout(0.1);
        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();
        app.frame();
        ImGui::Render();
        int w = 0, h = 0;
        glfwGetFramebufferSize(window, &w, &h);
        glViewport(0, 0, w, h);
        const ImVec4 water = ImGui::ColorConvertU32ToFloat4(imw::COLOUR_WATER);
        glClearColor(water.x, water.y, water.z, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
        glfwSwapBuffers(window);
    }
    app.shutdown();
    app.set_texture_host(nullptr);

    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();
    glfwDestroyWindow(window);
    glfwTerminate();
    return 0;
}

}  // namespace

int main(int argc, char** argv) {
    imw::AppOptions options;
    bool want_window = false;
    int width = 1280, height = 800;
    float scale = 1.0f;
    bool antialias = true;
    std::string snapshot, keys;
    int frames = 3;
    for (int i = 1; i < argc; i++) {
        const std::string arg = argv[i];
        const bool has_value = i + 1 < argc;
        if (arg == "--window") want_window = true;
        else if (arg == "--offline") options.offline = true;
        else if (arg == "--no-cache") options.no_cache = true;
        else if (arg == "--stats") options.stats = true;
        else if (arg == "--no-aa") antialias = false;
        else if (arg == "--settings" && has_value) options.settings_path = argv[++i];
        else if (arg == "--basemap" && has_value) options.basemap_path = argv[++i];
        else if (arg == "--width" && has_value) width = std::max(200, std::atoi(argv[++i]));
        else if (arg == "--height" && has_value) height = std::max(200, std::atoi(argv[++i]));
        else if (arg == "--snapshot" && has_value) snapshot = argv[++i];
        else if (arg == "--frames" && has_value) frames = std::max(1, std::atoi(argv[++i]));
        else if (arg == "--keys" && has_value) keys = argv[++i];
        else if (arg == "--scale" && has_value) scale = std::min(4.0f, std::max(0.5f, (float)std::atof(argv[++i])));
        else {
            std::fprintf(stderr, "imweather [--settings FILE] [--basemap FILE] [--offline] [--no-cache] [--stats] [--no-aa] [--window] [--width N] [--height N] [--scale X] [--snapshot FILE [--frames N] [--keys TEXT]]\n");
            return arg == "--help" || arg == "-h" ? 0 : 2;
        }
    }

    App app;
    app.init(options);
    if (!snapshot.empty()) return run_snapshot(app, snapshot, width, height, scale, antialias, frames, keys, options.stats);
    if (want_window == false && ImGui_ImplImterm_Detect()) {
        if (run_inside(app, scale, antialias) == 0) return 0;
    }
    return run_window(app, width, height, scale, antialias);
}

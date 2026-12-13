#include "app/soft_render.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace imw {

ImTextureID SoftRenderer::create(const unsigned char* rgba, int width, int height) {
    Texture t;
    t.width = width;
    t.height = height;
    t.rgba.assign(rgba, rgba + (size_t)width * height * 4);
    const uintptr_t id = 0x1000 + next_++;                  // (not the numbers ImGui's own textures are given)
    textures_[id] = std::move(t);
    return (ImTextureID)id;
}

void SoftRenderer::update(ImTextureID texture, int x, int y, int width, int height, const unsigned char* rgba) {
    auto it = textures_.find((uintptr_t)texture);
    if (it == textures_.end()) return;
    Texture& t = it->second;
    for (int row = 0; row < height; row++) {
        if (y + row < 0 || y + row >= t.height) continue;
        for (int col = 0; col < width; col++) {
            if (x + col < 0 || x + col >= t.width) continue;
            std::copy_n(rgba + ((size_t)row * width + col) * 4, 4, &t.rgba[((size_t)(y + row) * t.width + (x + col)) * 4]);
        }
    }
}

void SoftRenderer::destroy(ImTextureID texture) { textures_.erase((uintptr_t)texture); }

void SoftRenderer::prepare() {
#if IMGUI_VERSION_NUM < 19200
    if (textures_.count(FONT_TEXTURE) == 0) {                 // before 1.92 the font's picture is made once, here, and the renderer is told which it is
        unsigned char* pixels = nullptr;
        int w = 0, h = 0;
        ImGui::GetIO().Fonts->GetTexDataAsRGBA32(&pixels, &w, &h);
        Texture& t = textures_[FONT_TEXTURE];
        t.width = w;
        t.height = h;
        t.rgba.assign(pixels, pixels + (size_t)w * h * 4);
        ImGui::GetIO().Fonts->SetTexID((ImTextureID)(uintptr_t)FONT_TEXTURE);
    }
#endif
}

void SoftRenderer::take_textures(ImDrawData* data) {
#if IMGUI_VERSION_NUM >= 19200
    if (data->Textures == nullptr) return;
    for (ImTextureData* tex : *data->Textures) {
        if (tex->Status == ImTextureStatus_WantCreate || tex->Status == ImTextureStatus_WantUpdates) {
            const bool alpha_only = tex->Format == ImTextureFormat_Alpha8;
            const uintptr_t id = tex->Status == ImTextureStatus_WantCreate ? 0x100 + next_++ : (uintptr_t)tex->GetTexID();
            Texture& t = textures_[id];
            t.width = tex->Width;
            t.height = tex->Height;
            t.rgba.resize((size_t)t.width * t.height * 4);
            // (the whole of it again each time: the font's texture is small)
            for (int y = 0; y < t.height; y++)
                for (int x = 0; x < t.width; x++) {
                    unsigned char* out = &t.rgba[((size_t)y * t.width + x) * 4];
                    if (alpha_only) {
                        out[0] = out[1] = out[2] = 255;
                        out[3] = tex->Pixels[(size_t)y * tex->GetPitch() + x];
                    } else {
                        std::copy_n(&tex->Pixels[(size_t)y * tex->GetPitch() + (size_t)x * 4], 4, out);
                    }
                }
            tex->SetTexID((ImTextureID)id);
            tex->SetStatus(ImTextureStatus_OK);
        } else if (tex->Status == ImTextureStatus_WantDestroy && tex->UnusedFrames > 0) {
            textures_.erase((uintptr_t)tex->GetTexID());
            tex->SetTexID(ImTextureID_Invalid);
            tex->SetStatus(ImTextureStatus_Destroyed);
        }
    }
#else
    prepare();
    (void)data;
#endif
}

Picture SoftRenderer::render(ImDrawData* data, int width, int height, ImU32 clear) {
    Picture picture;
    picture.width = width;
    picture.height = height;
    picture.rgba.resize((size_t)width * height * 4);
    for (size_t i = 0; i < picture.rgba.size(); i += 4) {
        picture.rgba[i] = (unsigned char)(clear & 0xFF);
        picture.rgba[i + 1] = (unsigned char)((clear >> 8) & 0xFF);
        picture.rgba[i + 2] = (unsigned char)((clear >> 16) & 0xFF);
        picture.rgba[i + 3] = 255;
    }
    take_textures(data);
    if (data == nullptr) return picture;

    for (int n = 0; n < data->CmdListsCount; n++) {
        const ImDrawList* list = data->CmdLists[n];
        for (const ImDrawCmd& cmd : list->CmdBuffer) {
            if (cmd.UserCallback != nullptr) continue;
            const Texture* texture = nullptr;
            auto found = textures_.find((uintptr_t)cmd.GetTexID());
            if (found != textures_.end()) texture = &found->second;
            const int clip_x0 = std::max(0, (int)std::floor(cmd.ClipRect.x)), clip_y0 = std::max(0, (int)std::floor(cmd.ClipRect.y));
            const int clip_x1 = std::min(width, (int)std::ceil(cmd.ClipRect.z)), clip_y1 = std::min(height, (int)std::ceil(cmd.ClipRect.w));
            if (clip_x1 <= clip_x0 || clip_y1 <= clip_y0) continue;
            for (unsigned int i = 0; i + 2 < cmd.ElemCount; i += 3) {
                const ImDrawVert& a = list->VtxBuffer[list->IdxBuffer[cmd.IdxOffset + i] + cmd.VtxOffset];
                const ImDrawVert& b = list->VtxBuffer[list->IdxBuffer[cmd.IdxOffset + i + 1] + cmd.VtxOffset];
                const ImDrawVert& c = list->VtxBuffer[list->IdxBuffer[cmd.IdxOffset + i + 2] + cmd.VtxOffset];
                const float area = (b.pos.x - a.pos.x) * (c.pos.y - a.pos.y) - (b.pos.y - a.pos.y) * (c.pos.x - a.pos.x);
                if (std::fabs(area) < 1e-9f) continue;
                const int x0 = std::max(clip_x0, (int)std::floor(std::min({a.pos.x, b.pos.x, c.pos.x})));
                const int x1 = std::min(clip_x1, (int)std::ceil(std::max({a.pos.x, b.pos.x, c.pos.x})));
                const int y0 = std::max(clip_y0, (int)std::floor(std::min({a.pos.y, b.pos.y, c.pos.y})));
                const int y1 = std::min(clip_y1, (int)std::ceil(std::max({a.pos.y, b.pos.y, c.pos.y})));
                const float inverse = 1.0f / area;
                for (int y = y0; y < y1; y++) {
                    for (int x = x0; x < x1; x++) {
                        const float px = x + 0.5f, py = y + 0.5f;
                        // (barycentric weights; a sample on an edge counts as inside)
                        const float wa = ((b.pos.x - px) * (c.pos.y - py) - (b.pos.y - py) * (c.pos.x - px)) * inverse;
                        const float wb = ((c.pos.x - px) * (a.pos.y - py) - (c.pos.y - py) * (a.pos.x - px)) * inverse;
                        const float wc = 1.0f - wa - wb;
                        if (wa < -1e-4f || wb < -1e-4f || wc < -1e-4f) continue;
                        float r = 1, g = 1, bl = 1, al = 1;
                        if (texture != nullptr && !texture->rgba.empty()) {
                            const float u = wa * a.uv.x + wb * b.uv.x + wc * c.uv.x, v = wa * a.uv.y + wb * b.uv.y + wc * c.uv.y;
                            const int tx = std::max(0, std::min(texture->width - 1, (int)std::floor(u * texture->width)));
                            const int ty = std::max(0, std::min(texture->height - 1, (int)std::floor(v * texture->height)));
                            const unsigned char* t = &texture->rgba[((size_t)ty * texture->width + tx) * 4];
                            r = t[0] / 255.0f; g = t[1] / 255.0f; bl = t[2] / 255.0f; al = t[3] / 255.0f;
                        }
                        // the vertices' colours, blended by the weights
                        auto channel = [&](int shift) {
                            return (wa * (float)((a.col >> shift) & 0xFF) + wb * (float)((b.col >> shift) & 0xFF) + wc * (float)((c.col >> shift) & 0xFF)) / 255.0f;
                        };
                        const float alpha = channel(IM_COL32_A_SHIFT) * al;
                        if (alpha <= 0) continue;
                        unsigned char* out = &picture.rgba[((size_t)y * width + x) * 4];
                        const float src[3] = {channel(IM_COL32_R_SHIFT) * r, channel(IM_COL32_G_SHIFT) * g, channel(IM_COL32_B_SHIFT) * bl};
                        for (int k = 0; k < 3; k++) out[k] = (unsigned char)std::lround(std::min(255.0f, src[k] * alpha * 255.0f + out[k] * (1.0f - alpha)));
                    }
                }
            }
        }
    }
    return picture;
}

namespace {

uint32_t crc32_of(const unsigned char* data, size_t size, uint32_t crc = 0) {
    static uint32_t table[256];
    static bool made = false;
    if (!made) {
        for (uint32_t i = 0; i < 256; i++) {
            uint32_t c = i;
            for (int k = 0; k < 8; k++) c = (c & 1) ? 0xEDB88320u ^ (c >> 1) : c >> 1;
            table[i] = c;
        }
        made = true;
    }
    crc = ~crc;
    for (size_t i = 0; i < size; i++) crc = table[(crc ^ data[i]) & 0xFF] ^ (crc >> 8);
    return ~crc;
}

void put32(std::vector<unsigned char>& out, uint32_t v) {
    for (int shift = 24; shift >= 0; shift -= 8) out.push_back((unsigned char)(v >> shift));
}

void chunk(std::vector<unsigned char>& out, const char* type, const std::vector<unsigned char>& body) {
    put32(out, (uint32_t)body.size());
    std::vector<unsigned char> typed(type, type + 4);
    typed.insert(typed.end(), body.begin(), body.end());
    out.insert(out.end(), typed.begin(), typed.end());
    put32(out, crc32_of(typed.data(), typed.size()));
}

}  // namespace

bool write_png(const std::string& path, const Picture& picture) {
    std::vector<unsigned char> raw;                         // each row with its filter byte (0: none)
    for (int y = 0; y < picture.height; y++) {
        raw.push_back(0);
        raw.insert(raw.end(), picture.rgba.begin() + (size_t)y * picture.width * 4, picture.rgba.begin() + (size_t)(y + 1) * picture.width * 4);
    }
    std::vector<unsigned char> z = {0x78, 0x01};            // zlib: stored blocks
    for (size_t at = 0; at < raw.size() || at == 0;) {
        const size_t n = std::min<size_t>(65535, raw.size() - at);
        const bool last = at + n >= raw.size();
        z.push_back(last ? 1 : 0);
        z.push_back((unsigned char)(n & 0xFF)); z.push_back((unsigned char)(n >> 8));
        z.push_back((unsigned char)(~n & 0xFF)); z.push_back((unsigned char)((~n >> 8) & 0xFF));
        z.insert(z.end(), raw.begin() + at, raw.begin() + at + n);
        at += n;
        if (last) break;
    }
    uint32_t a = 1, b = 0;
    for (unsigned char c : raw) { a = (a + c) % 65521; b = (b + a) % 65521; }
    put32(z, (b << 16) | a);

    std::vector<unsigned char> out = {0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A};
    std::vector<unsigned char> header;
    put32(header, (uint32_t)picture.width);
    put32(header, (uint32_t)picture.height);
    header.insert(header.end(), {8, 6, 0, 0, 0});           // 8 bits, RGBA
    chunk(out, "IHDR", header);
    chunk(out, "IDAT", z);
    chunk(out, "IEND", {});
    FILE* file = std::fopen(path.c_str(), "wb");
    if (file == nullptr) return false;
    const bool ok = std::fwrite(out.data(), 1, out.size(), file) == out.size();
    return std::fclose(file) == 0 && ok;
}

}  // namespace imw

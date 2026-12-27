// ZenClient Launcher - its own look: settings, their panel and the background.
// Included from launcher.cpp inside its anonymous namespace. Kept in ZenClient\launcher_ui.ini; own looks in
// ZenClient\configs\launcher (that folder survives every update, also of older launchers).

struct Look {
    int bg = 0;                     // 0 moving lights, 1 gradient, 2 one colour, 3 own picture, 4 waves, 5 space
    float bg1[3] = {0.031f, 0.035f, 0.047f}, bg2[3] = {0.10f, 0.05f, 0.20f};
    float angle = 59.f;             // of the gradient
    float light = 1.f, lightSize = 1.f;      // brightness and size of the lights
    bool ownLights = false;
    float light1[3] = {0.27f, 0.87f, 0.55f}, light2[3] = {0.25f, 0.35f, 0.75f};
    std::string image;              // full path
    float dim = 0.40f;              // darkness over the picture
    bool imageBlur = false;
    float zoom = 1.f, imgX = 0.5f, imgY = 0.5f;
    int pattern = 0;                // 0 none, 1 dots, 2 grid, 3 lines, 4 honeycomb, 5 screen
    float patternA = 0.25f, vignette = 0.f, parallax = 0.f, speed = 1.f;
    int particles = 1;              // 0 none, 1 sparks, 2 snow, 3 petals, 4 rain, 5 bubbles, 6 stars, 7 symbols
    float pCount = 1.f, pSize = 1.f, pSpeed = 1.f, pAlpha = 1.f;
    bool ownPart = false;
    float partCol[3] = {1.f, 1.f, 1.f};
    bool ownAccent = false;         // otherwise the accent colour of the menu in the game
    float accent[3] = {0.27f, 0.87f, 0.55f};
    bool rainbow = false;
    float rainbowSpeed = 1.f;
    bool glass = true;
    float blur = 0.62f, saturation = 1.25f;
    float density = 0.5f, radius = 18.f;
    float panel[3] = {0.059f, 0.067f, 0.086f};
    float border = 1.f, borderA = 0.09f;
    bool borderAccent = false;
    int button = 0;                 // 0 filled, 1 gradient, 2 outline, 3 glass, 4 neon, 5 flat
    float btnH = 76.f, btnGlow = 1.f, btnRadius = 16.f, colW = 312.f;
    bool btnOwnRadius = false, btnCenter = false, btnPulse = false, btnShine = false, btnSub = true, ownBtn2 = false;
    float btn2[3] = {0.35f, 0.45f, 1.f};
    int icon = 0;                   // 0 play, 1 lightning, 2 door, 3 arrows, 4 none
    bool left = false;              // start button and channels on the left
    bool news = true, pills = true, motion = true;
    bool pillVer = true, pillChan = true, pillSys = true, pillTime = false, tagShow = true;
    int head = 0, titleFx = 0;      // left, middle, right; plain, gradient, rainbow, glow
    float titleSize = 1.f;
    bool ownText = false;
    float text[3] = {0.94f, 0.95f, 0.97f};
    int font = 0, intro = 0;        // intro: 0 from the sides, 1 fade, 2 at once
    float winW = 900.f, winH = 540.f;
    std::string tag = "G R A N N Y   L E G A C Y", title1 = "Zen", title2 = "Client", play = "Играть", sub, note;
};
Look g_look;
float g_menuAccent[3];              // from config.ini
bool g_lookOpen = false;
int g_lookTab = 0;
float g_lookDirty = -1.f;

struct LookKey { const char* key; char type; void* ptr; float lo, hi; };   // b, i, f, c = three colours, s
const LookKey kLook[] = {
    {"background", 'i', &g_look.bg, 0, 5}, {"color1", 'c', g_look.bg1, 0, 1}, {"color2", 'c', g_look.bg2, 0, 1}, {"light", 'f', &g_look.light, 0, 2},
    {"image", 's', &g_look.image, 0, 1000}, {"image_dim", 'f', &g_look.dim, 0, 0.95f}, {"image_blur", 'b', &g_look.imageBlur, 0, 1}, {"particles", 'i', &g_look.particles, 0, 7},
    {"own_accent", 'b', &g_look.ownAccent, 0, 1}, {"accent", 'c', g_look.accent, 0, 1}, {"glass", 'b', &g_look.glass, 0, 1}, {"density", 'f', &g_look.density, 0.1f, 1},
    {"radius", 'f', &g_look.radius, 0, 28}, {"button", 'i', &g_look.button, 0, 5}, {"left", 'b', &g_look.left, 0, 1}, {"news", 'b', &g_look.news, 0, 1},
    {"pills", 'b', &g_look.pills, 0, 1}, {"motion", 'b', &g_look.motion, 0, 1}, {"tag", 's', &g_look.tag, 0, 90}, {"title1", 's', &g_look.title1, 0, 60},
    {"title2", 's', &g_look.title2, 0, 60}, {"play", 's', &g_look.play, 0, 72},
    // since 3.0.7
    {"angle", 'f', &g_look.angle, 0, 360}, {"light_size", 'f', &g_look.lightSize, 0.4f, 2}, {"own_lights", 'b', &g_look.ownLights, 0, 1}, {"light1", 'c', g_look.light1, 0, 1}, {"light2", 'c', g_look.light2, 0, 1},
    {"image_zoom", 'f', &g_look.zoom, 1, 3}, {"image_x", 'f', &g_look.imgX, 0, 1}, {"image_y", 'f', &g_look.imgY, 0, 1},
    {"pattern", 'i', &g_look.pattern, 0, 5}, {"pattern_alpha", 'f', &g_look.patternA, 0.05f, 1}, {"vignette", 'f', &g_look.vignette, 0, 1}, {"parallax", 'f', &g_look.parallax, 0, 1}, {"speed", 'f', &g_look.speed, 0.1f, 4},
    {"part_count", 'f', &g_look.pCount, 0.2f, 4}, {"part_size", 'f', &g_look.pSize, 0.4f, 3}, {"part_speed", 'f', &g_look.pSpeed, 0.1f, 4}, {"part_alpha", 'f', &g_look.pAlpha, 0.1f, 2}, {"own_part", 'b', &g_look.ownPart, 0, 1}, {"part_color", 'c', g_look.partCol, 0, 1},
    {"rainbow", 'b', &g_look.rainbow, 0, 1}, {"rainbow_speed", 'f', &g_look.rainbowSpeed, 0.1f, 5}, {"blur", 'f', &g_look.blur, 0, 1}, {"saturation", 'f', &g_look.saturation, 0, 2},
    {"panel_color", 'c', g_look.panel, 0, 1}, {"border", 'f', &g_look.border, 0, 4}, {"border_alpha", 'f', &g_look.borderA, 0.02f, 1}, {"border_accent", 'b', &g_look.borderAccent, 0, 1},
    {"button_height", 'f', &g_look.btnH, 60, 96}, {"button_glow", 'f', &g_look.btnGlow, 0, 2}, {"button_own_radius", 'b', &g_look.btnOwnRadius, 0, 1}, {"button_radius", 'f', &g_look.btnRadius, 0, 48}, {"column", 'f', &g_look.colW, 260, 380},
    {"button_center", 'b', &g_look.btnCenter, 0, 1}, {"button_pulse", 'b', &g_look.btnPulse, 0, 1}, {"button_shine", 'b', &g_look.btnShine, 0, 1}, {"button_sub", 'b', &g_look.btnSub, 0, 1}, {"button_own2", 'b', &g_look.ownBtn2, 0, 1}, {"button_color2", 'c', g_look.btn2, 0, 1}, {"icon", 'i', &g_look.icon, 0, 4},
    {"pill_version", 'b', &g_look.pillVer, 0, 1}, {"pill_channel", 'b', &g_look.pillChan, 0, 1}, {"pill_system", 'b', &g_look.pillSys, 0, 1}, {"pill_time", 'b', &g_look.pillTime, 0, 1}, {"tag_show", 'b', &g_look.tagShow, 0, 1},
    {"head", 'i', &g_look.head, 0, 2}, {"title_fx", 'i', &g_look.titleFx, 0, 3}, {"title_size", 'f', &g_look.titleSize, 0.6f, 1.2f}, {"own_text", 'b', &g_look.ownText, 0, 1}, {"text_color", 'c', g_look.text, 0, 1},
    {"font", 'i', &g_look.font, 0, 7}, {"intro", 'i', &g_look.intro, 0, 2}, {"window_w", 'f', &g_look.winW, 860, 1280}, {"window_h", 'f', &g_look.winH, 500, 760}, {"sub", 's', &g_look.sub, 0, 120}, {"note", 's', &g_look.note, 0, 380}};

struct FontDef { const char *name, *body, *semi, *bold; };      // files of Windows; Inter comes with the client
const FontDef kFonts[] = {{"Inter", "", "", ""}, {"Segoe UI", "segoeui.ttf", "seguisb.ttf", "segoeuib.ttf"}, {"Trebuchet", "trebuc.ttf", "trebucbd.ttf", "trebucbd.ttf"}, {"Verdana", "verdana.ttf", "verdanab.ttf", "verdanab.ttf"},
    {"Georgia", "georgia.ttf", "georgiab.ttf", "georgiab.ttf"}, {"Consolas", "consola.ttf", "consolab.ttf", "consolab.ttf"}, {"Comic Sans", "comic.ttf", "comicbd.ttf", "comicbd.ttf"}, {"Impact", "segoeui.ttf", "seguisb.ttf", "impact.ttf"}};

std::wstring Wide(const std::string& s) {
    int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0);
    std::wstring w(n, 0);
    MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), w.data(), n);
    return w;
}
void ApplyAccent() {
    memcpy(g_accent, g_look.ownAccent ? g_look.accent : g_menuAccent, sizeof g_accent);
    if (g_look.rainbow) ImGui::ColorConvertHSVtoRGB(std::fmod(g_time * 0.05f * g_look.rainbowSpeed, 1.f), 0.62f, 1.f, g_accent[0], g_accent[1], g_accent[2]);
}
void LookChanged() { g_lookDirty = 0.6f; ApplyAccent(); }

// A light look needs dark hints: the opposite of white and black in the controls.
bool LightLook() { return g_look.ownText && 0.299f * g_look.text[0] + 0.587f * g_look.text[1] + 0.114f * g_look.text[2] < 0.4f; }
ImU32 Soft(float a) { return LightLook() ? RGBA(0, 0, 0, a) : RGBA(255, 255, 255, a); }         // hover, thin lines
ImU32 Well(float a) { return RGBA(0, 0, 0, LightLook() ? a * 0.22f : a); }                       // the bed of a control

// ---- the settings as text: the file, own looks, the clipboard and the steps back all use it
std::string LookText(bool image) {
    std::string t;
    char b[96];
    for (auto& k : kLook) {
        if (k.type == 's') { if (image || k.ptr != &g_look.image) t += std::string(k.key) + "=" + *(std::string*)k.ptr + "\n"; continue; }
        if (k.type == 'b') snprintf(b, sizeof b, "%s=%d\n", k.key, *(bool*)k.ptr);
        else if (k.type == 'i') snprintf(b, sizeof b, "%s=%d\n", k.key, *(int*)k.ptr);
        else if (k.type == 'f') snprintf(b, sizeof b, "%s=%.3f\n", k.key, *(float*)k.ptr);
        else snprintf(b, sizeof b, "%s=%.3f %.3f %.3f\n", k.key, ((float*)k.ptr)[0], ((float*)k.ptr)[1], ((float*)k.ptr)[2]);
        t += b;
    }
    return t;
}
// Keys that are missing or damaged keep their value. Returns how many were understood.
int ReadLook(const std::string& text) {
    int known = 0;
    for (size_t a = 0; a < text.size();) {
        size_t z = std::min(text.find('\n', a), text.size());
        std::string l = text.substr(a, z - a);
        a = z + 1;
        while (!l.empty() && l.back() == '\r') l.pop_back();
        size_t q = l.find('=');
        if (q == std::string::npos) continue;
        std::string v = l.substr(q + 1);
        l.resize(q);
        auto num = [](const char* s, float lo, float hi, float old) { char* end; float x = strtof(s, &end); return end != s && x == x ? std::clamp(x, lo, hi) : old; };
        for (auto& k : kLook) {
            if (l != k.key) continue;
            ++known;
            if (k.type == 'b') *(bool*)k.ptr = atoi(v.c_str()) != 0;
            else if (k.type == 'i') *(int*)k.ptr = std::clamp(atoi(v.c_str()), (int)k.lo, (int)k.hi);
            else if (k.type == 'f') *(float*)k.ptr = num(v.c_str(), k.lo, k.hi, *(float*)k.ptr);
            else if (k.type == 's') { if (v.size() <= (size_t)k.hi) *(std::string*)k.ptr = v; }
            else {
                const char* s = v.c_str();
                for (int i = 0; i < 3 && s; ++i) { ((float*)k.ptr)[i] = num(s, 0, 1, ((float*)k.ptr)[i]); s = strchr(s, ' '); if (s) ++s; }
            }
        }
    }
    return known;
}
bool ReadText(const std::wstring& path, std::string& t) {
    t.clear();
    FILE* f = _wfopen(path.c_str(), L"rb");
    if (!f) return false;
    char b[4096];
    size_t n;
    while (t.size() < 65536 && (n = fread(b, 1, sizeof b, f)) > 0) t.append(b, n);
    fclose(f);
    return true;
}
bool WriteText(const std::wstring& path, const std::string& t) {
    FILE* f = _wfopen(path.c_str(), L"wb");
    if (!f) return false;
    bool ok = fwrite(t.data(), 1, t.size(), f) == t.size();
    return fclose(f) == 0 && ok;
}

std::vector<std::string> g_lookBack;     // steps back
std::string g_lookSaved;
void LoadLook() {
    memcpy(g_menuAccent, g_accent, sizeof g_accent);
    std::string t;
    if (ReadText(g_dir + L"ZenClient\\launcher_ui.ini", t)) ReadLook(t);
    g_lookSaved = LookText(true);
    ApplyAccent();
}
void SaveLook() {
    g_lookDirty = -1.f;
    std::string t = LookText(true);
    if (t == g_lookSaved) return;
    g_lookBack.push_back(g_lookSaved);
    if (g_lookBack.size() > 40) g_lookBack.erase(g_lookBack.begin());
    g_lookSaved = t;
    WriteText(g_dir + L"ZenClient\\launcher_ui.ini", t);
}
void LookUndo() {
    if (g_lookDirty > 0) SaveLook();
    if (g_lookBack.empty()) return;
    ReadLook(g_lookSaved = g_lookBack.back());
    g_lookBack.pop_back();
    WriteText(g_dir + L"ZenClient\\launcher_ui.ini", g_lookSaved);
    ApplyAccent();
}
// ------------------------------------------------------------------ the picture
ID3D11ShaderResourceView* g_pic = nullptr;
std::string g_picPath;              // what g_pic was made of (also after a failure: tried once)
int g_picW = 0, g_picH = 0;
template <class T> void Free(T*& p) { if (p) p->Release(); p = nullptr; }

// Decodes the file and scales it so that it covers the window.
void LoadPicture() {
    if (g_picPath == g_look.image && g_picW == W && g_picH == H) return;
    g_picW = W; g_picH = H;
    g_picPath = g_look.image;
    Free(g_pic);
    if (g_picPath.empty()) return;
    IWICImagingFactory* fac = nullptr; IWICBitmapDecoder* dec = nullptr; IWICBitmapFrameDecode* fr = nullptr; IWICBitmapScaler* sc = nullptr; IWICFormatConverter* cv = nullptr;
    UINT w = 0, h = 0;
    std::vector<uint8_t> px((size_t)W * H * 4);
    bool ok = SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&fac))) &&
              SUCCEEDED(fac->CreateDecoderFromFilename(Wide(g_picPath).c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnDemand, &dec)) &&
              SUCCEEDED(dec->GetFrame(0, &fr)) && SUCCEEDED(fr->GetSize(&w, &h)) && w && h;
    if (ok) {
        double k = std::max((double)W / w, (double)H / h);
        UINT sw = std::max<UINT>(W, (UINT)std::lround(w * k)), sh = std::max<UINT>(H, (UINT)std::lround(h * k));
        WICRect part{(INT)(sw - W) / 2, (INT)(sh - H) / 2, W, H};
        ok = sw < 20000 && sh < 20000 && SUCCEEDED(fac->CreateBitmapScaler(&sc)) && SUCCEEDED(sc->Initialize(fr, sw, sh, WICBitmapInterpolationModeFant)) &&
             SUCCEEDED(fac->CreateFormatConverter(&cv)) && SUCCEEDED(cv->Initialize(sc, GUID_WICPixelFormat32bppRGBA, WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeCustom)) &&
             SUCCEEDED(cv->CopyPixels(&part, W * 4, (UINT)px.size(), px.data()));
    }
    if (ok) {
        D3D11_TEXTURE2D_DESC td{};
        td.Width = W; td.Height = H; td.MipLevels = td.ArraySize = 1; td.Format = DXGI_FORMAT_R8G8B8A8_UNORM; td.SampleDesc.Count = 1; td.BindFlags = D3D11_BIND_SHADER_RESOURCE;
        D3D11_SUBRESOURCE_DATA sd{px.data(), (UINT)W * 4, 0};
        ID3D11Texture2D* t = nullptr;
        if (SUCCEEDED(g_dev->CreateTexture2D(&td, &sd, &t))) g_dev->CreateShaderResourceView(t, nullptr, &g_pic);
        Free(t);
    }
    Free(cv); Free(sc); Free(fr); Free(dec); Free(fac);
}
void ChoosePicture() {
    wchar_t p[1024] = {};
    OPENFILENAMEW o{};
    o.lStructSize = sizeof o; o.hwndOwner = g_hwnd; o.lpstrFile = p; o.nMaxFile = 1023;
    o.lpstrFilter = L"Картинки\0*.png;*.jpg;*.jpeg;*.bmp;*.gif;*.webp;*.tif;*.tiff\0Все файлы\0*.*\0";
    o.lpstrTitle = L"Фон лаунчера";
    o.Flags = OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR | OFN_HIDEREADONLY;
    if (!GetOpenFileNameW(&o)) return;
    g_look.image = Utf8(p);
    g_picPath.clear();
    LookChanged();
}

// ------------------------------------------------------------------ background
ImU32 Col(const float* c, float a = 1.f) { return ImGui::ColorConvertFloat4ToU32(ImVec4(c[0], c[1], c[2], a)); }
void DrawPattern(ImDrawList* bg, ImVec2 d) {
    const float a = g_look.patternA;
    const ImU32 c = RGBA(255, 255, 255, a * 0.22f);
    switch (g_look.pattern) {
    case 1: for (float y = 14; y < d.y; y += 26) for (float x = 14; x < d.x; x += 26) bg->AddRectFilled(ImVec2(x, y), ImVec2(x + 2, y + 2), c); break;
    case 2: for (float x = 40; x < d.x; x += 40) bg->AddLine(ImVec2(x, 0), ImVec2(x, d.y), c); for (float y = 40; y < d.y; y += 40) bg->AddLine(ImVec2(0, y), ImVec2(d.x, y), c); break;
    case 3: for (float x = -d.y; x < d.x; x += 26) bg->AddLine(ImVec2(x, d.y), ImVec2(x + d.y, 0), c); break;
    case 4: {
        const float r = 24, w = r * 1.7320508f;
        int row = 0;
        for (float y = 0; y < d.y + r; y += r * 1.5f, ++row) for (float x = row & 1 ? w * 0.5f : 0; x < d.x + w; x += w) {
            const ImVec2 p[4] = {ImVec2(x - w * 0.5f, y + r * 0.5f), ImVec2(x - w * 0.5f, y - r * 0.5f), ImVec2(x, y - r), ImVec2(x + w * 0.5f, y - r * 0.5f)};
            bg->AddPolyline(p, 4, c, 0, 1.f);
        }
        break;
    }
    case 5: for (float y = 0; y < d.y; y += 4) bg->AddRectFilled(ImVec2(0, y), ImVec2(d.x, y + 1.5f), RGBA(0, 0, 0, a * 0.7f)); break;
    }
}
void DrawParticles(ImDrawList* bg, ImVec2 d, float t0, float e, ImVec2 shift) {
    const Look& l = g_look;
    if (!l.particles) return;
    static const int base[] = {0, 9, 46, 22, 70, 18, 90, 34};
    const int n = std::clamp((int)std::lround(base[l.particles] * l.pCount), 1, 400);
    const float z = l.pSize;
    auto tint = [&](float r, float g, float b, float a) { a = std::clamp(a * l.pAlpha, 0.f, 1.f) * e; return l.ownPart ? Col(l.partCol, a) : ImGui::ColorConvertFloat4ToU32(ImVec4(r, g, b, a)); };
    for (int i = 0; i < n; ++i) {
        const float near01 = 0.4f + 0.2f * (i % 4), rnd = std::fmod(i * 0.6180f + 0.13f, 1.f), sx = shift.x * near01, sy = shift.y * near01;
        switch (l.particles) {
        case 1: {
            float t = std::fmod(t0 * (0.018f + 0.004f * (i % 4)) + i * 0.37f, 1.f), x = d.x * std::fmod(0.13f + i * 0.271f, 1.f) + 18 * std::sin(t0 * 0.4f + i);
            bg->AddCircleFilled(ImVec2(x + sx, d.y * (1.05f - 1.1f * t) + sy), (1.4f + (i % 3) * 0.7f) * z, tint(g_accent[0], g_accent[1], g_accent[2], 0.35f * std::sin(t * IM_PI)), 12);
            break;
        }
        case 2: {
            float t = std::fmod(t0 * (0.035f + 0.012f * (i % 5)) + i * 0.217f, 1.f), x = d.x * rnd + 14 * std::sin(t0 * 0.7f + i * 1.7f);
            bg->AddCircleFilled(ImVec2(x + sx, d.y * (1.04f * t - 0.02f) + sy), (1.2f + (i % 4) * 0.6f) * z, tint(1, 1, 1, 0.25f + 0.12f * (i % 4)), 10);
            break;
        }
        case 3: {
            float t = std::fmod(t0 * (0.030f + 0.008f * (i % 4)) + i * 0.317f, 1.f), an = t0 * (0.5f + 0.15f * (i % 3)) + i, r = (5.f + i % 4) * z;
            ImVec2 c(d.x * std::fmod(rnd + t * 0.25f, 1.f) + 26 * std::sin(t0 * 0.5f + i * 1.3f) + sx, d.y * (1.1f * t - 0.05f) + sy), u(std::cos(an) * r, std::sin(an) * r), v(-u.y * 0.55f, u.x * 0.55f);
            ImVec2 q[14];                                    // round at one end, pointed at the other
            for (int k = 0; k < 14; ++k) { const float an2 = k * IM_PI * 2 / 14, along = std::cos(an2), wide = std::sin(an2) * (1.f - 0.45f * along); q[k] = ImVec2(c.x + u.x * along + v.x * wide, c.y + u.y * along + v.y * wide); }
            bg->AddConvexPolyFilled(q, 14, tint(1.f, 0.68f, 0.80f, 0.60f));
            break;
        }
        case 4: {
            float t = std::fmod(t0 * (0.55f + 0.12f * (i % 5)) + i * 0.137f, 1.f), len = (12.f + 4 * (i % 4)) * z, x = d.x * 1.1f * rnd - 30 * t + sx, y = (d.y + 60) * t - 30 + sy;
            bg->AddLine(ImVec2(x, y), ImVec2(x - len * 0.12f, y + len), tint(0.65f, 0.78f, 1.f, 0.16f + 0.06f * (i % 4)), std::max(1.f, 1.1f * z));
            break;
        }
        case 5: {
            float t = std::fmod(t0 * (0.022f + 0.006f * (i % 4)) + i * 0.29f, 1.f), r = (5.f + 4.f * (i % 5)) * z;
            ImVec2 c(d.x * rnd + 16 * std::sin(t0 * 0.6f + i * 2.1f) + sx, d.y * (1.08f - 1.16f * t) + sy);
            const float a = 0.30f * std::sin(t * IM_PI);
            bg->AddCircleFilled(c, r, tint(g_accent[0], g_accent[1], g_accent[2], a * 0.25f), 24);
            bg->AddCircle(c, r, tint(g_accent[0], g_accent[1], g_accent[2], a), 24, 1.2f);
            break;
        }
        case 6:
            bg->AddCircleFilled(ImVec2(d.x * rnd + sx, d.y * std::fmod(i * 0.7548f, 1.f) + sy), (0.7f + 0.35f * (i % 4)) * z, tint(1, 1, 1, (0.20f + 0.10f * (i % 5)) * (0.65f + 0.35f * std::sin(t0 * (0.8f + 0.3f * (i % 4)) + i))), 8);
            break;
        case 7: {
            const float fs = 13.f * z, x = d.x * (i + 0.5f) / n, head = std::fmod(t0 * (3.f + i % 5) + i * 7.3f, d.y / fs + 14);
            for (int k = 0; k < 12; ++k) {
                float y = (std::floor(head) - k) * fs;
                if (y < -fs || y > d.y) continue;
                const char s[2] = {"0123456789ZENCLIT"[(unsigned)(i * 31 + ((int)head - k) * 5 + (i * k) % 3) % 17], 0};
                bg->AddText(F_Small, fs, ImVec2(x + sx, y + sy), tint(g_accent[0], g_accent[1], g_accent[2], (k ? 0.32f : 0.7f) * (1 - k / 12.f)), s);
            }
            break;
        }
        }
    }
}
void DrawBackground(ImDrawList* bg, ImVec2 disp, float e) {
    const Look& l = g_look;
    static float tb = 12.f, tp = 12.f;           // own clocks: a change of the speed must not make things jump
    if (l.motion) { tb += g_dt * l.speed; tp += g_dt * l.speed * l.pSpeed; }
    static ImVec2 sh(0, 0);
    ImVec2 m = ImGui::GetIO().MousePos, want(0, 0);
    if (l.parallax > 0.01f && ImGui::IsMousePosValid(&m)) want = ImVec2((0.5f - std::clamp(m.x / disp.x, 0.f, 1.f)) * 36 * l.parallax, (0.5f - std::clamp(m.y / disp.y, 0.f, 1.f)) * 36 * l.parallax);
    sh = ImVec2(Approach(sh.x, want.x, 5.f), Approach(sh.y, want.y, 5.f));
    const ImVec4 ac(g_accent[0], g_accent[1], g_accent[2], 1);
    const ImVec4 la = l.ownLights ? ImVec4(l.light1[0], l.light1[1], l.light1[2], 1) : ac;
    const ImVec4 lb = l.ownLights ? ImVec4(l.light2[0], l.light2[1], l.light2[2], 1) : ImVec4(ac.x * 0.45f + 0.10f, ac.y * 0.35f + 0.10f, ac.z * 0.5f + 0.45f, 1);
    auto light = [&](ImVec2 c, float r, ImVec4 v, float k) {
        v.w = k * e * l.light;
        for (int i = 30; i >= 1; --i) bg->AddCircleFilled(ImVec2(c.x + sh.x, c.y + sh.y), r * l.lightSize * i / 30.f, ImGui::ColorConvertFloat4ToU32(v), 96);
    };
    bg->AddRectFilled(ImVec2(0, 0), disp, Col(l.bg1));
    if (l.bg == 0 && l.light > 0.01f) {
        light(ImVec2(disp.x * (0.78f + 0.07f * std::sin(tb * 0.21f)), disp.y * (0.30f + 0.12f * std::cos(tb * 0.27f))), 300, la, 0.013f);
        light(ImVec2(disp.x * (0.22f + 0.08f * std::cos(tb * 0.17f)), disp.y * (0.86f + 0.08f * std::sin(tb * 0.23f))), 280, lb, 0.012f);
    } else if (l.bg == 1) {
        const float an = l.angle * IM_PI / 180, cx = std::cos(an), cy = std::sin(an), full = std::max(1.f, std::fabs(disp.x * cx) + std::fabs(disp.y * cy));
        const ImU32 a = Col(l.bg1), b = Col(l.bg2);
        auto at = [&](float x, float y) { return Lerp(a, b, std::clamp(0.5f + (x * disp.x * cx + y * disp.y * cy) / full, 0.f, 1.f)); };
        bg->AddRectFilledMultiColor(ImVec2(0, 0), disp, at(-0.5f, -0.5f), at(0.5f, -0.5f), at(0.5f, 0.5f), at(-0.5f, 0.5f));
    } else if (l.bg == 3) {
        LoadPicture();
        if (g_pic) {
            const float k = 1.f / (l.zoom * (1 + 0.05f * l.parallax));         // the part of the picture that is seen
            const float u0 = std::clamp((1 - k) * l.imgX - sh.x / disp.x, 0.f, 1 - k), v0 = std::clamp((1 - k) * l.imgY - sh.y / disp.y, 0.f, 1 - k);
            bg->AddImage((ImTextureID)(intptr_t)g_pic, ImVec2(0, 0), disp, ImVec2(u0, v0), ImVec2(u0 + k, v0 + k));
            if (l.imageBlur) { BlurCapture(bg); BlurRect(bg, ImVec2(0, 0), disp, 0.f, 1.f); }
            bg->AddRectFilled(ImVec2(0, 0), disp, RGBA(0, 0, 0, l.dim));
        }
    } else if (l.bg == 4) {
        for (int w = 0; w < 4; ++w) {
            const ImVec4 v = ImVec4(la.x + (lb.x - la.x) * w / 3, la.y + (lb.y - la.y) * w / 3, la.z + (lb.z - la.z) * w / 3, std::clamp(0.13f * e * l.light, 0.f, 1.f));
            const ImU32 c = ImGui::ColorConvertFloat4ToU32(v), c0 = Fade(c, 0.15f);
            auto y = [&](float x) { return disp.y * (0.46f + 0.13f * w) + sh.y * (1 + w * 0.4f) + 30 * l.lightSize * std::sin((x + sh.x) * (0.0060f + 0.0011f * w) + tb * (0.35f + 0.09f * w) + w * 1.9f) + 14 * l.lightSize * std::sin(x * 0.013f - tb * 0.3f + w); };
            const float step = 12;
            for (float x = 0; x < disp.x; x += step) {
                const float y0 = y(x), y1 = y(x + step);
                bg->PrimReserve(6, 4);
                const ImVec2 uv = ImGui::GetFontTexUvWhitePixel();
                const ImDrawIdx i0 = (ImDrawIdx)bg->_VtxCurrentIdx;
                for (ImDrawIdx q : {0, 1, 2, 0, 2, 3}) bg->PrimWriteIdx((ImDrawIdx)(i0 + q));
                bg->PrimWriteVtx(ImVec2(x, y0), uv, c); bg->PrimWriteVtx(ImVec2(x + step, y1), uv, c); bg->PrimWriteVtx(ImVec2(x + step, disp.y), uv, c0); bg->PrimWriteVtx(ImVec2(x, disp.y), uv, c0);
            }
        }
    } else if (l.bg == 5) {
        light(ImVec2(disp.x * 0.68f, disp.y * 0.38f), 330, la, 0.008f);
        light(ImVec2(disp.x * 0.42f, disp.y * 0.66f), 300, lb, 0.009f);
        for (int i = 0; i < 170; ++i) {                      // flying through the stars
            const float z = 1.f - std::fmod(tb * 0.045f + i * 0.6180f, 1.f), px = (std::fmod(i * 0.7548f, 1.f) - 0.5f) / (z + 0.08f), py = (std::fmod(i * 0.5698f, 1.f) - 0.5f) / (z + 0.08f);
            const ImVec2 c(disp.x * (0.5f + px) + sh.x * (1.2f - z), disp.y * (0.5f + py) + sh.y * (1.2f - z));
            if (c.x < 0 || c.y < 0 || c.x > disp.x || c.y > disp.y) continue;
            bg->AddCircleFilled(c, 0.6f + 1.5f * (1 - z), RGBA(225, 232, 255, (0.15f + 0.75f * (1 - z)) * e * std::min(1.f, l.light)), 8);
        }
    }
    DrawPattern(bg, disp);
    DrawParticles(bg, disp, tp, e, sh);
    if (l.vignette > 0.01f) {
        const ImU32 k = RGBA(0, 0, 0, l.vignette * 0.75f), z = RGBA(0, 0, 0, 0);
        const float vx = disp.x * 0.35f, vy = disp.y * 0.35f;
        bg->AddRectFilledMultiColor(ImVec2(0, 0), ImVec2(vx, disp.y), k, z, z, k);
        bg->AddRectFilledMultiColor(ImVec2(disp.x - vx, 0), disp, z, k, k, z);
        bg->AddRectFilledMultiColor(ImVec2(0, 0), ImVec2(disp.x, vy), k, k, z, z);
        bg->AddRectFilledMultiColor(ImVec2(0, disp.y - vy), disp, z, z, k, k);
    }
    bg->AddRect(ImVec2(0, 0), disp, RGBA(255, 255, 255, 0.08f));
}
// ------------------------------------------------------------------ rows of the panel
const float kRow = 36, kName = 150;
ImVec2 RowBegin(const char* name) {
    ImVec2 p = ImGui::GetCursorScreenPos();
    Tx(ImGui::GetWindowDrawList(), F_Item, ImVec2(p.x + 4, p.y + (kRow - F_Item->FontSize) * 0.5f), RGBA(222, 226, 234), name);
    return p;
}
void RowEnd(ImVec2 p) { ImGui::SetCursorScreenPos(ImVec2(p.x, p.y + kRow)); ImGui::Dummy(ImVec2(1, 0)); }

bool Segments(const char* id, ImVec2 p, float w, float h, int* v, std::initializer_list<const char*> names) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    float cw = w / names.size();
    bool changed = false;
    ImGui::PushID(id);
    dl->AddRectFilled(p, ImVec2(p.x + w, p.y + h), Fade(Well(0.32f), g_alpha), 9);
    float at = Anim(ImGui::GetID("at"), (float)*v, 18.f);
    dl->AddRectFilled(ImVec2(p.x + at * cw + 2, p.y + 2), ImVec2(p.x + (at + 1) * cw - 2, p.y + h - 2), Fade(Accent(0.9f), g_alpha), 7);
    int i = 0;
    for (const char* n : names) {
        ImGui::SetCursorScreenPos(ImVec2(p.x + i * cw, p.y));
        ImGui::PushID(i);
        if (ImGui::InvisibleButton("##s", ImVec2(cw, h)) && *v != i) { *v = i; changed = true; }
        bool hov = ImGui::IsItemHovered();
        ImGui::PopID();
        ImVec2 ts = TS(F_Small, n);
        Tx(dl, F_Small, ImVec2(p.x + i * cw + (cw - ts.x) * 0.5f, p.y + (h - ts.y) * 0.5f), *v == i ? OnAccent() : hov ? RGBA(240, 242, 246) : RGBA(160, 166, 178), n);
        ++i;
    }
    ImGui::PopID();
    return changed;
}
void SegRow(const char* name, int* v, std::initializer_list<const char*> names) {
    ImVec2 p = RowBegin(name);
    if (Segments(name, ImVec2(p.x + kName, p.y + 4), ImGui::GetContentRegionAvail().x - kName, kRow - 8, v, names)) LookChanged();
    RowEnd(p);
}
void ToggleRow(const char* name, bool* v) {
    ImVec2 p = RowBegin(name);
    float w = ImGui::GetContentRegionAvail().x;
    if (ImGui::InvisibleButton(name, ImVec2(w, kRow))) { *v = !*v; LookChanged(); }
    float t = Anim(ImGui::GetID(name), *v ? 1.f : 0.f, 16.f);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 a(p.x + w - 38, p.y + 8), b(p.x + w, p.y + 28);
    dl->AddRectFilled(a, b, Fade(Lerp(RGBA(70, 75, 88, 0.8f), Accent(), t), g_alpha), 10);
    dl->AddCircleFilled(ImVec2(a.x + 10 + 18 * t, a.y + 10), 7, Fade(RGBA(255, 255, 255), g_alpha), 20);
    RowEnd(p);
}
void SliderRow(const char* name, float* v, float lo, float hi, const char* fmt, float show = 1.f) {
    ImVec2 p = RowBegin(name);
    float w = ImGui::GetContentRegionAvail().x, x0 = p.x + kName + 6, x1 = p.x + w - 56, y = p.y + kRow * 0.5f;
    ImGui::SetCursorScreenPos(ImVec2(x0 - 6, p.y));
    ImGui::InvisibleButton(name, ImVec2(x1 - x0 + 12, kRow));
    if (ImGui::IsItemActive()) {
        float nv = lo + (hi - lo) * std::clamp((ImGui::GetIO().MousePos.x - x0) / (x1 - x0), 0.f, 1.f);
        if (nv != *v) { *v = nv; LookChanged(); }
    }
    float t = std::clamp((*v - lo) / (hi - lo), 0.f, 1.f), k = x0 + (x1 - x0) * t;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->AddRectFilled(ImVec2(x0, y - 2), ImVec2(x1, y + 2), Fade(Soft(0.14f), g_alpha), 2);
    dl->AddRectFilled(ImVec2(x0, y - 2), ImVec2(k, y + 2), Fade(Accent(), g_alpha), 2);
    dl->AddCircleFilled(ImVec2(k, y), ImGui::IsItemHovered() || ImGui::IsItemActive() ? 8.f : 6.5f, Fade(RGBA(255, 255, 255), g_alpha), 24);
    char b[32];
    snprintf(b, sizeof b, fmt, *v * show);
    ImVec2 ts = TS(F_Small, b);
    Tx(dl, F_Small, ImVec2(p.x + w - ts.x, y - ts.y * 0.5f), Accent(), b);
    RowEnd(p);
}
void ColorRow(const char* name, float* c) {
    ImVec2 p = RowBegin(name);
    float w = ImGui::GetContentRegionAvail().x;
    ImGui::PushID(name);
    if (ImGui::InvisibleButton("##c", ImVec2(w, kRow))) ImGui::OpenPopup("##pick");
    bool hov = ImGui::IsItemHovered();
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 a(p.x + w - 52, p.y + 7), b(p.x + w, p.y + kRow - 7);
    dl->AddRectFilled(a, b, Fade(ImGui::ColorConvertFloat4ToU32(ImVec4(c[0], c[1], c[2], 1)), g_alpha), 7);
    dl->AddRect(a, b, Fade(Soft(hov ? 0.6f : 0.28f), g_alpha), 7);
    if (ImGui::BeginPopup("##pick")) {
        ImGui::SetNextItemWidth(190);
        if (ImGui::ColorPicker3("##p", c, ImGuiColorEditFlags_NoSidePreview | ImGuiColorEditFlags_PickerHueWheel)) LookChanged();
        ImGui::EndPopup();
    }
    ImGui::PopID();
    RowEnd(p);
}
void TextRow(const char* name, std::string* s, size_t limit) {
    ImVec2 p = RowBegin(name);
    char b[400];
    snprintf(b, sizeof b, "%s", s->c_str());
    ImGui::SetCursorScreenPos(ImVec2(p.x + kName, p.y + 3));
    ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x);
    ImGui::PushID(name);
    if (ImGui::InputText("##t", b, std::min(sizeof b, limit + 1))) { *s = b; LookChanged(); }
    ImGui::PopID();
    RowEnd(p);
}
bool PlainButton(const char* name, ImVec2 p, ImVec2 size, bool on = false) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImGui::SetCursorScreenPos(p);
    bool c = ImGui::InvisibleButton(name, size);
    float ht = Anim(ImGui::GetID(name), ImGui::IsItemHovered() ? 1.f : 0.f, 16.f);
    ImVec2 b(p.x + size.x, p.y + size.y), ts = TS(F_Small, name);
    dl->AddRectFilled(p, b, Fade(on ? Accent(0.22f) : Soft(0.06f + 0.06f * ht), g_alpha), 9);
    dl->AddRect(p, b, Fade(Lerp(Soft(0.08f), Accent(0.6f), on ? 1.f : ht), g_alpha), 9);
    Tx(dl, F_Small, ImVec2(p.x + (size.x - ts.x) * 0.5f, p.y + (size.y - ts.y) * 0.5f), RGBA(230, 233, 240), name);
    return c;
}

// One of many: arrows on both sides of the name.
void ChoiceRow(const char* name, int* v, const char* const* names, int n) {
    ImVec2 p = RowBegin(name);
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const float x0 = p.x + kName, x1 = p.x + ImGui::GetContentRegionAvail().x, h = kRow - 8, y = p.y + 4;
    dl->AddRectFilled(ImVec2(x0, y), ImVec2(x1, y + h), Fade(Well(0.32f), g_alpha), 9);
    ImGui::PushID(name);
    for (int s = 0; s < 2; ++s) {
        const float ax = s ? x1 - 34 : x0;
        ImGui::SetCursorScreenPos(ImVec2(ax, y));
        ImGui::PushID(s);
        if (ImGui::InvisibleButton("##a", ImVec2(34, h))) { *v = (*v + (s ? 1 : n - 1)) % n; LookChanged(); }
        const ImU32 c = Fade(ImGui::IsItemHovered() ? Accent() : Ink(RGBA(170, 176, 188)), g_alpha);
        ImGui::PopID();
        const float d = s ? 1.f : -1.f, cx = ax + 17, cy = y + h * 0.5f;
        dl->PathLineTo(ImVec2(cx - 2.5f * d, cy - 5)); dl->PathLineTo(ImVec2(cx + 2.5f * d, cy)); dl->PathLineTo(ImVec2(cx - 2.5f * d, cy + 5));
        dl->PathStroke(c, 0, 1.8f);
    }
    ImGui::PopID();
    ImVec2 ts = TS(F_Small, names[*v]);
    Tx(dl, F_Small, ImVec2((x0 + x1 - ts.x) * 0.5f, y + (h - ts.y) * 0.5f), RGBA(236, 238, 242), names[*v]);
    RowEnd(p);
}
void Caption(const char* t) {
    ImVec2 p = ImGui::GetCursorScreenPos();
    Tx(ImGui::GetWindowDrawList(), F_Small, ImVec2(p.x + 4, p.y + 10), Accent(), t);
    ImGui::SetCursorScreenPos(ImVec2(p.x, p.y + 30));
    ImGui::Dummy(ImVec2(1, 0));
}

// ------------------------------------------------------------------ the panel
const char* const kStyles[] = {"Стандарт", "Океан", "Закат", "Снегопад", "Неон", "Минимал", "Матрица", "Сакура", "Космос", "Новый год", "Хэллоуин", "Ливень", "Золото", "Светлый", "Радуга"};
// Ready looks change colours, shapes and effects: texts, the picture, the window and the places of things stay.
Look Fresh() {
    Look d;
    const Look& o = g_look;
    d.image = o.image; d.zoom = o.zoom; d.imgX = o.imgX; d.imgY = o.imgY; d.left = o.left; d.news = o.news; d.pills = o.pills; d.pillVer = o.pillVer; d.pillChan = o.pillChan; d.pillSys = o.pillSys; d.pillTime = o.pillTime; d.tagShow = o.tagShow;
    d.tag = o.tag; d.title1 = o.title1; d.title2 = o.title2; d.play = o.play; d.sub = o.sub; d.note = o.note; d.head = o.head; d.titleSize = o.titleSize; d.font = o.font; d.intro = o.intro; d.winW = o.winW; d.winH = o.winH;
    d.btnH = o.btnH; d.colW = o.colW; d.btnSub = o.btnSub; d.btnCenter = o.btnCenter; d.icon = o.icon; d.parallax = o.parallax;
    return d;
}
void Put3(float* c, float r, float g, float b) { c[0] = r; c[1] = g; c[2] = b; }
void ApplyStyle(int i) {
    Look d = Fresh();
    auto set = Put3;
    if (i) d.ownAccent = true;
    switch (i) {
    case 1: d.bg = 4; set(d.bg1, 0.02f, 0.06f, 0.13f); d.ownLights = true; set(d.light1, 0.10f, 0.55f, 0.85f); set(d.light2, 0.05f, 0.25f, 0.65f); set(d.accent, 0.30f, 0.80f, 1.f); d.button = 1; d.particles = 5; break;
    case 2: d.bg = 1; set(d.bg1, 0.16f, 0.05f, 0.18f); set(d.bg2, 0.45f, 0.17f, 0.12f); set(d.accent, 1.f, 0.60f, 0.35f); d.button = 1; d.radius = 22; break;
    case 3: d.bg = 1; set(d.bg1, 0.07f, 0.11f, 0.19f); set(d.bg2, 0.22f, 0.32f, 0.45f); set(d.accent, 0.72f, 0.90f, 1.f); d.particles = 2; d.radius = 24; d.density = 0.35f; break;
    case 4: set(d.bg1, 0.02f, 0.01f, 0.05f); set(d.accent, 1.f, 0.25f, 0.80f); d.light = 1.7f; d.button = 4; d.radius = 8; d.titleFx = 3; d.borderAccent = true; d.borderA = 0.35f; break;
    case 5: d.bg = 2; set(d.bg1, 0.05f, 0.05f, 0.055f); set(d.accent, 0.90f, 0.91f, 0.93f); d.particles = 0; d.glass = false; d.radius = 6; d.button = 5; d.btnGlow = 0; break;
    case 6: d.bg = 2; set(d.bg1, 0.01f, 0.03f, 0.015f); set(d.accent, 0.25f, 1.f, 0.40f); d.particles = 7; d.pattern = 5; d.patternA = 0.3f; d.button = 2; d.radius = 2; d.titleFx = 3; break;
    case 7: d.bg = 1; set(d.bg1, 0.20f, 0.09f, 0.15f); set(d.bg2, 0.38f, 0.20f, 0.29f); set(d.accent, 1.f, 0.66f, 0.80f); d.particles = 3; d.radius = 26; d.button = 1; d.ownBtn2 = true; set(d.btn2, 1.f, 0.83f, 0.74f); break;
    case 8: d.bg = 5; set(d.bg1, 0.012f, 0.012f, 0.035f); set(d.accent, 0.62f, 0.55f, 1.f); d.particles = 0; d.button = 1; d.titleFx = 1; d.vignette = 0.3f; break;
    case 9: d.bg = 0; set(d.bg1, 0.03f, 0.07f, 0.06f); d.ownLights = true; set(d.light1, 0.95f, 0.18f, 0.20f); set(d.light2, 0.10f, 0.65f, 0.30f); d.light = 1.3f; set(d.accent, 1.f, 0.36f, 0.36f); d.particles = 2; d.pCount = 1.6f; d.btnShine = true; break;
    case 10: d.bg = 0; set(d.bg1, 0.05f, 0.025f, 0.06f); d.ownLights = true; set(d.light1, 1.f, 0.42f, 0.05f); set(d.light2, 0.45f, 0.12f, 0.70f); d.light = 1.2f; set(d.accent, 1.f, 0.55f, 0.12f); d.vignette = 0.6f; d.btnPulse = true; break;
    case 11: d.bg = 1; set(d.bg1, 0.05f, 0.07f, 0.10f); set(d.bg2, 0.13f, 0.17f, 0.22f); d.angle = 90; set(d.accent, 0.55f, 0.72f, 0.95f); d.particles = 4; d.button = 3; d.vignette = 0.4f; break;
    case 12: d.bg = 2; set(d.bg1, 0.055f, 0.045f, 0.03f); set(d.accent, 0.95f, 0.77f, 0.38f); d.pattern = 4; d.patternA = 0.22f; d.button = 1; d.ownBtn2 = true; set(d.btn2, 0.80f, 0.52f, 0.18f); d.btnShine = true; d.vignette = 0.5f; d.titleFx = 1; d.radius = 10; break;
    case 13: d.bg = 1; set(d.bg1, 0.93f, 0.95f, 0.98f); set(d.bg2, 0.80f, 0.86f, 0.95f); set(d.accent, 0.20f, 0.48f, 0.95f); set(d.panel, 1, 1, 1); d.ownText = true; set(d.text, 0.08f, 0.10f, 0.15f); d.density = 0.7f; d.saturation = 1.f; d.ownPart = true; set(d.partCol, 0.3f, 0.5f, 0.95f); d.borderAccent = true; d.borderA = 0.2f; break;
    case 14: d.rainbow = true; d.titleFx = 2; d.button = 1; d.btnShine = true; d.light = 1.3f; break;
    default: break;
    }
    g_look = d;
    LookChanged();
}
// Colours that go together: one tone for the background, another one for the accent.
void RandomLook() {
    static unsigned seed = GetTickCount();
    auto rnd = [] { seed = seed * 1664525u + 1013904223u; return (seed >> 8) % 10000 / 10000.f; };
    auto hsv = [](float* c, float h, float s, float v) { ImGui::ColorConvertHSVtoRGB(std::fmod(h, 1.f), s, v, c[0], c[1], c[2]); };
    Look d = Fresh();
    const float h = rnd(), ha = h + (rnd() < 0.5f ? 0.08f : 0.45f) + rnd() * 0.1f;
    static const int bgs[] = {0, 1, 1, 4, 5, 0};
    d.bg = bgs[(int)(rnd() * 5.99f)];
    hsv(d.bg1, h, 0.55f + 0.3f * rnd(), 0.05f + 0.10f * rnd()); hsv(d.bg2, h + 0.06f, 0.6f, 0.22f + 0.2f * rnd());
    d.angle = std::floor(rnd() * 24) * 15;
    d.ownAccent = true; hsv(d.accent, ha, 0.45f + 0.35f * rnd(), 0.95f);
    d.ownLights = true; hsv(d.light1, ha, 0.7f, 0.9f); hsv(d.light2, h, 0.7f, 0.8f);
    d.light = 0.8f + rnd() * 0.7f; d.particles = (int)(rnd() * 7.99f); d.pattern = rnd() < 0.55f ? 0 : 1 + (int)(rnd() * 3.99f);
    d.button = (int)(rnd() * 5.99f); d.radius = std::floor(rnd() * 27); d.density = 0.35f + rnd() * 0.35f; d.titleFx = (int)(rnd() * 3.99f);
    d.vignette = rnd() < 0.5f ? 0 : rnd() * 0.6f; d.borderAccent = rnd() < 0.4f; d.borderA = d.borderAccent ? 0.25f : 0.09f; d.btnShine = rnd() < 0.3f; d.btnPulse = rnd() < 0.2f;
    g_look = d;
    LookChanged();
}

// ---- own looks: four places and the clipboard
const int kSlots = 4;
int g_slotAsk = -1;                 // "replace?" is shown there
float g_slotAskAt = 0;
std::string g_lookNote;             // the answer to the last button
bool g_slot[kSlots]; bool g_slotsRead = false;
std::wstring SlotPath(int i) { return g_dir + L"ZenClient\\configs\\launcher\\look" + std::to_wstring(i + 1) + L".ini"; }
const char kClipHead[] = "ZenClient launcher look";
bool SaveSlot(int i) {
    CreateDirectoryW((g_dir + L"ZenClient\\configs").c_str(), nullptr);
    CreateDirectoryW((g_dir + L"ZenClient\\configs\\launcher").c_str(), nullptr);
    return WriteText(SlotPath(i), LookText(true));
}
bool TakeLook(const std::string& t) {       // a whole look; what it does not name gets the standard value
    const Look was = g_look;
    g_look = Look();
    g_look.image = was.image;
    if (ReadLook(t) < 5) { g_look = was; return false; }
    LookChanged();
    return true;
}

void LookPanel(ImVec2 a, ImVec2 b) {
    ImDrawList* dl = ImGui::GetWindowDrawList();
    Tx(dl, F_Small, ImVec2(a.x + 22, a.y + 16), RGBA(130, 136, 148), g_lookNote.empty() ? "ОФОРМЛЕНИЕ ЛАУНЧЕРА" : g_lookNote.c_str());
    ImVec2 x(b.x - 42, a.y + 8);
    ImGui::SetCursorScreenPos(x);
    if (ImGui::InvisibleButton("##lookx", ImVec2(30, 28))) g_lookOpen = false;
    Cross(dl, ImVec2(x.x + 15, x.y + 14), 4.5f, Fade(Ink(ImGui::IsItemHovered() ? RGBA(245, 245, 245) : RGBA(150, 156, 168)), g_alpha), 1.6f);
    if ((!g_lookBack.empty() || g_lookDirty > 0) && PlainButton("Шаг назад", ImVec2(b.x - 134, a.y + 9), ImVec2(86, 26))) LookUndo();
    if (Segments("tabs", ImVec2(a.x + 12, a.y + 42), b.x - a.x - 24, 32, &g_lookTab, {"Стили", "Фон", "Частицы", "Панели", "Кнопка", "Шапка", "Окно"})) g_lookNote.clear();
    ImGui::SetCursorScreenPos(ImVec2(a.x + 16, a.y + 82));
    ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0, 0, 0, 0));
    ImGui::PushStyleColor(ImGuiCol_FrameBg, Well(0.32f));
    ImGui::PushStyleColor(ImGuiCol_Text, Ink(RGBA(236, 238, 242)));
    ImGui::PushStyleColor(ImGuiCol_PopupBg, LightLook() ? ImVec4(0.95f, 0.96f, 0.98f, 0.98f) : ImVec4(0.07f, 0.08f, 0.10f, 0.98f));
    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 8.f);
    ImGui::PushStyleVar(ImGuiStyleVar_PopupRounding, 12.f);
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(10, 7));
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(4, 0));
    ImGui::PushStyleVar(ImGuiStyleVar_ScrollbarSize, 5.f);
    ImGui::PushID(g_lookTab);
    ImGui::BeginChild("##look", ImVec2(b.x - a.x - 26, b.y - a.y - 94), 0, 0);
    ImGui::BeginChild("##rows", ImVec2(b.x - a.x - 40, 0), ImGuiChildFlags_AutoResizeY, ImGuiWindowFlags_NoScrollbar);
    Look& l = g_look;
    const float w = ImGui::GetContentRegionAvail().x;
    auto pair = [&](const char* n1, const char* n2) {       // two buttons in a row: 0 none, 1, 2
        ImVec2 p = ImGui::GetCursorScreenPos();
        int r = 0;
        if (PlainButton(n1, ImVec2(p.x, p.y + 3), ImVec2((w - 8) * 0.5f, 32))) r = 1;
        if (PlainButton(n2, ImVec2(p.x + (w + 8) * 0.5f, p.y + 3), ImVec2((w - 8) * 0.5f, 32))) r = 2;
        ImGui::SetCursorScreenPos(ImVec2(p.x, p.y + 40)); ImGui::Dummy(ImVec2(1, 0));
        return r;
    };
    switch (g_lookTab) {
    case 0: {
        ImVec2 p = ImGui::GetCursorScreenPos();
        const float cw = (w - 16) / 3;
        const int n = IM_ARRAYSIZE(kStyles);
        for (int i = 0; i < n; ++i) if (PlainButton(kStyles[i], ImVec2(p.x + (i % 3) * (cw + 8), p.y + (i / 3) * 40), ImVec2(cw, 33))) ApplyStyle(i);
        ImGui::SetCursorScreenPos(ImVec2(p.x, p.y + (n + 2) / 3 * 40 + 2)); ImGui::Dummy(ImVec2(1, 0));
        if (int r = pair("Случайный вид", "Сбросить всё"); r == 1) RandomLook(); else if (r == 2) { g_look = Look(); g_picPath.clear(); LookChanged(); g_lookNote = "Сброшено. «Шаг назад» вернёт"; }
        Caption("ЦВЕТ");
        ToggleRow("Свой акцентный цвет", &l.ownAccent);
        if (l.ownAccent) ColorRow("Акцент", l.accent);
        ToggleRow("Радужный акцент", &l.rainbow);
        if (l.rainbow) SliderRow("Скорость радуги", &l.rainbowSpeed, 0.1f, 5, "%.1fx");
        ToggleRow("Свой цвет текста", &l.ownText);
        if (l.ownText) ColorRow("Текст", l.text);
        Caption("МОИ ВИДЫ");
        if (!g_slotsRead) { g_slotsRead = true; for (int i = 0; i < kSlots; ++i) g_slot[i] = Exists(SlotPath(i)); }
        if (g_slotAsk >= 0 && g_time - g_slotAskAt > 4) g_slotAsk = -1;
        for (int i = 0; i < kSlots; ++i) {
            char nm[48];
            snprintf(nm, sizeof nm, g_slot[i] ? "Вид %d" : "Вид %d — пусто", i + 1);
            ImVec2 q = RowBegin(nm);
            const float bw = (w - kName - 8) * 0.5f;
            ImGui::PushID(i);
            if (g_slot[i] && PlainButton("Включить", ImVec2(q.x + kName, q.y + 3), ImVec2(bw, 30))) {
                std::string t;
                g_lookNote = ReadText(SlotPath(i), t) && TakeLook(t) ? "Вид включён" : "Файл вида повреждён";
            }
            if (PlainButton(g_slotAsk == i ? "Заменить?" : "Сохранить", ImVec2(q.x + kName + bw + 8, q.y + 3), ImVec2(bw, 30), g_slotAsk == i)) {
                if (g_slot[i] && g_slotAsk != i) { g_slotAsk = i; g_slotAskAt = g_time; }
                else { g_slotAsk = -1; bool ok = SaveSlot(i); g_slot[i] = g_slot[i] || ok; g_lookNote = ok ? "Вид сохранён" : "Не удалось записать файл"; }
            }
            ImGui::PopID();
            RowEnd(q);
        }
        if (int r = pair("Скопировать вид", "Вставить вид"); r == 1) {     // the path of the picture is private: not copied
            ImGui::SetClipboardText((std::string(kClipHead) + "\n" + LookText(false)).c_str());
            g_lookNote = "Скопировано, можно отправить другу";
        } else if (r == 2) {
            const char* c = ImGui::GetClipboardText();
            g_lookNote = c && strncmp(c, kClipHead, sizeof kClipHead - 1) == 0 && strlen(c) < 65536 && TakeLook(c) ? "Вид вставлен" : "В буфере нет вида лаунчера";
        }
        break;
    }
    case 1: {
        static const char* const bgs[] = {"Сияние", "Градиент", "Один цвет", "Картинка", "Волны", "Космос"};
        static const char* const pats[] = {"Нет", "Точки", "Сетка", "Полосы", "Соты", "Экран"};
        ChoiceRow("Фон", &l.bg, bgs, 6);
        if (l.bg == 3) {
            ImVec2 p = RowBegin(l.image.empty() ? "Файл не выбран" : g_pic ? "Картинка выбрана" : "Файл не открылся");
            if (PlainButton("Выбрать файл…", ImVec2(p.x + kName, p.y + 3), ImVec2(w - kName, kRow - 6))) ChoosePicture();
            RowEnd(p);
            SliderRow("Затемнение", &l.dim, 0, 0.95f, "%.0f%%", 100);
            SliderRow("Увеличение", &l.zoom, 1, 3, "%.2fx");
            if (l.zoom > 1.01f) { SliderRow("Сдвиг вбок", &l.imgX, 0, 1, "%.0f%%", 100); SliderRow("Сдвиг вверх-вниз", &l.imgY, 0, 1, "%.0f%%", 100); }
            ToggleRow("Размыть картинку", &l.imageBlur);
        }
        if (l.bg != 3) ColorRow(l.bg == 1 ? "Первый цвет" : "Цвет фона", l.bg1);
        if (l.bg == 1) { ColorRow("Второй цвет", l.bg2); SliderRow("Угол", &l.angle, 0, 360, "%.0f°"); }
        if (l.bg == 0 || l.bg == 4 || l.bg == 5) {
            SliderRow(l.bg == 4 ? "Яркость волн" : "Яркость сияния", &l.light, 0, 2, "%.0f%%", 100);
            SliderRow(l.bg == 4 ? "Высота волн" : "Размер сияния", &l.lightSize, 0.4f, 2, "%.0f%%", 100);
            ToggleRow("Свои цвета", &l.ownLights);
            if (l.ownLights) { ColorRow("Первый", l.light1); ColorRow("Второй", l.light2); }
        }
        ChoiceRow("Узор", &l.pattern, pats, 6);
        if (l.pattern) SliderRow("Заметность узора", &l.patternA, 0.05f, 1, "%.0f%%", 100);
        SliderRow("Тёмные края", &l.vignette, 0, 1, "%.0f%%", 100);
        SliderRow("Сдвиг за мышью", &l.parallax, 0, 1, "%.0f%%", 100);
        ToggleRow("Движение", &l.motion);
        if (l.motion) SliderRow("Скорость", &l.speed, 0.1f, 4, "%.1fx");
        break;
    }
    case 2: {
        static const char* const parts[] = {"Нет", "Искры", "Снег", "Лепестки", "Дождь", "Пузыри", "Звёзды", "Символы"};
        ChoiceRow("Частицы", &l.particles, parts, 8);
        if (!l.particles) break;
        SliderRow("Количество", &l.pCount, 0.2f, 4, "%.0f%%", 100);
        SliderRow("Размер", &l.pSize, 0.4f, 3, "%.0f%%", 100);
        SliderRow("Скорость", &l.pSpeed, 0.1f, 4, "%.1fx");
        SliderRow("Яркость", &l.pAlpha, 0.1f, 2, "%.0f%%", 100);
        ToggleRow("Свой цвет", &l.ownPart);
        if (l.ownPart) ColorRow("Цвет частиц", l.partCol);
        break;
    }
    case 3:
        ColorRow("Цвет панелей", l.panel);
        SliderRow("Плотность", &l.density, 0.1f, 1, "%.0f%%", 100);
        SliderRow("Скругление", &l.radius, 0, 28, "%.0f px");
        ToggleRow("Блюр под панелями", &l.glass);
        if (l.glass || (l.bg == 3 && l.imageBlur)) { SliderRow("Сила блюра", &l.blur, 0, 1, "%.0f%%", 100); SliderRow("Насыщенность", &l.saturation, 0, 2, "%.0f%%", 100); }
        Caption("РАМКА");
        SliderRow("Толщина", &l.border, 0, 4, "%.1f px");
        if (l.border > 0.05f) { SliderRow("Заметность", &l.borderA, 0.02f, 1, "%.0f%%", 100); ToggleRow("Цвет акцента", &l.borderAccent); }
        break;
    case 4: {
        static const char* const kinds[] = {"Заливка", "Градиент", "Контур", "Стекло", "Неон", "Плоская"};
        static const char* const icons[] = {"Треугольник", "Молния", "Дверь", "Стрелки", "Без значка"};
        TextRow("Надпись", &l.play, 72);
        ToggleRow("Строка под надписью", &l.btnSub);
        if (l.btnSub) TextRow("Свой текст строки", &l.sub, 120);
        ChoiceRow("Вид", &l.button, kinds, 6);
        if (l.button == 1) { ToggleRow("Свой второй цвет", &l.ownBtn2); if (l.ownBtn2) ColorRow("Второй цвет", l.btn2); }
        ChoiceRow("Значок", &l.icon, icons, 5);
        ToggleRow("Надпись по центру", &l.btnCenter);
        SliderRow("Свечение", &l.btnGlow, 0, 2, "%.0f%%", 100);
        ToggleRow("Пульсация", &l.btnPulse);
        ToggleRow("Блик", &l.btnShine);
        ToggleRow("Своё скругление", &l.btnOwnRadius);
        if (l.btnOwnRadius) SliderRow("Скругление", &l.btnRadius, 0, 48, "%.0f px");
        SliderRow("Высота", &l.btnH, 60, 96, "%.0f px");
        SliderRow("Ширина столбца", &l.colW, 260, 380, "%.0f px");
        int side = l.left ? 0 : 1;
        SegRow("Сторона", &side, {"Слева", "Справа"});
        l.left = side == 0;
        break;
    }
    case 5:
        TextRow("Название", &l.title1, 60);
        TextRow("Цветная часть", &l.title2, 60);
        SegRow("Эффект", &l.titleFx, {"Нет", "Градиент", "Радуга", "Сияние"});
        SliderRow("Размер", &l.titleSize, 0.6f, 1.2f, "%.0f%%", 100);
        SegRow("Место", &l.head, {"Слева", "Центр", "Справа"});
        ToggleRow("Строка над названием", &l.tagShow);
        if (l.tagShow) TextRow("Текст строки", &l.tag, 90);
        ToggleRow("Плашки под названием", &l.pills);
        if (l.pills) { ToggleRow("   Версия", &l.pillVer); ToggleRow("   Канал", &l.pillChan); ToggleRow("   Система", &l.pillSys); ToggleRow("   Часы и дата", &l.pillTime); }
        break;
    default: {
        static const char* names[IM_ARRAYSIZE(kFonts)];
        for (int i = 0; i < IM_ARRAYSIZE(kFonts); ++i) names[i] = kFonts[i].name;
        SliderRow("Ширина окна", &l.winW, 860, 1280, "%.0f px");
        SliderRow("Высота окна", &l.winH, 500, 760, "%.0f px");
        ChoiceRow("Шрифт", &l.font, names, IM_ARRAYSIZE(kFonts));
        SegRow("Появление", &l.intro, {"Сбоку", "Плавно", "Сразу"});
        ToggleRow("Блок «Что нового»", &l.news);
        if (l.news) TextRow("Своя заметка в нём", &l.note, 380);
    }
    }
    ImGui::EndChild();
    ImGui::EndChild();
    ImGui::PopID();
    ImGui::PopStyleVar(5);
    ImGui::PopStyleColor(4);
}
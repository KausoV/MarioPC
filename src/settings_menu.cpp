#include "settings_menu.h"
#include "glass_panel.h"
#include "iskra_title_poster.h"
#include "iskra_chapter_poster.h"
#include "ui_font.h"
#include "imgui.h"
#include "backends/imgui_impl_sdl3.h"
#include "backends/imgui_impl_sdlrenderer3.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <utility>
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

namespace mario {
namespace {
const ImVec4 Accent(1.0f, 0.84f, 0.54f, 1.0f);
const ImVec4 Muted(0.70f, 0.79f, 0.84f, 1.0f);
const ImVec4 Good(0.52f, 0.90f, 0.81f, 1.0f);
const ImVec4 Warning(1.0f, 0.73f, 0.34f, 1.0f);
bool videoChanged(const Settings& a, const Settings& b) {
    return a.monitor != b.monitor || a.screen_mode != b.screen_mode || a.width != b.width ||
        a.height != b.height || std::fabs(a.refresh_rate - b.refresh_rate) > 0.01f;
}
std::string resolutionLabel(int w, int h) { return std::to_string(w) + " × " + std::to_string(h); }
std::string rateLabel(float rate) {
    if (rate <= 0.0f) return "Автоматически";
    char text[48];
    if (std::fabs(rate - std::round(rate)) < 0.01f) std::snprintf(text, sizeof(text), "%.0f Гц", rate);
    else std::snprintf(text, sizeof(text), "%.2f Гц", rate);
    return text;
}
bool reserved(SDL_Scancode key) {
    return key == SDL_SCANCODE_ESCAPE || key == SDL_SCANCODE_F1 || key == SDL_SCANCODE_F2 ||
           key == SDL_SCANCODE_F11 || key == SDL_SCANCODE_F12;
}
void hint(const char* text) { ImGui::TextColored(Muted, "%s", text); }
void wrappedHint(const char* text) { ImGui::PushStyleColor(ImGuiCol_Text, Muted); ImGui::TextWrapped("%s", text); ImGui::PopStyleColor(); }
void tooltip(const std::string& text) {
    if (ImGui::IsItemHovered(ImGuiHoveredFlags_DelayNormal)) ImGui::SetTooltip("%s", text.c_str());
}
std::string fitLabel(const std::string& text, float maxWidth) {
    if (ImGui::CalcTextSize(text.c_str()).x <= maxWidth) return text;
    std::string clipped = text;
    while (!clipped.empty() && ImGui::CalcTextSize((clipped + "…").c_str()).x > maxWidth) {
        size_t at = clipped.size() - 1;
        while (at > 0 && (static_cast<unsigned char>(clipped[at]) & 0xc0) == 0x80) --at;
        clipped.resize(at);
    }
    return clipped + "…";
}
void setupStyle() {
    ImGui::StyleColorsDark();
    auto& s = ImGui::GetStyle();
    s.WindowPadding = ImVec2(22, 18); s.FramePadding = ImVec2(12, 8);
    s.ItemSpacing = ImVec2(12, 10); s.ItemInnerSpacing = ImVec2(8, 6);
    s.WindowRounding = 22; s.ChildRounding = 14; s.FrameRounding = 12;
    s.PopupRounding = 18; s.GrabRounding = 9; s.TabRounding = 12;
    s.WindowBorderSize = 1; s.ChildBorderSize = 0; s.ScrollbarSize = 11;
    const auto midnight = ImVec4(.048f,.088f,.143f,.99f);
    s.Colors[ImGuiCol_WindowBg] = midnight;
    s.Colors[ImGuiCol_ChildBg] = ImVec4(0,0,0,0);
    s.Colors[ImGuiCol_PopupBg] = midnight;
    s.Colors[ImGuiCol_TitleBg] = s.Colors[ImGuiCol_TitleBgActive] = ImVec4(.09f,.19f,.24f,1);
    s.Colors[ImGuiCol_Border] = ImVec4(.56f,.76f,.79f,.25f);
    s.Colors[ImGuiCol_FrameBg] = ImVec4(.10f,.18f,.24f,.94f);
    s.Colors[ImGuiCol_FrameBgHovered] = ImVec4(.14f,.27f,.32f,1);
    s.Colors[ImGuiCol_FrameBgActive] = ImVec4(.18f,.33f,.38f,1);
    s.Colors[ImGuiCol_Button] = ImVec4(.12f,.20f,.27f,.95f);
    s.Colors[ImGuiCol_ButtonHovered] = ImVec4(.17f,.34f,.39f,1);
    s.Colors[ImGuiCol_ButtonActive] = ImVec4(.14f,.29f,.31f,1);
    s.Colors[ImGuiCol_Header] = ImVec4(.13f,.29f,.32f,1);
    s.Colors[ImGuiCol_HeaderHovered] = ImVec4(.19f,.37f,.40f,1);
    s.Colors[ImGuiCol_HeaderActive] = ImVec4(.17f,.32f,.38f,1);
    s.Colors[ImGuiCol_Text] = ImVec4(.95f,.97f,.96f,1);
    s.Colors[ImGuiCol_TextDisabled] = Muted;
    s.Colors[ImGuiCol_NavCursor] = Accent;
    s.Colors[ImGuiCol_CheckMark] = s.Colors[ImGuiCol_SliderGrab] = Good;
    s.Colors[ImGuiCol_SliderGrabActive] = Accent;
    s.Colors[ImGuiCol_ScrollbarBg] = ImVec4(0,0,0,.1f);
    s.Colors[ImGuiCol_ScrollbarGrab] = ImVec4(.29f,.50f,.53f,.78f);
    s.Colors[ImGuiCol_ModalWindowDimBg] = ImVec4(.015f,.033f,.06f,.78f);
    s.Colors[ImGuiCol_TableHeaderBg] = ImVec4(.14f,.32f,.35f,.48f);
    s.Colors[ImGuiCol_TableRowBgAlt] = ImVec4(.22f,.33f,.41f,.18f);
    s.FrameRounding = 5; s.PopupRounding = 10; s.FrameBorderSize = 1;
}

// Draw the same icons in the title and pause menus at the local font scale.
enum class Glyph { Play, Solo, Duo, Rules, Screen, Keys, Pad, Options, Save, Load, Home, Quit, Pause };
void icon(ImDrawList* dl, Glyph kind, ImVec2 origin, float size, ImU32 color) {
    const float k=size/24.f, t=std::max(1.2f,1.8f*k);
    auto p=[&](float x,float y){return ImVec2(origin.x+(x-12)*k,origin.y+(y-12)*k);};
    auto line=[&](float x,float y,float a,float b){dl->AddLine(p(x,y),p(a,b),color,t);};
    auto circle=[&](float x,float y,float r){dl->AddCircle(p(x,y),r*k,color,20,t);};
    auto box=[&](float x,float y,float a,float b){dl->AddRect(p(x,y),p(a,b),color,2*k,t);};
    switch(kind) {
    case Glyph::Play: dl->AddTriangleFilled(p(6,2),p(21,12),p(6,22),color);break;
    case Glyph::Solo:
        box(2,6,22,18);line(12,6,12,2);line(10,2,14,2);line(8,10,8,14);line(16,10,16,14);
        line(7,21,17,21);break;
    case Glyph::Duo:
        for(int x:{7,17}) {
            circle(float(x),8,3.8f);
            dl->AddBezierCubic(p(x-5,20),p(x-5,12),p(x+5,12),p(x+5,20),color,t,12);
        }break;
    case Glyph::Options:
        circle(12,12,7.2f);circle(12,12,2.7f);
        for(int i=0;i<8;i++){float x=std::cos(i*.785398f),y=std::sin(i*.785398f);
            dl->AddLine(p(12+x*7,12+y*7),p(12+x*10,12+y*10),color,1.6f*t);}
        break;
    case Glyph::Home:
        line(1,12,12,2);line(12,2,23,12);line(5,9,5,21);line(19,9,19,21);line(4,21,20,21);
        line(12,15,12,21);break;
    case Glyph::Quit:
        dl->PathArcTo(origin,9*k,-.9f,4.04f,26);dl->PathStroke(color,t);
        line(12,1,12,12);break;
    case Glyph::Save:
        box(3,3,21,21);line(7,3,7,9);line(7,9,16,9);line(16,9,16,3);box(7,14,17,21);break;
    case Glyph::Load:
        dl->PathArcTo(origin,9*k,-2.75f,2.45f,26);dl->PathStroke(color,t);
        line(3,3,3,10);line(3,9,9,9);line(12,6,12,12);line(12,12,16,15);break;
    case Glyph::Pause:
        for(float x:{6.f,14.f})dl->AddRectFilled(p(x,4),p(x+4,20),color,k);
        break;
    case Glyph::Screen:
        box(2,4,22,17);line(12,17,12,21);line(7,21,17,21);break;
    case Glyph::Keys:
        box(1,5,23,19);line(7,15,17,15);
        for(int y:{9,12})for(int x=5;x<22;x+=4)dl->AddCircleFilled(p(x,y),k,color,5);
        break;
    case Glyph::Pad:
        dl->AddRect(p(1,5),p(23,19),color,5*k,t);line(5,12,11,12);line(8,9,8,15);
        for(int x:{15,18})dl->AddCircleFilled(p(x,28-x),k*1.35f,color,8);
        break;
    case Glyph::Rules:
        for(int i=0;i<3;i++){float y=5+i*7, x=i==1?16.f:8.f;
            line(2,y,x-3,y);line(x+3,y,22,y);circle(x,y,2.7f);}
        break;
    }
}
// Transparent ImGui buttons keep normal focus, accessibility and hit testing.
// Only the paint is custom; all input still goes through the button.
bool choiceButton(const char* label, Glyph symbol, ImVec2 size, bool title, bool selected=false) {
    auto* dl=ImGui::GetWindowDrawList();
    const float h=size.y;
    ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize,0);
    for(auto color:{ImGuiCol_Button,ImGuiCol_ButtonActive,ImGuiCol_ButtonHovered,ImGuiCol_Text,ImGuiCol_NavCursor})
        ImGui::PushStyleColor(color,IM_COL32(0,0,0,0));
    const bool hit=ImGui::Button(label,size);
    ImGui::PopStyleColor(5); ImGui::PopStyleVar();
    const auto a=ImGui::GetItemRectMin(), b=ImGui::GetItemRectMax();
    const bool hover=ImGui::IsItemHovered(), down=ImGui::IsItemActive();
    const bool active=title?selected:(ImGui::IsItemFocused()||hover);
    auto rgba=[](ImU32 value){return ImGui::GetColorU32(value);};
    const auto ink=rgba(active?IM_COL32(28,30,39,255):
              symbol==Glyph::Quit&&!title?IM_COL32(255,168,152,255):IM_COL32(245,242,233,255));
    const auto accent=active?ink:rgba(hover?IM_COL32_WHITE:IM_COL32(155,226,209,255));
    const float notch=h*.16f;
    const ImVec2 outline[]={{a.x+notch,a.y},{b.x-notch,a.y},{b.x,a.y+notch},{b.x,b.y-notch},
        {b.x-notch,b.y},{a.x+notch,b.y},{a.x,b.y-notch},{a.x,a.y+notch}};
    const auto fill=active?(down?IM_COL32(218,160,79,255):IM_COL32(255,215,140,255)):
                    hover?IM_COL32(30,68,80,252):title?IM_COL32(11,26,43,196):IM_COL32(30,53,70,192);
    dl->AddConvexPolyFilled(outline,8,rgba(fill));
    if(active) dl->AddLine({a.x+notch,a.y+1},{b.x-notch,a.y+1},rgba(IM_COL32(255,244,198,200)),1.2f);
    const auto edge=active?IM_COL32(255,236,176,255):hover?IM_COL32(133,222,210,220):IM_COL32(148,185,196,85);
    dl->AddPolyline(outline,8,rgba(edge),std::max(1.f,h*.026f),ImDrawFlags_Closed);
    const float mid=(a.y+b.y)*.5f;
    icon(dl,symbol,{a.x+h*.7f,mid},h*(title?.50f:.415f),accent);
    const float font=ImGui::GetFontSize()*(title?1.f:1.24f);
    const auto text=ImGui::GetFont()->CalcTextSizeA(font,1e5f,0,label);
    const float fit=std::min(1.f,(b.x-a.x-1.95f*h)/std::max(1.f,text.x));
    dl->AddText(ImGui::GetFont(),font*fit,{a.x+h*1.28f,mid-font*fit*.5f},ink,label);
    if(active) {
        const float x=b.x-h*.52f;
        const ImVec2 points[]={{x-h*.09f,mid-h*.13f},{x+h*.04f,mid},{x-h*.09f,mid+h*.13f}};
        dl->AddPolyline(points,3,ink,std::max(1.5f,h*.05f));
    }
    return hit;
}
}

struct SettingsMenu::Impl {
    SDL_Window* window;
    SDL_Renderer* renderer;
    SDL_Texture* texture;
    Settings& live;
    std::filesystem::path configPath;
    Gamepads& gamepads;
    bool padHints = gamepads.get() != nullptr;
    ImGuiContext* context = nullptr;
    GlassBackdrop backdrop;
    SDL_Texture* titlePoster = nullptr;
    SDL_Texture* wordmark = nullptr;
    SDL_Texture* chapterPoster = nullptr;
    PresentationHud presentationHud;
    SDL_FRect presentationDest{};
    Settings draft, previous;
    std::vector<DisplayInfo> monitors;
    bool isOpen = false, quit = false, pending = false, pendingClose = false;
    bool openConfirmation = false, openCapture = false, statusError = false;
    bool saveAvailable = false, gameRunning = true, returnConfirmation = false, openReturnConfirmation = false;
    bool focusGameAction = false;
    bool immortal = false;
    char cheatCode[64]{};
    bool titleWasReady = false, titleActivity = false;
    int titleChoice = 0, pendingTitlePlayers = -1;
    SMB_buttons previousTitleButtons{};
    MenuAction action = MenuAction::None;
    int tab = 0, vertices = 0;
    Uint64 deadline = 0, lastMonitorCheck = 0, navResumeAt = 0;
    std::string status;
    int captureAction = -1, captureSlot = 0, candidate = -1;
    bool capturePad = false;
    std::vector<std::pair<int, int>> conflicts;

    Impl(SDL_Window* w, SDL_Renderer* r, SDL_Texture* t, Settings& s,
         const std::filesystem::path& path, Gamepads& pads)
        : window(w), renderer(r), texture(t), live(s), configPath(path), gamepads(pads), backdrop(r), draft(s) {
        // Decode both full-screen paintings before the gameplay clock starts.
        titlePoster = loadPoster(IskraTitlePoster, sizeof IskraTitlePoster);
        chapterPoster = loadPoster(IskraChapterPoster, sizeof IskraChapterPoster);
        const auto res=FindResourceW(nullptr,L"WORDMARK",MAKEINTRESOURCEW(10));
        if(res) {
            const auto data=LoadResource(nullptr,res);
            if(data) wordmark=loadPoster(static_cast<const unsigned char*>(LockResource(data)),SizeofResource(nullptr,res));
        }
        IMGUI_CHECKVERSION(); context = ImGui::CreateContext(); ImGui::SetCurrentContext(context);
        auto& io = ImGui::GetIO(); io.IniFilename = nullptr; io.LogFilename = nullptr;
        io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard | ImGuiConfigFlags_NavEnableGamepad;
        ImFontConfig fontConfig; fontConfig.FontDataOwnedByAtlas = false;
        io.Fonts->AddFontFromMemoryTTF(const_cast<unsigned char*>(MarioUIFont),
            static_cast<int>(MarioUIFontSize), 18.0f, &fontConfig, io.Fonts->GetGlyphRangesCyrillic());
        setupStyle(); ImGui_ImplSDL3_InitForSDLRenderer(window, renderer); ImGui_ImplSDLRenderer3_Init(renderer);
        ImGui_ImplSDL3_SetGamepadMode(ImGui_ImplSDL3_GamepadMode_Manual, nullptr, 0);
    }
    ~Impl() {
        SDL_DestroyTexture(wordmark);
        SDL_DestroyTexture(titlePoster);
        SDL_DestroyTexture(chapterPoster);
        if (pending) revert(); ImGui::SetCurrentContext(context);
        ImGui_ImplSDLRenderer3_Shutdown(); ImGui_ImplSDL3_Shutdown(); ImGui::DestroyContext(context);
    }
    bool button(const char* label, const ImVec2& size = ImVec2(0,0)) {
        return ImGui::Button(label,size);
    }
    void message(std::string text, bool error = false) { status = std::move(text); statusError = error; }
    void cancelCapture() {
        if (captureAction >= 0) navResumeAt = SDL_GetTicks() + 200;
        captureAction = -1; candidate = -1; conflicts.clear();
    }
    void open(int index) {
        if (isOpen) { tab = std::clamp(index, 0, 4); focusGameAction = tab == 3; return; }
        draft = live; tab = std::clamp(index, 0, 4); focusGameAction = tab == 3; action = MenuAction::None; monitors = displays(); lastMonitorCheck = SDL_GetTicks();
        cheatCode[0] = 0;
        focusContent=tab!=3; status.clear(); isOpen = true; quit = false; cancelCapture();
    }
    void close() {
        if (pending) revert(); cancelCapture(); returnConfirmation = false; openReturnConfirmation = false;
        gamepads.select(live.gamepad_guid); draft = live; isOpen = false;
    }
    const DisplayInfo* monitor() const {
        if (monitors.empty()) return nullptr;
        return &monitors[static_cast<size_t>(std::clamp(draft.monitor, 0, static_cast<int>(monitors.size()) - 1))];
    }
    bool save(bool closeAfter) {
        std::string error;
        if (!saveSettings(configPath, live, error)) { message("Не удалось сохранить настройки: " + error, true); return false; }
        draft = live; gamepads.select(live.gamepad_guid); message("Настройки сохранены.");
        if (closeAfter) close(); return true;
    }
    void apply(bool closeAfter) {
        if (pending) return;
        Settings wanted = draft; normalize(wanted); previous = live; std::string error;
        if (!applyVideo(window, renderer, texture, wanted, error)) {
            std::string rollback; Settings restored = previous;
            if (!applyVideo(window, renderer, texture, restored, rollback)) {
                restored.screen_mode = 0; restored.width = 768; restored.height = 720; restored.refresh_rate = 0;
                applyVideo(window, renderer, texture, restored, rollback);
            }
            live = restored; gamepads.select(live.gamepad_guid);
            message("Не удалось включить режим экрана. Прежний режим восстановлен. " + error, true); return;
        }
        live = wanted; draft = wanted; gamepads.select(live.gamepad_guid);
        if (videoChanged(previous, wanted)) {
            pending = true; pendingClose = closeAfter; deadline = SDL_GetTicks() + 15000; openConfirmation = true;
            message("Проверьте изображение и подтвердите режим экрана.");
        } else save(closeAfter);
    }
    void revert() {
        if (!pending) return; pending = false; openConfirmation = false;
        std::string error; Settings restored = previous;
        bool ok = applyVideo(window, renderer, texture, restored, error);
        if (!ok) {
            restored.screen_mode = 0; restored.width = 768; restored.height = 720; restored.refresh_rate = 0;
            ok = applyVideo(window, renderer, texture, restored, error);
        }
        live = restored; draft = live; gamepads.select(live.gamepad_guid);
        message(ok ? "Изменение экрана отменено. Восстановлен безопасный режим." :
                "Не удалось восстановить режим экрана: " + error, !ok);
    }
    void resetTab() {
        Settings defaults = defaultSettings();
        if (tab == 0) {
            draft.monitor = defaults.monitor; draft.monitor_name = defaults.monitor_name;
            draft.screen_mode = defaults.screen_mode; draft.width = defaults.width; draft.height = defaults.height;
            draft.refresh_rate = defaults.refresh_rate; draft.scaling = defaults.scaling;
            draft.filter = defaults.filter; draft.vsync = defaults.vsync;
        } else if (tab == 1) {
            for (int a = 0; a < ActionCount; ++a) {
                draft.bindings[a].primary = defaults.bindings[a].primary;
                draft.bindings[a].secondary = defaults.bindings[a].secondary;
            }
        } else if (tab == 2) {
            for (int a = 0; a < ActionCount; ++a) draft.bindings[a].pad = defaults.bindings[a].pad;
            draft.deadzone = defaults.deadzone; draft.stick = defaults.stick;
            draft.gamepad_guid = defaults.gamepad_guid; gamepads.select(draft.gamepad_guid);
        } else if (tab == 4) {
            draft.no_timer = defaults.no_timer;
            draft.smart_enemies = defaults.smart_enemies;
        }
        message("Вкладка сброшена. Нажмите «Применить», чтобы сохранить.");
    }
    int binding(int action, int slot, bool pad) const {
        return pad ? draft.bindings[action].pad : static_cast<int>(slot == 0 ?
            draft.bindings[action].primary : draft.bindings[action].secondary);
    }
    void setBinding(int action, int slot, bool pad, int value) {
        if (pad) draft.bindings[action].pad = value;
        else if (slot == 0) draft.bindings[action].primary = static_cast<SDL_Scancode>(value);
        else draft.bindings[action].secondary = static_cast<SDL_Scancode>(value);
    }
    void startCapture(int action, int slot, bool pad) {
        captureAction = action; captureSlot = slot; capturePad = pad;
        candidate = -1; conflicts.clear(); openCapture = true; status.clear();
    }
    void captured(int value) {
        if (captureAction < 0) return; conflicts.clear(); candidate = value; navResumeAt = SDL_GetTicks() + 200;
        for (int a = 0; a < ActionCount; ++a) for (int s = 0; s < (capturePad ? 1 : 2); ++s) {
            if (a == captureAction && s == captureSlot) continue;
            if (binding(a, s, capturePad) == value) conflicts.emplace_back(a, s);
        }
        if (conflicts.empty()) {
            setBinding(captureAction, captureSlot, capturePad, value);
            message("Назначено: " + std::string(actionLabel(static_cast<Action>(captureAction))) + " — " +
                (capturePad ? padLabel(value) : keyLabel(static_cast<SDL_Scancode>(value)))); cancelCapture();
        }
    }
    bool event(const SDL_Event& e) {
        ImGui::SetCurrentContext(context); ImGui_ImplSDL3_ProcessEvent(&e);
        if (e.type == SDL_EVENT_KEY_DOWN || e.type == SDL_EVENT_MOUSE_BUTTON_DOWN) padHints = false;
        if (e.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN || e.type == SDL_EVENT_GAMEPAD_ADDED ||
            (e.type == SDL_EVENT_GAMEPAD_AXIS_MOTION && std::abs(int(e.gaxis.value)) > 16000)) padHints = true;
        if (captureAction >= 0) {
            if (capturePad && e.type == SDL_EVENT_GAMEPAD_REMOVED && !gamepads.get()) {
                cancelCapture(); message("Геймпад отключён."); return true;
            }
            if (e.type == SDL_EVENT_KEY_DOWN && e.key.scancode == SDL_SCANCODE_ESCAPE) {
                cancelCapture(); message("Назначение отменено."); return true;
            }
            if (candidate < 0 && !capturePad && e.type == SDL_EVENT_KEY_DOWN && !e.key.repeat) {
                if (reserved(e.key.scancode)) message("Esc, F1, F2, F11 и F12 зарезервированы для игры.", true);
                else if (e.key.scancode != SDL_SCANCODE_UNKNOWN) captured(static_cast<int>(e.key.scancode)); return true;
            }
            SDL_Gamepad* selected = gamepads.get(); SDL_JoystickID selectedID = selected ? SDL_GetGamepadID(selected) : 0;
            if (!capturePad && candidate < 0 && e.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN &&
                e.gbutton.which == selectedID && e.gbutton.button == SDL_GAMEPAD_BUTTON_EAST) {
                cancelCapture(); message("Назначение отменено."); return true;
            }
            if (candidate < 0 && capturePad && e.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN && e.gbutton.which == selectedID) {
                if (e.gbutton.button == SDL_GAMEPAD_BUTTON_START)
                    message("Кнопка Start открывает меню игры. Выберите другую кнопку.", true);
                else captured(static_cast<int>(e.gbutton.button)); return true;
            }
            if (candidate < 0 && capturePad && e.type == SDL_EVENT_GAMEPAD_AXIS_MOTION && e.gaxis.which == selectedID && e.gaxis.value >= 22937) {
                if (e.gaxis.axis == SDL_GAMEPAD_AXIS_LEFT_TRIGGER) captured(PadLeftTrigger);
                else if (e.gaxis.axis == SDL_GAMEPAD_AXIS_RIGHT_TRIGGER) captured(PadRightTrigger); return true;
            }
            return true;
        }
        return isOpen;
    }
    enum class Entry { Continue, New, Pair, Options, Quit };
    struct TitleItem { Entry id; const char* text; Glyph glyph; };
    static constexpr TitleItem choices[]={
        {Entry::Continue,"Продолжить",Glyph::Play},
        {Entry::New,"Новая игра",Glyph::Solo},
        {Entry::Pair,"Вдвоём по очереди",Glyph::Duo},
        {Entry::Options,"Настройки",Glyph::Options},
        {Entry::Quit,"Выход",Glyph::Quit}
    };
    int choiceCount() const { return IM_ARRAYSIZE(choices)-(saveAvailable?0:1); }
    const TitleItem& choiceAt(int index) const { return choices[index+(saveAvailable?0:1)]; }
    void activateTitleChoice(int choice) {
        titleActivity = true;
        titleChoice = std::clamp(choice,0,choiceCount()-1);
        pendingTitlePlayers = -1;
        switch(choiceAt(titleChoice).id) {
        case Entry::Continue: action=MenuAction::LoadGame; break;
        case Entry::New: case Entry::Pair:
            pendingTitlePlayers=choiceAt(titleChoice).id==Entry::Pair?1:0;
            action=MenuAction::StartGame;
            break;
        case Entry::Options: gameRunning=false;open(4);break;
        case Entry::Quit: action=MenuAction::QuitDesktop;break;
        }
    }
    void filterTitleControls(SMB_buttons& buttons) {
        const auto current = buttons;
        if (!presentationHud.titleVisible()) {
            titleWasReady = false; previousTitleButtons = {};
            return;
        }
        if (!titleWasReady) {
            titleChoice = saveAvailable ? 0 : std::clamp(presentationHud.titlePlayers,0,1);
            previousTitleButtons = {};
            titleWasReady = true;
        }
        buttons = {};
        if (!isOpen) {
            const bool next = (current.d && !previousTitleButtons.d) ||
                              (current.select && !previousTitleButtons.select);
            const bool previous = current.u && !previousTitleButtons.u;
            // The original title handles the unlocked chapter selector and its repeat timer.
            // Forward B only by itself. Navigation and activation belong to the visible menu.
            buttons.b = presentationHud.worldSelectAvailable && current.b &&
                        !current.u && !current.d && !current.l && !current.r &&
                        !current.a && !current.start && !current.select;
            if (next != previous) { titleChoice = (titleChoice + (next ? 1 : choiceCount()-1)) % choiceCount(); titleActivity = true; }
            if ((current.a && !previousTitleButtons.a) ||
                (current.start && !previousTitleButtons.start)) activateTitleChoice(titleChoice);
        }
        previousTitleButtons = current;
    }
    void rulesTab() {
        ImGui::TextColored(Accent,"Время на тропе");
        ImGui::Checkbox("Прохождение без таймера", &draft.no_timer);
        wrappedHint(draft.no_timer ? "Можно исследовать лес сколько угодно." : "Дойди до маяка, пока не истекло время.");
        ImGui::Spacing();ImGui::Separator();ImGui::Spacing();
        ImGui::TextColored(Accent,"ИИ противников");
        int intelligence = draft.smart_enemies ? 1 : 0;
        const char* choices[] = {"Стандартный", "Повышенный"};
        ImGui::SetNextItemWidth(-1);
        if (ImGui::Combo("##enemy_intelligence", &intelligence, choices, 2)) draft.smart_enemies = intelligence == 1;
        wrappedHint(draft.smart_enemies ?
            "Враги преследуют Искру и ищут безопасный спуск." :
            "Враги патрулируют привычные тропы.");
    }
    void screenTab() {
        const DisplayInfo* display = monitor();
        if (ImGui::BeginTable("screen_fields", 2, ImGuiTableFlags_SizingStretchProp)) {
            ImGui::TableSetupColumn("label", ImGuiTableColumnFlags_WidthStretch, 0.36f);
            ImGui::TableSetupColumn("value", ImGuiTableColumnFlags_WidthStretch, 0.64f);
            auto row = [](const char* label) {
                ImGui::TableNextRow(); ImGui::TableSetColumnIndex(0); ImGui::AlignTextToFramePadding();
                ImGui::TextUnformatted(label); ImGui::TableSetColumnIndex(1); ImGui::SetNextItemWidth(-1);
            };
            row("Монитор");
            std::string currentName = display ? display->name : "Нет доступных мониторов";
            if (ImGui::BeginCombo("##monitor", currentName.c_str())) {
                for (int i = 0; i < static_cast<int>(monitors.size()); ++i) {
                    std::string name = std::to_string(i + 1) + ". " + monitors[i].name;
                    if (ImGui::Selectable(name.c_str(), draft.monitor == i)) {
                        draft.monitor = i; draft.monitor_name = monitors[i].name;
                        if (draft.screen_mode == 2 && !monitors[i].modes.empty()) {
                            draft.width = monitors[i].modes.front().width; draft.height = monitors[i].modes.front().height; draft.refresh_rate = 0;
                        }
                    }
                    if (draft.monitor == i) ImGui::SetItemDefaultFocus();
                }
                ImGui::EndCombo();
            }
            display = monitor(); row("Режим экрана");
            const char* modes[] = {"Окно", "Без рамки", "Полный экран"};
            if (ImGui::Combo("##screenmode", &draft.screen_mode, modes, 3)) {
                if (draft.screen_mode == 2 && display && !display->modes.empty()) {
                    bool found = false;
                    for (const auto& m : display->modes) if (m.width == draft.width && m.height == draft.height) found = true;
                    if (!found) { draft.width = display->modes.front().width; draft.height = display->modes.front().height; }
                    draft.refresh_rate = 0;
                }
            }
            row("Разрешение");
            const bool borderless = draft.screen_mode == 1; ImGui::BeginDisabled(borderless);
            std::vector<std::pair<int, int>> sizes;
            if (draft.screen_mode == 0) sizes = {{512,480}, {768,720}, {960,720}, {1024,960}, {1280,720}, {1280,1200}, {1600,900}, {1920,1080}, {2560,1440}, {draft.width,draft.height}};
            if (display) for (const auto& m : display->modes) sizes.emplace_back(m.width, m.height);
            std::sort(sizes.begin(), sizes.end()); sizes.erase(std::unique(sizes.begin(), sizes.end()), sizes.end());
            std::string sizeText = borderless && display ? resolutionLabel(display->bounds.w, display->bounds.h) : resolutionLabel(draft.width, draft.height);
            if (ImGui::BeginCombo("##resolution", sizeText.c_str())) {
                for (const auto& size : sizes) {
                    bool selected = size.first == draft.width && size.second == draft.height;
                    if (ImGui::Selectable(resolutionLabel(size.first, size.second).c_str(), selected)) {
                        draft.width = size.first; draft.height = size.second; draft.refresh_rate = 0;
                    }
                    if (selected) ImGui::SetItemDefaultFocus();
                }
                ImGui::EndCombo();
            }
            ImGui::EndDisabled(); row("Частота"); ImGui::BeginDisabled(draft.screen_mode != 2);
            std::vector<float> rates = {0};
            if (display) for (const auto& m : display->modes) if (m.width == draft.width && m.height == draft.height) rates.push_back(m.refresh_rate);
            std::sort(rates.begin(), rates.end());
            rates.erase(std::unique(rates.begin(), rates.end(), [](float a, float b) { return std::fabs(a-b) < 0.01f; }), rates.end());
            if (ImGui::BeginCombo("##refresh", rateLabel(draft.refresh_rate).c_str())) {
                for (float rate : rates) {
                    const bool selected = std::fabs(rate - draft.refresh_rate) < 0.01f;
                    if (ImGui::Selectable(rateLabel(rate).c_str(), selected)) draft.refresh_rate = rate;
                    if (selected) ImGui::SetItemDefaultFocus();
                }
                ImGui::EndCombo();
            }
            ImGui::EndDisabled(); row("Масштабирование");
            const char* scaling[] = {"Целые пиксели", "Сохранить пропорции", "Широкий обзор"}; ImGui::Combo("##scaling", &draft.scaling, scaling, 3);
            row("Фильтр"); const char* filters[] = {"Чёткие пиксели", "Сглаживание"}; ImGui::Combo("##filter", &draft.filter, filters, 2);
            row("Синхронизация"); ImGui::Checkbox("VSync — без разрывов", &draft.vsync); ImGui::EndTable();
        }
        ImGui::Spacing();
        if (draft.scaling == 2) {
            ImGui::PushStyleColor(ImGuiCol_Text, Warning); ImGui::TextWrapped("Широкий обзор открывает больше мира по бокам."); ImGui::PopStyleColor();
        } else if (draft.scaling == 0) wrappedHint("Целый масштаб сохраняет чёткие пиксели. По краям могут появиться поля.");
        else wrappedHint("Изображение сохраняет пропорции оригинальной игры 256 × 240.");
        if (draft.screen_mode == 1) wrappedHint("Режим без рамки использует размер рабочего стола.");
        else if (draft.screen_mode == 2) wrappedHint("Новый режим экрана нужно подтвердить в течение 15 секунд.");
    }
    void keyboardTab() {
        wrappedHint("Выберите ячейку и нажмите клавишу. Esc отменяет назначение.");
        if (ImGui::BeginTable("keyboard", 3, ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingStretchProp | ImGuiTableFlags_PadOuterX)) {
            ImGui::TableSetupColumn("Действие", ImGuiTableColumnFlags_WidthStretch, 0.34f);
            ImGui::TableSetupColumn("Основная", ImGuiTableColumnFlags_WidthStretch, 0.33f);
            ImGui::TableSetupColumn("Вторая", ImGuiTableColumnFlags_WidthStretch, 0.33f); ImGui::TableHeadersRow();
            for (int a = 0; a < ActionCount; ++a) {
                ImGui::PushID(a); ImGui::TableNextRow(); ImGui::TableSetColumnIndex(0);
                ImGui::AlignTextToFramePadding(); ImGui::TextUnformatted(actionLabel(static_cast<Action>(a)));
                for (int slot = 0; slot < 2; ++slot) {
                    ImGui::TableSetColumnIndex(slot + 1); ImGui::PushID(slot);
                    if (focusContent && a == 0 && slot == 0) ImGui::SetKeyboardFocusHere();
                    std::string label = keyLabel(static_cast<SDL_Scancode>(binding(a, slot, false)));
                    float width = ImGui::GetContentRegionAvail().x;
                    if (button(fitLabel(label, width - ImGui::GetStyle().FramePadding.x * 2).c_str(), ImVec2(-1, 0))) startCapture(a, slot, false);
                    tooltip(label); ImGui::PopID();
                }
                ImGui::PopID();
            }
            ImGui::EndTable();
        }
    }
    void gamepadTab() {
        auto devices = gamepads.devices(); SDL_Gamepad* selected = gamepads.get();
        std::string deviceName = draft.gamepad_guid.empty() ? "Автоматический выбор" : "Устройство недоступно";
        for (const auto& device : devices) if (device.guid == draft.gamepad_guid) deviceName = device.name;
        ImGui::SetNextItemWidth(-1);
        if (ImGui::BeginCombo("##device", deviceName.c_str())) {
            if (ImGui::Selectable("Автоматический выбор", draft.gamepad_guid.empty())) { draft.gamepad_guid.clear(); gamepads.select(""); }
            for (const auto& device : devices) {
                ImGui::PushID(static_cast<int>(device.id));
                if (ImGui::Selectable(device.name.c_str(), draft.gamepad_guid == device.guid)) { draft.gamepad_guid = device.guid; gamepads.select(device.guid); }
                ImGui::PopID();
            }
            ImGui::EndCombo();
        }
        selected = gamepads.get();
        if (selected) {
            ImGui::PushStyleColor(ImGuiCol_Text, Good); ImGui::TextWrapped("Подключён  ·  %s", SDL_GetGamepadName(selected)); ImGui::PopStyleColor();
        } else wrappedHint("Подключите геймпад через USB или Bluetooth.");
        ImGui::Checkbox("Левый стик", &draft.stick);
        tooltip("Использовать левый стик для перемещения. Крестовина работает всегда.");
        if (ImGui::GetContentRegionAvail().x > 380) { ImGui::SameLine(); ImGui::SetNextItemWidth(-1); }
        else ImGui::SetNextItemWidth(-1);
        ImGui::SliderInt("##deadzone", &draft.deadzone, 5, 80, "Мёртвая зона: %d%%");
        tooltip("Увеличьте значение, если персонаж движется сам. Крестовина работает независимо от стика.");
        if (selected && draft.stick) {
            float x = std::abs(static_cast<float>(SDL_GetGamepadAxis(selected, SDL_GAMEPAD_AXIS_LEFTX))) / 32767.0f;
            float y = std::abs(static_cast<float>(SDL_GetGamepadAxis(selected, SDL_GAMEPAD_AXIS_LEFTY))) / 32767.0f;
            ImGui::ProgressBar(std::min(1.0f, std::max(x, y)), ImVec2(-1, 5), "");
        }
        ImGui::Spacing();
        if (ImGui::BeginTable("padbindings", 4, ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingStretchProp | ImGuiTableFlags_PadOuterX)) {
            for (int group = 0; group < 2; ++group) {
                ImGui::TableSetupColumn(group ? "Действие##b" : "Действие##a", ImGuiTableColumnFlags_WidthStretch, .215f);
                ImGui::TableSetupColumn(group ? "Кнопка##b" : "Кнопка##a", ImGuiTableColumnFlags_WidthStretch, .285f);
            }
            ImGui::TableHeadersRow();
            constexpr int rows = (ActionCount + 1) / 2;
            for (int i = 0; i < rows; ++i) {
                ImGui::TableNextRow();
                for (int group = 0; group < 2; ++group) {
                    const int a = i + group * rows;
                    if (a >= ActionCount) continue;
                    ImGui::PushID(a);
                    ImGui::TableSetColumnIndex(2 * group);
                    ImGui::AlignTextToFramePadding();
                    ImGui::TextUnformatted(a == static_cast<int>(Action::Start) ? "Доп. старт" : actionLabel(static_cast<Action>(a)));
                    ImGui::TableSetColumnIndex(2 * group + 1);
                    const auto label = padLabel(draft.bindings[a].pad);
                    ImGui::BeginDisabled(!selected);
                    const float inner = ImGui::GetContentRegionAvail().x - ImGui::GetStyle().FramePadding.x * 2;
                    const bool compact = inner < ImGui::GetFontSize() * 7.5f;
                    const auto caption = compact ? padLabel(draft.bindings[a].pad, true) : label;
                    if (button(fitLabel(caption, inner).c_str(), ImVec2(-1, 0))) startCapture(a, 0, true);
                    ImGui::EndDisabled();
                    tooltip(label); ImGui::PopID();
                }
            }
            ImGui::EndTable();
        }
        wrappedHint("Start / Options открывает паузу. Для назначения выберите ячейку.");
    }
    void gameTab(bool compact) {
        const float u=ImGui::GetFontSize()/20.f;
        const auto start=ImGui::GetCursorScreenPos();
        const auto area=ImGui::GetContentRegionAvail();
        const bool split=!compact && area.x>=605*u;
        const float column=split?area.x*.48f:area.x;
        const float gap=std::max(5.f,8*u);
        const float bottom=split || !gameRunning ? 0.f:ImGui::GetFrameHeight()+gap;
        const float h=std::max(30.f,std::floor((area.y-bottom-4*gap)/5));
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing,{gap,gap});
        if(focusGameAction) {
            ImGui::SetKeyboardFocusHere();
            ImGui::SetNavCursorVisible(true);
            focusGameAction=false;
        }
        if(choiceButton(gameRunning?"Продолжить":"Начать игру",Glyph::Play,{column,h},false)) {
            if(gameRunning) close(); else action=MenuAction::StartGame;
        }
        ImGui::BeginDisabled(!gameRunning);
        if(choiceButton("Сохранить игру",Glyph::Save,{column,h},false)) action=MenuAction::SaveGame;
        ImGui::EndDisabled();
        tooltip("Сохранить текущий момент в единственный слот.");
        ImGui::BeginDisabled(!saveAvailable);
        if(choiceButton("Загрузить игру",Glyph::Load,{column,h},false)) action=MenuAction::LoadGame;
        ImGui::EndDisabled();
        tooltip("Продолжить с последнего сохранения.");
        ImGui::BeginDisabled(!gameRunning);
        if(choiceButton("Выйти в меню",Glyph::Home,{column,h},false)) {
            returnConfirmation=true; openReturnConfirmation=true;
        }
        ImGui::EndDisabled();
        if(choiceButton("Выйти на рабочий стол",Glyph::Quit,{column,h},false))
            action=MenuAction::QuitDesktop;
        if(split) {
            const float x=start.x+column+gap*2.7f, w=area.x-column-gap*2.7f;
            const float photoH=std::min(w*.53f,area.y*.50f);
            const auto corner=ImVec2(x,start.y);
            const auto end=ImVec2(x+w,start.y+photoH);
            auto* dl=ImGui::GetWindowDrawList();
            if(chapterPoster) {
                const float aspect=float(chapterPoster->w)/chapterPoster->h;
                const float uw=std::min(1.f,w/(photoH*aspect)), vh=std::min(1.f,photoH*aspect/w);
                const float left=(1-uw)*.9f, top=(1-vh)*.48f;
                dl->AddImageRounded(ImTextureRef(reinterpret_cast<ImTextureID>(chapterPoster)),corner,end,
                    {left,top},{left+uw,top+vh},IM_COL32_WHITE,9*u);
                dl->AddRect(corner,end,IM_COL32(239,201,138,120),9*u,u);
            }
            ImGui::SetCursorScreenPos({x,end.y+gap*1.35f});
            ImGui::PushFont(nullptr,25*u);
            ImGui::TextColored(Accent,"%s",gameRunning?chapterName(presentationHud):"Хранитель леса");
            ImGui::PopFont();
            ImGui::SetCursorScreenPos({x,ImGui::GetCursorScreenPos().y-gap*.55f});
            ImGui::PushFont(nullptr,20.5f*u);
            wrappedHint(gameRunning?trailStory(presentationHud):"Восемь маяков погасли. Помоги Искре вернуть лесу свет.");
            ImGui::PopFont();
            ImGui::SetCursorScreenPos({x,start.y+area.y-ImGui::GetFrameHeight()-1});
        }
        if(gameRunning) {
            const char* label = "Ввести код";
            const float submitWidth = ImGui::CalcTextSize(label).x + 2 * ImGui::GetStyle().FramePadding.x;
            ImGui::SetNextItemWidth(-submitWidth - ImGui::GetStyle().ItemSpacing.x);
            const bool enter = ImGui::InputTextWithHint("##cheat_code",
                immortal ? "Неуязвимость включена" : "Чит-код", cheatCode, sizeof cheatCode,
                ImGuiInputTextFlags_EnterReturnsTrue);
            ImGui::SameLine();
            const bool submit = button(label, ImVec2(submitWidth, 0));
            if (enter || submit) {
                std::string code(cheatCode);
                const auto first = code.find_first_not_of(" \t\r\n");
                if (first != std::string::npos) {
                    code = code.substr(first, code.find_last_not_of(" \t\r\n") - first + 1);
                    if (SDL_strcasecmp(code.c_str(), "immortality") == 0) {
                        action = MenuAction::EnableImmortality;
                        cheatCode[0] = 0;
                    } else message("Неизвестный чит-код.", true);
                }
            }
        }
        ImGui::PopStyleVar();
    }
    void returnToTitlePopup() {
        if (openReturnConfirmation) { ImGui::OpenPopup("Выйти в меню?"); openReturnConfirmation = false; }
        const auto* viewport = ImGui::GetMainViewport();
        ImGui::SetNextWindowPos(viewport->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
        ImGui::SetNextWindowSize(ImVec2(std::min(500.0f, viewport->Size.x - 24), 0), ImGuiCond_Appearing);
        if (ImGui::BeginPopupModal("Выйти в меню?", nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoMove)) {
            if (!returnConfirmation || !isOpen) ImGui::CloseCurrentPopup();
            else {
                ImGui::TextWrapped("Текущая игра завершится. Сохранение останется."); ImGui::Spacing();
                if (ImGui::IsWindowAppearing()) ImGui::SetKeyboardFocusHere();
                if (button("Остаться в игре", ImVec2(-1, 0))) {
                    returnConfirmation = false; ImGui::CloseCurrentPopup();
                }
                ImGui::SetItemDefaultFocus();
                if (button("Выйти в меню", ImVec2(-1, 0))) {
                    action = MenuAction::ReturnToTitle; returnConfirmation = false; ImGui::CloseCurrentPopup();
                }
            }
            ImGui::EndPopup();
        }
    }
    void capturePopup() {
        if (openCapture) { ImGui::OpenPopup("Назначение управления"); openCapture = false; }
        const auto* viewport = ImGui::GetMainViewport();
        ImGui::SetNextWindowPos(viewport->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
        ImGui::SetNextWindowSize(ImVec2(std::min(500.0f, viewport->Size.x - 24), 0), ImGuiCond_Appearing);
        if (ImGui::BeginPopupModal("Назначение управления", nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoMove)) {
            if (captureAction < 0) ImGui::CloseCurrentPopup();
            else {
                ImGui::TextColored(Accent, "%s", actionLabel(static_cast<Action>(captureAction))); ImGui::Spacing();
                if (candidate < 0) {
                    ImGui::TextWrapped("%s", capturePad ? "Нажмите кнопку геймпада или триггер." : "Нажмите новую клавишу на клавиатуре.");
                    if (!status.empty()) { ImGui::PushStyleColor(ImGuiCol_Text, Warning); ImGui::TextWrapped("%s", status.c_str()); ImGui::PopStyleColor(); }
                    ImGui::Spacing();
                    if (button("Очистить привязку", ImVec2(-1, 0))) {
                        setBinding(captureAction, captureSlot, capturePad, capturePad ? -1 : SDL_SCANCODE_UNKNOWN);
                        cancelCapture(); message("Привязка удалена."); ImGui::CloseCurrentPopup();
                    }
                } else {
                    const std::string label = capturePad ? padLabel(candidate) : keyLabel(static_cast<SDL_Scancode>(candidate));
                    ImGui::TextWrapped("«%s» уже назначена:", label.c_str());
                    for (const auto& conflict : conflicts) ImGui::BulletText("%s", actionLabel(static_cast<Action>(conflict.first)));
                    ImGui::Spacing();
                    if (conflicts.size() == 1 && button("Обменять привязки", ImVec2(-1, 0))) {
                        const int old = binding(captureAction, captureSlot, capturePad);
                        setBinding(conflicts[0].first, conflicts[0].second, capturePad, old);
                        setBinding(captureAction, captureSlot, capturePad, candidate);
                        cancelCapture(); message("Привязки обменены."); ImGui::CloseCurrentPopup();
                    }
                    if (captureAction >= 0 && button("Назначить и убрать совпадения", ImVec2(-1, 0))) {
                        for (const auto& conflict : conflicts) setBinding(conflict.first, conflict.second, capturePad, capturePad ? -1 : SDL_SCANCODE_UNKNOWN);
                        setBinding(captureAction, captureSlot, capturePad, candidate);
                        cancelCapture(); message("Новая привязка назначена. Совпадения убраны."); ImGui::CloseCurrentPopup();
                    }
                }
                if (captureAction >= 0 && button("Отмена / Esc", ImVec2(-1, 0))) { cancelCapture(); ImGui::CloseCurrentPopup(); }
            }
            ImGui::EndPopup();
        }
    }
    void confirmationPopup() {
        if (openConfirmation) { ImGui::OpenPopup("Подтвердите режим экрана"); openConfirmation = false; }
        const auto* viewport = ImGui::GetMainViewport();
        ImGui::SetNextWindowPos(viewport->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
        ImGui::SetNextWindowSize(ImVec2(std::min(500.0f, viewport->Size.x - 24), 0), ImGuiCond_Appearing);
        if (ImGui::BeginPopupModal("Подтвердите режим экрана", nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoMove)) {
            if (!pending) ImGui::CloseCurrentPopup();
            else {
                const int seconds = static_cast<int>((deadline - std::min(deadline, SDL_GetTicks()) + 999) / 1000);
                ImGui::TextWrapped("Изображение видно правильно? Сохраните режим, иначе он автоматически отменится."); ImGui::Spacing();
                ImGui::TextColored(Accent, "Возврат через %d сек.", seconds); ImGui::ProgressBar(seconds / 15.0f, ImVec2(-1, 6), ""); ImGui::Spacing();
                if (button("Сохранить этот режим", ImVec2(-1, 0))) {
                    const bool closeAfter = pendingClose; pending = false; ImGui::CloseCurrentPopup(); save(closeAfter);
                }
                if (pending && button("Вернуть прежний режим", ImVec2(-1, 0))) { revert(); ImGui::CloseCurrentPopup(); }
            }
            ImGui::EndPopup();
        }
    }
    SDL_Texture* loadPoster(const unsigned char* bytes, size_t length) const {
        SDL_IOStream* stream = SDL_IOFromConstMem(bytes, length);
        SDL_Surface* surface = stream ? SDL_LoadPNG_IO(stream, true) : nullptr;
        if (!surface) return nullptr;
        SDL_Texture* image = SDL_CreateTextureFromSurface(renderer, surface);
        SDL_DestroySurface(surface);
        if (image) SDL_SetTextureScaleMode(image, SDL_SCALEMODE_LINEAR);
        return image;
    }
    SDL_Texture* poster() const {
        if (presentationHud.chapterVisible()) return chapterPoster;
        return presentationHud.titleCoverVisible() ? titlePoster : nullptr;
    }
    void drawTitleOptions() {
        if (!presentationHud.titleVisible() || presentationDest.w<=0 || presentationDest.h<=0) return;
        const auto& io=ImGui::GetIO();
        const float fx=std::max(.01f,io.DisplayFramebufferScale.x), fy=std::max(.01f,io.DisplayFramebufferScale.y);
        const float width=float(std::clamp(presentationHud.nativeWidth,256,512));
        const float sx=presentationDest.w/(width*fx),sy=presentationDest.h/(240*fy),unit=std::min(sx,sy);
        const float center=presentationDest.x/fx+titleColumnCenter(width)*sx;
        const float w=titleColumnWidth(width)*sx, step=(saveAvailable?21.0f:22.5f)*sy;
        const float start=presentationDest.y/fy+(saveAvailable?97.f:105.f)*sy;
        ImGui::SetNextWindowPos({center-w*.5f,start},ImGuiCond_Always);
        ImGui::SetNextWindowSize({w,step*choiceCount()},ImGuiCond_Always);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,{0,0});
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing,{0,0});
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding,{0,0});
        ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize,0);
        ImGui::Begin("##title_choices",nullptr,ImGuiWindowFlags_NoDecoration|ImGuiWindowFlags_NoSavedSettings|
                     ImGuiWindowFlags_NoMove|ImGuiWindowFlags_NoNav|ImGuiWindowFlags_NoBackground);
        ImGui::PushFont(nullptr,9.3f*unit);
        const auto pos=ImGui::GetWindowPos();
        if(ImGui::IsWindowHovered() && (io.MouseDelta.x!=0||io.MouseDelta.y!=0)) {
            const int index=int((io.MousePos.y-pos.y)/step);
            if(index>=0 && index<choiceCount()) {titleChoice=index;titleActivity=true;}
        }
        for(int i=0;i<choiceCount();++i) {
            ImGui::SetCursorPos({1,step*i+1.35f*sy});
            const auto& item=choiceAt(i);
            if(choiceButton(item.text,item.glyph,{w-2,step-2.7f*sy},true,i==titleChoice))
                activateTitleChoice(i);
        }
        ImGui::PopFont();
        ImGui::End();ImGui::PopStyleVar(4);
        if(!presentationHud.worldSelectAvailable) {
            auto* dl=ImGui::GetBackgroundDrawList();
            const auto* help=padHints && gamepads.get()?"A   Выбрать     ·     Start   Меню":"Enter   Выбрать     ·     Esc   Меню";
            auto* font=ImGui::GetFont();
            const float size=7.1f*unit;
            const auto ext=font->CalcTextSizeA(size,1e5f,0,help);
            dl->AddText(font,size,{center-ext.x*.5f,presentationDest.y/fy+215*sy},
                        IM_COL32(209,219,229,247),help);
        }
    }
    void drawHud() {
        if(presentationHud.chapterVisible() || presentationHud.titleCoverVisible()) return;
        if (!presentationHud.valid || presentationDest.w <= 0 || presentationDest.h <= 0) return;
        const auto& io = ImGui::GetIO();
        const float fx = io.DisplayFramebufferScale.x > 0 ? io.DisplayFramebufferScale.x : 1;
        const float fy = io.DisplayFramebufferScale.y > 0 ? io.DisplayFramebufferScale.y : 1;
        const float sx = presentationDest.w/(fx*std::clamp(presentationHud.nativeWidth,256,512));
        const float sy = presentationDest.h/(fy*240);
        const SDL_FRect slot = menuButtonRect(presentationHud);
        const ImVec2 pos{presentationDest.x/fx+slot.x*sx,presentationDest.y/fy+slot.y*sy};
        const ImVec2 size{slot.w*sx,slot.h*sy};
        ImGui::SetNextWindowPos(pos, ImGuiCond_Always);
        ImGui::SetNextWindowSize(size, ImGuiCond_Always);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowMinSize, {1,1});
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {0,0});
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, {0,0});
        ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 2*std::min(sx,sy));
        ImGui::Begin("##settings_hud", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoBackground |
            ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoNav);
        ImGui::PushFont(nullptr, 8*std::min(sx,sy));
        ImGui::PushStyleColor(ImGuiCol_Text, Accent);
        {
            if (ImGui::InvisibleButton("##pause", size)) open(3);
            const ImVec2 start = ImGui::GetItemRectMin();
            const ImVec2 end = ImGui::GetItemRectMax();
            // The input window clips its inner edge. Draw the full rim with the other HUD plates.
            auto* draw = ImGui::GetBackgroundDrawList();
            const float scale = std::min(sx, sy);
            const ImU32 fill = ImGui::IsItemActive() ? IM_COL32(69, 83, 91, 250) :
                               ImGui::IsItemHovered() ? IM_COL32(43, 62, 72, 248) : IM_COL32(13, 26, 39, 222);
            const ImVec2 mid{(start.x+end.x)*.5f,(start.y+end.y)*.5f};
            draw->AddCircleFilled(mid,7.8f*scale,fill,32);
            draw->AddCircle(mid,7.6f*scale,IM_COL32(213,183,130,185),32,std::max(1.f,.38f*scale));
            icon(draw,Glyph::Pause,mid,10.5f*scale,ImGui::GetColorU32(Accent));
        }
        ImGui::SetItemTooltip("Меню игры · Esc / F1 / Start");
        ImGui::PopStyleColor();
        ImGui::PopFont();
        ImGui::End();
        ImGui::PopStyleVar(4);
    }
    static constexpr int pageOrder[]={3,4,0,1,2};
    bool focusContent=false;
    void changePage(int page) {
        if(tab==page) return;
        tab=page;
        focusGameAction=tab==3;
        focusContent=!focusGameAction;
        status.clear();
    }
    void padNavigation(bool popup) {
        // Combo boxes consume B themselves. Never treat a binding press or
        // the Start button (owned by the outer loop) as a second action.
        if(!isOpen || SDL_GetTicks()<navResumeAt) return;
        const bool back=ImGui::IsKeyPressed(ImGuiKey_GamepadFaceRight,false);
        if(captureAction>=0) {
            if(back && (!capturePad || candidate>=0)) cancelCapture();
            return;
        }
        if(returnConfirmation) {if(back) returnConfirmation=false; return;}
        if(pending) {if(back) revert(); return;}
        if(popup) return;
        if(back) {close();return;}
        const bool prev=ImGui::IsKeyPressed(ImGuiKey_GamepadL1,false);
        const bool next=ImGui::IsKeyPressed(ImGuiKey_GamepadR1,false);
        if(prev!=next) {
            const int count=IM_ARRAYSIZE(pageOrder);
            int i=0;
            while(i<count && tab!=pageOrder[i]) ++i;
            changePage(pageOrder[(i+(next?1:count-1))%count]);
        }
    }
    void drawMenu() {
        auto* vp=ImGui::GetMainViewport();
        const float u=std::clamp(std::min(vp->Size.x/970.f,vp->Size.y/785.f),.86f,1.9f);
        const float w=std::max(260.f,std::min(890*u,vp->Size.x-24)), h=std::max(260.f,std::min(604*u,vp->Size.y-24));
        const bool compact=w<650*u;
        const float pad=(compact?15.f:26.f)*u;
        const auto center=vp->GetCenter();
        const ImVec2 a{std::floor(center.x-w*.5f),std::floor(center.y-h*.5f)}, b{a.x+w,a.y+h};
        auto* dl=ImGui::GetBackgroundDrawList();
        dl->AddRectFilled(vp->Pos,{vp->Pos.x+vp->Size.x,vp->Pos.y+vp->Size.y},IM_COL32(4,10,21,145));
        for(int i=1;i<5;i++)
            dl->AddRectFilled({a.x-i*3*u,a.y-i*u},{b.x+i*3*u,b.y+i*4*u},IM_COL32(0,4,15,32),18*u);
        backdrop.image(dl,a,b,16*u,.96f);
        dl->AddRectFilled(a,b,IM_COL32(10,24,39,232),16*u);
        dl->AddRect(a,b,IM_COL32(233,194,127,162),16*u,1.3f*u);
        dl->AddRect({a.x+5*u,a.y+5*u},{b.x-5*u,b.y-5*u},IM_COL32(133,207,191,46),12*u,u);
        ImGui::SetNextWindowPos(a);
        ImGui::SetNextWindowSize({w,h});
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,{pad,17*u});
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding,{10*u,5*u});
        ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing,{10*u,7*u});
        ImGui::PushStyleVar(ImGuiStyleVar_CellPadding,{5*u,2*u});
        ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding,5*u);
        ImGui::PushFont(nullptr,20*u);
        ImGui::Begin("##settings", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
                     ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBackground);
        const bool gamePage=tab==3;
        const float left=a.x+pad, right=b.x-pad, top=a.y+19*u;
        auto* list=ImGui::GetWindowDrawList();
        const auto gold=ImGui::GetColorU32(Accent), mint=ImGui::GetColorU32(Good);
        const auto line=IM_COL32(147,204,205,64);
        icon(list,gameRunning?Glyph::Pause:Glyph::Options,{left+16*u,top+19*u},31*u,gold);
        ImGui::SetCursorScreenPos({left+40*u,top+1*u});
        ImGui::PushFont(nullptr,32*u);
        ImGui::TextUnformatted(gameRunning?"Пауза":"Настройки");
        ImGui::PopFont();
        const std::string info=gameRunning?"Тропа "+std::to_string(presentationHud.world)+"."+std::to_string(presentationHud.level):
            (compact?"Искра":"Искра   /   Хранитель леса");
        ImGui::SetCursorScreenPos({right-56*u-ImGui::CalcTextSize(info.c_str()).x,top+8*u});
        ImGui::TextColored(Good,"%s",info.c_str());
        ImGui::SetCursorScreenPos({right-36*u,top});
        if(button("×##close",{36*u,36*u})) close();

        const char* tabs[]={"Игра","Правила","Экран",compact?"Клавиши":"Клавиатура","Геймпад"};
        constexpr Glyph glyphs[]={Glyph::Play,Glyph::Rules,Glyph::Screen,Glyph::Keys,Glyph::Pad};
        const float tabWidth=(right-left)/5, tabY=top+49*u, tabH=43*u;
        list->AddLine({left,tabY+tabH},{right,tabY+tabH},line,u);
        const bool modal=pending || captureAction>=0 || returnConfirmation;
        ImGui::BeginDisabled(modal);
        ImGui::PushFont(nullptr,(compact?17.f:19.f)*u);
        for(int i=0;i<5;i++) {
            const float x=left+i*tabWidth;
            ImGui::SetCursorScreenPos({x,tabY});
            if(ImGui::InvisibleButton(tabs[i],{tabWidth,tabH},ImGuiButtonFlags_EnableNav)) changePage(pageOrder[i]);
            const bool active=tab==pageOrder[i];
            const bool over=ImGui::IsItemHovered()||ImGui::IsItemFocused();
            if(active||over) list->AddRectFilled({x,tabY},{x+tabWidth,tabY+tabH},
                active?IM_COL32(65,154,146,52):IM_COL32(158,220,224,28),5*u);
            const auto color=active?mint:over?gold:ImGui::GetColorU32(Muted);
            const auto sz=ImGui::CalcTextSize(tabs[i]);
            const float tx=x+(tabWidth-sz.x+(compact?0:26*u))*.5f;
            if(!compact) icon(list,glyphs[i],{tx-17*u,tabY+tabH*.5f},20*u,color);
            list->AddText({tx,tabY+(tabH-sz.y)*.5f},color,tabs[i]);
            if(active)list->AddLine({x,tabY+tabH},{x+tabWidth,tabY+tabH},mint,2.4f*u);
        }
        ImGui::PopFont();
        ImGui::EndDisabled();
        const float contentTop=tabY+tabH+18*u;
        const float footer=b.y-(gamePage?62.f:101.f)*u;
        const float contentHeight=std::max(40.f,footer-contentTop-14*u);
        ImGui::SetCursorScreenPos({left,contentTop});
        ImGui::BeginDisabled(modal||action!=MenuAction::None);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,{0,0});
        ImGui::BeginChild("content",{right-left,contentHeight},ImGuiChildFlags_AlwaysUseWindowPadding);
        ImGui::PopStyleVar(); // Keep normal inset for combo popups within this child.
        if(focusContent) {
            ImGui::SetScrollY(0);
            if(tab!=1) ImGui::SetKeyboardFocusHere();
            ImGui::SetNavCursorVisible(true);
        }
        const bool shortWindow = (tab==1 || tab==2) && contentHeight < 342*u;
        if(shortWindow) {
            ImGui::PushStyleVar(ImGuiStyleVar_FramePadding,{8*u,3*u});
            ImGui::PushStyleVar(ImGuiStyleVar_CellPadding,{5*u,1*u});
        }
        if(tab==0)screenTab(); else if(tab==1)keyboardTab(); else if(tab==2)gamepadTab();
        else if(tab==4)rulesTab(); else gameTab(compact);
        if(shortWindow) ImGui::PopStyleVar(2);
        focusContent=false;
        ImGui::EndChild();
        ImGui::EndDisabled();
        list->AddLine({left,footer},{right,footer},line,u);
        ImGui::SetCursorScreenPos({left,footer+10*u});
        ImGui::PushFont(nullptr,(compact?15.6f:17.f)*u);
        const bool padMode=padHints && gamepads.get()!=nullptr;
        if(!status.empty()) {
            ImGui::PushStyleColor(ImGuiCol_Text,statusError?Warning:Good);
            ImGui::TextWrapped("%s",status.c_str());ImGui::PopStyleColor();
        } else if(padMode) {
            hint(compact?"LB / RB   Вкладки     A   Выбрать     B   Назад":
                         "LB / RB   Вкладки          A   Выбрать          B   Назад          Start   Меню");
        } else if(gamePage) {
            hint(compact?"Enter   Выбрать       Esc   Вернуться":"Стрелки   Навигация        Enter   Выбрать        Esc   Вернуться");
        } else hint("Примените изменения или закройте окно без сохранения.");
        ImGui::PopFont();
        if(!gamePage) {
            ImGui::BeginDisabled(modal);
            ImGui::SetCursorScreenPos({left,b.y-61*u});
            ImGui::PushFont(nullptr,(compact?16.f:19.f)*u);
            const float tw=(right-left-20*u)*.315f;
            if(button(compact?"Сбросить":"Сбросить вкладку",{tw,40*u}))resetTab();
            ImGui::SameLine();
            if(button("Применить",{tw,40*u}))apply(false);
            ImGui::SameLine();
            ImGui::PushStyleColor(ImGuiCol_Button,Accent);
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered,ImVec4(1,.9f,.68f,1));
            ImGui::PushStyleColor(ImGuiCol_ButtonActive,ImVec4(.88f,.66f,.32f,1));
            ImGui::PushStyleColor(ImGuiCol_Text,ImVec4(.09f,.12f,.18f,1));
            if(button("Сохранить и закрыть",{-1,40*u}))apply(true);
            ImGui::PopStyleColor(4);ImGui::PopFont();
            ImGui::EndDisabled();
        }
        ImGui::End();ImGui::PopFont();ImGui::PopStyleVar(5);
    }
    bool render() {
        ImGui::SetCurrentContext(context);
        if (pending && SDL_GetTicks() >= deadline) revert();
        if (isOpen && !pending && SDL_GetTicks() - lastMonitorCheck > 2000) { monitors = displays(); lastMonitorCheck = SDL_GetTicks(); }
        SDL_Gamepad* selected = gamepads.get();
        ImGui_ImplSDL3_SetGamepadMode(ImGui_ImplSDL3_GamepadMode_Manual, selected ? &selected : nullptr, selected ? 1 : 0);
        auto& io = ImGui::GetIO();
        bool held = false;
        if (captureAction >= 0 && candidate >= 0) {
            if (!capturePad) {
                int count = 0; const bool* state = SDL_GetKeyboardState(&count);
                held = candidate < count && state[candidate];
            } else if (selected) {
                if (candidate == PadLeftTrigger) held = SDL_GetGamepadAxis(selected, SDL_GAMEPAD_AXIS_LEFT_TRIGGER) >= 22937;
                else if (candidate == PadRightTrigger) held = SDL_GetGamepadAxis(selected, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER) >= 22937;
                else held = SDL_GetGamepadButton(selected, static_cast<SDL_GamepadButton>(candidate));
            }
        }
        if (!isOpen || (captureAction >= 0 && candidate < 0) || held || SDL_GetTicks() < navResumeAt)
            io.ConfigFlags &= ~(ImGuiConfigFlags_NavEnableKeyboard | ImGuiConfigFlags_NavEnableGamepad);
        else io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard | ImGuiConfigFlags_NavEnableGamepad;
        ImGui::GetStyle().FontScaleMain = 1.0f;
        ImGui_ImplSDLRenderer3_NewFrame(); ImGui_ImplSDL3_NewFrame();
        const bool hadPopup=ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopup);
        ImGui::NewFrame();
        padNavigation(hadPopup);
        SDL_Texture* cover=poster();
        // Chapter art can cover the entire window, including space outside
        // the maximum width or integer scaling of the playable viewport.
        SDL_FRect coverDest=presentationDest;
        int coverW=0,coverH=0;
        if(presentationHud.chapterVisible() && SDL_GetRenderOutputSize(renderer,&coverW,&coverH)
           && coverW>0 && coverH>0)
            coverDest={0,0,static_cast<float>(coverW),static_cast<float>(coverH)};
        if(!isOpen) drawPresentationHud(presentationHud,coverDest,cover!=nullptr,wordmark);
        if (isOpen) drawMenu(); else { drawTitleOptions(); drawHud(); } capturePopup(); confirmationPopup(); returnToTitlePopup(); ImGui::Render();
        vertices = ImGui::GetDrawData()->TotalVtxCount;
        int logicalW = 0, logicalH = 0; SDL_RendererLogicalPresentation presentation = SDL_LOGICAL_PRESENTATION_DISABLED;
        SDL_GetRenderLogicalPresentation(renderer, &logicalW, &logicalH, &presentation);
        SDL_Rect viewport{}; const bool hasViewport = SDL_RenderViewportSet(renderer); SDL_GetRenderViewport(renderer, &viewport);
        float sx = 1, sy = 1; SDL_GetRenderScale(renderer, &sx, &sy);
        SDL_SetRenderLogicalPresentation(renderer, 0, 0, SDL_LOGICAL_PRESENTATION_DISABLED);
        SDL_SetRenderViewport(renderer, nullptr); SDL_SetRenderScale(renderer, 1, 1);
        if (cover && coverDest.w > 0 && coverDest.h > 0) {
            float imageW, imageH;
            if (SDL_GetTextureSize(cover, &imageW, &imageH)) {
                // Crop around the lantern bearer without stretching the cover on narrow screens.
                const float fit = std::max(coverDest.w / imageW, coverDest.h / imageH);
                SDL_FRect src{0, 0, coverDest.w / fit, coverDest.h / fit};
                src.x = (imageW - src.w) * (presentationHud.chapterVisible()?.72f:.82f);
                src.y = (imageH - src.h) * .50f;
                SDL_RenderTexture(renderer, cover, &src, &coverDest);
            }
        }
        ImGui_ImplSDLRenderer3_RenderDrawData(ImGui::GetDrawData(), renderer);
        SDL_SetRenderLogicalPresentation(renderer, logicalW, logicalH, presentation);
        SDL_SetRenderViewport(renderer, hasViewport ? &viewport : nullptr); SDL_SetRenderScale(renderer, sx, sy);
        const bool requested = quit; quit = false; return requested;
    }
};

SettingsMenu::SettingsMenu(SDL_Window* window, SDL_Renderer* renderer, SDL_Texture* texture,
                         Settings& live, const std::filesystem::path& configPath, Gamepads& gamepads)
    : impl_(std::make_unique<Impl>(window, renderer, texture, live, configPath, gamepads)) {}
SettingsMenu::~SettingsMenu() = default;
void SettingsMenu::open(int tab) { impl_->open(tab); }
void SettingsMenu::close() { impl_->close(); }
bool SettingsMenu::visible() const { return impl_->isOpen; }
bool SettingsMenu::capturing() const { return impl_->captureAction >= 0; }
bool SettingsMenu::handleEvent(const SDL_Event& event) { return impl_->event(event); }
void SettingsMenu::filterTitleControls(SMB_buttons& buttons) { impl_->filterTitleControls(buttons); }
bool SettingsMenu::takeTitleActivity() { return std::exchange(impl_->titleActivity,false); }
int SettingsMenu::takeTitlePlayers() { return std::exchange(impl_->pendingTitlePlayers,-1); }
bool SettingsMenu::render() { return impl_->render(); }
MenuAction SettingsMenu::takeAction() { return std::exchange(impl_->action, MenuAction::None); }
void SettingsMenu::setSaveAvailable(bool available) { impl_->saveAvailable = available; }
void SettingsMenu::setGameRunning(bool running) { impl_->gameRunning = running; }
void SettingsMenu::setImmortal(bool active) { impl_->immortal = active; }
bool SettingsMenu::hasCover() const { return impl_->poster() != nullptr; }
void SettingsMenu::setPresentationHud(const PresentationHud& data, const SDL_FRect& renderDest) {
    impl_->presentationHud = data; impl_->presentationDest = renderDest;
}
void SettingsMenu::setBackdropPixels(const unsigned char* rgb, int width, int height, const SDL_FRect& renderDest, std::uint64_t frame) {
    if (impl_->isOpen) impl_->backdrop.update(rgb,width,height,renderDest,frame,impl_->presentationHud.titleCoverVisible());
}
void SettingsMenu::notifyGameAction(bool success, const std::string& message) {
    if(!success && !impl_->isOpen) impl_->open(3);
    impl_->message(message, !success);
}
int SettingsMenu::selectedTab() const { return impl_->tab; }
int SettingsMenu::renderedVertices() const { return impl_->vertices; }
} // namespace mario

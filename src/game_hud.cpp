#include "game_hud.h"
#include "imgui.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <limits>

namespace mario {
namespace {
constexpr ImU32 Ink = IM_COL32(247, 239, 248, 255);
constexpr ImU32 Mint = IM_COL32(141,236,215,255);
constexpr ImU32 Lilac = IM_COL32(202, 173, 241, 255);
constexpr ImU32 Amber = IM_COL32(255, 215, 138, 255);
constexpr ImU32 Coral = IM_COL32(249, 108, 106, 255);
constexpr ImU32 Night = IM_COL32(18, 20, 39, 255);
struct Chapter { const char* name; std::array<const char*,4> trail; const char* beacon; };
constexpr Chapter chapters[] = {
    {"Шёпот сосен", {"Восемь маяков погасли. Искра поднимает фонарь. На старой сосне проступает первая метка.", "Под корнями сосны светится янтарная жила.", "Искра идёт вдоль жилы. В хвое пахнет дымом.", "За каменным порогом ещё тлеет первый маяк."}, "Первый огонь выхватил из тьмы тропу к садам."},
    {"Забытые сады", {"За соснами лежит заброшенный сад. На ветвях звенит стекло.", "Стеклянное семя скатилось к самой воде.", "На тёмной коре остался золотой след.", "Искра подносит семя к погасшей чаше."}, "В кронах снова зажглись золотые плоды."},
    {"Зеркальные топи", {"Луна дрожит в чёрной воде. Её отражение плывёт против течения.", "Под ряской мерцает ступень. За ней — ещё одна.", "Камыш качнулся. Впереди показался сухой остров.", "Отражение остановилось прямо под чашей маяка."}, "На воде появилась светлая тропа к северу."},
    {"Серебряный бор", {"В серебряном бору под корой стучит крошечная искра.", "Тонкая ветвь звенит в такт шагам.", "Из разлома в старой сосне струится тёплый свет.", "Серебряная хвоя указывает на каменный свод."}, "Лес ответил тихим перезвоном хвои."},
    {"Янтарный перевал", {"Ветер крепчает. Искра прикрывает фонарь ладонью.", "В расселине уцелел кусочек тёплого янтаря.", "До вершины ещё один уступ. Огонёк держится.", "На седловине ждёт чаша, полная снега."}, "С высоты теперь видны огни долины."},
    {"Лиловый сумрак", {"Лиловые споры отступают от тёплого стекла фонаря.", "В тумане одна за другой проступают зарубки.", "Последняя зарубка ведёт к глухому оврагу.", "Сквозь лиловую пыль виден фитиль шестого маяка."}, "Туман расступился перед пламенем маяка."},
    {"Звёздная чаща", {"В ночной чаще звёзды зацепились за еловые лапы.", "С ветки в фонарь соскользнула первая звезда.", "Между кронами тянется нить холодного света.", "Нить обрывается у седьмого маяка."}, "Семь огней указали путь к сердцу леса."},
    {"Перед рассветом", {"Семь огней уже горят. Внизу, под корнями, темно.", "По корням бежит тепло от далёких маяков.", "Искра слышит под землёй медленный стук.", "Остался последний шаг. В корнях ждёт восьмая чаша."}, "Восемь маяков горят. Лес встречает рассвет."}
};
struct Canvas {
    ImDrawList* draw;
    ImVec2 pos;
    float width, sx, sy;
    ImVec2 at(float x, float y) const { return {pos.x + x * sx, pos.y + y * sy}; }
    float unit() const { return std::min(sx, sy); }
    void box(float x, float y, float w, float h, ImU32 color, float radius = 0) const {
        draw->AddRectFilled(at(x,y), at(x+w,y+h), color, radius*unit());
    }
    void label(float x, float y, float size, const std::string& value, ImU32 color, bool center = false) const {
        auto* font = ImGui::GetFont();
        size *= unit();
        auto p = at(x,y);
        if (center) p.x -= font->CalcTextSizeA(size, std::numeric_limits<float>::max(), 0, value.c_str()).x/2;
        draw->AddText(font, size, p, color, value.c_str());
    }
    void spark(float x,float y,float radius,ImU32 color) const {
        const auto left=at(x-radius*.73f,y), right=at(x+radius*.73f,y);
        draw->AddTriangleFilled(left, at(x,y-radius), right, color);
        draw->AddTriangleFilled(left, right, at(x,y+radius), color);
    }
};
std::string digits(int n, int width) {
    char buffer[16];
    std::snprintf(buffer,sizeof(buffer),"%0*d",width,std::max(0,n));
    return buffer;
}
std::string score(std::string s) {
    if (s.size()>6) s.erase(0,s.size()-6);
    for (auto& c : s) if (c<'0'||c>'9') c='0';
    return std::string(6-s.size(),'0')+s;
}
void title(const Canvas& c, const PresentationHud& d, const Chapter& ch, bool illustrated, SDL_Texture* mark) {
    if (!illustrated) c.box(0,0,c.width,240,Night);
    const auto shade=IM_COL32(6,14,30,225), clear=IM_COL32(9,17,34,0);
    c.draw->AddRectFilledMultiColor(c.at(0,0),c.at(c.width*.65f,240),shade,clear,clear,shade);
    const float cx=titleColumnCenter(c.width);
    const float w=titleColumnWidth(c.width)*1.12f;
    const float h=w*c.sx/(3*c.sy);
    const float y=48-h*.5f;
    if(mark) {
        const auto tex=ImTextureRef(reinterpret_cast<ImTextureID>(mark));
        c.draw->AddImage(tex,c.at(cx-w*.5f,y+1.4f),c.at(cx+w*.5f,y+h+1.4f),
                         {0,0},{1,1},IM_COL32(0,0,0,170));
        c.draw->AddImage(tex,c.at(cx-w*.5f,y),c.at(cx+w*.5f,y+h));
    } else c.label(cx,28,37,"ИСКРА",Amber,true);
    const float sub=48+h*.39f+6;
    const char* text="Х Р А Н И Т Е Л Ь   Л Е С А";
    const float size=std::min(8.7f,w/14);
    c.label(cx,sub,size,text,Ink,true);
    const float half=ImGui::GetFont()->CalcTextSizeA(size*c.unit(),1e5f,0,text).x/(2*c.sx);
    for(float side:{-1.f,1.f}) {
        const float end=cx+side*w*.465f;
        c.draw->AddLine(c.at(cx+side*(half+4),sub+size*.51f),c.at(end,sub+size*.51f),
                        IM_COL32(255,215,145,152),std::max(1.f,.32f*c.unit()));
        c.spark(end,sub+size*.51f,1.35f,Amber);
    }
    // Drift is tied to the presentation clock, so a pause freezes the motes.
    const float time=float(d.animationFrame%3600)*.017453293f;
    for(int i=0;i<33;++i) {
        const float phase=i*1.67f+time*(1+i%3)*.10f;
        const float x=c.width*(.42f+.57f*((i*19)%37)/37.f)+std::cos(phase)*2.f;
        const float py=233-std::fmod(i*43.f+time*(3+i%3),115.f);
        const float lit=(.5f+.5f*std::cos(phase*3))*std::min(1.f,std::min(233-py,py-118)/15.f);
        const auto p=c.at(x,py);
        c.draw->AddCircleFilled(p,c.unit()*2.2f,IM_COL32(255,163,43,int(36*lit)),10);
        c.spark(x,py,.82f,IM_COL32(255,234,157,int(245*lit)));
    }
    if(d.worldSelectAvailable) {
        c.label(cx,210,7.2f,"Маяк "+std::to_string(d.world)+"  ·  "+ch.name,Amber,true);
        c.label(cx,220,6.6f,"Кнопка бега меняет маяк",Ink,true);
    }
}
void trailOpening(const Canvas& c,const PresentationHud& d,const Chapter& ch,bool illustrated) {
    if(!illustrated)c.box(0,0,c.width,240,Night);
    const auto shade=IM_COL32(11,16,29,208), middle=IM_COL32(15,17,30,145), clear=IM_COL32(15,17,30,0);
    c.draw->AddRectFilledMultiColor(c.at(0,0),c.at(c.width*.32f,240),shade,middle,middle,shade);
    c.draw->AddRectFilledMultiColor(c.at(c.width*.32f,0),c.at(c.width*.76f,240),middle,clear,clear,middle);
    const float left=c.width*.065f;
    const float column=c.width*.465f;
    const float wrap=column*c.sx;
    auto* font=ImGui::GetFont();
    const float headingSize=std::clamp(c.width*.052f,14.5f,20.f)*c.unit();
    const float bodySize=8.25f*c.unit();
    const char* story=trailStory(d);
    const float headingH=font->CalcTextSizeA(headingSize,std::numeric_limits<float>::max(),wrap,ch.name).y/c.sy;
    const float storyH=font->CalcTextSizeA(bodySize,std::numeric_limits<float>::max(),wrap,story).y/c.sy;
    const float top=116-(14+headingH+8+storyH)*.5f;
    c.spark(left+2,top+4,2.4f,Amber);
    c.label(left+8,top,7.8f,"ТРОПА "+std::to_string(d.world)+"."+std::to_string(d.level),Amber);
    c.box(left+50,top+4,.22f*column,.4f,IM_COL32(249,202,132,147));
    c.draw->AddText(font,headingSize,c.at(left,top+13),Ink,ch.name,nullptr,wrap);
    c.draw->AddText(font,bodySize,c.at(left,top+13+headingH+8),IM_COL32(235,227,222,255),story,nullptr,wrap);
}
void chapterCard(const Canvas& c, const std::string& eyebrow, const char* name, const std::string& line, const char* hint = nullptr) {
    const float w=std::min(c.width-16.0f,239.0f), center=c.width*.5f;
    const float bottom=hint ? 162.0f : 149.0f;
    c.box(0,0,c.width,240,IM_COL32(2,7,18,98));
    c.box(center-w*.5f,86,w,bottom-86,IM_COL32(10,25,39,239),5);
    c.draw->AddRect(c.at(center-w*.5f,86),c.at(center+w*.5f,bottom),IM_COL32(229,190,115,174),5*c.unit(),.5f*c.unit());
    c.spark(center,86,3,Amber);
    c.label(center,93,6.8f,eyebrow,Mint,true);
    c.label(center,105,15.0f,name,Ink,true);
    c.label(center,130,6.9f,line,Amber,true);
    if (hint) c.label(center,148,6.3f,hint,Lilac,true);
}
void statusPlate(const Canvas& c, float left, float right) {
    const float a=5.f, b=21.f, r=3.f;
    auto edge=[&](float dy) {
        return std::array<ImVec2,8>{c.at(left+r,a+dy),c.at(right-r,a+dy),c.at(right,a+r+dy),
            c.at(right,b-r+dy),c.at(right-r,b+dy),c.at(left+r,b+dy),c.at(left,b-r+dy),c.at(left,a+r+dy)};
    };
    auto shadow=edge(.9f), border=edge(0);
    c.draw->AddConvexPolyFilled(shadow.data(),8,IM_COL32(3,8,18,99));
    c.draw->AddConvexPolyFilled(border.data(),8,IM_COL32(10,25,39,204));
    c.draw->AddPolyline(border.data(),8,IM_COL32(214,182,117,166),std::max(1.f,.38f*c.unit()),ImDrawFlags_Closed);
    c.box(left+3.4f,a+.5f,right-left-6.8f,.42f,IM_COL32(255,243,203,49));
    c.box(left+3.4f,b-.75f,right-left-6.8f,.38f,IM_COL32(92,185,175,68));
}

void heart(const Canvas& c, float x, float y) {
    auto* draw = c.draw;
    draw->PathLineTo(c.at(x, y - 2.4f));
    draw->PathBezierCubicCurveTo(c.at(x + 2.3f, y - 5.9f), c.at(x + 8.5f, y - 1.8f), c.at(x, y + 4.2f), 12);
    draw->PathBezierCubicCurveTo(c.at(x - 8.5f, y - 1.8f), c.at(x - 2.3f, y - 5.9f), c.at(x, y - 2.4f), 12);
    draw->PathFillConcave(Coral);
    draw->AddBezierCubic(c.at(x + 3.7f, y - 1.6f), c.at(x + 3.8f, y), c.at(x + 1.7f, y + 2),
                         c.at(x, y + 3.5f), IM_COL32(181, 47, 74, 222), .65f * c.unit(), 8);
    draw->AddCircleFilled(c.at(x - 2, y - 1.8f), .8f * c.unit(), IM_COL32(255, 219, 196, 255), 8);
}

void amberShard(const Canvas& c, float x, float y) {
    const auto top = c.at(x, y - 4.6f), bottom = c.at(x, y + 4.6f);
    const auto left = c.at(x - 3.6f, y), right = c.at(x + 3.6f, y);
    const auto facet = c.at(x - .55f, y - .45f);
    c.draw->AddQuadFilled(top, right, bottom, left, IM_COL32(225, 123, 32, 255));
    c.draw->AddTriangleFilled(top, right, facet, IM_COL32(255, 183, 44, 255));
    c.draw->AddTriangleFilled(top, facet, left, IM_COL32(255, 241, 161, 255));
    c.draw->AddTriangleFilled(left, facet, bottom, IM_COL32(255, 202, 71, 255));
    c.draw->AddQuad(top, right, bottom, left, Amber, .4f * c.unit());
}

void hourglass(const Canvas& c, float x, float y, ImU32 color) {
    for (float side : {-1.f, 1.f}) {
        const float edge = y + side * 3.8f;
        c.box(x - 3, edge - .36f, 6, .72f, color, .3f);
        c.draw->AddTriangle(c.at(x - 2.25f, edge), c.at(x + 2.25f, edge),
                            c.at(x, y), color, .55f * c.unit());
    }
    c.draw->AddTriangleFilled(c.at(x - 1.7f, y + 3.5f), c.at(x, y + 1.8f), c.at(x + 1.7f, y + 3.5f), color);
}

void hud(const Canvas& c, const PresentationHud& d, const Chapter& ch) {
    constexpr float middle=13.f;
    constexpr ImU32 divider=IM_COL32(194,214,208,92);
    const float cx=c.width*.5f;
    const SDL_FRect pause=menuButtonRect(d);
    statusPlate(c,5,pause.x-2.f);
    heart(c,13,middle);
    c.label(24,8.2f,9.5f,std::to_string(std::clamp(d.lives,0,255)),Ink,true);
    c.box(32,9,.4f,8,divider);
    amberShard(c,39,middle);
    c.label(45,8.2f,9.5f,digits(std::clamp(d.coins,0,99),2),Ink);
    const float right=c.width-5;
    const float scoreEnd=d.noTimer?right:right-30;
    const float scoreLeft=scoreEnd-42;
    statusPlate(c,scoreLeft,right);
    if(d.titlePlayers||d.currentPlayer) {
        c.label(scoreLeft+21,5.25f,6.6f,d.currentPlayer?"ЛУЧ":"ИСКРА",d.currentPlayer?Mint:Amber,true);
        c.label(scoreLeft+21,11.7f,8.8f,score(d.score),Ink,true);
    } else {
        const float x=scoreLeft+7.5f;
        // A four-point light, like the glint on the title.
        c.spark(x,middle,4.7f,Amber);
        c.draw->AddQuadFilled(c.at(x-5,middle),c.at(x,middle-1.6f),
                              c.at(x+5,middle),c.at(x,middle+1.6f),Amber);
        c.spark(x,middle,2.1f,IM_COL32(255,251,226,255));
        c.label(scoreLeft+14,8.5f,9.f,score(d.score),Ink);
    }
    if(!d.noTimer) {
        c.box(scoreEnd,9,.4f,8,divider);
        const bool urgent=d.timer>0 && d.timer<100;
        hourglass(c,scoreEnd+7,middle,urgent?Coral:Mint);
        c.label(scoreEnd+13,8.5f,9.f,digits(std::clamp(d.timer,0,999),3),urgent?Coral:Ink);
    }
    // Smooth vignette behind the trail name, with no opaque centre panel.
    const float span=std::min(76.f,std::min(scoreLeft-cx,cx-pause.x-pause.w)-1);
    const auto dark=IM_COL32(5,12,25,162), clear=IM_COL32(5,12,25,0);
    c.draw->AddRectFilledMultiColor(c.at(cx-span,0),c.at(cx,29),clear,dark,clear,clear);
    c.draw->AddRectFilledMultiColor(c.at(cx,0),c.at(cx+span,29),dark,clear,clear,clear);
    const auto section=std::to_string(d.world)+"."+std::to_string(d.level);
    const float width=ImGui::GetFont()->CalcTextSizeA(10*c.unit(),1e5f,0,ch.name).x;
    const float heading=std::min(10.f,18.f*span*c.sx/width);
    c.label(cx,4.7f,heading,ch.name,Night,true);
    c.label(cx,4.05f,heading,ch.name,Ink,true);
    c.label(cx,14.4f,7.4f,section,Night,true);
    c.label(cx,13.85f,7.4f,section,Amber,true);
    for(float sign:{-1.f,1.f}) {
        const float a=cx+sign*7;
        c.draw->AddLine(c.at(a,17.8f),c.at(a+sign*10,17.8f),IM_COL32(255,219,147,157),.41f*c.unit());
        c.spark(a+sign*11,17.8f,1.45f,Amber);
    }
}
}
float titleColumnWidth(float width) { return std::clamp(width*.32f,112.f,148.f); }
float titleColumnCenter(float width) { return std::max(width*.235f,titleColumnWidth(width)*.61f); }
const char* chapterName(const PresentationHud& data) {
    return chapters[std::clamp(data.world,1,8)-1].name;
}
const char* trailStory(const PresentationHud& data) {
    return chapters[std::clamp(data.world,1,8)-1].trail[std::clamp(data.level,1,4)-1];
}
SDL_FRect menuButtonRect(const PresentationHud& data) {
    if (data.titleVisible()) return {float(std::clamp(data.nativeWidth,256,512))-40,5,35,17};
    return {61,5,16,16};
}
void readWaygateSigns(PresentationHud& hud, int warpZone, const std::uint8_t* ppu, int cameraX) {
    hud.waygates = {};
    if (!ppu || hud.mode != 1 || hud.task != 3 || warpZone < 4 || warpZone > 6) return;
    // The three sign cells are written by the native warp-room message.
    // The second nametable begins halfway around the 512-pixel scrolling ring.
    for (int i = 0; i < 3; ++i) {
        const int column = 5 + i * 8;
        const int world = ppu[0x2400 + 17 * 32 + column];
        const int x = (256 + column * 8 + 4 - cameraX) & 511;
        if (world >= 1 && world <= 8 && x < hud.nativeWidth) hud.waygates[i] = {x, world};
    }
}
void drawPresentationHud(const PresentationHud& data,const SDL_FRect& dest,bool illustrated,SDL_Texture* mark) {
    if (!data.valid||!std::isfinite(dest.x)||!std::isfinite(dest.y)||!std::isfinite(dest.w)||
        !std::isfinite(dest.h)||dest.w<=0||dest.h<=0) return;
    const auto& io=ImGui::GetIO();
    const float fx=io.DisplayFramebufferScale.x>0?io.DisplayFramebufferScale.x:1;
    const float fy=io.DisplayFramebufferScale.y>0?io.DisplayFramebufferScale.y:1;
    const float width=float(std::clamp(data.nativeWidth,256,512));
    Canvas c{ImGui::GetBackgroundDrawList(),{dest.x/fx,dest.y/fy},width,dest.w/(width*fx),dest.h/(240*fy)};
    const auto& ch=chapters[std::clamp(data.world,1,8)-1];
    c.draw->PushClipRect(c.at(0,0),c.at(width,240),true);
    if (data.titleCoverVisible()) title(c,data,ch,illustrated,mark);
    else if(data.chapterVisible())trailOpening(c,data,ch,illustrated);
    else {
        if (data.passageFade > 0) {
            const int opacity = static_cast<int>(240 * std::min(data.passageFade, 1.f));
            c.box(0, 0, width, 240, IM_COL32(6, 10, 20, opacity));
        }
        c.draw->PushClipRect(c.at(0,0),c.at(width,32),true);
        hud(c,data,ch);
        c.draw->PopClipRect();
        for (const auto& sign : data.waygates) {
            if (!sign.world) continue;
            c.box(float(sign.x)-6,135,12,12,IM_COL32(34,27,45,240),2);
            c.label(float(sign.x),136,9.0f,std::to_string(sign.world),Amber,true);
        }
        if (data.mode==1&&data.task==1&&data.screenTask==5)
            chapterCard(c,"ВРЕМЯ ИСТЕКЛО","Фонарь погас","Новый огонь ждёт у начала тропы.");
        else if (data.mode==2&&data.task>=3)
            chapterCard(c,"МАЯК "+std::to_string(data.world)+" ИЗ 8",data.world==8?"Рассвет вернулся":"Маяк зажжён",ch.beacon,
                        data.world==8 && data.task==4 ? "Удерживай кнопку бега, чтобы вернуться в меню." : nullptr);
        else if (data.mode==3)
            chapterCard(c,"КОНЕЦ ПУТИ","Последняя искра","Огонёк уснул. Лес запомнит твой путь.");
    }
    c.draw->PopClipRect();
}
} // namespace mario

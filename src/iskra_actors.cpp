#include "iskra_actors.h"
#include "iskra_actor_atlas.h"
#include "iskra_world.h"
#include <SDL3/SDL.h>
#include <algorithm>
#include <cstdlib>
#include <memory>
#include <stdexcept>
#include <string>

namespace iskra {
namespace {
constexpr int cellPixels = 32; // Eight game pixels at presentation scale four.
constexpr int framePixels = 96;
constexpr int atlasPhases = 8;
constexpr int guardianPixels = 2 * cellPixels;
enum Look {
    Idle, Walk, Run, Jump, Fall, Swim, Climb, Crouch, Cast, Brake, Sleep,
    Beetle, Moth, Stonebug, Thornbug, Roll, Herald, Jelly, Minnow, Thistle, Ember,
    Owl, Mask, Bark, EnergyCore, Heart, Prism, Lamp, Wisp, Flare, Bubble, Fern, Beacon,
    Spring, Bough, Shard, Petal, Amber, Warden, Ten, Twenty, Forty, Fifty, Eighty,
    Zero, TwoZeroes, Plus, One,
    Moss, Cyclops, Toadstool, Hound, Cinder, Scarab, Frostback, Frostwing,
    Orchid, Piranha, Aurelia, Count
};
static_assert(Beetle == 11 && Count - Beetle == sizeof(art::silhouetteBounds)/sizeof(art::silhouetteBounds[0]));
const art::GuardianPose& guardianPose(int rows, int look, int frame) {
    // At a screen boundary only one hardware row may be present.
    return art::guardian[std::max(rows, 2) - 2][look][frame];
}
const SDL_Surface& atlas() {
    using Surface = std::unique_ptr<SDL_Surface, decltype(&SDL_DestroySurface)>;
    static const Surface rgba = [] {
        Surface source(SDL_LoadPNG_IO(SDL_IOFromConstMem(art::atlas, sizeof art::atlas), true), SDL_DestroySurface);
        if (!source || source->w != framePixels*atlasPhases || source->h != art::atlasHeight)
            throw std::runtime_error(std::string("Iskra actor atlas: ") + SDL_GetError());
        Surface result(SDL_ConvertSurface(source.get(), SDL_PIXELFORMAT_RGBA32), SDL_DestroySurface);
        if (!result) throw std::runtime_error(SDL_GetError());
        return result;
    }();
    return *rgba;
}

// Filter a whole pose once, before cutting it into the native 8x8 sprite cells.
// Overlap is measured in integer subpixels. Weighting by alpha avoids a dark
// fringe on the lamp, fine antennae and legs against a bright sky.
const unsigned char* filteredPose(const SDL_Surface& sheet, int art, int frame, int rows, int width) {
    static thread_local std::vector<unsigned char> poses[Count][atlasPhases][4];
    auto& pixels = poses[art][frame][rows - 1];
    const int height = rows * cellPixels;
    const auto bytes = size_t(width) * height * 4;
    if (pixels.size() == bytes) return pixels.data();
    pixels.assign(bytes, 0);
    const auto* origin = static_cast<const unsigned char*>(sheet.pixels)
                       + art * framePixels * sheet.pitch + frame * framePixels * 4;
    for (int y = 0; y < height; ++y) {
        const int top = y * framePixels, bottom = top + framePixels;
        for (int x = 0; x < width; ++x) {
            const int left = x * framePixels, right = left + framePixels;
            unsigned alpha = 0, red = 0, green = 0, blue = 0;
            for (int sy = top / height; sy * height < bottom; ++sy) {
                const int dy = std::min(bottom, (sy + 1) * height) - std::max(top, sy * height);
                for (int sx = left / width; sx * width < right; ++sx) {
                    const int dx = std::min(right, (sx + 1) * width) - std::max(left, sx * width);
                    const auto* src = origin + sy * sheet.pitch + sx * 4;
                    const unsigned weight = dx * dy * src[3];
                    alpha += weight;
                    red += weight * src[0];
                    green += weight * src[1];
                    blue += weight * src[2];
                }
            }
            if (!alpha) continue;
            constexpr unsigned area = framePixels * framePixels;
            auto* dst = pixels.data() + (y * width + x) * 4;
            dst[0] = static_cast<unsigned char>((red + alpha / 2) / alpha);
            dst[1] = static_cast<unsigned char>((green + alpha / 2) / alpha);
            dst[2] = static_cast<unsigned char>((blue + alpha / 2) / alpha);
            dst[3] = static_cast<unsigned char>((alpha + area / 2) / area);
        }
    }
    return pixels.data();
}

int actorLook(int id, int state, int power, bool bossTail) {
    // IDs are those of the native actor table. Defeated actors keep their species.
    static constexpr Look creatures[] = {
        Stonebug, Thornbug, Stonebug, Thornbug, Thistle, Herald, Beetle, Jelly,
        Ember, Moth, Minnow, Minnow, Ember, Thistle, Moth, Moth, Moth, Owl,
        Thornbug, Petal, Minnow, Flare, Flare
    };
    if (id <= 3 && ((state & 0x1f) > 1 || (state & 0x80))) return Roll;
    if (id >= 0 && id < int(sizeof creatures / sizeof creatures[0])) return creatures[id];
    switch (id) {
    case 0x2d: return bossTail ? Bark : Mask;
    case 0x2e: { static constexpr Look relic[] = {EnergyCore, Lamp, Prism, Heart}; return relic[power & 3]; }
    case 0x32: return Spring;
    case 0x33: return Ember;
    case 0x35: return Warden;
    default: return -1;
    }
}
// Hardware drawing slots rotate every frame. Native actor indices, in
// contrast, stay with each creature for its lifetime and survive a save.
// Choose only the paint here; movement, collisions, shadows and the common
// rolled-up pose are still driven by the original species.
int creatureSkin(int species, int slot, const unsigned char* ram) {
    const int seed = slot + ram[0x75f] * 5 + ram[0x75c]; // world, trail
    if(species == Beetle) {
        constexpr Look pack[] = {Hound, Cyclops, Toadstool, Moss, Beetle, Cinder};
        return pack[seed % 6];
    }
    if(seed % 2 == 0) return species;
    switch(species) {
    case Stonebug: return Scarab;
    case Thornbug: return Frostback;
    case Moth: return Frostwing;
    case Thistle: return Orchid;
    case Minnow: return Piranha;
    case Jelly: return Aurelia;
    default: return species;
    }
}
int heroLook(const unsigned char* ram) {
    const int vx = static_cast<std::int8_t>(ram[0x57]);
    if (ram[0xe] == 0x0b) return Sleep;
    if (ram[0x711]) return Cast;
    if (ram[0x1d] == 3) return Climb;
    if (ram[0x714]) return Crouch;
    if (ram[0x704] && ram[0x1d] == 1) return Swim;
    if (ram[0x1d] != 0) return static_cast<std::int8_t>(ram[0x9f]) < 0 ? Jump : Fall;
    if ((vx < -8 && ram[0x33] == 1) || (vx > 8 && ram[0x33] == 2)) return Brake;
    if (std::abs(vx)>24) return Run;
    return vx ? Walk : Idle;
}
int strideFrame(int worldX,bool facesLeft,int stride) {
    const int phase=(worldX%stride)*atlasPhases/stride;
    return facesLeft?(atlasPhases-phase)%atlasPhases:phase;
}
int unwrapX(int cellX,int origin) {
    return origin+((cellX-origin+128)&255)-128;
}
bool scoreStart(int id) { return (id >= 0xf6 && id <= 0xfa) || id == 0xfd; }
int tileEffect(int id) {
    // Loose particles, fragments and articulated sprites may share the enemy OAM slots.
    if (id >= 0x51 && id <= 0x53) return Flare;
    if (id >= 0x54 && id <= 0x57) return Beacon;
    if (id == 0x5b) return Bough;
    if (id >= 0x60 && id <= 0x63) return Amber;
    if (id == 0x64 || id == 0x65) return Wisp;
    if (id >= 0x66 && id <= 0x68) return -1; // One quarter of a single burst.
    // DrawPowerUp writes its four cells before collision deactivates the
    // slot. Only the active actor grid can paint them, never loose petals.
    if ((id >= 0x76 && id <= 0x79) || id == 0xd6 || id == 0xd9 ||
        id == 0x8d || id == 0xe4) return -1;
    if (id == 0x74 || id == 0x75) return Bubble;
    if (id == 0xe0 || id == 0xe1) return Fern;
    if (id >= 0x80 && id <= 0x84) return Shard;
    if (id == 0x7e || id == 0x7f) return -1; // One lantern is attached to the post in world space.
    if (id == 0xfc || id == 0xff) return -1;
    return Petal;
}
}
void prepareActorAtlas() {
    (void)atlas();
}

void Actors::prepare(const unsigned char* ram, std::uint64_t frame) {
    cells_.fill(Cell{});
    casters_.fill(CastPose{});
    hasFlame_ = fireMode_ = casting_ = false;
    ignition_ = 0;
    sideEntry_=verticalEntry_=false;
    entryAdvance_=0;
    pipePlants_.fill(false);
    phase_ = unsigned(frame/4 % atlasPhases);
    if (!ram) return;
    const auto oam = [ram](int slot){ return ram+0x200+4*(slot&63); };
    const int heroFirst = ((ram[0x6e4] ? ram[0x6e4] : 4) / 4) & 63;
    const auto heroSlot = [heroFirst](int slot){return ((slot-heroFirst+64)&63)<8;};
    const auto grid = [&](int first, int columns, int rows, int look, int poseFrame,
                          bool mirror, bool invert, int owner, unsigned tint) {
        const bool player = owner == 6;
        // Empty rows in a source pose encode a small or squashed silhouette.
        // Only trim rows of actual blank CHR. Hidden Y cells still own their
        // original slice, so entering pipes and scrolling offscreen clip the art.
        int firstRow=rows, lastRow=-1;
        for(int i=0;i<columns*rows;++i){
            const int slot=(first+i)&63;
            if (!player && heroSlot(slot)) continue;
            const auto* sprite=oam(slot);
            if(sprite[1]==0xfc || sprite[1]==0xff || (!player && scoreStart(sprite[1]))) continue;
            firstRow=std::min(firstRow,i/columns);lastRow=std::max(lastRow,i/columns);
        }
        if(firstRow>lastRow)return;
        for(int row=firstRow;row<=lastRow;++row) for(int col=0;col<columns;++col){
            const int slot=(first+row*columns+col)&63;
            if(!player && heroSlot(slot))continue;
            if(oam(slot)[0]>=0xf0)continue;
            cells_[slot]={look,poseFrame,col,row-firstRow,columns,lastRow-firstRow+1,mirror,invert,tint,owner};
        }
    };

    const int routine=ram[0x0e], entrance=ram[0x710];
    sideEntry_=(ram[0x3c4]&0x20) && (routine==2 || (routine==7 && (entrance==6 || entrance==7)));
    verticalEntry_=routine==3 || (routine==7 && ram[0x752]==2 && !ram[0x758]);
    if(sideEntry_ && (ram[0x86]&15)==0 && ram[0x6de]){
        // The core parks the player at the tile edge while the area timer finishes.
        // Continue the painted walk across the depth of the side-facing opening.
        const int delay=ram[0x71a]?0x34:0xa0;
        entryAdvance_=std::clamp((delay-ram[0x6de])/2,0,27);
    }
    heroWorldX_ = int(ram[0x6d])*256 + ram[0x86];
    for(int slot=1;slot<64;++slot){
        const auto* sprite=oam(slot);
        if(sprite[0]>=0xf0)continue;
        cells_[slot]={tileEffect(sprite[1]),int(phase_)};
    }
    for(int i=0;i<6;++i){
        const int active=ram[0x0f+i],id=ram[0x16+i],state=ram[0x1e+i];
        if(!active)continue;
        pipePlants_[i]=id==0x0d;
        const int first=(ram[0x6e5+i]/4)&63;
        const int phase=int((phase_+i)%atlasPhases);
        if (id>=0x1b && id<=0x22) {
            for(int j=0;j<6;++j){
                const auto slot=(first+j)&63;
                if(!heroSlot(slot) && oam(slot)[1]>=0x64 && oam(slot)[1]<=0x65)
                    cells_[slot]={Ember,phase};
            }
            continue;
        }
        if(id>=0x24 && id<=0x2c){
            for(int j=0;j<6;++j){
                const int slot=(first+j)&63;
                if(!heroSlot(slot) && (oam(slot)[1]==0x5b || oam(slot)[1]==0x75))
                    cells_[slot]={Bough,phase};
            }
            continue;
        }
        if(id==0x16)continue; // Firework OAM is arranged in columns, like a fireball impact.
        if(id==0x31){
            // The rising beacon has a reverse-ordered native two-by-two grid.
            for(int j=0;j<4;++j){
                const int slot=(first+j)&63,part=oam(slot)[1]-0x54;
                if(!heroSlot(slot)&&part>=0&&part<4)cells_[slot]={Beacon,phase,part%2,part/2,2,2};
            }
            continue;
        }
        const int look=actorLook(id,state,ram[0x39],active>=0x80);
        if(look<0)continue;
        const int enemyX=int(ram[0x6e+i])*256 + ram[0x87+i];
        const bool movingGround=look==Beetle||look==Stonebug||look==Thornbug||look==Roll||look==Herald;
        const bool facesLeft=ram[0x46+i]==2;
        const int gait=movingGround?strideFrame(enemyX,facesLeft,look==Roll?22:17):phase;
        const bool casts=(look>=Beetle&&look<=Thistle)||look==Mask||look==Bark||look==Owl||look==Warden;
        casters_[i].worldX=enemyX;
        casters_[i].airborne=look==Moth||look==Minnow||look==Jelly||look==Owl;
        if(id==0x15){grid(first,3,1,look,phase,facesLeft,false,-1,0);continue;}
        const unsigned tint=(id==1||id==3||id==11||id==15)?1u:0u;
        grid(first,2,id==0x2e?2:3,creatureSkin(look,i,ram),gait,facesLeft,
             (state&0x20)!=0,casts?i:-1,tint);
    }

    // DrawBlock and DrawExplosion_Fireworks use different four-cell layouts.
    // Decode the actual latched pattern: the block/projectile may already have
    // cleared its active flag by the time these cells reach the display.
    for (int block = 0; block < 2; ++block) {
        const int first = ram[0x6ec + block] / 4;
        const int top = oam(first)[1], bottom = oam(first + 2)[1];
        if (!((top == 0x85 || top == 0x86) && bottom == 0x86) &&
            !(top == 0x87 && bottom == 0x87)) continue;
        if (oam(first + 1)[1] != top || oam(first + 3)[1] != bottom) continue;
        const int blockTile = ram[0x3e8 + block];
        const int material = top == 0x87 ? 0xc4 :
                             blockTile >= 0x51 && blockTile <= 0x5e ? blockTile : 0x52;
        for (int j = 0; j < 4; ++j) {
            auto& c = cells_[(first + j) & 63];
            c = {};
            c.column = j & 1;
            c.row = j / 2;
            c.blockMaterial = material;
            c.blockRestY = 32 + ram[0x3e4 + block];
        }
    }
    for (int first = 1; first < 64; ++first) {
        const auto* a = oam(first);
        if (a[1] < 0x66 || a[1] > 0x68 || a[2] != 2) continue;
        const auto *b = oam(first + 1), *c = oam(first + 2), *d = oam(first + 3);
        if (b[1] != a[1] || c[1] != a[1] || d[1] != a[1] ||
            b[2] != 0x82 || c[2] != 0x42 || d[2] != 0xc2) continue;
        for (int j = 0; j < 4; ++j)
            cells_[(first+j)&63] = {Flare, (0x68-a[1])*2, j/2, j%2, 2, 2};
    }
    // A rotating fire bar also uses these tile IDs. Only the two live
    // player slots get a directional tail, never hazards or borrowed cells.
    for(int i=0;i<2;++i) {
        const auto state=ram[0x24+i];
        auto& shot=cells_[ram[0x6f1+i]/4];
        if(shot.art!=Wisp || (state!=1 && state!=0x80))continue;
        shot.flightX=std::clamp(int(static_cast<std::int8_t>(ram[0x5e+i]))/16,-4,4);
        shot.flightY=std::clamp(int(static_cast<std::int8_t>(ram[0xa6+i])),-4,4);
        shot.frame=int((frame/2)%atlasPhases);
        shot.mirror=shot.flightX<0;
    }
    // Score and jumping-amber pairs sometimes reuse part of a creature's grid.
    // Validate both visible cells before overriding the ownership of either.
    for(int slot=1;slot<63;++slot){
        if(heroSlot(slot)||heroSlot(slot+1))continue;
        const auto *a=oam(slot),*b=oam(slot+1);
        if(a[0]>=0xf0||b[0]>=0xf0)continue;
        // End-of-trail points use palette 1, coin and combat bonuses use 2.
        if((a[2]==1 || a[2]==2) && b[2]==a[2] && a[0]==b[0] && ((b[3]-a[3]+256)&255)==8 &&
            scoreStart(a[1]) && (b[1]==0x50||b[1]==0xfb||b[1]==0xfe)){
            const bool life=a[1]==0xfd && b[1]==0xfe;
            const int beat=life?int(phase_):0;
            cells_[slot]={life?Plus:Ten+(a[1]-0xf6),beat};
            cells_[slot+1]={life?One:b[1]==0x50?TwoZeroes:Zero,beat};
        }
        if(a[1]>=0x60 && a[1]<=0x63 && b[1]==a[1] && b[0]==a[0]+8 &&
            a[3]==b[3] && a[2]==2 && b[2]==0x82){
            cells_[slot]={Amber,int(phase_),0,0,1,2};cells_[slot+1]={Amber,int(phase_),0,1,1,2};
        }
    }
    const int look=sideEntry_?Walk:heroLook(ram);
    const bool facesLeft=ram[0x33]==2;
    int pose=int((frame/(look==Idle?10u:5u))%atlasPhases);
    // 1.5 native pixels/tick at a brisk walk and 2.5 at a run.
    // These distances keep eight readable poses per full stride at 60 Hz.
    // A single spatial phase keeps the support leg planted when speed crosses
    // the walk/run threshold; movement speed itself supplies the new cadence.
    if(look==Walk||look==Run)pose=strideFrame(heroWorldX_+entryAdvance_,facesLeft,30);
    if(look==Climb)pose=strideFrame(ram[0xce],false,14);
    if(look==Jump||look==Fall){
        const int vy=static_cast<std::int8_t>(ram[0x9f]);
        pose=std::clamp(((look==Jump?vy+6:vy)*7)/6,0,7);
    }
    fireMode_=ram[0x756]==2;
    casting_=look==Cast;
    if(fireMode_ && routine==12)ignition_=std::clamp(int(ram[0x747])-0xbf,0,64);
    if(casting_) {
        // The native throw counts down faster when running. The first
        // visible tick is timerSet-1, the last is 1.
        const int duration=std::max(1,int(ram[0x70c])-2);
        const int elapsed=std::clamp(int(ram[0x70c])-1-int(ram[0x711]),0,duration);
        pose=(elapsed*(atlasPhases-1)+duration/2)/duration;
    }
    casters_[6].worldX=heroWorldX_;
    casters_[6].airborne=ram[0x1d]!=0||look==Swim;
    unsigned tint=ram[0x753]?2u:0u;
    if(fireMode_)tint|=4u;
    if(ram[0x79f] && ((frame/4)&1u))tint|=8u;
    grid(heroFirst,2,4,look,pose,facesLeft,false,6,tint);
    // Top reserved rows of the regular small pose were skipped by grid().
    // An unassigned player row should be transparent even if OAM changed mid-transition.
    for(int i=0;i<8;++i){
        const auto slot=(heroFirst+i)&63;
        const auto* sprite = oam(slot);
        auto& part = cells_[slot];
        if (sprite[1] == 0xfc || sprite[1] == 0xff) part = {};
        if (part.art != look || sprite[2] & 0x20) continue;

        // The atlas generator records the actual wick after the hand, body and
        // hanging-lamp transforms. Use the same per-cell crop as the painter.
        const auto& image = guardianPose(part.rows,look,part.frame);
        const float u = image.flameX + .5f;
        const float x = part.mirror ? guardianPixels - u : u;
        const float y = (image.flameY + .5f) * (part.rows == 1 ? .5f : 1.f);
        if (int(x) / cellPixels != part.column || int(y) / cellPixels != part.row) continue;

        hasFlame_ = true;
        flameCellX_ = sprite[3];
        flameOffsetX_ = (x - part.column * cellPixels) / 4;
        flameY_ = sprite[0] + 1 + (y - part.row * cellPixels) / 4;
    }
    for(int slot=0;slot<64;++slot) {
        const auto& c=cells_[slot];
        if(c.owner<0) continue;
        const auto* sprite=oam(slot);
        if(sprite[0]>=0xf0 || (sprite[2]&0x20) || sprite[1]==0xfc || sprite[1]==0xff)continue;
        float left, right, bottom;
        if(c.art < Beetle) {
            const auto& image = guardianPose(c.rows,c.art,c.frame);
            left  = (c.mirror ? guardianPixels-image.right : image.left) * .25f - c.column*8;
            right = (c.mirror ? guardianPixels-image.left : image.right) * .25f - c.column*8;
            bottom = image.bottom * (c.rows == 1 ? .125f : .25f) - c.row*8;
        } else {
            const auto& bounds=art::silhouetteBounds[c.art-Beetle][c.frame];
            const float scale=float(c.columns*cellPixels)/(framePixels*4);
            left=(c.mirror?framePixels-bounds[2]:bounds[0])*scale-c.column*8;
            right=(c.mirror?framePixels-bounds[0]:bounds[2])*scale-c.column*8;
            bottom=float(c.invert?framePixels-bounds[1]:bounds[3])/framePixels*c.rows*8-c.row*8;
        }
        if(bottom<=0 || bottom>8 || left>=8 || right<=0)continue;
        auto& shadow=casters_[c.owner];
        if(!shadow.visible) shadow.cellX=sprite[3];
        const float offset=float(unwrapX(sprite[3],shadow.cellX)-shadow.cellX);
        const float visibleLeft=offset+std::max(0.f,left), visibleRight=offset+std::min(8.f,right);
        shadow.left=shadow.visible?std::min(shadow.left,visibleLeft):visibleLeft;
        shadow.right=shadow.visible?std::max(shadow.right,visibleRight):visibleRight;
        shadow.bottom=std::max(shadow.bottom,sprite[0]+1+bottom);
        shadow.visible=true;
    }
}
int Actors::shadowCasters(int cameraX, std::array<ShadowCaster,7>& out) const {
    int count=0;
    for(const CastPose& shadow:casters_){
        if(!shadow.visible)continue;
        const float center=unwrapX(shadow.cellX,shadow.worldX-cameraX)+(shadow.left+shadow.right)*.5f;
        out[count++]={center,shadow.bottom,shadow.right-shadow.left,shadow.airborne};
    }
    return count;
}


bool Actors::lanternPosition(int cameraX, float& screenX, float& screenY) const {
    if (!hasFlame_) return false;
    const int origin = heroWorldX_ - cameraX;
    screenX = unwrapX(flameCellX_,origin) + flameOffsetX_;
    screenY = flameY_;
    return true;
}

int Actors::platformSurfaceY(const SMB_tile& tile) const {
    if (tile.extra_type != TILE_TYPE_SPRITE || tile.extra_spriteidx >= cells_.size() ||
        tile.y >= 240 || tile.y <= -8) return -1;
    const auto& cell = cells_[tile.extra_spriteidx];
    if (cell.art != Bough) return -1;
    const int top = art::silhouetteBounds[Bough-Beetle][cell.frame][1];
    return tile.y * 4 + (top * cellPixels + framePixels - 1) / framePixels;
}

bool Actors::usesHollow(const SMB_tile& tile,bool sideways) const {
    if(tile.extra_spriteidx>=cells_.size())return false;
    const auto& cell=cells_[tile.extra_spriteidx];
    if(cell.owner==6)return sideways?sideEntry_:verticalEntry_;
    return !sideways && cell.owner>=0 && cell.owner<6 && pipePlants_[cell.owner];
}

// Screen-blended radiance is applied before the foreground sprites. Its
// extent is independent of the atlas and clipped only by the viewport.
namespace {
void radiance(std::vector<unsigned char>& rgb,int width,int height,int cx,int cy,
              int radius,int red,int green,int blue) {
    const int r2=radius*radius;
    const int first=std::max(0,cx-radius), last=std::min(width,cx+radius+1);
    for(int y=std::max(0,cy-radius);y<std::min(height,cy+radius+1);++y) {
        const int row=r2-(y-cy)*(y-cy);
        for(int x=first;x<last;++x) {
            const int d=row-(x-cx)*(x-cx);
            if(d<=0)continue;
            const int f=d*255/r2;
            const int a=(f*f+128)>>8;
            auto* p=&rgb[(std::size_t(y)*width+x)*3];
            p[0]+=((255-p[0])*red*a+32768)>>16;
            p[1]+=((255-p[1])*green*a+32768)>>16;
            p[2]+=((255-p[2])*blue*a+32768)>>16;
        }
    }
}
}
void Actors::lights(std::vector<unsigned char>& rgb,int width,const SMB_tile* sprites,
                    unsigned count,const Scenery& scene) const {
    if(width<=0)return;
    const int height=int(rgb.size()/(3u*width));
    if(scene.lantern.visible) {
        const int x=scene.lantern.x,y=scene.lantern.y;
        if(fireMode_) radiance(rgb,width,height,x,y,casting_?45:32,casting_?182:90,47,5);
        else radiance(rgb,width,height,x,y,27,56,29,5);
        // Fire-flower activation already freezes gameplay for 64 ticks. Tie
        // rising embers to that exact interval so a pause/save freezes them.
        if(ignition_>0) {
            const int age=64-ignition_;
            for(int i=0;i<9;++i) {
                const int t=age-i*3;
                if(t<0||t>=39)continue;
                const int sx=x+(i%2?1:-1)*(t*(i%3+1)/3+4);
                const int sy=y-2*t-(i*7)%11;
                const int heat=244-6*t;
                radiance(rgb,width,height,sx,sy,8,heat,heat/3,0);
                radiance(rgb,width,height,sx,sy,3,heat,heat*4/5,heat/3);
            }
        }
    }
    for(unsigned i=0;i<count;++i) {
        const auto& tile=sprites[i];
        if(tile.extra_spriteidx>=cells_.size()||tile.y>=240||tile.y<=-8)continue;
        const auto& cell=cells_[tile.extra_spriteidx];
        if(cell.row || cell.column)continue;
        const int x=tile.x*4+cell.columns*16, y=tile.y*4+cell.rows*16;
        if(cell.art==Wisp && cell.flightX) {
            // The first spark rises from the carried lamp. Once clear, follow
            // the current velocity so the tail turns on every bounce.
            const int dx=scene.lantern.x-x,dy=scene.lantern.y-y;
            const bool launching=casting_ && scene.lantern.visible && dx*dx+dy*dy<64*64;
            const int tx=launching?dx:-cell.flightX*8,ty=launching?dy:-cell.flightY*8;
            radiance(rgb,width,height,x,y,35,142,58,4);
            for(int j=1;j<=6;++j) {
                const int u=x+tx*j/6,v=y+ty*j/6;
                radiance(rgb,width,height,u,v,13-j,217-24*j,103-12*j,5);
                if(j%2)radiance(rgb,width,height,u,v,7-j/2,235-21*j,173-18*j,41);
            }
        } else if(cell.art==Flare && cell.rows==2) {
            radiance(rgb,width,height,x,y,42+cell.frame*4,190-cell.frame*30,88-cell.frame*14,10);
        } else if(cell.art==Plus) {
            radiance(rgb,width,height,x,y,31,86,7,23);
        } else if(cell.art==Lamp||cell.art==Beacon) {
            radiance(rgb,width,height,x,y+5,46,74,25,2);
        } else if(cell.art==Heart) {
            radiance(rgb,width,height,x,y,43,73,4,17);
        }
    }
}

void Actors::draw(std::vector<unsigned char>& rgb,int width,const SMB_tile& original,const Scenery& scene,
                  const unsigned char* shadowMask,const HollowMouth* mouth) const {
    SMB_tile tile=original;
    if(usesHollow(tile,true)){
        tile.x+=entryAdvance_;
        tile.y-=std::min(5,entryAdvance_/2);
    }
    if(tile.extra_type!=TILE_TYPE_SPRITE || tile.extra_spriteidx>=64 || width<=0) return;
    const auto& c=cells_[tile.extra_spriteidx];
    // The heart and +1 occupy a continuous two-cell badge.
    if (c.art == Zero) tile.x -= 2;
    if(tile.x*4>=width || tile.x<=-8 || tile.y>=240 || tile.y<=-8)return;
    const int height=int(rgb.size() / (3u*unsigned(width)));
    if (c.blockMaterial) {
        movingTerrainCell(rgb,width,height,scene,tile.x,tile.y,unsigned(c.blockMaterial),
                          c.column,c.row,c.blockRestY);
        return;
    }
    if(c.art<0)return;
    const auto& sheet=atlas();
    const int outputX=tile.x*4, outputY=tile.y*4;
    const int totalW=c.columns*cellPixels, totalH=c.rows*cellPixels;
    // Hero poses are already resolved to the exact output dimensions by the
    // atlas compiler. Cutting them here keeps terrain masks and tile priority.
    const bool hero = c.art < Beetle;
    const bool filter = !hero && ((c.columns == 2 && c.art != Flare) || c.art == Wisp || (c.art >= Ten && c.art <= One));
    const auto* origin = static_cast<const unsigned char*>(sheet.pixels);
    int pitch = sheet.pitch;
    if(hero) {
        const auto& image = guardianPose(c.rows,c.art,c.frame);
        origin += image.y * pitch + c.frame * guardianPixels * 4;
    } else if(filter) {
        origin = filteredPose(sheet,c.art,c.frame,c.rows,totalW);
        pitch = totalW * 4;
    } else {
        origin += c.art * framePixels * pitch + c.frame * framePixels * 4;
    }
    const int rangeLeft=std::max(0,-outputX), rangeRight=std::min(cellPixels,width-outputX);
    const int rangeTop=std::max(0,-outputY), rangeBottom=std::min(cellPixels,height-outputY);
    if(rangeLeft>=rangeRight || rangeTop>=rangeBottom) return;
    for(int y=rangeTop;y<rangeBottom;++y){
        int rowLeft=rangeLeft,rowRight=rangeRight;
        const int py=outputY+y;
        if(mouth){
            if(py<mouth->top || py>=mouth->bottom)continue;
            const auto span=mouth->spans[py-mouth->top];
            rowLeft=std::max(rowLeft,span.from-outputX);
            rowRight=std::min(rowRight,span.to-outputX);
        }
        const int logicalY = c.row * cellPixels + y;
        const int v = c.invert ? totalH - 1 - logicalY : logicalY;
        const int sourceY = hero ? (c.rows == 1 ? 2*v : v) : (filter ? v : v*framePixels/totalH);
        const auto* row = origin + sourceY * pitch;
        for(int x=rowLeft;x<rowRight;++x){
            const int logicalX = c.column*cellPixels + x;
            const int u = c.mirror ? totalW - 1 - logicalX : logicalX;
            const auto* source = row + ((hero || filter) ? u : u * framePixels / totalW) * 4;
            const unsigned alpha=source[3];
            if(!alpha)continue;
            auto* dest=rgb.data()+3*(std::size_t(outputY+y)*width+outputX+x);
            int r=source[0],g=source[1],b=source[2];
            if(c.tint&1){r=(r*4+b)/5;b=(b*4+r)/5;g=g*9/10;}
            // Player two wears a green scarf. Brass and glass keep their warm light.
            if((c.tint&2) && b>g && b>r && r>g) std::swap(g,b);
            if(c.tint&4){r=std::min(255,r+g/5);b=b*4/5;}
            if(c.tint&8){r=(r+255)/2;g=(g+247)/2;b=(b+235)/2;}
            if(mouth){
                const bool side=mouth->axis==HollowMouth::Axis::Side;
                const int depth=side?outputX+x-mouth->left:
                                    mouth->inverted?mouth->bottom-1-py:py-mouth->top;
                const int shade=std::clamp(depth*(side?2:5),0,102);
                r-=r*shade>>8;g-=g*shade>>8;b-=b*shade>>8;
            }
            if (shadowMask) {
                const int shade=shadowMask[y*cellPixels+x];
                r-=r*shade>>8; g-=g*shade>>8; b-=b*shade*7>>11;
            }
            dest[0]=static_cast<unsigned char>((r*alpha+dest[0]*(255-alpha)+127)/255);
            dest[1]=static_cast<unsigned char>((g*alpha+dest[1]*(255-alpha)+127)/255);
            dest[2]=static_cast<unsigned char>((b*alpha+dest[2]*(255-alpha)+127)/255);
        }
    }
}
} // namespace iskra

#include "game_data.h"
#include "iskra_actors.h"
#include "iskra_world.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <vector>

namespace {
using Image = std::vector<unsigned char>;
using Ram = std::array<unsigned char, 0x800>;
constexpr int Width = 240, Height = 240;
Image blank() { return Image(Width * Height * 3, 37); }
void check(bool ok, const char* message) { if (!ok) throw std::runtime_error(message); }
void hideOam(Ram& ram) {
    for (int slot = 0; slot < 64; ++slot) {
        ram[0x200 + slot * 4] = 0xf8;
        ram[0x201 + slot * 4] = 0xff;
    }
}
SMB_tile setCell(Ram& ram, int slot, int x, int y, int id, int attr) {
    auto* cell = ram.data() + 0x200 + slot * 4;
    cell[0] = u8(y - 1); cell[1] = u8(id); cell[2] = u8(attr); cell[3] = u8(x);
    SMB_tile tile{};
    tile.extra_type = TILE_TYPE_SPRITE; tile.extra_spriteidx = u8(slot);
    tile.x = x; tile.y = y; tile.tileidx = id;
    return tile;
}

void risingSignalLamp() {
    // The pole lives on the second screen page. Its lamp is a single
    // illustration attached to that post, not a second set of wrapped tiles.
    Ram ram{};
    hideOam(ram);
    ram[0x14]=1; ram[0x1b]=0x30; ram[0x6ea]=40*4;
    const auto left=setCell(ram,40,8,49,0x7e,1);
    const auto top=setCell(ram,41,16,49,0x7f,1);
    const auto bottom=setCell(ram,42,16,57,0x7e,1);
    iskra::Actors actors;
    actors.prepare(ram.data(),1);
    auto empty=blank();
    for(const auto& part:{left,top,bottom}) actors.draw(empty,Width,part,{});
    check(empty==blank(),"duplicate signal lantern on first screen page");

    iskra::TerrainWindow map;
    map.first=16; map.count=3;
    map.cells[1][0]=0x24; map.cells[1][1]=0x25; map.cells[1][10]=0x61;
    constexpr int width=427*4, height=240*4;
    auto render=[&](int routine,int markerY) {
        ram[0x0e]=u8(routine); ram[0xd4]=u8(markerY);
        iskra::Scenery scene;
        scene.readSignalLamp(ram.data());
        Image rgb(width*height*3,37);
        iskra::drawFinishLandmarks(rgb,width,height,scene,map);
        // The golden panes are left of the post. Locate them by brightness.
        int best=0, center=0;
        for(int y=0;y<height;++y) {
            int light=0;
            for(int x=17*64+8;x<17*64+24;++x) {
                auto p=rgb.data()+(y*width+x)*3;
                light+=std::max(0,int(p[0])-p[2]);
            }
            if(light>best) { best=light; center=y; }
        }
        check(best>0,"missing finish lamp");
        return center;
    };
    const int base=render(8,48), middle=render(4,109), topY=render(4,171);
    check(base>700 && middle>400 && middle<550 && topY>160 && topY<260,
          "signal lamp must rise from base to crown");
    check(render(5,160)==topY,"finish lamp dropped after award");
}

void collectedItemsDisappear() {
    // The four source cells may outlive their pickup by a single frame.
    for (int type = 0; type < 4; ++type) {
        const int sprite[][4] = {{0x76,0x77,0x78,0x79},{0xd6,0xd6,0xd9,0xd9},
                                 {0x8d,0x8d,0xe4,0xe4},{0x76,0x77,0x78,0x79}};
        Ram ram{};
        hideOam(ram);
        ram[0x6ea]=40*4;
        ram[0x39]=u8(type);
        std::array<SMB_tile,4> item{};
        for (int i=0; i<4; ++i)
            item[i]=setCell(ram,40+i,16+8*(i%2),16+8*(i/2),sprite[type][i],2);
        for (int active : {1,0}) {
            ram[0x14]=u8(active);
            ram[0x1b]=active ? 0x2e : 0;
            iskra::Actors actors;
            actors.prepare(ram.data(),50);
            auto image=blank();
            for (const auto& cell:item) actors.draw(image, Width, cell, {});
            check((image!=blank())==bool(active),"collected item fragments or missing pickup");
        }
    }
}

// Use the same sprite batches as the game. A glow extending beyond the atlas
// cell becomes a dark rectangular cutout over the blue cave background.
void pickupEdges() {
    Ram ram{};
    hideOam(ram);
    ram[0x6ea]=40*4;
    ram[0x14]=1;
    const auto render = [&](int type,int phase) {
        const bool beacon=type==4, amber=type==5;
        ram[0x1b]=u8(amber?0:beacon?0x31:0x2e);
        ram[0x39]=u8(type);
        std::array<SMB_tile,4> tiles{};
        const int count=amber?2:4, width=amber?32:64;
        for(int i=0;i<count;++i) {
            const int part=beacon?3-i:i;
            tiles[i]=setCell(ram,40+i,16+(amber?0:8*(part%2)),16+8*(amber?i:part/2),
                             amber?0x60:(beacon?0x54:0x76)+part,amber&&i?0x82:2);
        }
        iskra::Actors actors;
        actors.prepare(ram.data(),4*phase);
        for(unsigned char base : {35,211}) {
            Image image(Width*Height*3,base);
            for(int i=0;i<count;++i) actors.draw(image,Width,tiles[i],{});
            bool visible=false;
            for(int y=0;y<64;++y) for(int x=0;x<width;++x) {
                const auto* px=&image[((64+y)*Width+64+x)*3];
                if(px[0]==base && px[1]==base && px[2]==base) continue;
                visible=true;
                check(x>0 && y>0 && x<width-1 && y<63,"pickup glow clipped to its cell");
            }
            check(visible,"empty pickup frame");
        }
    };
    for(int i=0;i<6;++i) for(int f=0;f<8;++f) render(i,f);
}

// The right half of this 16px player starts at x=260, encoded as 4 in
// OAM. The carried light and the painted glass must stay on the same page.
void handheldLamp() {
    enum Action { Idle, Walk, Run, Jump, Fall, Swim, Climb, Crouch, Cast, Brake, Sleep };
    constexpr int width=320*4, x=252;
    iskra::Actors actors;
    for(Action action : {Idle,Walk,Run,Jump,Fall,Swim,Climb,Crouch,Cast,Brake,Sleep})
    for(int rows : {2,3,4}) for(int phase=0;phase<8;++phase) {
        const int y=14+(phase*14+7)/8; // Cover the climbing cycle.
        const int top=y+8*(4-rows);
        const auto render=[&](int direction,float& lx,float& ly) {
            Ram ram{};
            hideOam(ram);
            // Match travel phase when facing left, even as the camera moves.
            const int stride=direction==1 ? phase : (8-phase)%8;
            const int world=30*32+(stride*30+7)/8;
            const int camera=world-x, sign=direction==1?1:-1;
            ram[0x6d]=u8(world/256); ram[0x86]=u8(world);
            ram[0xce]=u8(y); ram[0x33]=u8(direction);
            switch(action) {
            case Idle: break;
            case Walk: ram[0x57]=u8(sign*16); break;
            case Run: ram[0x57]=u8(sign*32); break;
            case Jump: ram[0x1d]=1; ram[0x9f]=u8(std::min(-1,phase-6)); break;
            case Fall: ram[0x1d]=2; ram[0x9f]=u8(phase); break;
            case Swim: ram[0x704]=1; ram[0x1d]=1; break;
            case Climb: ram[0x1d]=3; break;
            case Crouch: ram[0x714]=1; break;
            case Cast: ram[0x756]=2; ram[0x70c]=9; ram[0x711]=u8(8-phase); break;
            case Brake: ram[0x57]=u8(-sign*16); break;
            case Sleep: ram[0x0e]=0x0b; break;
            }

            std::array<SMB_tile,8> hero{};
            const int first=1+2*(4-rows);
            for(int i=0;i<rows*2;++i)
                hero[i]=setCell(ram,first+i,x+8*(i%2),top+8*(i/2),0x32+i,0);
            const int clock=phase*(action==Idle?10:5);
            actors.prepare(ram.data(),clock);
            check(actors.lanternPosition(camera,lx,ly),"missing handheld light");
            check(lx>=x && lx<x+16 && ly>=top && ly<top+8*rows,"handheld light outside hero");
            Image image(width*Height*3,37);
            for(int i=0;i<rows*2;++i) actors.draw(image,width,hero[i],{});

            // The metal cage may cross the centre of the glowing pane.
            // Sample nearby pixels before compositing any world-space glow.
            int lit=0;
            for(int py=int(ly*4)-3;py<=int(ly*4)+3;++py)
                for(int px=int(lx*4)-3;px<=int(lx*4)+3;++px) {
                    const auto* p=&image[(py*width+px)*3];
                    if(p[0]>190 && p[1]>110 && p[0]>p[2]+24) ++lit;
                }
            check(lit>=3,"handheld light detached from painted flame");

            // Cover only the wick cell, leaving the rest of the hero visible.
            const int slot=first+2*((int(ly)-top)/8)+(int(lx)-x)/8;
            auto* cell=ram.data()+0x200+4*slot;
            float ghostX,ghostY;
            cell[2]=0x20;
            actors.prepare(ram.data(),clock);
            check(!actors.lanternPosition(camera,ghostX,ghostY),"light leaks through terrain");
            cell[2]=0;
            cell[0]=0xf8;
            actors.prepare(ram.data(),clock);
            check(!actors.lanternPosition(camera,ghostX,ghostY),"hidden wick still emits light");
            return image;
        };

        float rx,ry,lx,ly;
        const auto right=render(1,rx,ry), left=render(2,lx,ly);
        check(std::abs(rx+lx-(2*x+16))<.001f && std::abs(ry-ly)<.001f,
              "turning displaced handheld light");
        for(int py=top*4;py<(top+8*rows)*4;++py) for(int dx=0;dx<64;++dx) {
            const int start=py*width+x*4;
            check(!std::memcmp(&right[(start+dx)*3],&left[(start+63-dx)*3],3),
                  "handheld pose is not an exact mirror");
        }
    }
}

void castTiming() {
    Ram ram{};
    hideOam(ram);
    ram[0x756]=2;
    ram[0x70c]=7;
    std::array<SMB_tile,8> hero{};
    for(int i=0;i<8;++i)
        hero[i]=setCell(ram,1+i,8*(i%2),8+8*(i/2),0x32+i,0);
    const auto render=[&](int timer,int frame) {
        ram[0x711]=u8(timer);
        iskra::Actors actors;
        actors.prepare(ram.data(),frame);
        auto image=blank();
        for(const auto& part:hero) actors.draw(image,Width,part,{});
        return image;
    };
    check(render(6,0)==render(6,15),"cast pose depends on global clock");
    check(render(6,0)!=render(1,0),"cast never recovers as throw timer counts down");
}

void monsterSkins() {
    // All actors use identical tile patterns. Compare the alpha silhouettes
    // of matching poses, so recolouring or a different gait cannot pass.
    auto render = [](int id,int actor,int world,int trail,int x,int first,bool mirror) {
        Ram ram{};
        hideOam(ram);
        ram[0x75f]=u8(world); ram[0x75c]=u8(trail);
        ram[0x0f+actor]=1; ram[0x16+actor]=u8(id); ram[0x6e5+actor]=u8(first*4);
        ram[0x6e+actor]=u8(x/256); ram[0x87+actor]=u8(x);
        ram[0x46+actor]=mirror?2:1;
        std::array<SMB_tile,4> cells{};
        for(int i=0;i<4;i++) cells[i]=setCell(ram,first+2+i,(i%2)*8,8+(i/2)*8,0x70+i,0);
        iskra::Actors actors;
        actors.prepare(ram.data(),(8-actor)*4); // cancel the neutral idle offset
        auto image=blank();
        for(const auto& cell:cells) actors.draw(image,Width,cell,{});
        return image;
    };
    const auto different=[](const Image& a,const Image& b) {
        int area=0;
        for(int i=0;i<Width*Height*3;i+=3) {
            const bool hitA=a[i]!=37 || a[i+1]!=37 || a[i+2]!=37;
            const bool hitB=b[i]!=37 || b[i+1]!=37 || b[i+2]!=37;
            area+=hitA!=hitB;
        }
        check(area>50,"neighbouring monsters need distinct silhouettes");
    };
    for(int id : {0,1,6,7,9,10,13}){
        std::vector<Image> silhouettes;
        for(int actor=0;actor<(id==6?6:2);++actor) {
            const auto pose=render(id,actor,0,0,0,40,false);
            check(pose!=blank(),"missing monster");
            for(const auto& other:silhouettes) different(pose,other);
            silhouettes.push_back(pose);
            check(pose==render(id,actor,0,0,17*16,16,false),
                  "crossing a page or changing hardware cells changed skin");
            const auto turned=render(id,actor,0,0,0,16,true);
            for(int y=32;y<96;++y) for(int x=0;x<64;++x)
                check(!std::memcmp(&pose[(y*Width+x)*3],&turned[(y*Width+63-x)*3],3),
                      "turning changed a monster skin");
            different(pose,render(id,actor,0,1,0,40,false));
        }
    }
}

void scoreAndMirror() {
    // At the finish the native score uses palette 1. Coins and enemies use 2.
    // The pair of digits must be identical and must never animate as petals.
    auto score = [](int palette, int firstDigit, int lastDigit, int frame) {
        Ram ram{};
        hideOam(ram);
        ram[0x0f] = 1;
        ram[0x16] = 0x30;
        ram[0x6e5] = 40 * 4;
        const auto first = setCell(ram, 43, 0, 8, firstDigit, palette);
        const auto last = setCell(ram, 44, 8, 8, lastDigit, palette);
        iskra::Actors actors;
        actors.prepare(ram.data(), frame);
        auto image = blank();
        actors.draw(image, Width, first, {});
        actors.draw(image, Width, last, {});
        return image;
    };
    for (int firstDigit = 0xf6; firstDigit <= 0xfa; ++firstDigit) {
        for (int lastDigit : {0x50, 0xfb}) {
            const auto digits = score(2, firstDigit, lastDigit, 0);
            check(digits != blank() && score(1, firstDigit, lastDigit, 12) == digits,
                  "finish bonus rendered as particles");
        }
    }

    // Turning in place must only mirror the complete pose, including its lamp.
    for (int rows : {2, 3, 4}) {
        Ram ram{};
        hideOam(ram);
        std::vector<SMB_tile> hero;
        for (int i = 0; i < rows * 2; ++i)
            hero.push_back(setCell(ram, 1 + (4 - rows) * 2 + i, 8 * (i % 2), 8 + 8 * (i / 2), 0x32 + i, 0));
        auto render = [&](int direction) {
            ram[0x33] = u8(direction);
            iskra::Actors actors;
            actors.prepare(ram.data(), 20);
            auto image = blank();
            for (const auto& cell : hero) actors.draw(image, Width, cell, {});
            return image;
        };
        const auto left = render(2), right = render(1);
        check(left != blank(), "missing hero when turning");
        for (int y = 32; y < (rows + 1) * 32; ++y)
            for (int x = 0; x < 64; ++x)
                check(!std::memcmp(&left[(y * Width + x) * 3], &right[(y * Width + 63 - x) * 3], 3),
                      "turning changed the shape of the hero");
    }
}

void bursts() {
    for (int id = 0x66; id <= 0x68; ++id) {
        for (bool firework : {false, true}) {
            Ram ram{};
            hideOam(ram);
            std::array<SMB_tile, 4> tiles;
            constexpr int first = 40;
            if (firework) {
                ram[0x0f] = 1; ram[0x16] = 0x16; ram[0x6e5] = first * 4;
            }
            for (int j = 0; j < 4; ++j)
                tiles[j] = setCell(ram, first+j, (j/2)*8, 8+(j%2)*8, id,
                                   2 | ((j%2)*0x80) | ((j/2)*0x40));
            const auto full = setCell(ram, 36, 0, 8, 0x51, 2);
            iskra::Actors actors;
            actors.prepare(ram.data(), (0x68-id)*2*4);
            auto assembled = blank(), reference = blank();
            actors.draw(reference, Width, full, {});
            for (const auto& tile : tiles) actors.draw(assembled, Width, tile, {});
            check(reference != blank(), "missing reference flare");
            // A full 32px flare samples the same atlas texels as every other
            // pixel of the 64px version assembled from four native cells.
            for (int y = 0; y < 32; ++y)
                for (int x = 0; x < 32; ++x)
                    check(!std::memcmp(&reference[((32+y)*Width+x)*3],
                                       &assembled[((32+2*y)*Width+2*x)*3], 3),
                          "incorrect phase or swapped quarters in flare");
        }
    }
}

void bottomAndDeck() {
    Ram ram{};
    hideOam(ram);
    std::array<SMB_tile, 8> hero;
    for (int j = 0; j < 8; ++j)
        hero[j] = setCell(ram, 1+j, (j%2)*8, 8+(j/2)*8, 0x32+j, 0);
    iskra::Actors actors;
    auto heroImage = [&](int swim, int state) {
        ram[0x704] = u8(swim); ram[0x1d] = u8(state);
        actors.prepare(ram.data(), 17);
        auto image = blank();
        for (const auto& tile : hero) actors.draw(image, Width, tile, {});
        return image;
    };
    const auto standing = heroImage(0,0);
    check(standing != blank() && heroImage(1,0) == standing, "hero swimming while standing on bottom");
    check(heroImage(1,1) != standing, "missing swimming silhouette");

    const auto tile = setCell(ram, 40, 0, 8, 0x75, 2);
    actors.prepare(ram.data(), 0);
    check(actors.platformSurfaceY(tile) == -1, "bubble used as a shadow receiver");
    ram[0x0f] = 1; ram[0x16] = 0x24; ram[0x6e5] = 40*4;
    std::array<u8, 32*32> mask; mask.fill(144);
    for (int phase = 0; phase < 8; ++phase) {
        actors.prepare(ram.data(), phase*4);
        const int top = actors.platformSurfaceY(tile);
        auto lit = blank(), shaded = blank();
        actors.draw(lit, Width, tile, {});
        actors.draw(shaded, Width, tile, {}, mask.data());
        check(top >= 32 && top < 64 && lit != shaded, "missing deck surface or shadow");
        const auto empty = blank();
        int changed = 0, clear = 0;
        for (int y = 0; y < 32; ++y)
            for (int x = 0; x < 32; ++x) {
                const int i = ((32+y)*Width+x)*3;
                if (std::memcmp(&lit[i], &empty[i], 3)) {
                    changed += std::memcmp(&lit[i], &shaded[i], 3) != 0;
                } else {
                    check(!std::memcmp(&shaded[i], &empty[i], 3), "shadow on transparent deck pixel");
                    ++clear;
                }
            }
        check(changed && clear, "deck silhouette lost");
    }
}

struct Route {
    std::size_t cursor = 0;
    SMB_buttons buttons{};
    std::vector<SMB_tile> blocks;
    static bool read(void* data, u8* dst, std::size_t n) {
        auto& r = *static_cast<Route*>(data);
        if (n > MarioGameDataSize - r.cursor) return false;
        std::memcpy(dst, MarioGameData+r.cursor, n); r.cursor += n; return true;
    }
    static bool seek(void* data, std::size_t offset) {
        if (offset > MarioGameDataSize) return false;
        static_cast<Route*>(data)->cursor = offset; return true;
    }
    static void input(void* data, SMB_buttons* out) { *out = static_cast<Route*>(data)->buttons; }
    static void draw(void* data, SMB_tile tile) {
        if (tile.extra_type == TILE_TYPE_SPRITE && tile.tileidx == 0x87 && tile.y < 240)
            static_cast<Route*>(data)->blocks.push_back(tile);
    }
};
// Compare the same ordinary/concealed masonry face as a resting metatile and
// as four independently clipped cells at the apex of a bump.
void fieldstoneBump() {
    constexpr int width=288,height=200,rest=32,rise=6;
    for(int camera : {0,5,63,273}) for(unsigned material : {0x51u,0x55u,0x59u,0x5eu}){
        iskra::Scenery scene;
        scene.camera=camera;
        const int worldColumn=camera/16+1;
        const int x=worldColumn*16-camera;
        Image standing(width*height*3,37), lifted=standing;
        iskra::terrain(standing,width,height,scene,x,rest,material);
        for(int j=0;j<2;++j)for(int i=0;i<2;++i)
            iskra::movingTerrainCell(lifted,width,height,scene,x+i*8,rest-rise+j*8,material,i,j,rest);
        for(int y=0;y<64;++y)
            check(!std::memcmp(&standing[(size_t(4*rest+y)*width+x*4)*3],
                               &lifted[(size_t(4*(rest-rise)+y)*width+x*4)*3],64*3),
                  "forest masonry changed face while bumping");
    }
}
void blockCrossingPage() {
    Route route;
    std::unique_ptr<SMB_state, decltype(&std::free)> game(
        static_cast<SMB_state*>(std::calloc(1,SMB_state_size())), std::free);
    SMB_callbacks cb{};
    cb.userdata = &route; cb.read_rom_bytes = Route::read; cb.seek_rom = Route::seek;
    cb.joy1 = Route::input; cb.draw_tile = Route::draw;
    check(game && SMB_state_init(game.get(), &cb), "native level initialization");
    SMB_enable_backtracking(game.get(), true); SMB_set_smart_enemies(game.get(), true);
    SMB_set_viewport_width(game.get(), 427); SMB_start_on_level(game.get(), 1, 1);
    iskra::Actors actors;
    int displayed = 0;
    constexpr int viewport = 427*4, height = 240*4, worldX = 256, restY = 144;
    for (int i = 0; i < 436; ++i) {
        route.buttons.start = i == 50;
        route.buttons.r = route.buttons.b = i >= 310;
        route.buttons.a = (i>=338 && i<356) || (i>=407 && i<425);
        route.blocks.clear();
        actors.prepare(SMB_ram(game.get()), i);
        SMB_tick(game.get());
        if (route.blocks.empty()) continue;
        check(route.blocks.size() == 4, "incomplete bouncing-block frame");
        iskra::Scenery scene;
        scene.camera = SMB_viewport_camera_x(game.get());
        const int x = worldX-scene.camera;
        int y = 240;
        for (const auto& tile : route.blocks) {
            check(tile.x == x || tile.x == x+8, "block wrapped onto wrong world page");
            y = std::min(y, tile.y);
        }
        Image moving(viewport*height*3, 37), resting = moving;
        for (const auto& tile : route.blocks) actors.draw(moving, viewport, tile, scene);
        iskra::terrain(resting, viewport, height, scene, x, restY, 0xc4);
        check(resting != Image(resting.size(),37), "missing reference terrain");
        for (int row = 0; row < 64; ++row)
            check(!std::memcmp(&moving[((y*4+row)*viewport+x*4)*3],
                               &resting[((restY*4+row)*viewport+x*4)*3], 64*3),
                  "bouncing block does not match stationary terrain");
        ++displayed;
    }
    check(displayed >= 8, "native jump missed the underside of the block");
}
}
int main() {
    try {
        fieldstoneBump();
        blockCrossingPage();
        risingSignalLamp();
        collectedItemsDisappear();
        pickupEdges();
        castTiming();
        handheldLamp();
        monsterSkins();
        scoreAndMirror();
        bursts();
        bottomAndDeck();
        std::cout << "Bouncing terrain, composed explosions, swimming and deck transparency passed\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}

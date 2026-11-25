#include "render.hpp"
#include <ft2build.h>
#include FT_FREETYPE_H
#include <hb.h>
#include <hb-ot.h>
#include <algorithm>
#include <cmath>
#include <memory>

namespace wintertype {
namespace {
struct Rasterizer {
    FT_Library library=nullptr;
    FT_Face face=nullptr;
    ~Rasterizer() {
        if(face) FT_Done_Face(face);
        if(library) FT_Done_FreeType(library);
    }
};
struct Glyph { unsigned index; int x,y; };
int pixel(int subpixels) { return int(std::lround(subpixels/64.)); }
}

Lettering render(std::span<const uint8_t> bytes,std::string const& text,
                 mosaic::Pixel from,mosaic::Pixel to,Direction direction) {
    if(text.empty() || text.size()>512) return {{},"Enter up to 96 characters."};
    Rasterizer ft;
    if(bytes.empty() || bytes.size()>32*1024*1024 || FT_Init_FreeType(&ft.library) ||
        FT_New_Memory_Face(ft.library,bytes.data(),long(bytes.size()),0,&ft.face))
        return {{},"Could not read this font file."};
    constexpr int em=40;
    if(FT_Set_Pixel_Sizes(ft.face,0,em)) return {{},"This font has no scalable text outlines."};
    // Shape before rasterizing so ligatures, combining marks and joined scripts keep their positions.
    auto blob=hb_blob_create(reinterpret_cast<const char*>(bytes.data()),unsigned(bytes.size()),HB_MEMORY_MODE_READONLY,nullptr,nullptr);
    auto face=hb_face_create(blob,0); hb_blob_destroy(blob);
    auto font=hb_font_create(face); hb_face_destroy(face);
    hb_ot_font_set_funcs(font); hb_font_set_scale(font,em*64,em*64);
    auto buffer=hb_buffer_create();
    hb_buffer_add_utf8(buffer,text.data(),int(text.size()),0,int(text.size()));
    hb_buffer_guess_segment_properties(buffer); hb_shape(font,buffer,nullptr,0);
    unsigned count=0;
    auto ids=hb_buffer_get_glyph_infos(buffer,&count);
    auto pos=hb_buffer_get_glyph_positions(buffer,nullptr);
    std::vector<Glyph> glyphs;
    int penX=0,penY=0;
    bool missing=false;
    for(unsigned i=0;i<count;++i) {
        missing|=ids[i].codepoint==0;
        glyphs.push_back({ids[i].codepoint,pixel(penX+pos[i].x_offset),pixel(penY+pos[i].y_offset)});
        penX+=pos[i].x_advance; penY+=pos[i].y_advance;
    }
    hb_buffer_destroy(buffer); hb_font_destroy(font);
    if(missing) return {{},"This font is missing a character. Try another family."};
    int left=0,top=0,right=0,bottom=0;
    auto load=[&](Glyph g) {
        return FT_Load_Glyph(ft.face,g.index,FT_LOAD_NO_HINTING|FT_LOAD_NO_BITMAP)==0 &&
               FT_Render_Glyph(ft.face->glyph,FT_RENDER_MODE_NORMAL)==0;
    };
    bool first=true;
    for(auto g:glyphs) {
        if(!load(g)) return {{},"Could not draw this font's outlines."};
        auto slot=ft.face->glyph;
        if(!slot->bitmap.width || !slot->bitmap.rows) continue;
        int x=g.x+slot->bitmap_left, y=-g.y-slot->bitmap_top;
        if(first) {left=right=x; top=bottom=y; first=false;}
        left=std::min(left,x);top=std::min(top,y);
        right=std::max(right,x+int(slot->bitmap.width)); bottom=std::max(bottom,y+int(slot->bitmap.rows));
    }
    int w=right-left,h=bottom-top;
    if(!w || !h) return {{},"Enter visible text or choose an outline font."};
    if(w>5000 || h>192 || w*h>500000) return {{},"This line is too large. Insert it in two parts."};
    mosaic::Image img{w,h,std::vector<mosaic::Pixel>(size_t(w)*h)};
    for(auto g:glyphs) {
        if(!load(g)) return {{},"Could not draw this font."};
        auto slot=ft.face->glyph;
        auto const& bmp=slot->bitmap;
        for(unsigned y=0;y<bmp.rows;++y) {
            auto row=bmp.buffer+int(y)*bmp.pitch;
            for(unsigned x=0;x<bmp.width;++x) {
                auto& out=img.pixels[size_t(-g.y-slot->bitmap_top-top+y)*w+(g.x+slot->bitmap_left-left+x)];
                out.a=std::max(out.a,row[x]);
            }
        }
    }
    for(int y=0;y<h;++y) for(int x=0;x<w;++x) {
        auto& p=img.pixels[size_t(y)*w+x];
        if(p.a<40) {p={};continue;}
        float t=direction==Direction::Solid?0.f:direction==Direction::Across?float(x)/std::max(1,w-1):float(y)/std::max(1,h-1);
        t=std::round(t*23.f)/23.f;
        auto channel=[t](int a,int b){return uint8_t(std::lround(a+(b-a)*t));};
        p={channel(from.r,to.r),channel(from.g,to.g),channel(from.b,to.b),uint8_t(p.a<160?128:255)};
    }
    auto plan=mosaic::nativePlan(img);
    if(plan.objectCount()>12000) return {{},"Too many objects. Insert this line in shorter parts."};
    if(plan.tiles.empty()) return {{},"No visible glyphs after rendering."};
    return {std::move(plan),{}};
}
}

#include "image.hpp"
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#define STBI_ONLY_JPEG
#define STBI_NO_STDIO
#define STBI_NO_HDR
#define STBI_NO_LINEAR
#define STBI_MAX_DIMENSIONS 32768
#include "../third_party/stb_image.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <fstream>
#include <limits>
#include <map>
#include <memory>
#include <span>
#include <tuple>

namespace mosaic {
namespace {
using Bytes = std::span<const unsigned char>;

unsigned orientationFromTiff(Bytes data) {
    if (data.size() < 8) return 1;
    bool le = data[0] == 'I' && data[1] == 'I';
    if (!le && (data[0] != 'M' || data[1] != 'M')) return 1;
    auto u16 = [&](size_t p) -> unsigned {
        return le ? data[p] | data[p+1] << 8 : data[p] << 8 | data[p+1];
    };
    if (u16(2) != 42) return 1;
    uint32_t offset = le ? u16(4) | (u16(6) << 16) : (u16(4) << 16) | u16(6);
    if (offset > data.size() - 2) return 1;
    size_t p = size_t(offset) + 2;
    unsigned entries = u16(offset);
    for (unsigned i = 0; i < entries && data.size()-p >= 12; ++i, p += 12) {
        if (u16(p) != 0x112 || u16(p+2) != 3 ||
            u16(p+4) != (le ? 1u : 0u) || u16(p+6) != (le ? 0u : 1u)) continue;
        auto n = u16(p+8);
        return n >= 1 && n <= 8 ? n : 1;
    }
    return 1;
}

unsigned jpegOrientation(Bytes bytes) {
    if (bytes.size() < 4 || bytes[0] != 0xff || bytes[1] != 0xd8) return 1;
    for (size_t p = 2; p + 4 <= bytes.size() && bytes[p] == 0xff;) {
        while (p < bytes.size() && bytes[p] == 0xff) ++p;
        if (bytes.size()-p < 3) break;
        auto marker = bytes[p++];
        if (marker == 0xda || marker == 0xd9) break;
        size_t len = bytes[p] * 256u + bytes[p+1];
        if (len < 2 || len > bytes.size()-p) break;
        if (marker == 0xe1 && len >= 8 && std::memcmp(bytes.data()+p+2, "Exif\0\0", 6) == 0)
            return orientationFromTiff(bytes.subspan(p+8, len-8));
        p += len;
    }
    return 1;
}

Image orient(Image input, unsigned n) {
    if (n == 1) return input;
    int w = input.width, h = input.height;
    Image out{n >= 5 ? h : w, n >= 5 ? w : h, std::vector<Pixel>(input.pixels.size())};
    for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) {
        int u = (n == 2 || n == 3 || n == 7 || n == 8) ? w-1-x : x;
        int v = (n == 3 || n == 4 || n == 6 || n == 7) ? h-1-y : y;
        if (n >= 5) std::swap(u,v);
        out.pixels[v*out.width+u] = input.pixels[y*w+x];
    }
    return out;
}

Image resize(Pixel const* src, int w, int h, int limit) {
    double scale = std::min(1., double(limit) / std::max(w,h));
    int width = std::max(1, int(std::lround(w*scale)));
    int height = std::max(1, int(std::lround(h*scale)));
    if (width == w && height == h) return {w,h,{src,src+size_t(w)*h}};
    Image image{width,height,std::vector<Pixel>(width*height)};
    static const auto linear = []{
        std::array<double,256> a{};
        for (size_t i = 0; i < a.size(); ++i) {
            double v = i/255.;
            a[i] = v <= .04045 ? v/12.92 : std::pow((v+.055)/1.055,2.4);
        }
        return a;
    }();
    auto srgb = [](double v) -> uint8_t {
        v = std::clamp(v,0.,1.);
        return uint8_t(std::lround(255*(v <= .0031308 ? 12.92*v : 1.055*std::pow(v,1./2.4)-.055)));
    };
    for (int y = 0; y < height; ++y) for (int x = 0; x < width; ++x) {
        double x0 = double(x)*w/width, x1 = double(x+1)*w/width;
        double y0 = double(y)*h/height, y1 = double(y+1)*h/height;
        double opacity = 0, r = 0, g = 0, b = 0;
        for (int sy = int(y0); sy < y1; ++sy) {
            double dy = std::min(y1,sy+1.)-std::max(y0,double(sy));
            for (int sx = int(x0); sx < x1; ++sx) {
                auto c = src[size_t(sy)*w+sx];
                double weight = c.a*dy*(std::min(x1,sx+1.)-std::max(x0,double(sx)));
                opacity += weight;
                r += weight*linear[c.r]; g += weight*linear[c.g]; b += weight*linear[c.b];
            }
        }
        if (opacity > 0)
            image.pixels[y*width+x] = {srgb(r/opacity),srgb(g/opacity),srgb(b/opacity),
                uint8_t(std::clamp(std::lround(opacity/((x1-x0)*(y1-y0))),0l,255l))};
    }
    return image;
}
}

Loaded load(std::filesystem::path const& path) {
    std::ifstream f(path,std::ios::binary | std::ios::ate);
    if (!f) return {{}, "Could not open this file."};
    auto size = static_cast<std::streamoff>(f.tellg());
    if (size <= 0 || size > 32*1024*1024) return {{}, "Choose a nonempty file under 32 MiB."};
    std::vector<unsigned char> data(static_cast<size_t>(size));
    f.seekg(0);
    if (!f.read(reinterpret_cast<char*>(data.data()),size)) return {{}, "Could not read this file."};
    int w = 0, h = 0, channels = 0;
    if (!stbi_info_from_memory(data.data(),int(size),&w,&h,&channels))
        return {{}, "Choose a PNG or JPEG image."};
    if (w < 1 || h < 1 || uint64_t(w)*h > 16'777'216)
        return {{}, "Resize the image to 16 megapixels or less."};
    std::unique_ptr<stbi_uc,decltype(&stbi_image_free)> pixels(
        stbi_load_from_memory(data.data(),int(size),&w,&h,&channels,4),stbi_image_free);
    if (!pixels) return {{}, "Could not decode this image."};
    auto orientation = jpegOrientation(data);
    auto* raw = reinterpret_cast<Pixel const*>(pixels.get());
    Loaded result;
    result.originalWidth = orientation >= 5 ? h : w;
    result.originalHeight = orientation >= 5 ? w : h;
    result.source = orient(resize(raw,w,h,sourceSide),orientation);
    result.image = std::max(w,h) <= maxSide ? result.source : orient(resize(raw,w,h,maxSide),orientation);
    return result;
}

namespace {
Pixel paletteColor(Pixel c, Palette palette) {
    if (palette == Palette::Original) return c;
    if (palette == Palette::Winter) {
        constexpr std::array<Pixel,8> ice{{
            {12,25,48,255}, {22,49,78,255}, {34,79,110,255}, {47,111,146,255},
            {79,149,183,255}, {126,191,219,255}, {180,227,245,255}, {237,250,255,255}
        }};
        return ice[(54*c.r + 183*c.g + 19*c.b) / 8192];
    }
    if (palette == Palette::Pocket4) {
        constexpr std::array<Pixel,4> greens{{
            {15,56,15,255}, {48,98,48,255}, {139,172,15,255}, {155,188,15,255}
        }};
        // Rec. 709 luma coefficients scaled to sum to 256.
        int luma = 54*c.r + 183*c.g + 19*c.b;
        return greens[luma / (64*256)];
    }
    constexpr std::array<Pixel,16> arcade{{
        {0,0,0,255},       {29,43,83,255},    {126,37,83,255},  {0,135,81,255},
        {171,82,54,255},   {95,87,79,255},    {194,195,199,255},{255,241,232,255},
        {255,0,77,255},    {255,163,0,255},   {255,236,39,255}, {0,228,54,255},
        {41,173,255,255},  {131,118,156,255}, {255,119,168,255},{255,204,170,255}
    }};
    int bestDistance = std::numeric_limits<int>::max();
    Pixel best = arcade.front();
    for (Pixel p : arcade) {
        int red = c.r-p.r, green = c.g-p.g, blue = c.b-p.b;
        int meanRed = (int(c.r)+p.r)/2;
        int distance = (512+meanRed)*red*red + 1024*green*green + (767-meanRed)*blue*blue;
        if (distance < bestDistance) {
            bestDistance = distance;
            best = p;
        }
    }
    return best;
}

Plan atResolution(Image const& image, int longestSide, Palette palette, bool sourceColors) {
    Plan result;
    result.sourceColors = sourceColors;
    result.preview = resized(image,longestSide);
    auto& pic = result.preview;
    // The pixel-art presets simulate coverage. Source keeps straight alpha for native alpha groups.
    constexpr int threshold[4][4] = {{0,8,2,10},{12,4,14,6},{3,11,1,9},{15,7,13,5}};
    std::array<bool,256> usesAlpha{};
    using Run = std::tuple<int,int,uint32_t>;
    std::map<Run,size_t> previous;
    for (int y = 0; y < pic.height; ++y) {
        auto* row = pic.pixels.data()+pic.width*y;
        for (int x = 0; x < pic.width; ++x) {
            if (sourceColors) {
                if (!row[x].a) row[x] = {};
                else usesAlpha[row[x].a] = true;
            }
            else if (row[x].a <= 8 + 16*threshold[y%4][x%4]) row[x] = {};
            else {
                row[x].a = 255;
                row[x] = paletteColor(row[x],palette);
            }
        }
        std::map<Run,size_t> current;
        for (int x = 0; x < pic.width;) {
            int start = x++;
            auto c = row[start];
            while (x < pic.width && row[x] == c) ++x;
            if (!c.a) continue;
            Run key{start,x,(uint32_t(c.r)<<24) | (uint32_t(c.g)<<16) | (uint32_t(c.b)<<8) | c.a};
            auto it = previous.find(key);
            if (it != previous.end()) {
                ++result.tiles[it->second].height;
                current.emplace(key,it->second);
            } else {
                current.emplace(key,result.tiles.size());
                result.tiles.push_back({start,y,x-start,1,c});
            }
        }
        previous = std::move(current);
    }
    for (unsigned a=1; a<255; ++a)
        if (usesAlpha[a]) result.opacityLevels.push_back(static_cast<uint8_t>(a));
    return result;
}

Plan fit(Image const& image, int longestSide, Palette palette, std::size_t objectLimit, bool sourceColors) {
    if (image.pixels.empty()) return {};
    Plan chosen = atResolution(image,longestSide,palette,sourceColors);
    int width = chosen.preview.width, height = chosen.preview.height;
    if (objectLimit && chosen.objectCount() > objectLimit) {
        // Merging can make counts fluctuate with resolution. Keep only measured fits.
        int low = 1, high = std::max(width,height)-1;
        while (low <= high) {
            int side = (low+high)/2;
            auto candidate = atResolution(image,side,palette,sourceColors);
            if (candidate.objectCount() <= objectLimit) {
                chosen = std::move(candidate);
                low = side+1;
            } else {
                high = side-1;
            }
        }
        // One fractional pixel requires both a tile and an alpha trigger.
        if (chosen.objectCount() > objectLimit) return {};
    }
    chosen.canvasWidth = width;
    chosen.canvasHeight = height;
    return chosen;
}

}
Image resized(Image const& image, int longestSide) {
    if (image.width < 1 || image.height < 1 || longestSide < 1 ||
        image.pixels.size() != size_t(image.width)*image.height) return {};
    return resize(image.pixels.data(),image.width,image.height,longestSide);
}

Plan plan(Image const& image, int longestSide, Palette palette, std::size_t objectLimit) {
    return fit(image,std::clamp(longestSide,1,maxSide),palette,objectLimit,false);
}
Plan nativePlan(Image const& image) {
    return fit(image,std::max(image.width,image.height),Palette::Original,0,true);
}
Plan sourcePlan(Image const& source, std::size_t objectLimit) {
    return fit(source,sourceSide,Palette::Original,objectLimit,true);
}
}

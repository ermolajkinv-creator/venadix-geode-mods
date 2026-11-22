// miniaudio 0.11.24 and stb_vorbis, licensed as noted in the vendored files.
#define MA_NO_DEVICE_IO
#define MA_NO_ENGINE
#define MA_NO_RESOURCE_MANAGER
#define MA_NO_NODE_GRAPH
#define MA_NO_GENERATION
#define MA_NO_THREADING
#define STB_VORBIS_HEADER_ONLY
#include "../third_party/stb_vorbis.c"
#define MINIAUDIO_IMPLEMENTATION
#include "../third_party/miniaudio.h"
#undef STB_VORBIS_HEADER_ONLY
#include "../third_party/stb_vorbis.c"

#include "mix.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <memory>

namespace mashup {
namespace {
constexpr int rate = 44100, channels = 2, block = 2048;
using Frame = std::int64_t;
using Buffer = std::array<float,block*channels>;

struct Track {
    ma_decoder decoder{};
    bool open = false;
    Frame begin = 0, length = 0;
    ~Track() { if (open) ma_decoder_uninit(&decoder); }
    bool load(std::filesystem::path const& path, Frame offset, Frame start) {
        auto cfg = ma_decoder_config_init(ma_format_f32,channels,rate);
#ifdef _WIN32
        open = ma_decoder_init_file_w(path.c_str(),&cfg,&decoder)==MA_SUCCESS;
#else
        open = ma_decoder_init_file(path.c_str(),&cfg,&decoder)==MA_SUCCESS;
#endif
        if (!open) return false;
        ma_uint64 frames = 0;
        if (ma_decoder_get_length_in_pcm_frames(&decoder,&frames)!=MA_SUCCESS || !frames ||
            frames > UINT32_MAX) return false;
        begin = offset;
        length = static_cast<Frame>(frames);
        Frame skip = std::max<Frame>(0,start-begin);
        return skip>=length || !skip || ma_decoder_seek_to_pcm_frame(&decoder,skip)==MA_SUCCESS;
    }
    bool read(Frame pos, int count, Buffer& output) {
        std::fill_n(output.begin(),count*channels,0.f);
        Frame first = std::max({Frame(0),pos,begin});
        Frame end = std::min(pos+count,begin+length);
        if (first>=end) return true;
        ma_uint64 got = 0;
        auto res = ma_decoder_read_pcm_frames(&decoder,output.data()+(first-pos)*channels,end-first,&got);
        return res==MA_SUCCESS || res==MA_AT_END;
    }
};
}

std::string render(Mix const& mix, std::filesystem::path const& output,
                   Frame startMs, int previewMs, std::atomic_bool const& cancelled) {
    if (!std::isfinite(mix.gainA) || !std::isfinite(mix.gainB) ||
        mix.gainA<0 || mix.gainA>1 || mix.gainB<0 || mix.gainB>1 ||
        startMs < -86400000 || startMs>86400000 || mix.offsetMs < -86400000 ||
        mix.offsetMs>86400000 || previewMs<0 || (!previewMs && startMs)) return "Invalid mix settings.";
    if (cancelled) return "Cancelled.";
    auto frames = [](Frame ms) { return std::llround(ms*(rate/1000.)); };
    Frame start = frames(startMs);
    auto a = std::make_unique<Track>(), b = std::make_unique<Track>();
    if (!a->load(mix.a,0,std::max<Frame>(0,start))) return "Cannot read track A. Choose MP3, WAV, FLAC or Ogg Vorbis.";
    if (!b->load(mix.b,frames(mix.offsetMs),std::max<Frame>(0,start))) return "Cannot read track B. Choose MP3, WAV, FLAC or Ogg Vorbis.";
    Frame end = std::max(a->length,b->begin+b->length);
    if (start>=end) return "Preview starts after the end of the mix.";
    if (previewMs) end=std::min<Frame>(end,start+frames(previewMs));
    if (end-start>(UINT32_MAX-64)/(channels*2)) return "Mix is too long for a WAV file.";

    auto cfg = ma_encoder_config_init(ma_encoding_format_wav,ma_format_s16,channels,rate);
    ma_encoder enc{};
#ifdef _WIN32
    auto result = ma_encoder_init_file_w(output.c_str(),&cfg,&enc);
#else
    auto result = ma_encoder_init_file(output.c_str(),&cfg,&enc);
#endif
    if (result!=MA_SUCCESS) return "Cannot create the audio file. Check free storage.";
    Buffer left{}, right{};
    std::array<std::int16_t,block*channels> pcm;
    std::string error;
    for (Frame pos=start; pos<end; pos+=block) {
        int n = static_cast<int>(std::min<Frame>(block,end-pos));
        if (cancelled) { error="Cancelled."; break; }
        if (!a->read(pos,n,left) || !b->read(pos,n,right)) { error="Could not decode the audio."; break; }
        for (int i=0; i<n*channels; i+=channels) {
            float l=left[i]*mix.gainA+right[i]*mix.gainB;
            float r=left[i+1]*mix.gainA+right[i+1]*mix.gainB;
            if (!std::isfinite(l)) l=0.f;
            if (!std::isfinite(r)) r=0.f;
            float peak=std::max(std::abs(l),std::abs(r));
            // Compress peaks above 90% while retaining the stereo balance.
            float gain=peak>.9f ? (.9f+.1f*(peak-.9f)/(peak-.8f))/peak : 1.f;
            pcm[i]=static_cast<std::int16_t>(std::lround(std::clamp(l*gain,-1.f,1.f)*32767));
            pcm[i+1]=static_cast<std::int16_t>(std::lround(std::clamp(r*gain,-1.f,1.f)*32767));
        }
        ma_uint64 written=0;
        if (ma_encoder_write_pcm_frames(&enc,pcm.data(),n,&written)!=MA_SUCCESS || written!=static_cast<unsigned>(n)) {
            error="Could not finish writing the mix. Check free storage."; break;
        }
    }
    ma_encoder_uninit(&enc);
    std::error_code ec;
    if (error.empty() && std::filesystem::file_size(output,ec)<static_cast<uintmax_t>((end-start)*4+44))
        error="Incomplete WAV file. Check free storage.";
    if (ec && error.empty()) error="Could not verify the mix.";
    if (!error.empty()) std::filesystem::remove(output,ec);
    return error;
}
}

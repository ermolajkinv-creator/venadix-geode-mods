#include "../third_party/signalsmith/signalsmith-stretch.h"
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

// Compare pitch-class profiles across the recording rather than trusting filenames.
struct Profile {
    std::array<double,12> notes{};
    double rms = 0;
};
bool analyze(std::filesystem::path const& path, Profile& profile, std::atomic_bool const& cancelled) {
    Track track;
    if (!track.load(path,0,0)) return false;
    constexpr int notes = 48, count = 2048, stride = 4;
    std::array<double,notes> coefficient{};
    std::array<double,count> window{};
    for (int k=0;k<notes;++k)
        coefficient[k]=2*std::cos(2*3.141592653589793*65.40639*std::exp2(k/12.)*stride/rate);
    for (int j=0;j<count;++j) window[j]=.5-.5*std::cos(2*3.141592653589793*j/(count-1));
    Buffer pcm{};
    std::array<double,count> mono{};
    double energy=0;
    int sampled=0;
    auto windows=std::clamp<int>(int(track.length/(count*stride)),1,24);
    for (int w=0;w<windows;++w) {
        if (cancelled) return false;
        Frame begin=std::max<Frame>(0, track.length-count*stride)*(2*w+1)/(2*windows);
        if (ma_decoder_seek_to_pcm_frame(&track.decoder,begin)!=MA_SUCCESS) return false;
        int used=0;
        for (int section=0;section<stride;++section) {
            Frame pos=begin+section*block;
            int n=int(std::clamp<Frame>(track.length-pos,0,block));
            if (!track.read(pos,n,pcm)) return false;
            for (int j=0;j+stride<=n;j+=stride) {
                double sum=0;
                for (int h=0;h<stride*2;++h) {
                    double v=pcm[2*j+h];
                    if (!std::isfinite(v)) return false;
                    sum+=v;
                    energy+=v*v/(2*stride);
                }
                mono[used]=sum/(2*stride)*window[used];
                ++used;
            }
        }
        sampled+=used;
        for (int k=0;k<notes;++k) {
            double q1=0,q2=0;
            for (int j=0;j<used;++j) {
                double q0=mono[j]+coefficient[k]*q1-q2;
                q2=q1; q1=q0;
            }
            profile.notes[k%12]+=std::sqrt(std::max(0.,q1*q1+q2*q2-coefficient[k]*q1*q2));
        }
    }
    profile.rms=std::sqrt(energy/std::max(1,sampled));
    return true;
}

struct PitchReader {
    signalsmith::stretch::SignalsmithStretch<float> dsp{42};
    std::array<std::array<float,block>,2> input{}, output{};
    int latency=0;
    void configure(int semitones) {
        dsp.presetDefault(channels,rate);
        dsp.setTransposeSemitones(float(semitones));
        latency=dsp.inputLatency()+dsp.outputLatency();
    }
    bool read(Track& track, Frame pos, int n, Buffer& data) {
        if (!track.read(pos+latency,n,data)) return false;
        for (int j=0;j<n;++j) for (int c=0;c<channels;++c) input[c][j]=data[2*j+c];
        dsp.process(input,n,output,n);
        for (int j=0;j<n;++j) {
            bool active=pos+j>=std::max(Frame(0),track.begin) && pos+j<track.begin+track.length;
            for (int c=0;c<channels;++c) data[j*2+c]=active ? output[c][j] : 0;
        }
        return true;
    }
};
}

std::string match(std::filesystem::path const& a, std::filesystem::path const& b,
                  Balance& result, std::atomic_bool const& cancelled) {
    Profile left,right;
    if (!analyze(a,left,cancelled) || !analyze(b,right,cancelled))
        return cancelled ? "Cancelled." : "Could not analyze both recordings.";
    result={};
    if (std::min(left.rms,right.rms)<.0001)
        return "Too little audio to match. Use the manual controls.";
    result.gainA=float(std::clamp(right.rms/(left.rms+right.rms),.03,.97));
    result.gainB=1-result.gainA;
    auto center=[](auto& notes) {
        double mean=0, power=0;
        for (auto v:notes) mean+=v/12;
        for (auto& v:notes) { v-=mean; power+=v*v; }
        return std::sqrt(power);
    };
    double norm=center(left.notes)*center(right.notes);
    if (norm<=1e-8) return {};
    double best=-2,runnerUp=-2;
    int shift=0;
    for (int k=-5;k<=6;++k) {
        double score=0;
        for (int n=0;n<12;++n) score+=left.notes[(n+k+12)%12]*right.notes[n]/norm;
        if (score>best) { runnerUp=best; best=score; shift=k; }
        else runnerUp=std::max(runnerUp,score);
    }
    result.tonalMatch=best>.55 && best-runnerUp>.08;
    result.pitchB=result.tonalMatch ? shift : 0;
    return {};
}

std::string render(Mix const& mix, std::filesystem::path const& output,
                   Frame startMs, int previewMs, std::atomic_bool const& cancelled) {
    if (!std::isfinite(mix.gainA) || !std::isfinite(mix.gainB) ||
        mix.pitchB < -12 || mix.pitchB > 12 || mix.gainA<0 || mix.gainA>1 || mix.gainB<0 || mix.gainB>1 ||
        startMs < -86400000 || startMs>86400000 || mix.offsetMs < -86400000 ||
        mix.offsetMs>86400000 || previewMs<0 || (!previewMs && startMs)) return "Invalid mix settings.";
    if (cancelled) return "Cancelled.";
    auto frames = [](Frame ms) { return std::llround(ms*(rate/1000.)); };
    Frame start = frames(startMs);
    auto a = std::make_unique<Track>(), b = std::make_unique<Track>();
    if (!a->load(mix.a,0,std::max<Frame>(0,start))) return "Cannot read track A. Choose MP3, WAV, FLAC or Ogg Vorbis.";
    std::unique_ptr<PitchReader> pitch;
    Frame warm=start;
    if (mix.pitchB) {
        pitch=std::make_unique<PitchReader>();
        pitch->configure(mix.pitchB);
        warm=start-2*pitch->latency;
    }
    auto readFrom=std::max<Frame>(0,warm+(pitch ? pitch->latency : 0));
    if (!b->load(mix.b,frames(mix.offsetMs),readFrom)) return "Cannot read track B. Choose MP3, WAV, FLAC or Ogg Vorbis.";
    Frame end = std::max(a->length,b->begin+b->length);
    if (start>=end) return "Preview starts after the end of the mix.";
    if (previewMs) end=std::min<Frame>(end,start+frames(previewMs));
    if (end-start>(UINT32_MAX-64)/(channels*2)) return "Mix is too long for a WAV file.";

    if (pitch) {
        Buffer discarded{};
        for (Frame pos=warm;pos<start;pos+=block) {
            if (cancelled) return "Cancelled.";
            if (!pitch->read(*b,pos,int(std::min<Frame>(block,start-pos)),discarded))
                return "Could not prepare pitched audio.";
        }
    }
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
        if (!a->read(pos,n,left) || !(pitch ? pitch->read(*b,pos,n,right) : b->read(pos,n,right))) { error="Could not decode the audio."; break; }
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

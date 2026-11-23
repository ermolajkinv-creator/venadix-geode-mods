#include "video.hpp"
#include <windows.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <propvarutil.h>

namespace mosaic::video {
namespace {
template<class T> struct Com {
    T* p = nullptr;
    T* operator->() const { return p; }
    ~Com() { if (p) p->Release(); }
};
struct Media {
    HRESULT com = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    HRESULT mf = SUCCEEDED(com) || com == RPC_E_CHANGED_MODE ? MFStartup(MF_VERSION) : com;
    ~Media() { if (SUCCEEDED(mf)) MFShutdown(); if (SUCCEEDED(com)) CoUninitialize(); }
};
}

Clip decode(std::filesystem::path const& path, Settings s, std::atomic_bool const& cancel) {
    Media media;
    Com<IMFAttributes> attrs;
    Com<IMFSourceReader> reader;
    constexpr DWORD stream = MF_SOURCE_READER_FIRST_VIDEO_STREAM;
    if (FAILED(media.mf) || FAILED(MFCreateAttributes(&attrs.p,1)) ||
        FAILED(attrs->SetUINT32(MF_SOURCE_READER_ENABLE_VIDEO_PROCESSING,TRUE)) ||
        FAILED(MFCreateSourceReaderFromURL(path.c_str(),attrs.p,&reader.p)))
        return failure("Windows could not open this video. Try a local H.264 MP4.");
    PROPVARIANT duration{};
    HRESULT result = reader->GetPresentationAttribute(MF_SOURCE_READER_MEDIASOURCE,MF_PD_DURATION,&duration);
    auto length = SUCCEEDED(result) && duration.vt == VT_UI8 ? duration.uhVal.QuadPart/10 : 0;
    PropVariantClear(&duration);
    Com<IMFMediaType> type, actual, native;
    if (!length || FAILED(reader->GetNativeMediaType(stream,0,&native.p)) ||
        FAILED(reader->SetStreamSelection(MF_SOURCE_READER_ALL_STREAMS,FALSE)) ||
        FAILED(reader->SetStreamSelection(stream,TRUE)) ||
        FAILED(MFCreateMediaType(&type.p)) || FAILED(type->SetGUID(MF_MT_MAJOR_TYPE,MFMediaType_Video)) ||
        FAILED(type->SetGUID(MF_MT_SUBTYPE,MFVideoFormat_RGB32)) ||
        FAILED(reader->SetCurrentMediaType(stream,nullptr,type.p)) || FAILED(reader->GetCurrentMediaType(stream,&actual.p)))
        return failure("This file has no decodable video track.");
    UINT32 w = 0, h = 0;
    if (FAILED(MFGetAttributeSize(actual.p,MF_MT_FRAME_SIZE,&w,&h)) || !w || !h || uint64_t(w)*h > 34'000'000)
        return failure("Unsupported video dimensions.");
    auto rotation = MFGetAttributeUINT32(native.p,MF_MT_VIDEO_ROTATION,0);
    auto stride = LONG(MFGetAttributeUINT32(actual.p,MF_MT_DEFAULT_STRIDE,w*4));
    int sw = std::max(1,int(std::lround(double(w)*s.side/std::max(w,h))));
    int sh = std::max(1,int(std::lround(double(h)*s.side/std::max(w,h))));
    Image current, next;
    Time nextTime = -1;
    bool ended = false;
    // Decode forwards, retaining just the sampled-size current and look-ahead frames.
    auto readNext = [&]() -> bool {
        DWORD flags = 0;
        LONGLONG stamp = 0;
        Com<IMFSample> item;
        if (FAILED(reader->ReadSample(stream,0,nullptr,&flags,&stamp,&item.p)) ||
            (flags & (MF_SOURCE_READERF_ERROR | MF_SOURCE_READERF_CURRENTMEDIATYPECHANGED))) return false;
        ended = (flags & MF_SOURCE_READERF_ENDOFSTREAM) != 0;
        if (!item.p) return true;
        Com<IMFMediaBuffer> buffer;
        if (FAILED(item->ConvertToContiguousBuffer(&buffer.p))) return false;
        Com<IMF2DBuffer> bitmap;
        BYTE* top = nullptr;
        LONG pitch = stride;
        bool is2D = SUCCEEDED(buffer->QueryInterface(IID_PPV_ARGS(&bitmap.p)));
        if (is2D) {
            if (FAILED(bitmap->Lock2D(&top,&pitch))) return false;
        } else {
            DWORD used = 0;
            if (FAILED(buffer->Lock(&top,nullptr,&used))) return false;
            auto span = std::abs(int64_t(pitch));
            if (span < w*4 || span*(h-1)+w*4 > used) { buffer->Unlock(); return false; }
            if (pitch < 0) top += span*(h-1);
        }
        bool sideways = rotation == 90 || rotation == 270;
        Image sampled{sideways ? sh : sw, sideways ? sw : sh, std::vector<Pixel>(sw*sh)};
        for (int y = 0; y < sh; ++y) for (int x = 0; x < sw; ++x) {
            size_t u = (2*x+1)*uint64_t(w)/(2*sw), v = (2*y+1)*uint64_t(h)/(2*sh);
            auto* p = top + ptrdiff_t(v)*pitch + 4*u;
            int dx=x,dy=y;
            if (rotation==90) { dx=sh-y-1; dy=x; }
            if (rotation==180) { dx=sw-x-1; dy=sh-y-1; }
            if (rotation==270) { dx=y; dy=sw-x-1; }
            sampled.pixels[dy*sampled.width+dx] = {p[2],p[1],p[0],255};
        }
        if (is2D) bitmap->Unlock2D(); else buffer->Unlock();
        nextTime = stamp/10;
        next = std::move(sampled);
        return true;
    };
    return sample(Time(length),s,cancel,[&](Time target) -> Image {
        while (next.pixels.empty() || nextTime <= target) {
            if (!next.pixels.empty()) current = std::move(next);
            if (ended) break;
            if (cancel || !readNext()) return {};
        }
        return current.pixels.empty() ? next : current;
    });
}
}

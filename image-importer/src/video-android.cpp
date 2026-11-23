#include "video.hpp"
#include <Geode/cocos/platform/android/jni/JniHelper.h>
#include <cstdlib>

namespace mosaic::video {
namespace {
struct JavaThread {
    JavaVM* vm = cocos2d::JniHelper::getJavaVM();
    JNIEnv* env = nullptr;
    bool attached = false;
    JavaThread() {
        if (vm && vm->GetEnv(reinterpret_cast<void**>(&env), JNI_VERSION_1_6) == JNI_EDETACHED)
            attached = vm->AttachCurrentThread(&env, nullptr) == JNI_OK;
    }
    ~JavaThread() { if (attached) vm->DetachCurrentThread(); }
};
bool failed(JNIEnv* env) {
    if (!env->ExceptionCheck()) return false;
    env->ExceptionClear();
    return true;
}
struct Locals {
    JNIEnv* env;
    bool ok;
    explicit Locals(JNIEnv* e) : env(e), ok(e->PushLocalFrame(32) == JNI_OK) {}
    ~Locals() { failed(env); if (ok) env->PopLocalFrame(nullptr); }
};
struct Retriever {
    JNIEnv* env;
    jobject object;
    jmethodID release;
    ~Retriever() { if (object && release) { env->CallVoidMethod(object, release); failed(env); } }
};
}

Clip decode(std::filesystem::path const& path, Settings s, std::atomic_bool const& cancel) {
    JavaThread thread;
    auto* e = thread.env;
    if (!e) return failure("Could not open the Android video decoder.");
    Locals scope(e);
    if (!scope.ok) return failure("Android has insufficient memory.");
    auto cls = e->FindClass("android/media/MediaMetadataRetriever");
    auto bitmap = e->FindClass("android/graphics/Bitmap");
    if (failed(e) || !cls || !bitmap) return failure("Android video decoder is unavailable.");
    auto ctor = e->GetMethodID(cls, "<init>", "()V");
    auto release = e->GetMethodID(cls, "release", "()V");
    auto setPath = e->GetMethodID(cls, "setDataSource", "(Ljava/lang/String;)V");
    auto metadata = e->GetMethodID(cls, "extractMetadata", "(I)Ljava/lang/String;");
    if (failed(e) || !ctor || !release || !setPath || !metadata) return failure("Cannot open Android media.");
    Retriever r{e, e->NewObject(cls, ctor), release};
    if (failed(e) || !r.object) return failure("Cannot create the video reader.");
    // Geode's Android picker returns its Java path in JNI modified UTF-8.
    auto name = e->NewStringUTF(path.c_str());
    if (failed(e) || !name) return failure("Could not read the file name.");
    e->CallVoidMethod(r.object, setPath, name);
    if (failed(e)) return failure("Android could not open this video. Choose a local MP4.");
    auto number = [&](int key) -> int64_t {
        auto str = static_cast<jstring>(e->CallObjectMethod(r.object, metadata, key));
        if (failed(e) || !str) return 0;
        auto chars = e->GetStringUTFChars(str, nullptr);
        if (!chars) { failed(e); return 0; }
        auto value = std::strtoll(chars, nullptr, 10);
        e->ReleaseStringUTFChars(str, chars);
        return value;
    };
    auto ms = number(9), w = number(18), h = number(19), rotation = number(24);
    if (ms <= 0 || ms > INT64_MAX/1000 || w < 1 || w > 65535 || h < 1 || h > 65535)
        return failure("The selected file has no readable video track.");
    if (rotation == 90 || rotation == 270) std::swap(w, h);
    int outW = std::max(1, int(std::lround(double(w)*s.side/std::max(w,h))));
    int outH = std::max(1, int(std::lround(double(h)*s.side/std::max(w,h))));
    auto scaled = e->GetMethodID(cls, "getScaledFrameAtTime", "(JIII)Landroid/graphics/Bitmap;");
    failed(e); // Added in API 27. Older phones scale one decoded bitmap at a time.
    auto frame = e->GetMethodID(cls, "getFrameAtTime", "(JI)Landroid/graphics/Bitmap;");
    auto resize = e->GetStaticMethodID(bitmap, "createScaledBitmap", "(Landroid/graphics/Bitmap;IIZ)Landroid/graphics/Bitmap;");
    auto width = e->GetMethodID(bitmap, "getWidth", "()I");
    auto height = e->GetMethodID(bitmap, "getHeight", "()I");
    auto pixels = e->GetMethodID(bitmap, "getPixels", "([IIIIIII)V");
    auto recycle = e->GetMethodID(bitmap, "recycle", "()V");
    if (failed(e) || !frame || !resize || !width || !height || !pixels || !recycle)
        return failure("Android bitmap decoding is unavailable.");
    if (!scaled && w*h > 8'500'000) return failure("Resize the video to 4K or below on this phone.");
    return sample(ms*1000, s, cancel, [&](Time at) -> Image {
        Locals refs(e);
        if (!refs.ok) return {};
        jobject small;
        if (scaled) small = e->CallObjectMethod(r.object, scaled, jlong(at), 3, outW, outH);
        else {
            auto full = e->CallObjectMethod(r.object, frame, jlong(at), 3);
            if (failed(e) || !full) return {};
            small = e->CallStaticObjectMethod(bitmap, resize, full, outW, outH, JNI_TRUE);
            if (failed(e) || !small) return {};
            if (!e->IsSameObject(full, small)) e->CallVoidMethod(full, recycle);
        }
        if (failed(e) || !small) return {};
        int bw = e->CallIntMethod(small, width), bh = e->CallIntMethod(small, height);
        if (failed(e) || bw <= 0 || bh <= 0 || bw > 128 || bh > 128) return {};
        auto array = e->NewIntArray(bw*bh);
        if (failed(e) || !array) return {};
        e->CallVoidMethod(small, pixels, array, 0, bw, 0, 0, bw, bh);
        if (failed(e)) return {};
        std::vector<jint> argb(bw*bh);
        e->GetIntArrayRegion(array, 0, bw*bh, argb.data());
        e->CallVoidMethod(small, recycle);
        if (failed(e)) return {};
        Image out{bw,bh,{}};
        for (auto v : argb) out.pixels.push_back({uint8_t(v>>16),uint8_t(v>>8),uint8_t(v),255});
        return out;
    });
}
}

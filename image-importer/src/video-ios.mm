#include "video.hpp"
#import <AVFoundation/AVFoundation.h>
#import <CoreGraphics/CoreGraphics.h>

namespace mosaic::video {
Clip decode(std::filesystem::path const& path, Settings s, std::atomic_bool const& cancel) {
    @autoreleasepool {
        NSString* name = [[NSFileManager defaultManager]
            stringWithFileSystemRepresentation:path.c_str() length:path.native().size()];
        if (!name) return failure("Could not read this file name.");
        NSURL* url = [NSURL fileURLWithPath:name];
        AVURLAsset* asset = [AVURLAsset URLAssetWithURL:url
            options:@{AVURLAssetPreferPreciseDurationAndTimingKey:@YES}];
        double seconds = CMTimeGetSeconds(asset.duration);
        if (!std::isfinite(seconds) || seconds <= 0 || seconds > 1e10 || [asset tracksWithMediaType:AVMediaTypeVideo].count == 0)
            return failure("Choose a local video with a readable video track.");
        AVAssetImageGenerator* reader = [AVAssetImageGenerator assetImageGeneratorWithAsset:asset];
        reader.appliesPreferredTrackTransform = YES;
        reader.maximumSize = CGSizeMake(s.side,s.side);
        reader.requestedTimeToleranceBefore = kCMTimeZero;
        reader.requestedTimeToleranceAfter = kCMTimeZero;
        return sample(std::llround(seconds * second), s, cancel, [&](Time at) -> Image {
            @autoreleasepool {
                CGImageRef frame = [reader copyCGImageAtTime:CMTimeMake(at,second) actualTime:nullptr error:nullptr];
                if (!frame) return {};
                int w = int(CGImageGetWidth(frame)), h = int(CGImageGetHeight(frame));
                Image image{w,h,std::vector<Pixel>(size_t(w)*h)};
                auto colors = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
                auto context = colors ? CGBitmapContextCreate(image.pixels.data(),w,h,8,w*4,colors,
                    kCGImageAlphaNoneSkipLast | kCGBitmapByteOrder32Big) : nullptr;
                if (colors) CGColorSpaceRelease(colors);
                if (context) {
                    CGContextDrawImage(context,CGRectMake(0,0,w,h),frame);
                    CGContextRelease(context);
                } else image = {};
                CGImageRelease(frame);
                return image;
            }
        });
    }
}
}

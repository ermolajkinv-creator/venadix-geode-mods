// SPDX-License-Identifier: GPL-2.0-or-later OR LGPL-3.0-or-later

// Metal on iOS 16.6.1 (20G81) lacks these two NSError domains.
// Only RgfxMetalDevice+Unsupported uses them to report unsupported calls.
// Keep the definitions local to the iOS 16 bundle.
#import <Foundation/Foundation.h>

NSErrorDomain const MTLLogStateErrorDomain = @"MTLLogStateErrorDomain";
NSErrorDomain const MTLTensorDomain = @"MTLTensorDomain";

/*
	Copyright (C) 2015 Apple Inc. All Rights Reserved.
	See LICENSE.txt for this sample’s licensing information
	
	Abstract:
	Header for the embedded ResamplerFramework.
*/

#if TARGET_OS_IPHONE
@import UIKit;
#else
@import Foundation;
#endif

//! Project version number for ResamplerFramework.
FOUNDATION_EXPORT double ResamplerFramework_VersionNumber;

//! Project version string for ResamplerFramework.
FOUNDATION_EXPORT const unsigned char ResamplerFramework_VersionString[];

// In this header, you should import all the public headers of your framework using statements like #import <ResamplerFramework/PublicHeader.h>
#import <ResamplerFramework/ResamplerAU.h>

@class ResamplerViewController;

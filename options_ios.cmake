# This file is part of Desktop App Toolkit,
# a set of libraries for developing nice desktop applications.
#
# For license and copyright information please follow this link:
# https://github.com/desktop-app/legal/blob/master/LEGAL

target_include_directories(common_options SYSTEM
INTERFACE
    ${libs_loc}/local/include
)

target_compile_options(common_options
INTERFACE
    -pipe
    -Wall
    -Wextra
    -fPIE
    $<$<COMPILE_LANGUAGE:OBJC,OBJCXX>:-fobjc-weak>
    "$<$<COMPILE_LANGUAGE:CXX,OBJCXX>:SHELL:-Xclang -fno-pch-timestamp>"
    -fvisibility-inlines-hidden
    -fvisibility=hidden
    -Wno-unused-variable
    -Wno-unused-parameter
    -Wno-unused-function
    -Wno-deprecated-this-capture
    -Wno-switch
    -Wno-missing-field-initializers
    -Wno-sign-compare
    -Wno-shorten-64-to-32
)

target_link_frameworks(common_options
INTERFACE
    UIKit
    Foundation
    CoreFoundation
    CFNetwork
    CoreGraphics
    CoreImage
    CoreText
    CoreMedia
    CoreVideo
    CoreAudio
    CoreHaptics
    BackgroundTasks
    PushKit
    CallKit
    CoreLocation
    CoreMotion
    AudioToolbox
    VideoToolbox
    AVFoundation
    AVFAudio
    AVKit
    MediaPlayer
    QuartzCore
    Metal
    IOSurface
    IOKit
    OpenGLES
    ImageIO
    Security
    SystemConfiguration
    GSS
    Network
    UniformTypeIdentifiers
    Photos
    PhotosUI
    LocalAuthentication
    NaturalLanguage
    QuickLook
    SafariServices
    UserNotifications
    Vision
)

target_link_libraries(common_options
INTERFACE
    resolv
)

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
    -fPIC
    -fvisibility-inlines-hidden
    -fvisibility=hidden
    -Wno-unused-variable
    -Wno-unused-parameter
    -Wno-unused-function
    -Wno-deprecated-this-capture
    -Wno-switch
    -Wno-missing-field-initializers
    -Wno-sign-compare
)

target_link_libraries(common_options
INTERFACE
    android
    log
    dl
)

# libtier0.so - Android shim
#
# Mirrors the reference build: one file for the C entry points, one for the C++
# overloads, static libc++ so nothing extra has to be shipped.

add_library(tier0 SHARED
    tier0_android.cpp
    tier0_overloads.cpp
)

target_compile_options(tier0 PRIVATE
    -fno-exceptions
    -Wall
)

# -static-libstdc++ on the NDK maps to the static libc++ runtime, which is what
# makes libtier0.so self-contained (the reference lib does the same).
target_link_options(tier0 PRIVATE -static-libstdc++)
target_link_libraries(tier0 PRIVATE log)

set_target_properties(tier0 PROPERTIES
    PREFIX "lib"
    OUTPUT_NAME "tier0"
)

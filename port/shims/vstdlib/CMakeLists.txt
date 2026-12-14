# libvstdlib.so - Android shim
#
# CommandLine / KeyValuesSystem / random streams, plus the C++ runtime re-export
# the reference library provides. Msg() is left undefined on purpose: it is
# resolved from the preloaded libtier0.so at runtime (same as the reference).

add_library(vstdlib SHARED
    vstdlib_android.cpp
)

target_compile_options(vstdlib PRIVATE
    -fno-exceptions
    -Wall
)

target_link_options(vstdlib PRIVATE -static-libstdc++)

set_target_properties(vstdlib PROPERTIES
    PREFIX "lib"
    OUTPUT_NAME "vstdlib"
)

/*
 * Android replacement for tier1/processor_detect_linux.cpp.
 *
 * The public SDK file uses x86 inline assembly (cpuid). ARM builds do not have
 * that instruction; tier1 only asks these predicates for legacy MMX/SSE/3DNow
 * code-path selection, and the portable C++ fallbacks are always used here.
 */
#include <tier1/processor_detect.h>

bool CheckMMXTechnology(void)
{
    return false;
}

bool CheckSSETechnology(void)
{
    return false;
}

bool CheckSSE2Technology(void)
{
    return false;
}

bool Check3DNowTechnology(void)
{
    return false;
}

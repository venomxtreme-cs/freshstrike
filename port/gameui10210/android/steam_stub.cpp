/*
 * Offline Steamworks stand-in for GameUI build 10210.
 *
 * The full Valve tree pulls the Steam friends accessor from
 * CreateMultiplayerGameGameplayPage (local player name for the hostname
 * field). On Android there is no libsteam_api.so, so the three C entry points
 * the inline accessor imports are defined here, hidden inside libGameUI.so.
 *
 * The returned ISteamFriends pointer only needs GetPersonaName (first virtual
 * slot) for the one caller in this build. Returning a small, fixed name keeps
 * the Create Game hostname deterministic without touching the network.
 */
#include <stdint.h>

#if defined(__GNUC__)
#pragma GCC visibility push(hidden)
#endif

namespace
{
struct FakeSteamFriends
{
    void **vptr;
};

const char *SteamFriends_GetPersonaName(void *)
{
    return "Player";
}

void *g_fakeFriendsVtable[1] = { reinterpret_cast<void *>( &SteamFriends_GetPersonaName ) };
FakeSteamFriends g_fakeFriends = { g_fakeFriendsVtable };

struct SteamContextInitData
{
    void (*pfn)(void *);
    uintptr_t counter;
    void *result;
};
} // namespace

extern "C" int SteamAPI_GetHSteamUser()
{
    return 1;
}

extern "C" void *SteamInternal_ContextInit(void *pContextInitData)
{
    SteamContextInitData *data = reinterpret_cast<SteamContextInitData *>(pContextInitData);
    if (!data)
        return nullptr;
    if (data->counter == 0 && data->pfn)
        data->pfn(&data->result);
    ++data->counter;
    return data->result;
}

extern "C" void *SteamInternal_FindOrCreateUserInterface(int, const char *)
{
    return &g_fakeFriends;
}

#if defined(__GNUC__)
#pragma GCC visibility pop
#endif

/*
 * Minimal offline stand-in for the parts of the Steamworks SDK API that the
 * NextClient GameUI ServerBrowser still references.
 *
 * The Android client must not ship or load libsteam_api.so. Instead this
 * translation unit is compiled directly into libGameUI.so with hidden
 * visibility, so the few ServerBrowser call sites resolve internally and no
 * Steam symbols are exported or required from another library.
 *
 * Behaviour is purely offline:
 *   - game language is English
 *   - no Steam user / no DLC / no overlay
 *   - server browser favourite/history writes are accepted but not persisted
 *   - matchmaking queries complete immediately with no servers
 *
 * The symbol names/signatures come from the public SDK headers in
 * ncl-hl1-source-sdk/public/steam, so the rest of the port compiles unchanged.
 */
// Everything declared/defined in this TU is an internal implementation detail
// of libGameUI.so; keep it out of the dynamic export table.
#if defined(__GNUC__)
#pragma GCC visibility push(hidden)
#endif

#include <steam/steam_api.h>
#include <string.h>

namespace
{
class CSteamAppsStub : public ISteamApps
{
public:
    bool BIsSubscribed() override { return false; }
    bool BIsLowViolence() override { return false; }
    bool BIsCybercafe() override { return false; }
    bool BIsVACBanned() override { return false; }
    const char *GetCurrentGameLanguage() override { return "english"; }
    const char *GetAvailableGameLanguages() override { return "english"; }
    bool BIsSubscribedApp(AppId_t) override { return false; }
    bool BIsDlcInstalled(AppId_t) override { return false; }
    uint32 GetEarliestPurchaseUnixTime(AppId_t) override { return 0; }
    bool BIsSubscribedFromFreeWeekend() override { return false; }
    int GetDLCCount() override { return 0; }
    bool BGetDLCDataByIndex(int, AppId_t *, bool *, char *, int) override { return false; }
    void InstallDLC(AppId_t) override {}
    void UninstallDLC(AppId_t) override {}
    void RequestAppProofOfPurchaseKey(AppId_t) override {}
    bool GetCurrentBetaName(char *pchName, int cchNameBufferSize) override
    {
        if (pchName && cchNameBufferSize > 0)
            pchName[0] = 0;
        return false;
    }
    bool MarkContentCorrupt(bool) override { return false; }
    uint32 GetInstalledDepots(DepotId_t *, uint32) override { return 0; }
    uint32 GetAppInstallDir(AppId_t, char *pchFolder, uint32 cchFolderBufferSize) override
    {
        if (pchFolder && cchFolderBufferSize > 0)
            pchFolder[0] = 0;
        return 0;
    }
};

class CSteamUtilsStub : public ISteamUtils
{
public:
    uint32 GetSecondsSinceAppActive() override { return 0; }
    uint32 GetSecondsSinceComputerActive() override { return 0; }
    EUniverse GetConnectedUniverse() override { return k_EUniversePublic; }
    uint32 GetServerRealTime() override { return 0; }
    const char *GetIPCountry() override { return "US"; }
    bool GetImageSize(int, uint32 *, uint32 *) override { return false; }
    bool GetImageRGBA(int, uint8 *, int) override { return false; }
    bool GetCSERIPPort(uint32 *, uint16 *) override { return false; }
    uint8 GetCurrentBatteryPower() override { return 255; }
    uint32 GetAppID() override { return 10; }
    void SetOverlayNotificationPosition(ENotificationPosition) override {}
    bool IsAPICallCompleted(SteamAPICall_t, bool *pbFailed) override
    {
        if (pbFailed)
            *pbFailed = false;
        return true;
    }
    ESteamAPICallFailure GetAPICallFailureReason(SteamAPICall_t) override
    {
        return k_ESteamAPICallFailureNone;
    }
    bool GetAPICallResult(SteamAPICall_t, void *, int, int, bool *pbFailed) override
    {
        if (pbFailed)
            *pbFailed = false;
        return false;
    }
    void RunFrame() override {}
    uint32 GetIPCCallCount() override { return 0; }
    void SetWarningMessageHook(SteamAPIWarningMessageHook_t) override {}
    bool IsOverlayEnabled() override { return false; }
    bool BOverlayNeedsPresent() override { return false; }
    SteamAPICall_t CheckFileSignature(const char *) override { return k_uAPICallInvalid; }
    bool ShowGamepadTextInput(EGamepadTextInputMode, EGamepadTextInputLineMode,
                              const char *, uint32) override
    {
        return false;
    }
    uint32 GetEnteredGamepadTextLength() override { return 0; }
    bool GetEnteredGamepadTextInput(char *, uint32) override { return false; }
    const char *GetSteamUILanguage() override { return "english"; }
};

class CSteamMatchmakingStub : public ISteamMatchmaking
{
public:
    int GetFavoriteGameCount() override { return 0; }
    bool GetFavoriteGame(int, AppId_t *, uint32 *, uint16 *, uint16 *, uint32 *, uint32 *) override
    {
        return false;
    }
    int AddFavoriteGame(AppId_t, uint32, uint16, uint16, uint32, uint32) override { return 0; }
    bool RemoveFavoriteGame(AppId_t, uint32, uint16, uint16, uint32) override { return true; }
    SteamAPICall_t RequestLobbyList() override { return k_uAPICallInvalid; }
    void AddRequestLobbyListStringFilter(const char *, const char *, ELobbyComparison) override {}
    void AddRequestLobbyListNumericalFilter(const char *, int, ELobbyComparison) override {}
    void AddRequestLobbyListNearValueFilter(const char *, int) override {}
    void AddRequestLobbyListFilterSlotsAvailable(int) override {}
    void AddRequestLobbyListDistanceFilter(ELobbyDistanceFilter) override {}
    void AddRequestLobbyListResultCountFilter(int) override {}
    void AddRequestLobbyListCompatibleMembersFilter(CSteamID) override {}
    CSteamID GetLobbyByIndex(int) override { return CSteamID(); }
    SteamAPICall_t CreateLobby(ELobbyType, int) override { return k_uAPICallInvalid; }
    SteamAPICall_t JoinLobby(CSteamID) override { return k_uAPICallInvalid; }
    void LeaveLobby(CSteamID) override {}
    bool InviteUserToLobby(CSteamID, CSteamID) override { return false; }
    int GetNumLobbyMembers(CSteamID) override { return 0; }
    CSteamID GetLobbyMemberByIndex(CSteamID, int) override { return CSteamID(); }
    const char *GetLobbyData(CSteamID, const char *) override { return ""; }
    bool SetLobbyData(CSteamID, const char *, const char *) override { return false; }
    int GetLobbyDataCount(CSteamID) override { return 0; }
    bool GetLobbyDataByIndex(CSteamID, int, char *, int, char *, int) override { return false; }
    bool DeleteLobbyData(CSteamID, const char *) override { return false; }
    const char *GetLobbyMemberData(CSteamID, CSteamID, const char *) override { return ""; }
    void SetLobbyMemberData(CSteamID, const char *, const char *) override {}
    bool SendLobbyChatMsg(CSteamID, const void *, int) override { return false; }
    int GetLobbyChatEntry(CSteamID, int, CSteamID *, void *, int, EChatEntryType *) override
    {
        return 0;
    }
    bool RequestLobbyData(CSteamID) override { return false; }
    void SetLobbyGameServer(CSteamID, uint32, uint16, CSteamID) override {}
    bool GetLobbyGameServer(CSteamID, uint32 *, uint16 *, CSteamID *) override { return false; }
    bool SetLobbyMemberLimit(CSteamID, int) override { return false; }
    int GetLobbyMemberLimit(CSteamID) override { return 0; }
    bool SetLobbyType(CSteamID, ELobbyType) override { return false; }
    bool SetLobbyJoinable(CSteamID, bool) override { return false; }
    CSteamID GetLobbyOwner(CSteamID) override { return CSteamID(); }
    bool SetLobbyOwner(CSteamID, CSteamID) override { return false; }
    bool SetLinkedLobby(CSteamID, CSteamID) override { return false; }
};

class CSteamMatchmakingServersStub : public ISteamMatchmakingServers
{
public:
    HServerListRequest RequestInternetServerList(AppId_t, MatchMakingKeyValuePair_t **, uint32,
                                                 ISteamMatchmakingServerListResponse *) override
    {
        return nullptr;
    }
    HServerListRequest RequestLANServerList(AppId_t, ISteamMatchmakingServerListResponse *) override
    {
        return nullptr;
    }
    HServerListRequest RequestFriendsServerList(AppId_t, MatchMakingKeyValuePair_t **, uint32,
                                                 ISteamMatchmakingServerListResponse *) override
    {
        return nullptr;
    }
    HServerListRequest RequestFavoritesServerList(AppId_t, MatchMakingKeyValuePair_t **, uint32,
                                                  ISteamMatchmakingServerListResponse *) override
    {
        return nullptr;
    }
    HServerListRequest RequestHistoryServerList(AppId_t, MatchMakingKeyValuePair_t **, uint32,
                                                ISteamMatchmakingServerListResponse *) override
    {
        return nullptr;
    }
    HServerListRequest RequestSpectatorServerList(AppId_t, MatchMakingKeyValuePair_t **, uint32,
                                                  ISteamMatchmakingServerListResponse *) override
    {
        return nullptr;
    }
    void ReleaseRequest(HServerListRequest) override {}
    gameserveritem_t *GetServerDetails(HServerListRequest, int) override { return nullptr; }
    void CancelQuery(HServerListRequest) override {}
    void RefreshQuery(HServerListRequest) override {}
    bool IsRefreshing(HServerListRequest) override { return false; }
    int GetServerCount(HServerListRequest) override { return 0; }
    void RefreshServer(HServerListRequest, int) override {}
    HServerQuery PingServer(uint32, uint16, ISteamMatchmakingPingResponse *) override { return 0; }
    HServerQuery PlayerDetails(uint32, uint16, ISteamMatchmakingPlayersResponse *) override { return 0; }
    HServerQuery ServerRules(uint32, uint16, ISteamMatchmakingRulesResponse *) override { return 0; }
    void CancelServerQuery(HServerQuery) override {}
};

CSteamAppsStub g_SteamAppsStub;
CSteamUtilsStub g_SteamUtilsStub;
CSteamMatchmakingStub g_SteamMatchmakingStub;
CSteamMatchmakingServersStub g_SteamMatchmakingServersStub;
}

#define NK_STEAM_INTERNAL __attribute__((visibility("hidden")))

extern "C" NK_STEAM_INTERNAL ISteamApps *SteamApps()
{
    return &g_SteamAppsStub;
}

extern "C" NK_STEAM_INTERNAL ISteamUtils *SteamUtils()
{
    return &g_SteamUtilsStub;
}

extern "C" NK_STEAM_INTERNAL ISteamMatchmaking *SteamMatchmaking()
{
    return &g_SteamMatchmakingStub;
}

extern "C" NK_STEAM_INTERNAL ISteamMatchmakingServers *SteamMatchmakingServers()
{
    return &g_SteamMatchmakingServersStub;
}

#if defined(__GNUC__)
#pragma GCC visibility pop
#endif

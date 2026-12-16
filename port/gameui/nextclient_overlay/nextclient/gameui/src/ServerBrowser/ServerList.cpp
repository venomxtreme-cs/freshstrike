#include "ServerList.h"

#include <GameUi.h>
#include <next_engine_mini/MatchmakingServersInterface.h>

namespace
{
MatchmakingServersInterface* GetMatchmakingServers()
{
    EngineMiniInterface* engine_mini = EngineMini();
    return engine_mini ? engine_mini->GetSteamMatchmakingServers() : nullptr;
}

AppId_t GetSteamAppId()
{
    ISteamUtils* utils = SteamUtils();
    return utils ? utils->GetAppID() : AppId_t(0);
}
}

CServerList::CServerList(IServerRefreshResponse *response_target) :
    response_target_(response_target)
{

}

CServerList::~CServerList()
{
    Clear();
}

void CServerList::RequestFavorites(MatchMakingKeyValuePair_t **ppchFilters, uint32 nFilters)
{
    Clear();

    MatchmakingServersInterface* servers = GetMatchmakingServers();
    if (servers == nullptr)
        return;

    server_list_request_ = servers->RequestFavoritesServerList(GetSteamAppId(), ppchFilters, nFilters, this);
}

void CServerList::RequestInternet(MatchMakingKeyValuePair_t **ppchFilters, uint32 nFilters)
{
    Clear();

    MatchmakingServersInterface* servers = GetMatchmakingServers();
    if (servers == nullptr)
        return;

    server_list_request_ = servers->RequestInternetServerList(GetSteamAppId(), ppchFilters, nFilters, this);
}

void CServerList::RequestUnique(MatchMakingKeyValuePair_t **ppchFilters, uint32 nFilters)
{
    Clear();
}

void CServerList::RequestHistory(MatchMakingKeyValuePair_t **ppchFilters, uint32 nFilters)
{
    Clear();

    MatchmakingServersInterface* servers = GetMatchmakingServers();
    if (servers == nullptr)
        return;

    server_list_request_ = servers->RequestHistoryServerList(GetSteamAppId(), ppchFilters, nFilters, this);
}

void CServerList::RequestFriends(MatchMakingKeyValuePair_t **ppchFilters, uint32 nFilters)
{
    Clear();

    MatchmakingServersInterface* servers = GetMatchmakingServers();
    if (servers == nullptr)
        return;

    server_list_request_ = servers->RequestFriendsServerList(GetSteamAppId(), ppchFilters, nFilters, this);
}

void CServerList::RequestLan()
{
    Clear();

    MatchmakingServersInterface* servers = GetMatchmakingServers();
    if (servers == nullptr)
        return;

    server_list_request_ = servers->RequestLANServerList(GetSteamAppId(), this);
}

bool CServerList::IsServerExists(int iServer)
{
    return servers_.count(iServer) > 0;
}

serveritem_t &CServerList::GetServer(int iServer)
{
    return servers_.at(iServer);
}

unsigned int CServerList::ServerCount()
{
    if (server_list_request_ == nullptr)
        return 0;

    MatchmakingServersInterface* servers = GetMatchmakingServers();
    if (servers == nullptr)
        return 0;

    return servers->GetServerCount(server_list_request_);
}

uint32_t CServerList::get_revision() const
{
    return revision_;
}

void CServerList::StartRefreshServer(int iServer)
{
    if (server_list_request_ == nullptr)
        return;

    if (servers_.count(iServer) == 0)
        return;

    MatchmakingServersInterface* servers = GetMatchmakingServers();
    if (servers == nullptr)
        return;

    servers->RefreshServer(server_list_request_, iServer);
}

void CServerList::StartRefresh()
{
    if (server_list_request_ == nullptr)
        return;

    MatchmakingServersInterface* servers = GetMatchmakingServers();
    if (servers == nullptr)
        return;

    servers->RefreshQuery(server_list_request_);
}

void CServerList::StopRefresh(IGameList::CancelQueryReason reason)
{
    if (server_list_request_ == nullptr)
        return;

    MatchmakingServersInterface* servers = GetMatchmakingServers();
    if (servers == nullptr)
        return;

    servers->CancelQuery(server_list_request_);
}

void CServerList::Clear()
{
    if (server_list_request_ == nullptr)
        return;

    MatchmakingServersInterface* servers = GetMatchmakingServers();
    if (servers != nullptr)
    {
        if (IsRefreshing())
            servers->CancelQuery(server_list_request_);

        servers->ReleaseRequest(server_list_request_);
    }

    server_list_request_ = nullptr;
    servers_.clear();
    revision_++;
}

bool CServerList::IsRefreshing()
{
    if (server_list_request_ == nullptr)
        return false;

    MatchmakingServersInterface* servers = GetMatchmakingServers();
    if (servers == nullptr)
        return false;

    return servers->IsRefreshing(server_list_request_);
}

std::unordered_map<int, serveritem_t>::iterator CServerList::begin()
{
    return servers_.begin();
}

std::unordered_map<int, serveritem_t>::iterator CServerList::end()
{
    return servers_.end();
}

void CServerList::ServerResponded(HServerListRequest hRequest, int iServer)
{
    if (server_list_request_ != hRequest)
        return;

    UpdateServerItem(true, iServer);

    if (response_target_ != nullptr && servers_.count(iServer) != 0)
        response_target_->ServerResponded(servers_.at(iServer));
}

void CServerList::ServerFailedToRespond(HServerListRequest hRequest, int iServer)
{
    if (server_list_request_ != hRequest)
        return;

    UpdateServerItem(false, iServer);

    if (response_target_ != nullptr && servers_.count(iServer) != 0)
        response_target_->ServerFailedToRespond(servers_.at(iServer));
}

void CServerList::RefreshComplete(HServerListRequest hRequest, EMatchMakingServerResponse response)
{
    if (server_list_request_ != hRequest)
        return;

    if (response_target_ != nullptr)
        response_target_->RefreshComplete();
}

void CServerList::UpdateServerItem(bool successful_response, int iServer)
{
    MatchmakingServersInterface* servers = GetMatchmakingServers();
    if (servers == nullptr)
        return;

    gameserveritem_t* server_details = servers->GetServerDetails(server_list_request_, iServer);
    if (server_details == nullptr)
        return;

    ServerDetailsNext next_details{};
    servers->GetServerDetailsNext(server_list_request_, iServer, &next_details);

    if (servers_.contains(iServer))
    {
        servers_.at(iServer).gs = *server_details;
        servers_.at(iServer).next_details = next_details;
        servers_.at(iServer).hadSuccessfulResponse = successful_response;
    }
    else
    {
        servers_.emplace(iServer, serveritem_t(successful_response, iServer, *server_details, next_details));
    }

    revision_++;
}

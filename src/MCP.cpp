#include "MCP.h"

namespace {
    MoreRagdollAPI::Interface* api = nullptr;
    bool unavailableLogged = false;

    constexpr float kRagdollHoldSeconds = 0.5F;

    void LogUnavailableOnce(std::string_view reason)
    {
        if (!unavailableLogged) {
            logger::error("More Ragdoll API is unavailable: {}.", reason);
            unavailableLogged = true;
        }
    }
}

bool FreeFall::MoreRagdollClient::Initialize()
{
    if (api) {
        return true;
    }

    const auto module = GetModuleHandleW(L"MoreRagdoll.dll");
    if (!module) {
        LogUnavailableOnce("MoreRagdoll.dll is not loaded");
        return false;
    }

    const auto getInterface = reinterpret_cast<MoreRagdollAPI::GetInterface_t>(
        GetProcAddress(module, "GetMoreRagdollAPI"));
    if (!getInterface) {
        LogUnavailableOnce("GetMoreRagdollAPI export was not found");
        return false;
    }

    auto* candidate = getInterface();
    if (!candidate || candidate->GetVersion() != MoreRagdollAPI::API_VERSION) {
        LogUnavailableOnce("exact API version 1 is required");
        return false;
    }

    api = candidate;
    unavailableLogged = false;
    logger::info("Connected to More Ragdoll API version {}.", api->GetVersion());
    return true;
}

bool FreeFall::MoreRagdollClient::StartRagdoll(RE::FormID actorFormID)
{
    if (actorFormID == 0 || (!api && !Initialize())) {
        return false;
    }

    // Releasing without forcing GetUp lets Skyrim keep the actor ragdolled
    // while airborne and recover naturally after ground contact.
    return api->StartRagdoll(actorFormID, kRagdollHoldSeconds, false);
}

bool FreeFall::MoreRagdollClient::IsHeld(RE::FormID actorFormID)
{
    return actorFormID != 0 && api && api->IsHeld(actorFormID);
}

bool FreeFall::MoreRagdollClient::IsAvailable()
{
    return api != nullptr;
}

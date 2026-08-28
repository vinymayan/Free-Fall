#include "logger.h"
#include "Events.h"
#include "MCP.h"
#include "Manager.h"
#include "Settings.h"

void OnMessage(SKSE::MessagingInterface::Message* message) {
    if (!message) {
        return;
    }

    if (message->type == SKSE::MessagingInterface::kPostLoad) {
        FreeFall::MoreRagdollClient::Initialize();
        FreeFall::Settings::RegisterMenu();
    } else if (message->type == SKSE::MessagingInterface::kDataLoaded) {
        FreeFall::Settings::Load();
        RE::ScriptEventSourceHolder::GetSingleton()->AddEventSink(
            FreeFall::Events::PC3DLoadEventHandler::GetSingleton());
        logger::info("[Actor3DLoadEventHandler] Free Fall PC3D load sink registered.");
    }

    if (message->type == SKSE::MessagingInterface::kNewGame ||
        message->type == SKSE::MessagingInterface::kPostLoadGame) {
        FreeFall::Manager::Reset();
        if (auto* player = RE::PlayerCharacter::GetSingleton()) {
            FreeFall::Events::ScheduleSinkRegistration(player);
        }
    }
}

SKSEPluginLoad(const SKSE::LoadInterface *skse) {

    SetupLog();
    logger::info("Free Fall plugin loaded.");
    SKSE::Init(skse);
    SKSE::GetMessagingInterface()->RegisterListener(OnMessage);
    return true;
}

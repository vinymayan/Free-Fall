#include "Events.h"

#include "DelayedDispatcher.h"
#include "Manager.h"

RE::BSEventNotifyControl FreeFall::Events::FreeFallSink::ProcessEvent(
    const RE::BSAnimationGraphEvent* event,
    RE::BSTEventSource<RE::BSAnimationGraphEvent>*)
{
    if (!event || !event->holder) {
        return RE::BSEventNotifyControl::kContinue;
    }

    auto* actor = event->holder->As<RE::Actor>();
    if (!actor) {
        return RE::BSEventNotifyControl::kContinue;
    }

    const RE::FormID actorFormID = actor->GetFormID();
    const std::string_view eventName = event->tag;
    if (eventName == "JumpFall") {
        SKSE::GetTaskInterface()->AddTask([actorFormID] {
            Manager::HandleJumpFall(actorFormID);
        });
    } else if (eventName.starts_with("JumpLand")) {
        SKSE::GetTaskInterface()->AddTask([actorFormID] {
            Manager::HandleLanding(actorFormID);
        });
    }

    return RE::BSEventNotifyControl::kContinue;
}

namespace FreeFall::Events {
    void ScheduleSinkRegistration(RE::Actor* actor, int attempts)
    {
        if (attempts > 20) {
            SKSE::log::critical(
                "[Actor3DLoadEventHandler] Giving up after {} attempts for actor {:08X}.",
                attempts,
                actor->GetFormID());
            return;
        }

        auto actorHandle = actor->CreateRefHandle();

        Utils::DelayedDispatcher::Get().PostDelayed(std::chrono::milliseconds(100), [actorHandle, attempts]() {
            SKSE::GetTaskInterface()->AddTask([actorHandle, attempts]() {
                if (!actorHandle) return;
                if (!actorHandle.get()) return;

                auto actor = actorHandle.get();

                RE::BSTSmartPointer<RE::BSAnimationGraphManager> graphManager;
                actor->GetAnimationGraphManager(graphManager);

                if (graphManager) {
                    actor->RemoveAnimationGraphEventSink(FreeFallSink::GetSingleton());
                    actor->AddAnimationGraphEventSink(FreeFallSink::GetSingleton());
                } else {
                    // Graph is still null; retry using the same cycle as Dodge for All.
                    ScheduleSinkRegistration(actor.get(), attempts + 1);
                }
            });
        });
    }
}

RE::BSEventNotifyControl FreeFall::Events::PC3DLoadEventHandler::ProcessEvent(
    const RE::TESObjectLoadedEvent* event,
    RE::BSTEventSource<RE::TESObjectLoadedEvent>*)
{
    if (!event || !event->loaded) {
        return RE::BSEventNotifyControl::kContinue;
    }

    // As in Dodge for All, resolve the exact form reported by the load event.
    auto* form = RE::TESForm::LookupByID(event->formID);
    if (!form) return RE::BSEventNotifyControl::kContinue;

    auto* actor = form->As<RE::Actor>();

    if (actor) {
        ScheduleSinkRegistration(actor, 0);
    }

    return RE::BSEventNotifyControl::kContinue;
}

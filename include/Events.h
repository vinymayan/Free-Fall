#pragma once

namespace FreeFall::Events {
    void ScheduleSinkRegistration(RE::Actor* actor, int attempts = 0);

    class FreeFallSink : public RE::BSTEventSink<RE::BSAnimationGraphEvent> {
    public:
        static FreeFallSink* GetSingleton()
        {
            static FreeFallSink singleton;
            return &singleton;
        }

        RE::BSEventNotifyControl ProcessEvent(
            const RE::BSAnimationGraphEvent* event,
            RE::BSTEventSource<RE::BSAnimationGraphEvent>*) override;
    };

    class PC3DLoadEventHandler : public RE::BSTEventSink<RE::TESObjectLoadedEvent> {
    public:
        static PC3DLoadEventHandler* GetSingleton()
        {
            static PC3DLoadEventHandler singleton;
            return &singleton;
        }

        RE::BSEventNotifyControl ProcessEvent(
            const RE::TESObjectLoadedEvent* event,
            RE::BSTEventSource<RE::TESObjectLoadedEvent>*) override;
    };
}

#pragma once

namespace FreeFall::Manager {
    enum class FallState : std::uint8_t {
        kIdle,
        kTiming,
        kTriggered
    };

    void HandleJumpFall(RE::FormID actorFormID);
    void HandleLanding(RE::FormID actorFormID);
    void Reset();

    [[nodiscard]] bool IsActorFalling(RE::Actor* actor);
    [[nodiscard]] FallState GetState();
}

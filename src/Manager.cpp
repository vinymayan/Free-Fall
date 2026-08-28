#include "Manager.h"

#include "DelayedDispatcher.h"
#include "MCP.h"
#include "Settings.h"

namespace {
    using Clock = std::chrono::steady_clock;

    constexpr auto kTickInterval = std::chrono::milliseconds(50);
    constexpr auto kDescentConfirmationWindow = std::chrono::milliseconds(500);
    constexpr float kMinimumDownwardVelocity = -0.01F;

    std::mutex stateMutex;
    FreeFall::Manager::FallState state = FreeFall::Manager::FallState::kIdle;
    std::uint64_t generation = 0;
    RE::FormID activeActorFormID = 0;
    float elapsedFallingSeconds = 0.0F;
    Clock::time_point lastTick{};
    Clock::time_point jumpFallReceivedAt{};
    bool descentConfirmed = false;

    bool IsAlive(RE::Actor* actor)
    {
        if (!actor || actor->IsDead()) {
            return false;
        }
        const auto lifeState = actor->GetLifeState();
        return lifeState != RE::ACTOR_LIFE_STATE::kDead &&
               lifeState != RE::ACTOR_LIFE_STATE::kDying;
    }

    void ResetLocked()
    {
        state = FreeFall::Manager::FallState::kIdle;
        activeActorFormID = 0;
        elapsedFallingSeconds = 0.0F;
        lastTick = {};
        jumpFallReceivedAt = {};
        descentConfirmed = false;
        ++generation;
    }

    float GetVerticalVelocity(RE::Actor* actor)
    {
        if (!actor) {
            return 0.0F;
        }
        RE::NiPoint3 velocity{};
        actor->GetLinearVelocity(velocity);
        return velocity.z;
    }

    void ScheduleTick(
        RE::ActorHandle actorHandle,
        RE::FormID actorFormID,
        std::uint64_t expectedGeneration);

    void Tick(
        RE::ActorHandle actorHandle,
        RE::FormID actorFormID,
        std::uint64_t expectedGeneration)
    {
        const auto actor = actorHandle.get();
        if (!actor || actor->GetFormID() != actorFormID || !IsAlive(actor.get())) {
            std::scoped_lock lock(stateMutex);
            if (generation == expectedGeneration && activeActorFormID == actorFormID) {
                ResetLocked();
            }
            return;
        }

        bool shouldTrigger = false;
        bool shouldContinue = false;
        {
            std::scoped_lock lock(stateMutex);
            if (generation != expectedGeneration ||
                activeActorFormID != actorFormID ||
                state == FreeFall::Manager::FallState::kIdle) {
                return;
            }

            if (!FreeFall::Settings::IsEnabled()) {
                ResetLocked();
                return;
            }

            const auto now = Clock::now();
            if (state == FreeFall::Manager::FallState::kTriggered) {
                const bool stillBusy = actor->IsInMidair() ||
                                       actor->IsInRagdollState() ||
                                       FreeFall::MoreRagdollClient::IsHeld(actorFormID);
                if (!stillBusy) {
                    ResetLocked();
                    return;
                }
                shouldContinue = true;
            } else if (RE::UI::GetSingleton() && RE::UI::GetSingleton()->GameIsPaused()) {
                lastTick = now;
                shouldContinue = true;
            } else if (!FreeFall::Manager::IsActorFalling(actor.get())) {
                if (!descentConfirmed && now - jumpFallReceivedAt <= kDescentConfirmationWindow) {
                    lastTick = now;
                    shouldContinue = true;
                } else {
                    ResetLocked();
                    return;
                }
            } else {
                if (!descentConfirmed) {
                    descentConfirmed = true;
                    lastTick = now;
                } else {
                    elapsedFallingSeconds += std::chrono::duration<float>(now - lastTick).count();
                    lastTick = now;
                }

                if (elapsedFallingSeconds >= FreeFall::Settings::GetFallTimeSeconds()) {
                    state = FreeFall::Manager::FallState::kTriggered;
                    shouldTrigger = true;
                }
                shouldContinue = true;
            }
        }

        if (shouldTrigger && !FreeFall::MoreRagdollClient::StartRagdoll(actorFormID)) {
            logger::error("More Ragdoll rejected the Free Fall request for actor {:08X}.", actorFormID);
        }

        if (shouldContinue) {
            ScheduleTick(actorHandle, actorFormID, expectedGeneration);
        }
    }

    void ScheduleTick(
        RE::ActorHandle actorHandle,
        RE::FormID actorFormID,
        std::uint64_t expectedGeneration)
    {
        Utils::DelayedDispatcher::Get().PostDelayed(
            kTickInterval,
            [actorHandle, actorFormID, expectedGeneration] {
                SKSE::GetTaskInterface()->AddTask([actorHandle, actorFormID, expectedGeneration] {
                    Tick(actorHandle, actorFormID, expectedGeneration);
                });
            });
    }
}

bool FreeFall::Manager::IsActorFalling(RE::Actor* actor)
{
    if (!actor || !actor->IsInMidair() || actor->IsInRagdollState()) {
        return false;
    }

    const float velocityZ = GetVerticalVelocity(actor);
    return std::isfinite(velocityZ) && velocityZ < kMinimumDownwardVelocity;
}

void FreeFall::Manager::HandleJumpFall(RE::FormID actorFormID)
{
    auto* actor = RE::TESForm::LookupByID<RE::Actor>(actorFormID);
    auto* player = RE::PlayerCharacter::GetSingleton();

    // The sink is actor-agnostic. Current gameplay scope remains player-only;
    // this is the single point to expand when NPC support is implemented.
    if (!actor || !player || actorFormID != player->GetFormID() || !Settings::IsEnabled()) {
        return;
    }

    std::uint64_t newGeneration = 0;
    {
        std::scoped_lock lock(stateMutex);
        if (state != FallState::kIdle) {
            return;
        }

        state = FallState::kTiming;
        activeActorFormID = actorFormID;
        elapsedFallingSeconds = 0.0F;
        lastTick = Clock::now();
        jumpFallReceivedAt = lastTick;
        descentConfirmed = false;
        newGeneration = ++generation;
    }

    ScheduleTick(actor->GetHandle(), actorFormID, newGeneration);
}

void FreeFall::Manager::HandleLanding(RE::FormID actorFormID)
{
    std::scoped_lock lock(stateMutex);
    if (state != FallState::kIdle && activeActorFormID == actorFormID) {
        ResetLocked();
    }
}

void FreeFall::Manager::Reset()
{
    std::scoped_lock lock(stateMutex);
    ResetLocked();
}

FreeFall::Manager::FallState FreeFall::Manager::GetState()
{
    std::scoped_lock lock(stateMutex);
    return state;
}

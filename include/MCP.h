#pragma once

#include "MoreRagdollAPI.h"

namespace FreeFall::MoreRagdollClient {
    bool Initialize();
    bool StartRagdoll(RE::FormID actorFormID);
    bool IsHeld(RE::FormID actorFormID);
    bool IsAvailable();
}

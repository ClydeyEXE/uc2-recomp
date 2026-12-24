// UC_VIEW: a file with a line a frame of what the first player's view hangs on and which way it is turned, for tests that
// compare a cutscene with the mouse moved and not
#include <cstdio>
#include <cstdlib>

#include "game/script.h"

#include "game/recomp_menu.h"

void uc::ViewProbe(X86Context& ctx) {
    static const char* path = std::getenv("UC_VIEW");
    static std::FILE* f = path ? std::fopen(path, "w") : nullptr;
    uint32_t player = ue::LocalPlayer();
    if (!f || !player) return;
    static int frame = 0;
    uint32_t target = ue::Get<uint32_t>(player, "ViewTarget"), pawn = ue::Get<uint32_t>(player, "Pawn"),
             level = ue::Get<uint32_t>(player, "Level");
    auto turn = [](uint32_t o) {
        uint32_t at = o ? ue::Offset(o, "Rotation") : 0;
        return at ? ue::At<int>(o + at) : nullptr;
    };
    int *p = turn(player), *t = turn(target);
    std::fprintf(f, "%d %.3f state %s target %s interp %d %d scene %s rot %d %d target %d %d fov %.1f lock %X pawn %d on %s\n", frame++,
                 ue::Get<float>(level, "TimeSeconds"), ue::NameText(ue::Invoke(ctx, player, "GetStateName")),
                 target ? ue::Name(ue::Class(target)) : "-", ue::GetBool(player, "bInterpolating"),
                 target ? ue::GetBool(target, "bInterpolating") : 0,
                 pawn && ue::Get<uint32_t>(pawn, "CurrentSceneManager") ? ue::Name(ue::Get<uint32_t>(pawn, "CurrentSceneManager")) : "-",
                 p ? p[0] & 65535 : 0, p ? p[1] & 65535 : 0, t ? t[0] & 65535 : 0, t ? t[1] & 65535 : 0,
                 ue::Get<float>(player, "FOVAngle"),
                 ue::Get<uint32_t>(player, "MasterHijackKey"), pawn != 0,
                 ue::GetBool(player, "bIsLocked") ? "locked" : ue::GetBool(player, "bWantsToLock") ? "wants" : "free");
    if (frame % 30 == 0) std::fflush(f);
}

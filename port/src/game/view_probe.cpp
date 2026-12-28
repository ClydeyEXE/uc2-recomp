// UC_VIEW: a file with a line a frame of what the first player's view hangs on and which way it is turned, for tests that
// compare a cutscene with the mouse moved and not. UC_VIEW_FIELDS: names of values, by commas, to add from the player's
// controller (C), pawn (P) and weapon (W), as many of the three as have one of that name
#include <cstdio>
#include <cstdlib>
#include <sstream>
#include <string>
#include <vector>

#include "game/script.h"

#include "game/recomp_menu.h"

using namespace uc;

static void Fields(std::FILE* f, char who, uint32_t object) {
    static const std::vector<std::string> names = [] {
        std::vector<std::string> v;
        const char* e = std::getenv("UC_VIEW_FIELDS");
        std::stringstream all(e ? e : "");
        for (std::string n; std::getline(all, n, ',');) v.push_back(n);
        return v;
    }();
    for (const std::string& n : names) {
        uint32_t property = object ? ue::Property(ue::Class(object), n.c_str()) : 0, at = property ? ue::Offset(object, n.c_str()) : 0;
        if (!at) continue;
        const std::string kind = ue::Name(ue::Class(property));
        std::fprintf(f, " %c.%s=", who, n.c_str());
        if (kind == "FloatProperty") std::fprintf(f, "%.4f", *ue::At<float>(object + at));
        else if (kind == "IntProperty") std::fprintf(f, "%d", *ue::At<int>(object + at));
        else if (kind == "ByteProperty") std::fprintf(f, "%d", *ue::At<uint8_t>(object + at));
        else if (kind == "BoolProperty") std::fprintf(f, "%d", ue::GetBool(object, n.c_str()));
        else if (kind == "StructProperty") {
            const float* v = ue::At<float>(object + at);
            std::fprintf(f, "%.2f/%.2f/%.2f", v[0], v[1], v[2]);
        } else {
            uint32_t v = *ue::At<uint32_t>(object + at);
            std::fprintf(f, "%s", kind != "ObjectProperty" ? kind.c_str() : v ? ue::Name(ue::Class(v)) : "-");
        }
    }
}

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
    std::fprintf(f, "%d %.3f state %s target %s interp %d %d scene %s rot %d %d target %d %d fov %.1f lock %X pawn %d on %s", frame++,
                 ue::Get<float>(level, "TimeSeconds"), ue::NameText(ue::Invoke(ctx, player, "GetStateName")),
                 target ? ue::Name(ue::Class(target)) : "-", ue::GetBool(player, "bInterpolating"),
                 target ? ue::GetBool(target, "bInterpolating") : 0,
                 pawn && ue::Get<uint32_t>(pawn, "CurrentSceneManager") ? ue::Name(ue::Get<uint32_t>(pawn, "CurrentSceneManager")) : "-",
                 p ? p[0] & 65535 : 0, p ? p[1] & 65535 : 0, t ? t[0] & 65535 : 0, t ? t[1] & 65535 : 0,
                 ue::Get<float>(player, "FOVAngle"),
                 ue::Get<uint32_t>(player, "MasterHijackKey"), pawn != 0,
                 ue::GetBool(player, "bIsLocked") ? "locked" : ue::GetBool(player, "bWantsToLock") ? "wants" : "free");
    Fields(f, 'C', player), Fields(f, 'P', pawn), Fields(f, 'W', pawn ? ue::Get<uint32_t>(pawn, "Weapon") : 0);
    std::fputc('\n', f);
    if (frame % 30 == 0) std::fflush(f);
}

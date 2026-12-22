// UC_CONSOLE: a file whose text is run as a console command each time it changes, for tests that change map in one run
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#include "game/recomp_menu.h"
#include "game/script.h"

// "node n yaw pitch": the player to the level's nth path node, looking that way (65536 a turn)
static void GoToNode(X86Context& ctx, const char* text) {
    unsigned want = 0;
    int yaw = 0, pitch = 0;
    std::sscanf(text, "%u %d %d", &want, &yaw, &pitch);
    uint32_t player = uc::ue::LocalPlayer(), pawn = uc::ue::Get<uint32_t>(player, "Pawn"), node = 0;
    unsigned n = 0;
    for (uint32_t i = 0; i < uc::ue::ObjectCount(); i++) {
        uint32_t o = uc::ue::Object(i);
        if (!o || !uc::ue::IsA(o, "NavigationPoint") || !uc::ue::Get<uint32_t>(o, "Region")) continue;
        if (n++ == want) node = o;
    }
    LOGI("uc: node %u of %u: %08X", want, n, node);
    if (!node || !pawn) return;
    struct { float at[3]; int turn[3]; } to{{}, {pitch, yaw, 0}};
    std::memcpy(to.at, uc::ue::At<float>(node + uc::ue::Offset(node, "Location")), sizeof(to.at));
    uc::ue::Call(ctx, player, "ClientSetLocation", &to, sizeof(to));
}

// "foe ahead aside": the player to that far in front of and beside the first opponent, who is held there
static void GoToFoe(X86Context& ctx, const char* text) {
    float ahead = 600, aside = 0;
    std::sscanf(text, "%f %f", &ahead, &aside);
    uint32_t player = uc::ue::LocalPlayer(), pawn = uc::ue::Get<uint32_t>(player, "Pawn"), foe = 0;
    auto team = [](uint32_t p) {
        uint32_t info = uc::ue::Get<uint32_t>(p, "PlayerReplicationInfo");
        return info ? uc::ue::Get<uint32_t>(info, "Team") : 0u;
    };
    for (uint32_t i = 0; i < uc::ue::ObjectCount() && !foe; i++) {
        uint32_t o = uc::ue::Object(i);
        if (o && o != pawn && uc::ue::IsA(o, "Pawn") && uc::ue::Get<uint32_t>(o, "Controller") &&
            uc::ue::Get<uint32_t>(o, "Controller") != player && uc::ue::Get<int>(o, "Health") > 0 &&
            (!team(pawn) || team(o) != team(pawn)))
            foe = o;
    }
    if (!foe || !pawn) return;
    struct { float at[3]; int turn[3]; } to{{}, {0, 0, 0}};
    std::memcpy(to.at, uc::ue::At<float>(foe + uc::ue::Offset(foe, "Location")), sizeof(to.at));
    int faces = uc::ue::At<int>(foe + uc::ue::Offset(foe, "Rotation"))[1];
    float yaw = float(faces) * 3.14159265f / 32768;
    to.at[0] += std::cos(yaw) * ahead - std::sin(yaw) * aside;
    to.at[1] += std::sin(yaw) * ahead + std::cos(yaw) * aside;
    to.turn[1] = faces + 32768;
    uc::ue::Call(ctx, player, "ClientSetLocation", &to, sizeof(to));
    uc::ue::Set(foe, "GroundSpeed", 0.0f);
    uc::ue::Set(foe, "Health", 9999);
    uc::ue::Set(pawn, "Health", 9999);
}

void uc::ConsoleTick(X86Context& ctx) {
    static const char* path = std::getenv("UC_CONSOLE");
    if (!path) return;
    static int frame = 0;
    static std::string last;
    if (++frame % 6) return;
    std::FILE* f = std::fopen(path, "rb");
    if (!f) return;
    char text[256]{};
    size_t n = std::fread(text, 1, sizeof(text) - 1, f);
    std::fclose(f);
    std::string command(text, n);
    if (command == last || command.empty()) return;
    last = command;
    LOGI("uc: console: %s", command.c_str());
    while (!command.empty() && command.back() == ' ') command.pop_back();
    if (command.starts_with("open "))  // the console's own open is not in this build
        uc::ue::Invoke(ctx, uc::ue::LocalPlayer(), "ClientTravel", {{"URL", command.substr(5)}});
    else if (command == "ammo")
        for (const char* kind : {"EnergyAmmo", "ExplosiveAmmo"}) {
            uint32_t pawn = uc::ue::Get<uint32_t>(uc::ue::LocalPlayer(), "Pawn");
            uc::ue::Set(pawn, (std::string(kind) + "Amount").c_str(), uc::ue::Get<float>(pawn, (std::string("Max") + kind).c_str()));
        }
    else if (uint32_t pawn = uc::ue::Get<uint32_t>(uc::ue::LocalPlayer(), "Pawn"); command.starts_with("power"))
        // as often as asked: "power 2"
        uc::ue::Set(pawn, "Adrenaline", 100.0f), uc::ue::Set(pawn, "Health", 9999);
    else if (command == "stun")  // locking on stuns
        uc::ue::SetBool(uc::ue::LocalPlayer(), "bStunLockedEnemyCheat", true);
    else if (command.starts_with("foe "))
        GoToFoe(ctx, command.c_str() + 4);
    else if (command.starts_with("scene "))  // a lesson of the tutorial, from 0
        for (uint32_t i = 0; i < uc::ue::ObjectCount(); i++) {
            uint32_t o = uc::ue::Object(i);
            if (o && uc::ue::IsA(o, "Screenplay") && uc::ue::Get<uint32_t>(o, "Level"))
                uc::ue::Invoke(ctx, o, "SceneStart", {{"ID", std::atoi(command.c_str() + 6)}});
        }
    else if (command.starts_with("node "))
        GoToNode(ctx, command.c_str() + 5);
    else
        uc::ue::Invoke(ctx, uc::ue::LocalPlayer(), "ConsoleCommand", {{"Command", command}});
}

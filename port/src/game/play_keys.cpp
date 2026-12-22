// What a keyboard does in a match that the controller has no button for: a weapon by its number or either way with the
// wheel, a power by the mouse button of its side while their menu is open, the scoreboard for as long as its key is down
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>

#include <utility>

#include "common/mouse_keyboard.h"
#include "game/recomp_menu.h"
#include "game/script.h"
using uc::ue::Get;
using uc::ue::Invoke;

namespace {

constexpr const char* kSlots[] = {"EnergyWeapon", "ExplosiveWeapon", "RaceWeapon"};  // the exec functions' names too
enum { Energy, Explosive, Pistols };

// the game takes a weapon change next to a weapon on the ground as the wish to pick it up: that stays with Change Weapon
void Choose(X86Context& ctx, uint32_t player, uint32_t pawn, const char* function) {
    uint32_t offered = Get<uint32_t>(pawn, "PickupNotifier");
    if (offered) uc::ue::Set(pawn, "PickupNotifier", 0u);
    Invoke(ctx, player, function);
    if (offered) uc::ue::Set(pawn, "PickupNotifier", offered);
}

void Step(X86Context& ctx, uint32_t player, uint32_t pawn, int way) {
    constexpr int kOrder[] = {Pistols, Energy, Explosive};
    uint32_t now = Get<uint32_t>(pawn, "PendingWeapon");
    if (!now) now = Get<uint32_t>(pawn, "Weapon");
    int at = -1;
    for (int i = 0; i < 3; i++)
        if (now && now == Get<uint32_t>(pawn, kSlots[kOrder[i]])) at = i;
    if (at < 0) return Choose(ctx, player, pawn, "NextWeapon");  // from the blade to the last gun
    for (int n = 1; n < 3; n++) {
        const char* slot = kSlots[kOrder[(at + way * n + 3) % 3]];
        uint32_t weapon = Get<uint32_t>(pawn, slot);
        if (weapon && Invoke(ctx, weapon, "HasAmmo")) return Choose(ctx, player, pawn, slot);
    }
}

void Scores(X86Context& ctx, uint32_t player, bool on) {
    static bool ours = false;  // up since the key went down
    uint32_t hud = Get<uint32_t>(player, "myHUD");
    if (!hud) return;
    if (on) ours = !uc::ue::GetBool(hud, "bShowScores");
    else if (!std::exchange(ours, false)) return;
    Invoke(ctx, hud, "SetShowScores", {{"bNewValue", on && ours}});
}

}  // namespace

void uc::PlayKeys(X86Context& ctx, uint32_t viewport) {
    // the keyboard's player is the first: with two on one screen this is asked for each
    static uint32_t first = 0;
    static ULONGLONG seen = 0;
    ULONGLONG now = GetTickCount64();
    if (viewport != first && now - seen < 1000) return;
    first = viewport, seen = now;
    uint32_t player = ue::LocalPlayer(), commands = keys::TakeCommands();
    if (!player || !ue::IsA(player, "UCPlayerController")) return keys::SetShowing(keys::Showing::Nothing);
    auto has = [&](int c) { return (commands >> c & 1) != 0; };
    if (has(keys::ScoresOn)) Scores(ctx, player, true);
    if (has(keys::ScoresOff)) Scores(ctx, player, false);
    if (uint32_t pawn = Get<uint32_t>(player, "Pawn"); pawn && ue::IsA(pawn, "UCPawn")) {
        for (int i = 0; i < 6; i++)
            if (has(keys::Power1 + i) && Get<uint8_t>(player, "ComboLevel")) {
                Invoke(ctx, player, "TryCombo", {{"ComboIdx", i}});
                break;
            }
        if (has(keys::Dodge)) Invoke(ctx, player, "Dodge");  // the way the move keys are held: on the ground, or off a wall
        if (has(keys::Weapon1)) Choose(ctx, player, pawn, kSlots[Pistols]);
        if (has(keys::Weapon2)) Choose(ctx, player, pawn, kSlots[Energy]);
        if (has(keys::Weapon3)) Choose(ctx, player, pawn, kSlots[Explosive]);
        if (has(keys::WeaponBack)) Step(ctx, player, pawn, -1);
        if (has(keys::WeaponOn)) Step(ctx, player, pawn, 1);
    }
    uint8_t row = Get<uint8_t>(player, "ComboLevel");
    uint32_t enemy = Get<uint32_t>(player, "Enemy"), pawn = Get<uint32_t>(player, "Pawn"),
             weapon = pawn ? Get<uint32_t>(pawn, "Weapon") : 0;
    bool finishing = enemy && ue::GetBool(player, "bIsLocked") && ue::GetBool(enemy, "bIsStunned") && weapon &&
                     ue::IsA(weapon, "UCWeap_Melee");
    keys::SetShowing(row == 1                                          ? keys::Showing::UpperPowers
                     : row                                             ? keys::Showing::LowerPowers
                     : Get<uint8_t>(player, "VoiceMenuDepth", 255) != 255 ? keys::Showing::Taunts
                                                                       : keys::Showing::Nothing,
                     finishing);
}

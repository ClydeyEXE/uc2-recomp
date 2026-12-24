// The mouse turns the view directly: its movement is added to the axes the engine turns the view by after the
// game's own input script has worked them out, past the acceleration and aim help the look stick passes through
#include <algorithm>
#include <bit>

#include "common/mouse_keyboard.h"
#include "common/prompts.h"
#include "game/recomp_menu.h"
#include "game/script.h"
using namespace kernel;

namespace {
constexpr uint32_t kViewportActor = 0x34;
constexpr float kDegrees = 0.055f;  // a count, at sensitivity 1
// the engine turns by 32 rotation units a second for each unit of the axis; a turn is 65536
constexpr float kAxis = kDegrees * 65536 / 360 / 32;

float g_seconds;  // the title's thread only

// Locked on, the view turns toward the enemy, but not by less than a least step a frame: at a high frame rate every step
// is less, and the view stops well short. The step is made what it was a second at the console's rate.
// Turning away harder than the pull-off strength for half a second lets go. That suits a stick, and is a mouse turned at
// 17 degrees a second: with the mouse it takes a swipe.
void LockOn(uint32_t player, float seconds) {
    constexpr float kConsoleFrame = 1.0f / 30, kSwipe = 720;  // the axis's units: 127 degrees a second
    static int turn = 0, look = 0;  // the game's own
    static float pull = 0;
    auto step = [&](const char* name, int& own) {
        uint32_t at = uc::ue::Offset(player, name);
        if (!at) return;
        int& value = *uc::ue::At<int>(player + at);
        if (!own) own = value;
        value = std::max(1, int(float(own) * std::min(seconds / kConsoleFrame, 1.0f)));
    };
    step("MinLockAdjust_Turn", turn);
    step("MinLockAdjust_LookUp", look);
    if (!pull) pull = uc::ue::Get<float>(player, "LockPullOffStrength");
    if (pull) uc::ue::Set(player, "LockPullOffStrength", uc::keys::KeyboardActive() ? std::max(pull, kSwipe) : pull);
}
}  // namespace

// in the viewport's UpdateInput, once a frame: esi the viewport, ebx the frame's seconds as a float
void MouseAxes(X86Context& ctx, uint8_t*) {
    uc::ue::SetLocalPlayer(R32(ctx.esi + kViewportActor));
    uc::ue::UpdateHooks();
    uc::MenuTick(ctx, ctx.esi);
    uc::MenuMouse(ctx, ctx.esi);
    uc::PlayKeys(ctx, ctx.esi);
    uc::prompts::Tick();
    uc::ConsoleTick(ctx);
    uc::ViewProbe(ctx);
    g_seconds = std::bit_cast<float>(ctx.ebx);
    if (uint32_t player = uc::ue::LocalPlayer(); player && g_seconds > 0) LockOn(player, g_seconds);
}

static void PlayerInput(uc::ue::ScriptCall& call) {
    call.Original();
    uint32_t player = uc::ue::LocalPlayer();
    float dx, dy;
    if (!player || uc::ue::Get<uint32_t>(player, "PlayerInput") != call.object || !(g_seconds > 0) ||
        !uc::keys::TakeMouse(dx, dy))
        return;
    // Scenes, finishing moves and leaps take the look stick away for as long as they turn the view themselves. The game's
    // script has just emptied its axes for that; what the mouse moved meanwhile is dropped the same way.
    constexpr uint32_t kLook = 2;
    if (uc::ue::Get<uint32_t>(player, "MasterHijackKey") & kLook) return;
    // zoomed in, a count turns less by as much as the picture is larger
    float fov = uc::ue::Get<float>(player, "FOVAngle"), normal = uc::ue::Get<float>(player, "DefaultFOV");
    float zoom = fov > 1 && normal > 1 && fov < normal ? fov / normal : 1;
    float k = kAxis * zoom / g_seconds;
    uc::ue::Set(player, "aTurn", uc::ue::Get<float>(player, "aTurn") + dx * k);
    uc::ue::Set(player, "aLookUp", uc::ue::Get<float>(player, "aLookUp") + dy * k);
}

// The tutorial has the player pull a trigger to turn the look stick upside down, and keeps it in the profile. A mouse
// button is the trigger there, but the mouse has a setting of its own: nothing would show until a controller is used.
static void InvertToggle(uc::ue::ScriptCall& call) {
    if (!uc::keys::KeyboardActive() || call.object != uc::ue::LocalPlayer()) call.Original();
}

static const bool g_hooked = (uc::ue::Hook("UCPlayerInput", "PlayerInput", PlayerInput),
                              uc::ue::Hook("PlayerController", "InvertMouseToggle", InvertToggle), true);

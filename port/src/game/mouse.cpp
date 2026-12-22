// The mouse turns the view directly: its movement is added to the axes the engine turns the view by after the
// game's own input script has worked them out, past the acceleration and aim help the look stick passes through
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
}  // namespace

// in the viewport's UpdateInput, once a frame: esi the viewport, ebx the frame's seconds as a float
void MouseAxes(X86Context& ctx, uint8_t*) {
    uc::ue::SetLocalPlayer(R32(ctx.esi + kViewportActor));
    uc::ue::UpdateHooks();
    uc::MenuTick(ctx);
    uc::MenuMouse(ctx, ctx.esi);
    uc::prompts::Tick();
    uc::ConsoleTick(ctx);
    g_seconds = std::bit_cast<float>(ctx.ebx);
}

static void PlayerInput(uc::ue::ScriptCall& call) {
    call.Original();
    uint32_t player = uc::ue::LocalPlayer();
    float dx, dy;
    if (!player || uc::ue::Get<uint32_t>(player, "PlayerInput") != call.object || !(g_seconds > 0) ||
        !uc::keys::TakeMouse(dx, dy))
        return;
    // zoomed in, a count turns less by as much as the picture is larger
    float fov = uc::ue::Get<float>(player, "FOVAngle"), normal = uc::ue::Get<float>(player, "DefaultFOV");
    float zoom = fov > 1 && normal > 1 && fov < normal ? fov / normal : 1;
    float k = kAxis * zoom / g_seconds;
    uc::ue::Set(player, "aTurn", uc::ue::Get<float>(player, "aTurn") + dx * k);
    uc::ue::Set(player, "aLookUp", uc::ue::Get<float>(player, "aLookUp") + dy * k);
}

static const bool g_hooked = (uc::ue::Hook("UCPlayerInput", "PlayerInput", PlayerInput), true);

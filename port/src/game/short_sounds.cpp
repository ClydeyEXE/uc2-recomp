// Sounds short enough for one packet, such as lock-on, the countdown and a weapon raised. XACT reads a streamed sound into
// two packets with overlapped reads; when a sound runs out of data it asks sub_00362D65 whether a read is still in flight,
// and ends the stream if none is. On the Xbox the only read of a short sound is always still running there. Here reads are
// done before they return, so the stream was ended with the packet not yet handed to DirectSound, and nothing played.
// At that one call such a packet counts as in flight, and XACT hands it over the next time it serves the voice.
#include "xdk/hle.h"
using namespace kernel;

X86_EXTERN_FUNC(__imp__sub_00362D65);
X86_FUNC(sub_00362D65) {
    constexpr uint32_t kOutOfData = 0x00369C08;  // where the call at the end of the data returns to
    constexpr uint32_t kPlaying = 0x8000000A, kRead = 0xAAAA, kPastEnd = 0xDEAD, kReading = 0x103;
    if (R32(ctx.esp) != kOutOfData) return __imp__sub_00362D65(ctx, base);
    uint32_t packet = ctx.ecx + 0x10;  // status, -, state, the read's own status
    ctx.eax = 0;
    for (int i = 0; i < 2 && !ctx.eax; i++, packet += 0x20) {
        if (R32(packet + 8) == kPastEnd) continue;
        if (R32(packet + 8) == kRead && R32(packet + 12) == kReading) W32(packet, kPlaying);
        ctx.eax = R32(packet) == kPlaying;
    }
    ctx.esp += 4;
}

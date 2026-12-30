#include "SprayLevel.hpp"
#include <Stock.hpp>
using namespace opxy;
using platform::stock;
using hprobe::Tag;
extern "C" u32 sdk_voice_ticks() __asm__("sdk_voice_ticks");
namespace {
Tag receiving;
hprobe::Watches watches;
constexpr u32 reportType=0xb5;
Tag for_track(u32 track) { return receiving.dest==track ? receiving : Tag{}; }
u32 read32(const u8* p) {
    return u32(p[0]) | (u32(p[1])<<8) | (u32(p[2])<<16) | (u32(p[3])<<24);
}
bool report(const u8* m) {
    const u8* p=m+4;
    if (m[2]!=reportType) return false;
    if (m[3]==13 && p[0]=='H' && p[1]=='K' && p[2]==1 && p[3]<8 && p[4]=='F'
        && p[9]<8 && p[10]>=1 && p[10]<=6 && read32(p+5)) {
        if (!stock<u32()>(::opxy::platform::r31::guiRole)()) {
            const u32 age=p[11]|(u32(p[12])<<8);
            watches.release({read32(p+5),p[3],p[9],p[10],sdk_voice_ticks()-age});
        }
        return true;
    }
    return false;
}
}
extern "C" {
u32 sdk_hprobe_dispatch(void*,const u8*) __asm__("sdk_hprobe_dispatch");
void* sdk_hprobe_fresh(u8*,const u8*,u32) __asm__("sdk_hprobe_fresh");
void sdk_hprobe_pending(void*,u32) __asm__("sdk_hprobe_pending");
void* sdk_hprobe_promote(u8*,const u8*,u32) __asm__("sdk_hprobe_promote");
int sdk_idle_render(unsigned char*, i32*) __asm__("sdk_idle_render") __attribute__((weak));
u32 sdk_hprobe_render(void*,i32*) __asm__("sdk_hprobe_render");

u32 sdk_hprobe_dispatch(void* context,const u8* message) {
    if (report(message)) return 1;
    const Tag previous=receiving;
    receiving=hprobe::decode(message,message[2]==0x98 && message[3]==20 ? sdk_voice_ticks() : 0);
    // A decay-phase attack also supplies the release if an earlier notice was lost.
    if (receiving.owner && receiving.fade) watches.release(receiving);
    const u32 result=stock<u32(void*,const u8*)>(::opxy::platform::r31::dispatch)(context,message);
    receiving=previous;
    return result;
}
void* sdk_hprobe_fresh(u8* dst,const u8* src,u32 n) {
    // Stock initializes active state then mirrors it into pending.
    if (n==13) watches.bind(dst-0x64,for_track(src[1]),true);
    return stock<void*(void*,const void*,u32)>(0x040230c4)(dst,src,n);
}
void sdk_hprobe_pending(void* voice,u32 track) {
    watches.bind(voice,for_track(track),false);
}
void* sdk_hprobe_promote(u8* dst,const u8* src,u32 n) {
    if (n==13) watches.promote(dst-0x54);
    return stock<void*(void*,const void*,u32)>(0x040230c4)(dst,src,n);
}
u32 sdk_hprobe_render(void* voice,i32* output) {
    const u32 index=watches.find(voice);
    const bool fading=index<watches.size && watches.entries[index].active.fade;
    const hprobe::Block block=watches.begin(index,fading ? sdk_voice_ticks() : 0);
    const u32 result = sdk_idle_render ? sdk_idle_render(static_cast<u8*>(voice), output)
                                      : stock<u32(void*,i32*)>(::opxy::platform::r31::renderVoice)(voice,output);
    block.apply(output);
    if (result && block.tag.owner) watches.remove(watches.find(voice));
    return result;
}
}

#if defined(__bfin__)
__asm__(R"pending(
.include "sdk/platform/opxy-1.2.1/runtime/hook.inc"
.section .text
.align 2
/* This write commits the pending velocity on both stock reuse branches. */
.global sdk_hprobe_pending_hook
.type sdk_hprobe_pending_hook, STT_FUNC
sdk_hprobe_pending_hook:
    HOOK_SAVE
    R0 = P5;
    R1 = R5;
    CALL sdk_hprobe_pending;
    HOOK_RESTORE
    B[P5 + 0x64] = R6;
    RTS;
.size sdk_hprobe_pending_hook, .-sdk_hprobe_pending_hook
)pending");
#endif

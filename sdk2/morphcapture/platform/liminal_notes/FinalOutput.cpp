/// @file Final note delivery through the source-level Print Player queue ABI.
#include "FinalOutput.hpp"
#include <Stock.hpp>
#include "SprayLevel.hpp"
extern "C" opxy::u32 sdk_voice_ticks() __asm__("sdk_voice_ticks");
namespace spray = morphcapture::note::spray;

namespace liminal {
namespace {
using namespace opxy::platform;
using Queue = u32(void*,u32,const u8*,u32,u32,u32,u32);
}

bool FinalOutput::attach(void* p, PanelDelivery* panel)
{
    auto& self = *static_cast<FinalOutput*>(p);
    if (panel && (self.listener_ || panel!=&self.panel_)) return false;
    self.listener_ = panel;
    return true;
}

bool FinalOutput::sample(void* p, u32& epoch, u8& muted)
{
    auto& self = *static_cast<FinalOutput*>(p);
    const u32 id = self.project_;
    if (!id || word(::opxy::platform::r31::loading) || word(::opxy::platform::r31::projectPtr)!=id) return false;
    epoch = word(::opxy::platform::r31::generation);
    // Same 33-byte scene records as Print Player and SDK TrackControl::muted.
    // The writer's edit eligibility is intentionally independent of playback.
    const u32 scene = byte(id+6);
    if (scene>=100) return false;
    const u32 mask = id+0x98+33*scene+16;
    muted = 0;
    for (u32 t=0;t<pp::Tracks;++t)
        if (byte(mask+t)&2) muted |= u8(1u<<t);
    return !word(::opxy::platform::r31::loading) && word(::opxy::platform::r31::projectPtr)==id && word(::opxy::platform::r31::generation)==epoch && byte(id+6)==scene;
}

bool FinalOutput::connect(u32 phase)
{
    if (listener_ || sending_ || word(::opxy::platform::r31::loading)) return false;
    project_ = word(::opxy::platform::r31::projectPtr);
    if (!panel_.connect({this,attach,sample,attack,release},phase)) return false;
    spray::port={this,sdk_voice_ticks,fade};
    return true;
}

void FinalOutput::disconnect()
{
    if (sending_) return;
    panel_.disconnect();
    if (spray::port.session==this) spray::port={};
    project_ = 0;
}

u32 FinalOutput::forward(const Packet& p)
{
    return stock_whole<Queue,0x11a00ec0>()(
        p.queue,p.kind,p.data,p.size,p.flags,p.src,p.dst);
}

u32 FinalOutput::send(const Packet& p)
{
    const bool previous = sending_;
    sending_ = true;
    const u32 status = forward(p);
    sending_ = previous;
    return status;
}

// The terminal owns one release slot per destination pitch. Independent roots
// sharing the pitch have already been merged by Hocket. A slot verifies local
// admission only. The opaque stock return is never treated as an audio receipt.
bool FinalOutput::attack(void* p, const u8* b)
{
    auto& self = *static_cast<FinalOutput*>(p);
    if (!self.listener_ || self.sending_ || b[0]>=pp::Tracks || b[1]>=pp::Pitches ||
        !b[2] || b[2]>=128) return false;
    auto& bits = self.held_[b[0]][b[1]/32];
    const u32 bit = 1u<<(b[1]%32);
    if (bits&bit) return false;
    bits |= bit;
    const auto tag=spray::current;
    if (tag.id && tag.track==b[0] && spray::port.session==p) {
        alignas(4) u8 bytes[20];
        __builtin_memcpy(bytes,b,8);
        bytes[2]=u8(tag.original);
        const auto size=hprobe::encode(bytes,{tag.id,u8(tag.source),b[0],u8(tag.tail),tag.stamp},
                                      tag.tail ? sdk_voice_ticks() : 0);
        self.send({at<void>(::opxy::platform::r31::audioQueue),0x98,bytes,size,0,255,255});
    } else self.send({at<void>(::opxy::platform::r31::audioQueue),0x98,b,8,0,255,255});
    return true;
}

// Existing Hocket voice protocol. An attack during the fade carries the
// same release age in case the first notice was lost. Board clocks are local.
void FinalOutput::fade(void* p,const spray::Mark& tag)
{
    auto& self=*static_cast<FinalOutput*>(p);
    if (!self.listener_ || self.sending_ || !tag.id || !tag.tail || tag.tail>6 ||
        tag.source>=8 || tag.track>=8) return;
    alignas(4) u8 msg[13]={'H','K',1,u8(tag.source),'F'};
    for (u32 j=0;j<4;++j) msg[5+j]=u8(tag.id>>(8*j));
    msg[9]=u8(tag.track); msg[10]=u8(tag.tail);
    const u32 age=hprobe::wire_age(sdk_voice_ticks(),tag.stamp);
    msg[11]=u8(age); msg[12]=u8(age>>8);
    self.send({at<void>(::opxy::platform::r31::audioQueue),0xb5,msg,sizeof msg,0,255,255});
}

void FinalOutput::release(void* p, const u8* b)
{
    auto& self = *static_cast<FinalOutput*>(p);
    auto& bits = self.held_[b[0]][b[1]/32];
    const u32 bit = 1u<<(b[1]%32);
    if (!(bits&bit)) return;
    bits &= ~bit;
    self.send({at<void>(::opxy::platform::r31::audioQueue),0x99,b,3,0,255,255});
}

u32 FinalOutput::original(u32 expected, const Packet& p)
{
    using namespace opxy::platform;
    if (sending_ || !ready() || expected!=p.kind || p.queue!=at<void>(::opxy::platform::r31::audioQueue) ||
        !p.data || p.size!=(expected==0x98 ? 8u : expected==0x99 ? 3u : 1u) ||
        p.data[0]>=pp::Tracks) return send(p);
    // Release and clear retire existing pitch ownership regardless of the
    // current player selection. A player can change while a key is sounding.
    if (expected!=0x98 || !p.data[2]) return direct(p);
    if (p.data[1]>=pp::Pitches || p.data[2]>=128) return send(p);
    // Never call a player's getter during project replacement. Refresh the
    // generation before consulting the active track's player state.
    if (word(::opxy::platform::r31::loading) || word(::opxy::platform::r31::projectPtr)!=project_) {
        (void)listener_->refresh();
        return send(p);
    }
    if (stock<u32(u32)>(::opxy::platform::r31::playerOn)(p.data[0])) {
        // Only a matching synchronous press proves origin here. An unrelated
        // or delayed tone cannot borrow a previous keyboard event.
        return player(p,directOrigin(p.data[0],p.data[1]));
    }
    return direct(p);
}

u32 FinalOutput::direct(const Packet& p)
{
    const auto origin = p.kind==0x98 && p.data && p.size==8 ?
        directOrigin(p.data[0],p.data[1]) : NoteSource::OtherNote;
    return deliver(p,Source::Direct,origin);
}

u32 FinalOutput::deliver(const Packet& p, Source stage, NoteSource origin)
{
    // Only the admitted final instrument path enters here. Generated and
    // audition traffic goes straight to the sender. A real attack may have
    // to retire a routed pitch before the original reaches the instrument.
    if (!sending_ && listener_ && p.queue==at<void>(::opxy::platform::r31::audioQueue)) {
        bool owned=false;
        if (listener_->accepted(p.kind,p.data,p.size,stage,origin,&owned) && owned) return 0;
    }
    return send(p);
}
} // namespace liminal

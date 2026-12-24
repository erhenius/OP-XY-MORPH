/// @file Hocket phrase playback. Same 240 PPQN clock and terminal as R7.
/// Fixed storage, no heap, recursion or callbacks through the track player.
#pragma once
#include "NoteRoutes.hpp"
#include "SpraySend.hpp"
namespace morphcapture::note {
class Phrases {
    static constexpr u32 limit=64;
    static constexpr bool due(u32 now,u32 at) { return now-at<0x80000000u; }
    struct Lane {
        Row row;
        u32 root, born, grid, next, ordinal, end, noise, order, ticket, off, fade, serial;
        u32 voiceId, fadeStamp;
        u16 delay;
        u8 track, key, velocity, path;
        bool keyboard, released, finished, gate, fading;
        // A Root receiver owns its delayed release. A Steps receiver shares
        // the producing Spray's envelope, including hits queued before key-up.
        u8 original, tail, receivers;
        bool rootCopy, inheritedFade;
    };
    Lane lanes_[limit]{};
    u32 count_{}, dropped_{}, epoch_{}, tempo_{1200}, sequence_{}, released_{};
    u8 cursor_[8]{}, phraseCount_[8]{};

    static u32 random(u32& x) {
        x^=x<<13; x^=x>>17; x^=x<<5;
        return x;
    }
    static u32 length(const Pattern& g) {
        u32 n=0;
        for (u32 bits=g.mask();bits;bits>>=1)
            n+=g.option(Pattern::Rest)?1u:bits&1u;
        return n;
    }
    static u32 slot(u32 mask,u32 index) {
        for (u32 i=0;i<8;++i) if (mask&(1u<<i)) {
            if (!index) return i;
            --index;
        }
        return 8;
    }
    static u32 shuffle(Lane& e) {
        u8 a[8];
        u32 size=0, order=0;
        for (u32 i=0;i<8;++i) if (e.row.grid.mask()&(1u<<i)) a[size++]=u8(i);
        for (u32 n=size;n>1;--n) {
            const u32 j=((random(e.noise)>>16)*n)>>16;
            const u8 t=a[j]; a[j]=a[n-1]; a[n-1]=t;
        }
        u32 j=0;
        for (u32 i=0;i<8;++i) if (e.row.grid.mask()&(1u<<i)) order|=u32(a[j++])<<(i*4);
        return order;
    }
    void erase(u32 i) {
        const u32 track=lanes_[i].track;
        if (lanes_[i].row.phrase() && !--phraseCount_[track]) cursor_[track]=0;
        --count_;
        if (i!=count_) lanes_[i]=lanes_[count_];
    }
    template<class Sink> static void end(Lane& e,Sink& out) {
        if (e.ticket) out.end(e.ticket);
        e.ticket=0;
    }

    /// Traverse each receiver at its earliest delay. Step sends expand only
    /// after a real hit, never through an ancestor or a suppressed pattern.
    bool plan(const Settings& s,u32 root,u32 from,u32 key,u32 velocity,bool keyboard,
              u32 now,u8 ancestors,u32 duration,u32 mute,Status* status,bool initial,Lane* parent=nullptr)
    {
        // Only used while traversing this graph. No pointer survives compaction.
        Lane* source[8]{};
        if (parent && parent->row.enabled==Spray) source[from]=parent;
        u16 delay[8]; u8 path[8]{};
        for (auto& d:delay) d=65535;
        delay[from]=0; path[from]=ancestors | u8(1u<<from);
        u32 visited=ancestors & ~(1u<<from);
        for (u32 n=0;n<8;++n) {
            u32 best=65535,t=8;
            for (u32 i=0;i<8;++i) if (!(visited&(1u<<i)) && delay[i]<best) { best=delay[i]; t=i; }
            if (t==8) break;
            visited|=1u<<t;
            const auto& row=s.routes.row[t];
            if (t!=from || (initial && row.phrase())) {
                if (count_==limit) {
                    ++dropped_; status[from]={Notice::Full,0};
                    return t!=from;
                }
                auto& e=lanes_[count_++];
                e={};
                e.root=root; e.born=e.grid=e.next=now+best; e.delay=u16(best);
                e.row=row; e.path=path[t]; e.track=u8(t); e.key=u8(key); e.velocity=u8(velocity);
                e.keyboard=keyboard;
                if (row.phrase()) ++phraseCount_[t];
                if (row.enabled==Spray) {
                    e.voiceId=spray::next();
                    e.original=e.velocity;
                    e.tail=row.grid.tail;
                    source[t]=&e;
                } else if (row.phrase()) {
                    // A receiving Arp generates its own phrase.
                    source[t]=nullptr;
                } else if (source[t] && spray::port.session) {
                    auto& owner=*source[t];
                    e.original=owner.original;
                    e.tail=owner.tail;
                    if (&owner==parent) {
                        e.voiceId=owner.voiceId;
                        e.inheritedFade=owner.fading;
                        e.fadeStamp=owner.fadeStamp;
                        e.fade=owner.fade;
                        owner.receivers|=u8(1u<<t);
                    } else {
                        e.voiceId=spray::next();
                        e.rootCopy=true;
                    }
                }
                e.noise=(++sequence_*0x9e3779b9u ^ e.born ^ key)|1;
                if (duration) { e.released=true; e.end=e.born+duration; e.serial=++released_; }
                if (t!=from) status[from]={Notice::Pending,255};
            }
            if (!row.enabled || (row.phrase() && ((t!=from || initial) &&
                (row.grid.option(Pattern::Steps) || !row.grid.mask())))) continue;
            const u32 branches=row.phrase()?3:row.sends(velocity);
            for (u32 j=0;j<2;++j) {
                if (!(branches&(1u<<j)) || !row.to[j] || row.to[j]>8) continue;
                const u32 dest=row.to[j]-1;
                if ((mute|visited)&(1u<<dest)) continue;
                const u32 at=best+ticks(row.delay[j],tempo_);
                if (at<delay[dest]) {
                    delay[dest]=u16(at); path[dest]=path[t]|u8(1u<<dest);
                    source[dest]=source[t];
                }
            }
        }
        return true;
    }

    static spray::Mark mark(const Lane& e) {
        return {e.voiceId,e.root/128u,e.track,(e.fading || e.inheritedFade) ? u32(e.tail)+1u : 0u,
                e.fadeStamp,e.original};
    }
    void releaseVoices(const Lane& e) {
        auto release=mark(e);
        spray::port.release(spray::port.session,release);
        if (!e.receivers) return;
        // Include voices whose step gates have already ended. A synth can
        // still be in release. The token scopes this to a single phrase.
        for (u32 t=0;t<8;++t) if (e.receivers&(1u<<t)) {
            release.track=t;
            spray::port.release(spray::port.session,release);
        }
        for (u32 i=0;i<count_;++i) {
            auto& child=lanes_[i];
            if (child.voiceId!=e.voiceId || child.row.phrase()) continue;
            child.inheritedFade=true;
            child.fadeStamp=e.fadeStamp;
            child.fade=e.fade;
        }
    }
    // Release order is independent of lane order. Compaction swaps lanes.
    // On handoff the outgoing note keeps its original gate and its share
    // of a common pitch. No extra hit, no pitch flush, no forced attack.
    static constexpr u32 maxFading=6;
    template<class Sink>
    void prepareTails(u32 now,u32 mute,u8 printed,Sink& out) {
        u8 counts[8]{};
        u32 overflow=0;
        // The phrase grid follows tempo. Spray release is a real-time control.
        u32 stamp=0;
        bool sampled=false;
        for (u32 i=0;i<count_;++i) {
            auto& e=lanes_[i];
            if (e.path&(mute|(e.keyboard?0:printed))) {
                end(e,out); e.finished=true; continue;
            }
            if (e.finished || (e.row.enabled!=Spray && !e.rootCopy) || !e.released || !due(now,e.end)) continue;
            if (spray::port.session && !sampled) {
                stamp=spray::port.clock();
                sampled=true;
            }
            if (!e.fading) {
                e.fading=true;
                if (spray::port.session) {
                    e.fadeStamp=stamp;
                    // Same units as sdk_voice_ticks(). Round up to avoid an early cutoff.
                    e.fade=(tails[e.tail]*3125u+1023u)/1024u;
                    releaseVoices(e);
                } else {
                    e.fade=(tails[e.row.grid.tail]*tempo_+2499u)/2500u;
                    if (e.ticket && due(e.off,e.end+e.fade)) e.off=e.end+e.fade;
                }
            }
            const auto age=spray::port.session ? stamp-e.fadeStamp : now-e.end;
            if (age>=e.fade) { end(e,out); e.finished=true; continue; }
            if (++counts[e.track]>maxFading) overflow|=1u<<e.track;
        }
        // Select the newest six before pumping this tick. This also handles
        // seven keys released together and delayed handoffs crossing wrap.
        for (u32 t=0;overflow;++t) {
            if (!(overflow&(1u<<t))) continue;
            overflow&=~(1u<<t);
            Lane* keep[maxFading];
            u32 used=0;
            for (u32 i=0;i<count_;++i) {
                Lane* a=&lanes_[i];
                if (a->track!=t || a->finished || !a->fading) continue;
                for (u32 j=0;j<used;++j) {
                    auto* b=keep[j];
                    if (now-a->end < now-b->end ||
                        (a->end==b->end && released_-a->serial < released_-b->serial)) {
                        keep[j]=a; a=b;
                    }
                }
                if (used<maxFading) keep[used++]=a;
                else {
                    // A held Root has no scheduled step-off. Give back its
                    // pitch normally and let the existing release ramp run.
                    if (a->rootCopy) end(*a,out);
                    a->fading=false;
                    a->finished=true; // pump still services the outstanding note-off
                }
            }
        }
    }

    /// A finite Arp completes its pass after release. Repeat stops at key-up.
    /// Spray fades after the delayed key-up. No catch-up burst after a stall.
    template<class Sink>
    void pump(Lane& e,const Settings& s,u32 now,u32 mute,u8 printed,Sink& out,Status* status)
    {
        if (e.gate && due(now,e.off)) end(e,out);
        if (e.finished) return;
        const auto& p=e.row.grid;
        const bool released=e.released && due(now,e.end);
        if (!e.row.phrase()) {
            if ((released && !e.rootCopy) ||
                (e.inheritedFade && spray::port.clock()-e.fadeStamp>=e.fade)) {
                end(e,out); e.finished=true; return;
            }
            if (!e.ticket && due(now,e.born)) {
                spray::Scope active(mark(e));
                e.ticket=out.start(e.track,e.key,e.velocity,e.keyboard);
                if (!e.ticket) { ++dropped_; e.finished=true; }
                else notify(e,status);
            }
            return;
        }
        const u32 size=length(p);
        if (!size) { e.finished=true; return; }
        const bool spray=e.row.enabled==Spray;
        if (released && !spray && p.option(Pattern::Repeat)) { e.finished=true; return; }
        if (!due(now,e.next)) return;
        u32 velocity=e.velocity;
        if (e.fading) {
            const u32 age=spray::port.session ? spray::port.clock()-e.fadeStamp : now-e.end;
            if (age>=e.fade) { end(e,out); e.finished=true; return; }
            velocity=e.velocity*(e.fade-age)/e.fade;
            // Keep a soft attack eligible until the audio envelope runs out.
            if (!velocity && spray::port.session) velocity=1;
        }
        const u32 rate=rates[p.rate()];
        if (now-e.next>=rate) {
            const auto skip=(now-e.next)/rate;
            if (!spray && !p.option(Pattern::Repeat) && skip>=size-e.ordinal) {
                e.finished=true; return;
            }
            e.ordinal+=skip; e.grid+=rate*skip;
        }
        const u32 index=e.ordinal%size;
        const u32 beat=p.option(Pattern::Rest)?index:slot(p.mask(),index);
        const bool hit=beat<8 && (p.mask()&(1u<<beat));
        const auto& live=s.routes.row[e.track].grid;
        if (!index || !e.order) e.order=p.option(Pattern::Shuffle)?shuffle(e):0;
        if (hit && velocity) {
            u32 k=e.order ? (e.order>>(4*beat))&7u : beat;
            if (spray && !p.option(Pattern::Shuffle)) {
                u32 n=0;
                for (u32 bits=p.mask();bits;bits>>=1) n+=bits&1;
                k=slot(p.mask(),((random(e.noise)>>16)*n)>>16);
            }
            const i32 pitch=i32(e.key)+live.pitch(k);
            if (pitch>=0 && pitch<=127) {
                u32 gate=rate*(p.gate()+1)/20;
                if (e.fading && !spray::port.session && e.fade-(now-e.end)<gate) gate=e.fade-(now-e.end);
                end(e,out);
                {
                    // Print and downstream Steps keep their event velocity curve.
                    // Only the matching native Spray attack restores the original
                    // dynamics before the separate per-voice audio ramp.
                    spray::Scope active(mark(e));
                    e.ticket=out.start(e.track,pitch,velocity,e.keyboard);
                }
                if (e.ticket) {
                    e.gate=true; e.off=now+gate; cursor_[e.track]=u8(k+1);
                    notify(e,status);
                    if (p.option(Pattern::Steps))
                        plan(s,e.root,e.track,pitch,velocity,e.keyboard,now,e.path,gate,
                             mute|(e.keyboard?0:printed),status,false,&e);
                } else { ++dropped_; status[e.track]={Notice::Full,0}; }
            }
        }
        ++e.ordinal;
        if (!spray && !p.option(Pattern::Repeat) && e.ordinal>=size) { e.finished=true; return; }
        e.grid+=rate; e.next=e.grid;
        if (spray) {
            const u32 radius=rate*live.nudge/40;
            const u32 offset=((random(e.noise)>>16)*(2*radius+1)>>16);
            e.next+=offset-radius;
            // Avoid two consecutive attacks on the same tick at 100% nudge.
            if (!(e.ordinal&1u) && 2*radius==rate && (offset==0 || offset==2*radius))
                e.next+=offset ? 0u-1u : 1u;
        } else if (e.ordinal&1u) {
            const u32 offset=(rate*live.magnitude()+50u)/100u;
            e.next+=live.swing<0 ? 0u-offset : offset;
        }
    }

    static void notify(const Lane& e,Status* status) {
        const u8 src=u8(e.root/128);
        if (src!=e.track) {
            status[src]={Notice::Sent,e.track};
            status[e.track]={Notice::Received,src};
        }
    }
public:
    const u8* cursor() const { return cursor_; }
    u32 active() const { return count_; }
    u32 tailsOn(u32 track) const {
        u32 n=0;
        for (u32 i=0;i<count_;++i)
            if (lanes_[i].track==track && lanes_[i].fading && !lanes_[i].finished) ++n;
        return n;
    }
    u32 dropped() const { return dropped_; }
    void tempo(u32 bpm10) { if (bpm10>=200 && bpm10<=3000) tempo_=bpm10; }
    /// Keep all pure Note graphs on the proven R7 path.
    static bool needed(const Settings& s,u32 t,u32 velocity,u32 blocked=0) {
        if (!s.enabled) return false;
        u32 seen=0,work=1u<<t;
        for (u32 i=0;i<8 && (work&~seen);++i) {
            u32 at=0;
            while (!((work&~seen)&(1u<<at))) ++at;
            seen|=1u<<at;
            const auto& r=s.routes.row[at];
            if (r.phrase()) return true;
            if (!r.enabled) continue;
            const u32 sends=r.sends(velocity);
            for (u32 j=0;j<2;++j) if ((sends&(1u<<j)) && r.to[j] && r.to[j]<=8)
                work|=(1u<<(r.to[j]-1)) & ~blocked;
        }
        return false;
    }

    template<class Sink> void stop(Sink& out) {
        while (count_) end(lanes_[--count_],out);
        for (u32 t=0;t<8;++t) cursor_[t]=phraseCount_[t]=0;
    }
    template<class Sink> void sync(const Settings& s,Sink& out) {
        if (s.epoch!=epoch_ || !s.enabled) stop(out);
        epoch_=s.epoch;
    }
    template<class Sink> void retire(u32 mask,bool protect,Sink& out) {
        for (u32 i=0;i<count_;) {
            auto& e=lanes_[i];
            if ((e.path&mask) && (!protect || !e.keyboard)) { end(e,out); erase(i); }
            else ++i;
        }
    }
    template<class Sink> void displace(u32 track,u32 key,Sink& out) {
        for (u32 i=0;i<count_;++i) if (lanes_[i].ticket==1+128*track+key) {
            end(lanes_[i],out);
            if (!lanes_[i].row.phrase()) lanes_[i].finished=true;
        }
    }
    template<class Sink>
    void step(const Settings& s,u32 now,u32 mute,u8 printed,Sink& out,Status* status) {
        sync(s,out);
        prepareTails(now,mute,printed,out);
        // Pump once per lane, including new zero-delay children. No recursion.
        for (u32 i=0;i<count_;++i) {
            auto& e=lanes_[i];
            pump(e,s,now,mute,printed,out,status);
        }
        for (u32 i=0;i<count_;) {
            if (lanes_[i].finished && !lanes_[i].ticket) erase(i);
            else ++i;
        }
    }
    template<class Sink> void release(u32 root,u32 now,bool replace,Sink& out,HumMove* move=nullptr) {
        for (u32 i=0;i<count_;) {
            auto& e=lanes_[i];
            if (e.root==root) {
                // A new hit of the same key can coexist with a previous Spray tail.
                // A step with its own scheduled off belongs to the earlier
                // trigger. Retriggering its source must not cancel the echo.
                const bool scheduled=e.released && e.delay && e.track!=root/128u &&
                                     !e.row.phrase() && !e.rootCopy;
                if (replace && !scheduled && e.row.enabled!=Spray) {
                    end(e,out); erase(i); continue;
                }
                // Transfer the next scheduled step, including swing and shuffle.
                // The old gate still owns its timed off. A completed Once phrase
                // has no remaining clock and starts a fresh pass on a new key.
                if (move && !e.released && !e.finished && e.keyboard &&
                    e.track==move->track && e.row.enabled==Arp) {
                    move->grid=e.grid; move->next=e.next; move->ordinal=e.ordinal;
                    move->order=e.order; move->noise=e.noise; move->valid=true;
                    e.finished=true;
                }
                if (!e.released) {
                    e.released=true; e.serial=++released_;
                    e.end=now+e.delay;
                    if (e.end==e.born) ++e.end;
                }
            }
            ++i;
        }
    }
    bool start(const Settings& s,u32 track,u32 key,u32 velocity,bool keyboard,
               u32 now,u32 mute,u8 printed,Status* status,HumMove* move=nullptr) {
        const u32 first=count_;
        const bool ok=plan(s,track*128+key,track,key,velocity,keyboard,now,0,0,
                           mute|(keyboard?0:printed),status,true);
        if (ok && move && move->valid && first<count_) {
            auto& e=lanes_[first];
            if (e.track==track && e.row.enabled==Arp) {
                e.grid=move->grid; e.next=move->next; e.ordinal=move->ordinal;
                e.order=move->order; e.noise=move->noise;
            }
        }
        return ok;
    }
};
} // namespace morphcapture::note

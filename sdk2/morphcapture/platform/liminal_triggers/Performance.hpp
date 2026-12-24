#pragma once
#include "MicPage.hpp"
#include "../liminal_notes/FinalService.hpp"

namespace liminal::performance {
using field::Action;
using field::Page;
using opxy::u32;

// Controller role, serialized with the actual physical note edges. Never call
// a menu operation or render the eye in the audio callback.
struct Keyboard {
    void* context;
    void (*note)(void*,unsigned track,unsigned key,unsigned velocity);
    bool (*available)(void*,unsigned track,unsigned key)=nullptr;
    bool (*move)(unsigned track,unsigned before,unsigned after,unsigned velocity)=nullptr;
};

void drawPrint(field::Grey& g);

class Controller {
    friend class MicController;
    Keyboard keyboard_;
    unsigned inputSession_=0;
    bool remote_=false;
    field::Music music_;
    field::Menu menu_{};
    static inline Controller* bound_{};
    Route route_{};
    bool visible_=false, routing_=false;
    int first_=53;
    unsigned destinations_=0;
    // Bits for each key's actual receivers. Physical takeover, adding a new
    // destination or changing the active track must never generate a stray off.
    opxy::u8 sounding_[24]{};
    unsigned velocity_=127, controls_=0, bindings_=0;
    u32 keyboardDown_[8]{};
    u32 lastBlock_{}, lastArrival_{};
    bool tempoDown_=false, internal_=false, playable_=false, seen_=false;
    bool saved_=true;

    void release(unsigned index,unsigned tracks) {
        const unsigned due=sounding_[index] & tracks;
        if (!due) return;
        sounding_[index]&=opxy::u8(~due);
        for (unsigned t=0;t<8;++t) if (due & (1u<<t))
            keyboard_.note(keyboard_.context,t,unsigned(music_.first)+index,0);
    }
    static void send(void* context,int index,int velocity) {
        auto& self=*static_cast<Controller*>(context);
        if (unsigned(index)>=24) return;
        if (!velocity) { self.release(unsigned(index),0xff); return; }
        const unsigned level=self.music_.cfg.mode==field::Hum ? self.velocity_ : unsigned(velocity);
        const unsigned receivers=self.destinations_;
        const auto bit=unsigned(1u<<index);
        const bool latch=self.music_.cfg.mode==field::Hum && self.music_.cfg.hold && !self.music_.step;
        const bool repeated=self.sounding_[index]!=0;
        const unsigned first=unsigned(self.music_.first);
        for (unsigned t=0;t<8;++t) {
            const unsigned receiver=1u<<t;
            if (!(receivers & receiver) || (self.keyboardDown_[t] & bit) ||
                (self.sounding_[index] & receiver)) continue;
            // Each receiver owns its Hold independently. A Note chord may
            // still own C while a phrase returns to it from E.
            if (latch && self.keyboard_.move) {
                bool moved=false;
                for (unsigned k=0;k<24;++k) {
                    if (!(self.sounding_[k] & receiver)) continue;
                    if (!self.keyboard_.move(t,first+k,first+unsigned(index),level)) break;
                    self.sounding_[k]&=opxy::u8(~receiver);
                    if (!self.sounding_[k]) self.music_.clearKey(k);
                    self.sounding_[index]|=opxy::u8(receiver);
                    moved=true;
                    break;
                }
                if (moved) continue;
            }
            if (repeated) continue;
            if (self.keyboard_.available && !self.keyboard_.available(
                    self.keyboard_.context,t,unsigned(self.music_.first)+index)) continue;
            self.sounding_[index]|=opxy::u8(1u<<t);
            self.keyboard_.note(self.keyboard_.context,t,unsigned(self.music_.first+index),level);
        }
    }
    void close() {
        music_.cancel();
        visible_=routing_=false;
    }
    static bool toggle(u32 track) {
        if (!bound_ || track>=8) return false;
        auto& s=*bound_;
        if (s.visible()) s.close();
        else {
            s.select(int(track));
            s.visible_=true;
            s.menu_.open(s.music_);
            s.menu_.sawFlash=s.menu_.sawClear=false;
            s.menu_.flashCount=s.music_.flashes;
            s.menu_.clearCount=s.music_.clears;
        }
        return true;
    }
    void retarget() {
        const unsigned next=music_.cfg.mode==field::Off ? 0u : route_.destinations();
        if (next==destinations_) return;
        const unsigned removed=destinations_ & ~next;
        if (removed) {
            if (!(next & destinations_)) { ++inputSession_; music_.discontinuity(); }
            else for (unsigned k=0;k<24;++k) {
                if (!(sounding_[k] & removed)) continue;
                release(k,removed);
                // Receivers added mid-hold only join on a new attack.
                // Re-arm just this pitch when its last actual receiver leaves.
                if (!sounding_[k]) music_.clearKey(k);
            }
        }
        destinations_=next;
    }
    void select(int track) {
        route_.selected=track;
        retarget();
    }
    void navigate(unsigned code) {
        if (code!=9 || routing_) music_.click();
        if (code==9) {
            if (routing_) routing_=false;
            else action(Action::Back);
            return;
        }
        music_.cancel();
        if (code==7) {
            routing_=!routing_;
            if (routing_) route_.enter();
            return;
        }
        routing_=false;
        menu_.open(music_);
        if (code==8 && music_.cfg.mode!=field::Off) {
            menu_.page=Page::Settings;
            menu_.row=0;
        }
    }
    void action(Action what,int value=0) {
        if (what==Action::Enter || what==Action::Back || what==Action::Bind) music_.click();
        const bool mode=what==Action::Enter && menu_.page==Page::Modes;
        if (menu_.act(what,value,music_)) close();
        if (mode) retarget();
    }
    void loseInput() {
        if (seen_ || internal_) music_.environment(false,playable_,false,first_);
        seen_=internal_=false;
    }
public:
    explicit Controller(Keyboard output):keyboard_(output),music_({this,send}) {}
    Controller(const Controller&)=delete;
    Controller& operator=(const Controller&)=delete;

    // One instance per controller lifetime, like the R20 final-note service.
    [[nodiscard]] bool attach(TempoPanel stock) {
        if (bound_ || !keyboard_.note || stock.micTriggers) return false;
        stock.micTriggers=toggle;
        if (!bindTempoPanel(stock)) return false;
        bound_=this;
        return true;
    }
    bool visible() const { return visible_; }
    void dismiss() { if (visible_) close(); }
    void stopNotes() { ++inputSession_; music_.discontinuity(); }
    bool routing() const { return routing_; }
    const Route& route() const { return route_; }
    unsigned destinations() const { return destinations_; }
    const field::Music& mic() const { return music_; }
    const field::Menu& page() const { return menu_; }
    void projectChanged() {
        ++inputSession_;
        close();
        music_.discontinuity();
        auto next=music_.cfg;
        next.mode=field::Off;
        music_.configure(next);
        destinations_=0;
        route_=Route{};
        loseInput();
        for (auto& mask:keyboardDown_) mask=0;
        velocity_=127;
    }
    void selection(unsigned selected,int first,bool playable) {
        if (selected>=8 && visible()) close();
        select(selected<8 ? int(selected) : -1);
        if (first<0 || first>104) { playable=false; first=first_; }
        if (first_==first && playable_==playable) return;
        music_.environment(internal_,playable,false,first);
        if (first_!=first) for (auto& mask:keyboardDown_) mask=0;
        first_=first;
        playable_=playable;
    }
    // The sender supplies the original four words. A false result passes the
    // same event to the next owner, including the release of a short Tempo tap.
    [[nodiscard]] bool key(const u32* e,bool eligible) {
        if (!e) return false;
        const unsigned code=e[0];
        const bool down=e[1]!=0;
        if (code==1) {
            if (down && !tempoDown_ && destinations_) music_.click();
            const bool fresh=down && !tempoDown_;
            tempoDown_=down;
            const bool wasVisible=visible();
            const bool used=tempoKey(e,eligible);
            if (fresh && wasVisible && used && visible()) close();
            return used;
        }
        if (code>=6 && code<=13) {
            const unsigned bit=1u<<(code-6);
            if (controls_&bit) {
                if (!down) controls_&=~bit;
                return true;
            }
        }
        if (tempoKey(e,eligible)) return true;
        if (code>=50 && code<=52 && down && destinations_) music_.click();
        if (!visible()) return false;
        if (!down || code<6 || code>13) return false;
        controls_|=1u<<(code-6);
        if (code<10) navigate(code);
        else if (routing_) route_.bank^=1;
        else if (code==11) action(Action::Enter);
        else if (code==13) action(Action::Back);
        return true;
    }
    void turn(unsigned knob,const int* e) {
        if (!visible() || knob>=4 || !e) { tempoTurn(knob,e); return; }
        const int steps=e[1]>96?96:e[1]<-96?-96:e[1];
        if (routing_) { route_.turn(knob,steps); retarget(); return; }
        if (steps && knob<2) action(knob==0?Action::Move:Action::Edit,steps);
    }
    // Observe physical input only. Never feed generated notes back into this method.
    [[nodiscard]] bool piano(unsigned track,unsigned index,unsigned velocity) {
        if (index>=24 || track>=8 || velocity>127) return false;
        const auto bit=1u<<index;
        if (bindings_&bit) {
            if (!velocity) bindings_&=~bit;
            return true;
        }
        if (velocity && visible() && !routing_ && int(track)==route_.selected &&
            (music_.lesson==field::HitKey || music_.lesson==field::RemapKey)) {
            bindings_|=bit;
            action(Action::Bind,first_+int(index));
            return true;
        }
        if (velocity) {
            velocity_=velocity;
            keyboardDown_[track]|=bit;
            if (sounding_[index] & (1u<<track)) {
                sounding_[index]&=opxy::u8(~(1u<<track));
                if (!sounding_[index]) music_.clearKey(index);
            }
        }
        else keyboardDown_[track]&=~bit;
        return false;
    }
    // One stereo Q31 block of 64 frames at 44.1 kHz. No allocation, mixing,
    // rendering or storage access. Ignore duplicate capture callbacks.
    void block(const opxy::i32* stereo,bool internal,u32 serial,u32 nowMs) {
        if (remote_ || (!destinations_ && !visible())) return;
        if (!internal || !stereo) { loseInput(); return; }
        if (seen_ && serial==lastBlock_) return;
        if (seen_ && serial!=lastBlock_+1) music_.discontinuity();
        if (!internal_) music_.environment(true,playable_,false,first_);
        internal_=seen_=true;
        lastBlock_=serial;
        lastArrival_=nowMs;
        if (destinations_ && playable_) music_.block(stereo);
    }
    void tick(u32 ms) {
        if (!remote_ && seen_ && ms-lastArrival_>=40) loseInput();
    }
    void draw(field::Grey& canvas,u32 ms) {
        if (!visible()) { drawPrint(canvas); return; }
        canvas.begin();
        if (routing_) route_.paint(canvas);
        else {
            menu_.sync(music_,ms);
            micPage(canvas,menu_,music_,route_,ms,playable_,saved_);
        }
        const unsigned active=routing_ ? 1u : menu_.page==Page::Modes ? 0u : 2u;
        canvas.foot(0,"M1   Mode",active==0);
        canvas.foot(1,"M2   Route",active==1);
        canvas.foot(2,"M3   Settings",active==2,music_.cfg.mode==field::Off);
        canvas.foot(3,"M4   Back");
    }
    void save(field::Saved& data,unsigned revision) const { music_.save(data,revision); }
    void saved(bool ok) { saved_=ok; }
    [[nodiscard]] bool restore(const field::Saved& data) {
        if (visible() || destinations_ || !field::Music::valid(data)) return false;
        if (!music_.restore(data)) return false;
        // Learned slots and clap survive. Never re-arm a different project.
        auto cfg=music_.cfg;
        cfg.mode=field::Off;
        music_.configure(cfg);
        return true;
    }
};

[[nodiscard]] Controller* attach(Keyboard output,TempoPanel stock);
}

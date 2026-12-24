/// GUI control only. Keep both retained menus independent from Morph's render loop.
#pragma once
#include "Performance.hpp"
#include "MicController.hpp"
#include "MicExchange.hpp"

namespace liminal::performance {
/// Restore settings and learned sounds only. Never arm on a restore.
struct Preferences {
    using Saved=field::Saved;
    using Music=field::Music;
    using File=bool(*)(unsigned,Saved&,bool);
    Saved scratch[2]{};
    unsigned slot{},generation{},observed{};
    bool dirty{},failed{};

    void load(Controller& c,File file) {
        bool ok[2]{};
        for (unsigned i=0;i<2;++i)
            ok[i]=file(i,scratch[i],false) && Music::valid(scratch[i]);
        const unsigned delta=Music::generation(scratch[1])-Music::generation(scratch[0]);
        const unsigned first=ok[1] && (!ok[0] || (delta && delta<0x80000000u));
        for (unsigned j=0;j<2;++j) {
            unsigned i=first^j;
            if (ok[i] && c.restore(scratch[i])) {
                slot=i;
                generation=Music::generation(scratch[i]);
                break;
            }
        }
        observed=c.mic().revision;
    }
    void observe(const Controller& c) {
        if (observed!=c.mic().revision) {
            observed=c.mic().revision;
            dirty=true;
            failed=false;
        }
    }
    static bool equal(const Saved& a,const Saved& b) {
        auto x=reinterpret_cast<const unsigned char*>(&a);
        auto y=reinterpret_cast<const unsigned char*>(&b);
        for (unsigned i=0;i<sizeof a;++i) if (x[i]!=y[i]) return false;
        return true;
    }
    void flush(Controller& c,File file) {
        if (!dirty || failed || c.visible()) return;
        const unsigned next=slot^1;
        auto& pending=scratch[next];
        auto& check=scratch[slot];
        c.save(pending,generation+1);
        const bool ok=Music::valid(pending) && file(next,pending,true) &&
            file(next,check,false) && Music::valid(check) && equal(pending,check);
        if (ok) { ++generation; slot=next; dirty=false; }
        failed=!ok; // Never retry on every tick after an I/O failure.
        c.saved(ok);
    }
};

struct Front {
    Controller* panel{};
    unsigned project{},revision{},held[8][4]{};
    int first{53};
    bool live{},primed{},requested{};
    Preferences prefs{};

    bool begin(Keyboard keyboard,TempoPanel input,Preferences::File file) {
        if (primed) return panel!=nullptr;
        primed=true;
        auto* p=attach(keyboard,input);
        if (!p || !startPanel(*p)) return false;
        prefs.load(*p,file);
        panel=p;
        return true;
    }
    void reset() {
        if (!live) return;
        prefs.observe(*panel);
        panel->projectChanged();
        prefs.observed=panel->mic().revision;
        __builtin_memset(held,0,sizeof held);
        live=false;
    }
    void update(unsigned id,unsigned gen,unsigned track,bool onInstrument,bool playable,
                bool idle,Preferences::File file,int (*lowest)(unsigned)) {
        if (!panel) return;
        if (live && (id!=project || gen!=revision)) reset();
        if (!id) return;
        project=id; revision=gen; live=true;
        if (!onInstrument) panel->dismiss();
        const bool armed=panel->mic().cfg.mode!=field::Off;
        if (panel->visible() || armed || requested) {
            const unsigned selected=onInstrument ? track : 8u;
            unsigned anchor=selected;
            // Keep a fixed group in one range even if an unrelated track is selected.
            const unsigned mask=panel->route().mask;
            if (mask) { anchor=0; while (anchor<8 && !(mask&(1u<<anchor))) ++anchor; }
            int base=anchor<8 ? lowest(anchor) : first;
            if (base>=0 && base<=104) first=base;
            panel->selection(selected,base,playable);
            prefs.observe(*panel);
            requested=panel->visible() || armed;
        }
        if (prefs.dirty && idle && !panel->visible()) prefs.flush(*panel,file);
    }
    bool key(const u32* e,bool eligible) {
        if (!panel || !e) return false;
        if (e[0]==1 && e[1] && eligible && live) requested=true;
        return panel->key(e,live && eligible);
    }
    bool turn(unsigned index,const opxy::i32* event,bool print) {
        if (!live || !event || (!panel->visible() && !print)) return false;
        if (index>23 && (index<32 || index>35)) return false;
        const int values[]={int(event[0]),int(event[1])};
        panel->turn(index%4,values);
        return true;
    }
    // Only physical input reaches this path. Pair a claimed learning press
    // with its original pitch even after a menu or octave change.
    bool piano(unsigned track,unsigned pitch,unsigned velocity) {
        if (!panel || track>=8 || pitch>=128 || velocity>127) return false;
        unsigned& bits=held[track][pitch>>5];
        const unsigned bit=1u<<(pitch&31);
        if (bits&bit) {
            if (!velocity) bits&=~bit;
            return true;
        }
        if (!live || pitch<unsigned(first) || pitch>=unsigned(first)+24) return false;
        const unsigned index=pitch-unsigned(first);
        if (!panel->piano(track,index,velocity)) return false;
        if (velocity) {
            bits|=bit;
            (void)panel->piano(track,index,0);
        }
        return true;
    }
};
}

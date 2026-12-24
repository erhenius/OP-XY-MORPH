// Independent M4 view. Input is a read-only controller snapshot. No audio,
// routing or project services here. Included once inside morphcapture.
#pragma once
namespace hocket_view {
#include "HocketAxis.hpp"
static const char* pitch_text(opxy::i32 n) {
    static const char* const names[]={
        "-48","-47","-46","-45","-44","-43","-42","-41","-40","-39","-38","-37",
        "-36","-35","-34","-33","-32","-31","-30","-29","-28","-27","-26","-25",
        "-24","-23","-22","-21","-20","-19","-18","-17","-16","-15","-14","-13",
        "-12","-11","-10","-9","-8","-7","-6","-5","-4","-3","-2","-1",
        "0","+1","+2","+3","+4","+5","+6","+7","+8","+9","+10","+11",
        "+12","+13","+14","+15","+16","+17","+18","+19","+20","+21","+22","+23",
        "+24","+25","+26","+27","+28","+29","+30","+31","+32","+33","+34","+35",
        "+36","+37","+38","+39","+40","+41","+42","+43","+44","+45","+46","+47",
        "+48"
    };
    return names[n+48];
}

inline void draw_page(Frame& f, const hud::Snapshot& snapshot)
{
    using namespace note_art;
    const auto& r = snapshot.hocket;
    const bool alt = snapshot.shifted;
    const char* const tracks[] = {"Off","T1","T2","T3","T4","T5","T6","T7","T8"};
    const char* const delays[] = {"0","1/64","1/32","1/16","2/16","3/16","4/16","5/16",
        "6/16","7/16","8/16","9/16","10/16","11/16","12/16","13/16","14/16","15/16",
        "20ms","50ms","100ms","250ms","500ms"};
    static_assert(sizeof(delays)/sizeof(*delays) == note::delayCount);
    const char* const forks[] = {"Off","16","24","32","40","48","56","64","72","80",
                                 "88","96","104","112","120"};
    using P = note::Pattern;
    const auto& g = r.grid;
    const auto& e = snapshot.editor;
    const bool spray = r.enabled==note::Spray;
    const bool phrase = r.phrase();
    const u32 slot=snapshot.cursor ? snapshot.cursor-1 : 8;
    const auto show = [&](Leaf p, i32 dx=0, i32 dy=0) { node(f,p.id,p.x+dx,p.y+dy); };
    const auto label = [&](u32 id,i32 x,i32 y,i32 size,const char* value) {
        txt(f,id,x,y,value,(size*1024+7)/15);
    };
    const auto foot = [&](u32 k,const char* value) {
        show(mainPressIds[k]); show(brackets[k]);
        label(7+k,55+106*i32(k),206,11,value);
    };
    const auto badge = [&](i32 x,i32 y) {
        node(f,shiftBadge.id,x,y);
        txt(f,24,x+3,y+9,"SHIFT",587);
    };
    // These light slots are shared with Morph. The two pages are exclusive.
    constexpr u32 light[]={11,12,13,14,15,28,29,30};
    d::hide(f,ui::cover);
    show(back); show(topRule); show(footerRule);
    label(0,30,29,13,"hocket");
    if (e.open) {
        const char* const count[]={"0 / 8","1 / 8","2 / 8","3 / 8","4 / 8","5 / 8","6 / 8","7 / 8","8 / 8"};
        label(1,365,29,12,e.armed?"capture":(spray?"spray editor":"arp editor"));
        label(2,30,64,15,e.armed?"Play notes":(e.enable?"Steps on/off":"Semitones"));
        label(3,345,63,11,e.armed?count[e.count]:(alt?"5-8":"Hold Shift for 5-8"));
        if (alt && !e.armed) badge(298,51);
        show(tab0); show(cell0);
        const char* const numbers[]={"1","2","3","4","5","6","7","8"};
        for (u32 i=0;i<8;++i) {
            const bool focus=!e.armed && (i>=4)==alt;
            const bool on=e.armed ? i<e.count : g.mask()&(1u<<i);
            const auto cell=cellOnIds[i];
            const i32 x=cell.x+24;
            if (focus) {
                show(tabSelIds[i%4],alt?212:0);
                show(bankKnobIds[i%4],alt?212:0);
            }
            label(focus && i%4>=2 ? 25+i%2 : light[i],x-4,99,13,numbers[i]);
            const i32 pitch=e.armed?e.pitch(i):g.pitch(i);
            if (on) {
                show(cell);
                label(40+i,x,133,17,pitch_text(pitch));
            } else if (!e.armed) {
                const i32 half=!pitch?5:((pitch>9||pitch<-9)?14:10);
                label(32+i,x-half,133,17,pitch_text(pitch));
            }
        }
        if (!e.armed && slot<8) node(f,cursor.id,cellOnIds[slot].x+22,149);
        if (!e.armed) {
            foot(0,g.option(P::Shuffle)?"Shuffle":(spray?"Scatter":"Forward"));
            foot(1,"Playhead");
        }
        foot(2,e.armed?"Keep":"Capture");
        foot(3,e.armed?"Cancel":(e.enable?"Edit on/off":"Edit pitch"));
        return;
    }
    show(bottomRule);
    label(32,382,29,12,alt?"handoffs":"playhead");
    if (alt) badge(335,17);
    const char* const modes[]={"Off","Note","Spray","Arp"};
    const char* const rates[]={"1/32","1/32.","1/16","1/16.","1/8","1/8.","1/4","1/4.","1/2"};
    const char* const times[]={"Decay  1 s","Decay  2 s","Decay  3 s","Decay  5 s","Decay  250 ms","Decay  500 ms"};
    const auto percent = [&](u32 id,i32 x,i32 n) {
        char word[7]={};
        u32 i=0;
        if (n<0) { word[i++]='-'; n=-n; }
        if (n>=100) word[i++]='1';
        if (n>=10) word[i++]=char('0'+n/10%10);
        word[i++]=char('0'+n%10); word[i]='%';
        label(id,x,77,17,word);
    };
    if (!alt) for (u32 k=0;k<(phrase?4u:2u);++k) show(mainKnobIds[k]);
    if (r.enabled) show(modeIconIds[r.enabled-1]);
    label(33,47,56,10,"Playhead"); label(1,72,77,17,modes[r.enabled]);
    label(34,153,56,10,phrase?(spray?"Nudge":"Swing"):"Vel fork");
    label(36,365,56,10,"Gate");
    if (!phrase) {
        label(2,153,77,17,forks[r.fork]); label(4,365,77,17,"Held");
        show(noteWire);
    } else {
        percent(2,153,spray?5*i32(g.nudge):(g.swing<0?-1:1)*i32(g.magnitude()));
        label(35,259,56,10,"Rate"); label(3,259,77,17,rates[g.rate()]);
        percent(4,365,5*i32(g.gate()+1));
        hocket_axis::Axis axis{};
        i32 pitches[8];
        for (u32 i=0;i<8;++i) pitches[i]=g.pitch(i);
        axis.build(pitches,g.mask());
        for (u32 i=0;i<8;++i) {
            show(hocket_dot_Ids[i]);
            if (axis.contains(pitches[i])) {
                const auto mark=hocket_dot_Ids[8+2*i+((g.mask()>>i&1u)?0u:1u)];
                d::place(f,mark.id,mark.x*1024,axis.mark(pitches[i])-512,1024,0,d::Paint::keep);
            }
            if (i<axis.count) {
                const i32 n=axis.pitches[i], y=axis.labels[i];
                const i32 width=n==0?4:(n>9||n<-9?12:8);
                d::text(f,light[i],(101-width)*1024+512,y+2560,478,pitch_text(n));
                d::place(f,axisTickIds[i].id,103*1024,y,1024,0,d::Paint::keep);
                if (!n) d::place(f,zeroLine.id,112*1024,axis.mark(n),1024,0,d::Paint::keep);
            }
        }
        if (slot<8) show(cursor,15*i32(slot)+(slot>=4?4:0));
    }
    show(originBox); label(40,51,149,19,tracks[snapshot.track+1]);
    show(stem);
    for (u32 j=0;j<2;++j) {
        const auto dest=r.to[j];
        show(dest?(j?branchOn1:branchOn0):(j?branchOff1:branchOff0));
        show(j?destBox1:destBox0);
        if (alt) {
            if (dest) show(j?destEdit1:destEdit0);
            show(j?knockout1:knockout0);
            show(j?routeKnob2:routeKnob0);
            show(j?routeKnob3:routeKnob1);
        }
        label(5+j,372,122+47*i32(j),14,tracks[dest]);
        if (dest) label(37+j,423,121+47*i32(j),12,delays[r.delay[j]]);
    }
    if (!snapshot.noteProvider) label(39,30,206,11,"PREVIEW");
    else if (!alt) {
        foot(1,"Semitones");
        if (phrase) {
            foot(0,g.option(P::Steps)?"Steps":"Root");
            foot(2,spray?times[g.tail]:(g.option(P::Repeat)?"Repeat":"Once"));
            foot(3,g.option(P::Rest)?"Rest":"Skip");
        }
    } else {
        const auto state = snapshot.routeStatus;
        const char* const sent[] = {"sent to T1","sent to T2","sent to T3","sent to T4",
                                    "sent to T5","sent to T6","sent to T7","sent to T8"};
        const char* const received[] = {"received from T1","received from T2","received from T3",
            "received from T4","received from T5","received from T6","received from T7","received from T8"};
        using R = note::Notice;
        if (state.kind == R::Sent) label(39,30,206,11,sent[state.track & 7]);
        if (state.kind == R::Received) label(39,30,206,11,received[state.track & 7]);
        if (state.kind == R::Pending) label(39,30,206,11,"handoff pending");
        if (state.kind == R::Full) label(39,30,206,11,"Hocket queue full");
    }
}
} // namespace hocket_view

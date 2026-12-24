#pragma once
#include "Route.hpp"
#include "menu.hpp"
#include "FieldRows.hpp"

namespace liminal::performance {
using field::Grey;
using field::Page;

inline const char* heading(Page page) {
    switch (page) {
    case Page::Modes: return "mode";
    case Page::Settings: return "settings";
    case Page::HumEdit: return "hum settings";
    case Page::HitMap: return "sound map";
    case Page::Slot: return "edit slot";
    case Page::Root: return "root";
    case Page::Scale: return "scale";
    case Page::Teach: return "learn hit";
    case Page::Clap: return "release clap";
    }
    return "";
}

inline void micPage(Grey& g,const field::Menu& menu,const field::Music& m,
                    const Route& route,unsigned ms,bool keysReady,bool saved) {
    const Page page=menu.page;
    g.title("mic triggers",heading(page),247);
    g.box(355,8,1,181,136);
    g.icon(419,110,field::hudEye);
    const int count=menu.rows(m);
    const int visible=count>7?7:count;
    const int first=field::clamp(menu.row-3,0,count-visible);
    const int height=visible==7 ? 19 : visible==6 ? 22 : 29;
    const int top=visible>=6 ? 39 : 49;
    for (int j=0;j<visible;++j) {
        const int i=first+j,y=top+j*height;
        const bool selected=i==menu.row;
        field::Word name,value;
        field::rowWords(menu,m,i,name,value);
        const auto ink=selected ? Grey::Black : Grey::White;
        g.box(8,y,337,height-2,selected?248:35);
        const int baseline=y+(height+8)/2;
        g.text(16,baseline,name.buf,15,ink);
        if (value.len) {
            const bool longValue=value.len>12;
            g.text(longValue?115:222,baseline,value.buf,longValue?13:14,ink);
        }
    }
    if (count>visible) {
        const int extent=height*visible-2;
        g.box(348,top,2,extent,46);
        g.box(348,top+extent*first/count,2,extent*visible/count,216);
    }
    const char* firstTip="K1 scroll";
    const char* secondTip=page==Page::HumEdit && menu.row<2 ? "K2 adjust" : "K2 select";
    if (!saved) { firstTip="Save failed"; secondTip=""; }
    else if (page==Page::Teach || m.lesson==field::ClapSound) {
        firstTip=m.lesson==field::ClapSound?"Clap once":m.lesson==field::HitSound?"Make sound":"Play a key";
        secondTip="K4 cancel";
    }
    g.text(14,188,firstTip,11,Grey::GreyText);
    g.text(122,188,secondTip,11,Grey::GreyText);
    g.text(237,188,page==Page::Modes?"K4 exit":"M2 route",11,Grey::GreyText);

    // Empty squares on Route mean Follow. The current effective track is
    // identified here without setting a switch on the user's behalf.
    char follow[]="Follow T1";
    if (unsigned(route.selected)<8) follow[8]=char('1'+route.selected);
    g.text(370,24,route.mask?"Selected":route.selected<0?"Follow":follow,12);
    const unsigned destinations=route.destinations();
    for (unsigned i=0;i<8;++i) {
        const int x=370+int(i)*12;
        g.box(x,31,9,3,(destinations&(1u<<i)) ? 245 : 55);
    }
    g.text(370,59,m.cfg.mode==field::Hum?"Hum":m.cfg.mode==field::Hit?"Hit":"Off",17);
    g.box(370,155,94,3,48);
    if (m.mic && m.cfg.mode!=field::Off)
        g.box(370,155,field::clamp(int(m.meter)*94/15000,0,94),3,244);

    const bool live=m.mic && m.armed && m.cfg.mode!=field::Off;
    const bool flash=menu.sawFlash && ms-menu.flashAt<410;
    const char* state=m.cfg.mode==field::Off?"Standby":!keysReady?"Keys unavailable":
        !m.mic?"Waiting for mic":!m.armed?"Input paused":
        m.lesson==field::HitSound?"Make a sound":
        m.lesson==field::HitKey || m.lesson==field::RemapKey?"Play a key":
        m.lesson==field::ClapSound?"Clap once":
        menu.sawClear && ms-menu.clearAt<700?"Clap released":
        flash?"Note on":m.held() && m.cfg.hold?"Hold":"Listening";
    g.text(370,174,state,11,flash && live?Grey::White:Grey::GreyText);
    if (live) {
        field::Word notes;
        if (m.cfg.hold && m.held()) {
            unsigned shown=0;
            for (int k=0;k<24;++k) if (m.isHeld(k)) {
                if (shown==3) { notes.add(" +"); break; }
                if (shown++) notes.chr(' ');
                notes.note(m.first+k);
            }
        } else if (m.played>=0) {
            notes.note(m.heard); notes.add(" > "); notes.note(m.played);
        }
        g.text(370,188,notes.buf,notes.len>12?10:12);
    }
}
}

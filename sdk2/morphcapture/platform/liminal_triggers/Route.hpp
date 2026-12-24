#pragma once
#include "Grey.hpp"
#include "Eyes.hpp"

namespace liminal::performance {
// Keep explicit choices independent from the current instrument. A blank
// grid follows it without silently selecting the corresponding switch.
struct Route {
    int selected=-1;
    unsigned mask=0, bank=0;
    unsigned destinations() const {
        return mask ? mask : unsigned(selected)<8 ? 1u<<selected : 0u;
    }
    void enter() {
        bank=mask ? unsigned((mask&15)==0) : unsigned(selected>=4);
    }
    void turn(unsigned knob,int delta) {
        if (knob>=4) return;
        const unsigned bit=1u<<(bank*4+knob);
        if (delta>0) mask|=bit;
        if (delta<0) mask&=~bit;
    }
    void paint(field::Grey& g) const {
        // Match Morph AUX M2, including both banks and the unselected cells.
        g.title("mic triggers", "route",295);
        g.text(363,24,bank?"Tracks 5-8":"Tracks 1-4",12);
        char follow[]="Follow T1";
        if (unsigned(selected)<8) follow[8]=char('1'+selected);
        g.text(35,70,mask?"Selected":selected<0?"Follow":follow,10);
        g.icon(71,109,field::routeEye);
        g.box(108,109,20,1,232);
        g.box(127,90,1,39,232);
        g.box(127,90,21,1,232);
        g.box(127,128,21,1,232);
        constexpr unsigned gradient[]={5,85,155,204};
        for (unsigned t=0;t<8;++t) {
            const int x=148+32*int(t);
            const bool focus=t/4==bank, active=(mask&(1u<<t))!=0;
            g.text(x+6,70,active?"on":"off",10);
            g.box(x,75,29,33,236);
            if (focus) g.box(x+1,76,27,31,gradient[t%4]);
            g.digit(t,x+14,100,24,!focus || t%4>=2);
            g.box(x,112,29,33,236);
            if (!active) g.box(x+1,113,27,31,5);
        }
        g.text(12,185,"Click to switch banks",11,field::Grey::GreyText);
        g.text(188,185,"Clear all to follow",11,field::Grey::GreyText);
    }
};
}

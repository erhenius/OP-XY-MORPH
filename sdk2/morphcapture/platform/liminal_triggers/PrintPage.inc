// Include in the same translation unit as the existing TEMPO owner. All
// player state, key handling, capture, audition and editing remain in R20.
#include "Grey.hpp"
namespace liminal::performance {
void drawPrint(field::Grey& g) {
    using G=field::Grey;
    if (!tempoOutput() || !tempoOutput()->ready()) return;
    if (!opened) {
        if (ready && system_page()) {
            g.begin(false);
            g.box(288,198,177,17,18);
            g.text(292,211,"Print / hold Tempo",11);
        }
        return;
    }
    g.begin();
    g.title("print player",settings?"settings":"instrument",251);
    g.box(345,32,126,1,112);
    if (settings) {
        g.text(21,70,"Capture"); g.text(371,70,listen?"On":"Off",17);
        g.box(20,86,440,1,76);
        g.text(21,114,"Pass size"); g.text(365,114,labels[setting],17);
        g.text(414,114,"bars",11,G::GreyText);
        g.text(21,157,"All eight tracks",12,G::GreyText);
        g.foot(0,"Capture"); g.foot(1,"Shorter"); g.foot(2,"Longer"); g.foot(3,"Back");
    } else {
        const char* scopes[]={"Current","All","Selected"};
        g.text(20,53,"Scope",10,G::GreyText);
        g.text(20,74,scopes[scope],17);
        const unsigned mask=tracks();
        for (unsigned t=0;t<8;++t) {
            const int x=222+int(t)*30;
            const bool active=(mask&(1u<<t))!=0;
            g.box(x,50,25,25,active?248:35);
            g.digit(t,x+12,68,15,active);
        }
        const Pass* p=panel_take();
        g.text(126,53,"K2 shift 1/16",10,G::GreyText);
        if (!p || !shift_ticks) g.text(126,74,"Raw",17);
        else {
            int amount=int(shift_ticks);
            if (shift_ticks>p->length/2) amount-=int(p->length);
            unsigned n=unsigned(amount<0?-amount:amount);
            char value[19]="";
            int pos=12;
            do { value[--pos]=char('0'+n%10); n/=10; } while (n);
            if (amount<0) value[--pos]='-';
            __builtin_memcpy(value+12," ticks",7);
            g.text(126,74,value+pos,13);
        }
        g.box(20,86,441,1,76);
        if (p) {
            // Keep the original time grid, wrapped notes and audition marker.
            const auto rect=[&](int x,int y,int w,int h,U c) {
                g.box(x,y,w,h,c==0xffe53640?255:c&255);
            };
#include "PrintChart.inc"
        } else g.text(22,134,"First pass incomplete",15,G::GreyText);
        g.foot(0,"Scope"); g.foot(1,::opxy::platform::r31::shiftHeld()?"Undo":"Settings");
        g.foot(2,preview.playing?"Stop":"Audition"); g.foot(3,"Print");
    }
    if (status) {
        unsigned n=0;
        while (status[n]) ++n;
        if (n<opxy::draw::text_capacity) g.text(20,186,status,12);
        else {
            unsigned cut=opxy::draw::text_capacity-1;
            while (cut && status[cut]!=' ') --cut;
            if (!cut) cut=opxy::draw::text_capacity-1;
            char head[opxy::draw::text_capacity]{};
            __builtin_memcpy(head,status,cut);
            g.text(20,186,head,12);
            g.text(215,186,status+cut,12);
        }
    }
}
}

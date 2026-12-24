#pragma once
#include <opxy/ui/Drawing.hpp>

// Borrow Morph's retained caption slots only during the frontmost page.
// Positions are baselines. All labels use the same 15 px template and Q10
// size conversion as HocketView.hpp. Colour and anchor belong to the SVG.
namespace field {
struct Grey {
    using U=opxy::u32;
    static constexpr U text_count=48;
    opxy::draw::Text (&texts)[text_count];
    void* context;
    void (*fill)(void*,int,int,int,int,unsigned);
    void (*span)(void*,int,int,const opxy::u8*,int);
    unsigned light=0, muted=0, inverted=0;
    bool valid=true, active=false;

    void box(int x,int y,int w,int h,unsigned shade) {
        if (w>0 && h>0) fill(context,x,y,w,h,shade);
    }
    void begin(bool full=true) {
        active=true;
        light=muted=inverted=0;
        for (U i=0;i<text_count;++i) opxy::draw::text(*this,i,640*1024,320*1024,1024,"");
        if (full) box(0,0,480,220,5);
    }
    enum Ink { White, GreyText, Black };
    void put(unsigned slot,int x,int y,const char* s,int px) {
        if (slot>=text_count || !active || texts[slot].chars[0]) { valid=false; return; }
        for (U i=0;s[i];++i) if (i>=opxy::draw::text_capacity-1) { valid=false; return; }
        opxy::draw::text(*this,slot,x*1024,y*1024,(px*1024+7)/15,s);
    }
    void text(int x,int y,const char* s,int px=15,Ink ink=White) {
        if (!s || !*s) return;
        U slot=text_count;
        if (ink==White && light<20) { slot=light<16?light:light+12; ++light; }
        if (ink==GreyText && muted<8) slot=32+muted++;
        if (ink==Black && inverted<4) slot=24+inverted++;
        put(slot,x,y,s,px);
    }
    void digit(unsigned t,int cx,int y,int px,bool dark) {
        const char number[]={char('1'+t),0};
        if (dark) put(40+t,cx,y,number,px);
        else text(cx-(px*5)/16,y,number,px);
    }
    template<int H,int W>
    void icon(int cx,int cy,const opxy::u8 (&data)[H][W]) {
        for (int y=0;y<H;++y) span(context,cx-W/2,cy-H/2+y,data[y],W);
    }
    void title(const char* name,const char* sub,int x) {
        text(12,24,name,13);
        text(x,24,sub,12,GreyText);
        box(9,32,336,1,112);
    }
    void foot(int i,const char* s,bool selected=false,bool dim=false) {
        const int x=120*i;
        box(x,197,120,1,110);
        if (selected) box(x+1,198,118,22,242);
        else if (i) box(x,201,1,15,104);
        text(x+16,213,s,11,selected?Black:dim?GreyText:White);
    }
};
}

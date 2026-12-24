#pragma once

#include "music.hpp"
namespace field {
enum class Page { Modes, Settings, HumEdit, HitMap, Slot, Root, Scale, Teach, Clap };
enum class Action { Move, Edit, Enter, Back, Bind };
struct Menu {
    Page page=Page::Modes;
    int row=0,slot=0;
    unsigned flashAt=0,flashCount=0,clearAt=0,clearCount=0;
    bool sawFlash=false,sawClear=false;
    void open(const Music& m);
    bool act(Action a,int value,Music& m); // true closes the page
    void sync(const Music& m,unsigned ms);

    int rows(const Music& m) const;
    void go(Page p,int index=0){page=p;row=index;}
};
}

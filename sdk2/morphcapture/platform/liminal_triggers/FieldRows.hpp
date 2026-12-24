#pragma once
#include "menu.hpp"
namespace field {
inline int clamp(int x,int a,int b){return x<a?a:x>b?b:x;}
struct Word {
    char buf[56]{};unsigned len=0;
    void chr(char c){if(len+1<sizeof(buf)){buf[len++]=c;buf[len]=0;}}
    void add(const char* s){while(*s)chr(*s++);}
    void num(int n){
        if(n<0){chr('-');n=-n;}
        if(n>=10)num(n/10);
        chr(char('0'+n%10));
    }
    void note(int n){if(n<0){add("--");return;}add(names[n%12]);num(n/12-1);}
};
inline void rowWords(const Menu& menu,const Music& m,int i,Word& l,Word& r) {
        switch(menu.page){
        case Page::Modes:l.add(i==0?"Hum":i==1?"Hit":"Off");if((i==0&&m.cfg.mode==Hum)||(i==1&&m.cfg.mode==Hit)||(i==2&&m.cfg.mode==Off))r.add("Active");break;
        case Page::Settings:{
            const char* const f[]={"Mode","Hold","Scale lock","Root","Scale",m.cfg.mode==Hum?"Hum settings":"Hit sound map"};
            l.add(f[i]);
            if(!i)r.add(m.cfg.mode==Hum?"Hum":"Hit");else if(i==1||i==2)r.add((i==1?m.cfg.hold:m.cfg.locked)?"On":"Off");
            else if(i==3)r.add(names[m.cfg.root]);else if(i==4)r.add(scales[m.cfg.scale].name);else r.chr('>');
            break;}
        case Page::Root:l.add(names[i]);if(i==m.cfg.root)r.add("SET");break;
        case Page::Scale:l.add(scales[i].name);if(i==m.cfg.scale)r.chr('*');break;
        case Page::HumEdit:l.add(i==0?"Pitch lock":i==1?"Transpose":"Release clap");
            if(!i){r.num(m.cfg.lock*5);r.chr('%');}else if(i==1){r.num(int(m.cfg.transpose)-48);r.add(" st");}else r.add(m.customClap()?"Learned":"Factory");break;
        case Page::HitMap:l.add("Slot ");l.num(i+1);if(m.trained(i))r.note(m.cfg.keys[i]);else r.add("Empty");break;
        case Page::Slot:l.add(i?"Relearn sound":"Assigned key");if(!i)r.note(m.cfg.keys[menu.slot]);break;
        case Page::Teach:l.add(m.lesson==HitSound?"Make the sound":"Press a piano key");r.chr('#');r.num(menu.slot+1);break;
        case Page::Clap:l.add(i?"Use factory clap":m.lesson==ClapSound?"Clap once":"Teach my clap");break;
        }
}
}

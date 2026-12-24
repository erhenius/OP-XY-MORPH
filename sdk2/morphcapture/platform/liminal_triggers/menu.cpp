#include "menu.hpp"
#include "FieldRows.hpp"
namespace field {
int Menu::rows(const Music&) const{
    switch(page){
    case Page::Modes:case Page::HumEdit:return 3;
    case Page::Settings:return 6;
    case Page::HitMap:return 8;
    case Page::Slot:case Page::Clap:return 2;
    case Page::Root:return 12;
    case Page::Scale:return 17;
    case Page::Teach:return 1;
    }return 1;
}
void Menu::open(const Music& m){go(Page::Modes,m.cfg.mode==Hit?1:0);}
bool Menu::act(Action a,int value,Music& m){
    Config c=m.cfg;
    if(a==Action::Bind){if(page==Page::Teach && m.bind(value))go(Page::HitMap,slot);return false;}
    if(a==Action::Back){
        m.cancel();
        switch(page){
        case Page::Modes:return true;
        case Page::Settings:open(m);break;
        case Page::Root:go(Page::Settings,3);break;
        case Page::Scale:go(Page::Settings,4);break;
        case Page::HumEdit:case Page::HitMap:go(Page::Settings,5);break;
        case Page::Slot:case Page::Teach:go(Page::HitMap,slot);break;
        case Page::Clap:go(Page::HumEdit,2);break;
        }return false;
    }
    if(a==Action::Move){if(page!=Page::Teach && m.lesson!=ClapSound)row=clamp(row+value,0,rows(m)-1);return false;}
    if(a==Action::Edit){
        if(page==Page::Settings && (row==1 || row==2)){
            Byte& flag=row==1?c.hold:c.locked;flag=value>0;
        }else if(page==Page::HumEdit && row<2){
            if(row==0)c.lock=Byte(clamp(int(c.lock)+value,0,20));
            else c.transpose=Byte(clamp(int(c.transpose)+value,0,96));
        }else return act(Action::Move,value,m);
        m.configure(c);return false;
    }
    if(page==Page::Modes){
        c.mode=row==0?Hum:row==1?Hit:Off;m.configure(c);
        if(c.mode==Off)return true;
        go(Page::Settings);return false;
    }
    if(page==Page::Settings){
        switch(row){
        case 0:open(m);break;
        case 1:c.hold=!c.hold;m.configure(c);break;
        case 2:c.locked=!c.locked;m.configure(c);break;
        case 3:go(Page::Root,c.root);break;
        case 4:go(Page::Scale,c.scale);break;
        case 5:go(c.mode==Hum?Page::HumEdit:Page::HitMap);break;
        }return false;
    }
    if(page==Page::Root || page==Page::Scale){
        if(page==Page::Root){c.root=Byte(row);go(Page::Settings,3);}
        else{c.scale=Byte(row);go(Page::Settings,4);}
        m.configure(c);return false;
    }
    if(page==Page::HitMap){
        slot=row;
        if(m.trained(slot))go(Page::Slot);else if(m.mic && m.armed){m.learnHit(slot);go(Page::Teach);}
    }else if(page==Page::Slot){
        if(!m.mic || !m.armed)return false;
        if(row==0)m.remap(slot);else m.learnHit(slot);
        go(Page::Teach);
    }else if(page==Page::HumEdit && row==2)go(Page::Clap);
    else if(page==Page::Clap && m.lesson==None){
        if(row==0){if(m.mic && m.armed)m.learnClap();}else{m.factoryClap();go(Page::HumEdit,2);}
    }
    return false;
}
void Menu::sync(const Music& m,unsigned ms){
    if(flashCount!=m.flashes){flashCount=m.flashes;flashAt=ms;sawFlash=true;}
    if(clearCount!=m.clears){clearCount=m.clears;clearAt=ms;sawClear=true;}
    if(page==Page::Teach && m.lesson==None)go(Page::HitMap,slot);
}
}

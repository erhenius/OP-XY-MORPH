namespace {
void line(int a,int b,int y,U ink){
    if(y<0||y>=220||a>b||a>=480||b<0)return;
    int start[2]={(a<0?0:a)*1024,y*1024},end[2]={(b>479?479:b)*1024,y*1024};
    stock<void(int*,int*,const U*)>(::opxy::platform::r31::drawLine)(start,end,&ink);
}
const char* labels[]={"1/4","1/2","3/4","1","2","3","4","5","6","7","8","12","16"};
constexpr U cell=0xff232323,grey=0xffaaaaaa,white=0xffeeeeee;
}

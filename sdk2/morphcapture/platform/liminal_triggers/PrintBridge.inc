// Included beside the single Print history, inside the temporary R26 collection.
#include "PrintPage.inc"
extern "C" bool liminal_print_visible() { return opened && ownerReady(); }
extern "C" bool liminal_print_system() { return system_page(); }
extern "C" void liminal_print_dismiss() {
    // Release audition notes via the normal close path. Preserve key-up ownership.
    if (opened) { pending=false; close(); }
}
extern "C" void liminal_print_cancel() {
    // Drop a pending tap without replaying it into a new project.
    pending=opened=tempo=settings=system_origin=false;
    shift_ticks=0;
    history.pinned=-1;
    status=nullptr;
}
extern "C" void liminal_grey_line(int a,int b,int y,unsigned level) {
    line(a,b,y,0xff000000u|(0x010101u*(level&255)));
}
extern "C" bool liminal_settings(unsigned index,field::Saved& data,bool write) {
    if (index>1) return false;
    const char* path=index?"/fat32/liminal-mic-b.cfg":"/fat32/liminal-mic-a.cfg";
    return micPrefFile(path,data,write);
}

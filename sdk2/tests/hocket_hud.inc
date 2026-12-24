#include "NoteOutput.hpp"
nh::HocketRoutes playback{};
const auto& published = playback.settings();
void note_frame(const char* name)
{
    auto* out = std::fopen(name, "w");
    VERIFY(out);
    for (u32 k=0; k<canvas.node_count; ++k) {
        const auto& n = canvas.nodes[k];
        if (n.x != 640*1024 || n.y != 320*1024) {
            VERIFY(n.scale==1024 && n.cos==1024 && !n.sin);
            std::fprintf(out, "node\t%u\t%d\t%d\t%d\t%d\t%d\t%u\t%u\n",k,n.x,n.y,n.scale,n.cos,n.sin,n.shade,static_cast<u32>(n.paint));
        }
    }
    for (u32 k=0; k<canvas.text_count; ++k) {
        const auto& t = canvas.texts[k];
        if (*t.chars) std::fprintf(out,"text\t%u\t%d\t%d\t%d\t%s\n",k,t.x,t.y,t.scale,t.chars);
    }
    VERIFY(std::fclose(out) == 0);
}
bool shows(const char* label)
{
    for (const auto& t:canvas.texts) if (!std::strcmp(t.chars,label)) return true;
    return false;
}
void hocket_hud()
{
    using Origin = nh::Edge::Origin;
    selected = 0;
    foreground = kInstrumentController;
    module = held_keys = shift = 0;
    advance(2);
    VERIFY(!edge(9,true) && !edge(9,false)); // outside HUD
    tap_track(0);
    hold_hud(12);
    VERIFY(draw_hud());
    const auto old = project.scene[0][0][0];
    const auto mode = s.mode;
    const auto travel = s.travel;
    const auto writes = sets;
    VERIFY(edge(9,true) && edge(9,true) && edge(9,false));
    advance(2);
    VERIFY(draw_hud() && morph::screen.hocket && morph::screen.latch && module == 0);
    VERIFY(shows("hocket"));
    VERIFY(shows("PREVIEW"));
    VERIFY(!edge(14,true));
    hold_hud(12);
    VERIFY(!draw_hud(74) && !edge(14,false));
    VERIFY(playback.connect(nh::feed));
    VERIFY(!playback.connect(nh::feed));
    hold_hud(3);
    VERIFY(draw_hud());
    VERIFY(!shows("PREVIEW"));
    turn_hud(0, 1);
    turn_hud(1, 7);
    turn_hud(2, 2);
    turn_hud(3, 3);
    advance(2);
    VERIFY(draw_hud());
    VERIFY(!s.routes.row[0].to[0] && !s.routes.row[0].to[1]);
    VERIFY(shows("Note"));
    VERIFY(shows("64"));
    shift = 1;
    VERIFY(draw_hud());
    turn_hud(0,2);
    turn_hud(2,3);
    turn_hud(1,3);
    turn_hud(3,1);
    advance(2);
    VERIFY(draw_hud());
    note_frame("handoffs.tsv");
    shift = 0;
    VERIFY(draw_hud());
    note_frame("playhead.tsv");
    VERIFY(shows("Semitones"));
    // Exercise the real published settings while the Morph M1 HUD owns the screen.
    // The test stream runs on the sequencer clock, without an M4 display callback.
    const auto background = [&](nh::Playhead mode, opxy::routing::Source origin) {
        struct Audio {
            bool live[8][128]{};
            u32 hits[8]{}, starts{}, ends{};
            bool sendOn(u32 t, u32 k, u32 velocity, bool) {
                VERIFY(t<8 && k<128 && velocity && !live[t][k]);
                live[t][k]=true;
                ++hits[t]; ++starts;
                return true;
            }
            void sendOff(u32 t,u32 k) {
                VERIFY(t<8 && k<128 && live[t][k]);
                live[t][k]=false; ++ends;
            }
        } sink;
        VERIFY(published.enabled && published.routes.row[0].enabled==mode);
        const auto frame=[](u32 step) {
            return opxy::routing::Frame{step,step*2/5,1200,0,true};
        };
        playback.input({0,60,101,origin},frame(0),sink);
        VERIFY(playback.replaced() && sink.hits[0]==1);
        VERIFY(edge(9,true) && edge(9,false));
        hold_hud(3);
        VERIFY(draw_hud() && !morph::screen.hocket && !shows("hocket"));
        playback.step(frame(30),sink);
        hold_hud(2);
        VERIFY(draw_hud() && published.routes.row[0].enabled==mode);
        playback.step(frame(60),sink);
        VERIFY(sink.hits[0]==2 && sink.hits[1]==1);
        playback.input({0,60,0,origin},frame(61),sink);
        playback.step(frame(90),sink);
        playback.step(frame(120),sink);
        VERIFY(sink.hits[0]==3 && !playback.dropped());
        playback.stop(sink);
        VERIFY(!playback.active() && sink.starts==sink.ends);
        VERIFY(edge(9,true) && edge(9,false));
        hold_hud(3);
        VERIFY(draw_hud() && morph::screen.hocket && shows("hocket"));
    };
    const auto noteOnly=s.routes.row[0];
    turn_hud(0,1); advance(2);
    VERIFY(draw_hud() && shows("Spray") && shows("Nudge") && shows("Decay  1 s"));
    note_frame("spray.tsv");
    background(nh::Spray,opxy::routing::Source::Direct);
    turn_hud(0,1); advance(2);
    VERIFY(draw_hud() && shows("Arp") && shows("Swing") && shows("Once"));
    note_frame("arp.tsv");
    background(nh::Arp,opxy::routing::Source::Player);
    std::puts("PASS M4 to Morph M1 with direct Spray, player Arp, receiver, release and Stop");
    const auto click = [](u32 k) {
        VERIFY(edge(10+k,true) && edge(10+k,false));
        advance(2); VERIFY(draw_hud());
    };
    click(0); click(2); click(3);
    VERIFY(shows("Steps") && shows("Repeat") && shows("Rest"));
    click(1);
    VERIFY(shows("Semitones") && shows("Playhead") && shows("Capture") && shows("Edit pitch"));
    note_frame("editor.tsv");
    turn_hud(0,-12); advance(2);
    VERIFY(draw_hud() && shows("-12") && s.routes.row[0].grid.pitch(0)==-12);
    shift=1; VERIFY(draw_hud());
    turn_hud(3,14); advance(2);
    VERIFY(draw_hud() && shows("+14") && s.routes.row[0].grid.pitch(7)==14);
    note_frame("shifted.tsv");
    shift=0; advance(2); click(3);
    VERIFY(shows("Steps on/off"));
    turn_hud(0,-1); advance(2);
    VERIFY(!(s.routes.row[0].grid.mask()&1u));
    click(2);
    nh::feed.editor.listen(0,60);
    nh::feed.editor.listen(1,63);
    nh::feed.editor.listen(0,67);
    advance(2); VERIFY(draw_hud() && shows("2 / 8"));
    note_frame("capture.tsv");
    click(2);
    VERIFY(s.routes.row[0].grid.mask()==3 && s.routes.row[0].grid.pitch(1)==7);
    click(1); VERIFY(shows("Arp"));
    s.routes.row[0]=noteOnly; nh::feed.invalidate(); advance(2);
    VERIFY(draw_hud() && shows("Note") && !shows("Swing") && !shows("Edit pitch"));
    advance(2);
    VERIFY(edge(13,true) && edge(13,false)); // no accidental LIVE toggle
    advance(2);
    const auto& row = published.routes.row[0];
    VERIFY(published.enabled && row.enabled && row.split() == 64 &&
           row.to[0] == 2 && row.to[1] == 3 && row.delay[0] == 3 && row.delay[1] == 1);
    VERIFY(s.mode == mode && s.travel == travel && sets == writes && project.scene[0][0][0] == old);
    nh::Router route{};
    NoteOutput audio{};
    route.input({1,0,60,64,Origin::Player},published,0,1200,0,audio);
    route.input({1,0,60,0,Origin::Player},published,7,1200,0,audio);
    route.input({2,0,62,63,Origin::Track},published,8,1200,0,audio);
    // Close Hocket with the active track. A pending note survives dismissal.
    tap_track(0);
    hold_hud(2);
    VERIFY(!draw_hud() && !morph::screen.latch && !morph::screen.hocket);
    VERIFY(published.enabled && published.routes.row[0].enabled);
    VERIFY(!edge(9,true) && !edge(9,false)); // M4 is stock while closed
    tap_track(0);
    hold_hud(2);
    VERIFY(draw_hud() && !morph::screen.hocket);
    VERIFY(edge(9,true) && edge(9,false));
    hold_hud(3);
    VERIFY(draw_hud() && morph::screen.hocket);
    VERIFY(edge(9,true) && edge(9,false));
    hold_hud(3);
    VERIFY(draw_hud() && !morph::screen.hocket);
    static_assert(canvas.text_count==48 && canvas.node_count==371, "M4 view budget");
    for (u32 k=32; k<canvas.text_count; ++k) VERIFY(!*canvas.texts[k].chars);
    for (u32 k=282; k<canvas.node_count; ++k)
        VERIFY(canvas.nodes[k].x==640*1024 && canvas.nodes[k].y==320*1024);
    VERIFY(!shows("hocket") && !shows("Semitones") && !shows("Capture"));
    tap_track(0);
    VERIFY(!draw_hud());
    route.step(published,23,0,audio);
    VERIFY(audio.starts == 1 && audio.voices[0].track == 2 && audio.voices[0].key == 62);
    route.input({2,0,62,0,Origin::Track},published,24,1200,0,audio);
    route.step(published,39,0,audio);
    VERIFY(!audio.live);
    route.step(published,60,0,audio);
    VERIFY(audio.live == 1 && audio.voices[1].track == 1 && audio.voices[1].velocity == 64);
    route.step(published,67,0,audio);
    VERIFY(!audio.live && audio.ends == 2 && !route.active());

    // Run the same M4 configuration through the pitch-only provider. Every
    // raw key comes from either the direct track or the selected player's output.
    namespace routing = opxy::routing;
    struct TestOutput {
        unsigned ons{}, offs{}, dest{}, expected{60};
        bool sendOn(u32 t, u32 key, u32 velocity)
        {
            VERIFY(key == expected && velocity == 100);
            dest=t;
            ++ons;
            return true;
        }
        void sendOff(u32 t, u32 key) { VERIFY(t==dest && key==expected); ++offs; }
    } output;
#ifdef MORPH_TEST_PRINT
    static pp::History history{};
    history.init(0,true);
    pp::FinalCapture recorder(history);
#else
    routing::NoCapture recorder;
#endif
    routing::FinalNotes post(playback,recorder,output);
    auto clock = [&](u32 step) {
        VERIFY(post.advance({step,step*2/5,1200,0,true}));
    };
    // A real SDK fixture player quantizes C# to C. Its input must never
    // become a second source. With no player, the same C# must stay C#.
    probepads::State probe{};
    opxy::player::Controls controls{};
    opxy::player::Plan plan{};
    VERIFY(probepads::press(probe,controls,61,100,plan));
    VERIFY(plan.count==1 && plan.tones[0].pitch==60 && !plan.tones[0].delay);
    const auto& tone = plan.tones[0];
    clock(0);
    clock(100);
    VERIFY(post.observe({0,tone.pitch,tone.velocity,routing::Source::Player}));
    VERIFY(!probepads::release(probe,61) && !probe.held);
    clock(103);
    VERIFY(post.observe({0,tone.pitch,0,routing::Source::Player}));
    clock(159);
    VERIFY(nh::feed.feedback && nh::feed.feedback[0].kind == nh::Notice::Pending);
    VERIFY(!output.ons);
    clock(160);
    VERIFY(nh::feed.feedback[0].kind == nh::Notice::Sent && nh::feed.feedback[0].track == 1);
    VERIFY(nh::feed.feedback[1].kind == nh::Notice::Received && nh::feed.feedback[1].track == 0);
    VERIFY(output.ons == 1 && output.dest==1 && !output.offs);
    clock(163);
    VERIFY(!playback.active() && output.offs==1);
    output.expected = 61;
    clock(164);
    VERIFY(post.observe({0,61,100,routing::Source::Direct}));
    clock(168);
    VERIFY(post.observe({0,61,0,routing::Source::Direct}));
    clock(224);
    VERIFY(output.ons == 2 && output.dest==1 && output.offs==1);
    clock(228);
    VERIFY(!playback.active() && output.offs==2);
#ifdef MORPH_TEST_PRINT
    VERIFY(post.advance({240,96,1200,0,false}));
    const auto* take = history.pin();
    VERIFY(take && take->lanes[0].count==2 && take->lanes[1].count==2);
    for (u32 t=0; t<2; ++t) {
        const auto* notes=take->lanes[t].notes;
        VERIFY(notes[0].gate.key==60 && notes[0].start==40+24*t && notes[0].length==1);
        VERIFY(notes[1].gate.key==61 && notes[1].start==65+24*t && notes[1].length==2);
    }
    for (u32 t=2; t<8; ++t) VERIFY(!take->lanes[t].count);
    std::puts("PASS M4 edits -> closed HUD -> SDK player/direct -> Hocket -> Print Player, four captured notes");
#endif
    std::puts("PASS SDK probepads C# -> C, direct C# unchanged, one delayed copy each");
    // M4 from envelope/filter, stock save shortcut, and loss of panel priority.
    for (u32 m=1; m<3; ++m) {
        module = m;
        selected = m;
        advance();
        tap_track(m);
        hold_hud(2);
        VERIFY(draw_hud() && !morph::screen.hocket);
        VERIFY(!edge(14+m,true) && !edge(9,true));
        VERIFY(!edge(14+m,false) && !edge(9,false));
        hold_hud(2);
        VERIFY(draw_hud() && !morph::screen.hocket);
        VERIFY(edge(9,true) && edge(9,false));
        hold_hud(3);
        VERIFY(draw_hud() && morph::screen.hocket);
        const auto initial = s.routes.row[m].pack();
        turn_hud(m==1?8:16,1);
        foreground = kPlayerController;
        VERIFY(!draw_hud());
        advance(2);
        VERIFY(s.routes.row[m].pack() == initial);
        foreground = kInstrumentController;
        held_keys = 4;
        VERIFY(!draw_hud());
        held_keys = 0;
        hold_hud(2);
    }
    module = 0;
    aux_view();
    std::puts("PASS M4 from latched M1/M2/M3, stock save, velocity fork, direct/player gates, HUD exit");
}

void note_save_checks()
{
    using namespace morphcapture::storage;
    auto old = s.routes;
    opxy::u8 extended[kDefaultSavedBytes+60]{}, dormant[kDefaultSavedBytes+60]{};
    for (u32 t=0; t<8; ++t) s.printed.bits[t]=static_cast<opxy::u16>(0x8001u | (1u<<(2+t)));
    const auto expected = s.printed;
    const auto marked = morph::control_save(s,extended,sizeof(extended));
    VERIFY(marked && marked==get32(extended+8)+60);
    VERIFY(!morph::control_save(s,extended,marked-1));
    s.routes={};
    for (auto& mask : s.printed.bits) mask=0xffffu;
    VERIFY(morph::control_save(s,dormant,sizeof(dormant))==marked);
    s.printed = {};
    s.routes = old;
    opxy::u8 bytes[kDefaultSavedBytes+44]{};
    const auto len = morph::control_save(s,bytes,sizeof(bytes));
    const auto base = get32(bytes+8);
    VERIFY(base && len == base + 44);
    VERIFY(!morph::control_save(s,bytes,len-1));
    s.routes = {};
    opxy::u8 unextended[kDefaultSavedBytes]{};
    VERIFY(morph::control_save(s,unextended,sizeof(unextended)) == base);
    VERIFY(!std::memcmp(bytes,unextended,base));
    s.routes=old;
    // Test bad records only after roundtrip has exercised the real companion.
    morph::ControlState read{};
    opxy::u8 all[kDefaultSavedBytes+188]{};
    const auto saved=s.printed;
    s.printed=expected;
    for (u32 t=0;t<8;++t) {
        auto& row=s.routes.row[t];
        row.enabled=t%2?nh::Arp:nh::Spray;
        row.grid.pitch(7,48-i32(t));
        row.grid.maskXor=0xf0+t;
        row.grid.flags=t;
    }
    const auto phrase=morph::control_save(s,all,sizeof(all));
    VERIFY(phrase==base+188 && !morph::control_save(s,all,phrase-1));
    morph::control_load(read,all,phrase);
    for (u32 t=0;t<8;++t) {
        const auto& p=read.routes.row[t];
        VERIFY(p.enabled==(t%2?nh::Arp:nh::Spray) && p.grid.pitch(7)==48-i32(t));
        VERIFY(p.grid.maskXor==0xf0+t && p.grid.flags==t && read.printed.bits[t]==expected.bits[t]);
    }
    for (u32 cut=1;cut<188;++cut) {
        morph::control_load(read,all,phrase-cut);
        VERIFY(!read.project.pending && read.printed.empty() && read.routes.empty());
    }
    all[base+56+10]=255;
    put32(all+phrase-4,saved_checksum(all,phrase-4));
    morph::control_load(read,all,phrase);
    VERIFY(!read.project.pending && read.routes.empty());
    s.routes=old; s.printed=saved;
    morph::control_load(read,dormant,marked);
    VERIFY(read.project.pending && read.routes.empty());
    for (auto mask : read.printed.bits) VERIFY(mask==0xffffu);
    morph::control_load(read,extended,marked);
    VERIFY(read.project.pending && read.routes.row[0].pack()==old.row[0].pack());
    for (u32 t=0; t<8; ++t) VERIFY(read.printed.bits[t]==expected.bits[t]);
    for (u32 cut=1;cut<60;++cut) {
        morph::control_load(read,extended,marked-cut);
        VERIFY(!read.project.pending && read.printed.empty() && read.routes.empty());
    }
    for (u32 pos=base;pos<marked;++pos) {
        extended[pos]^=1;
        morph::control_load(read,extended,marked);
        VERIFY(!read.project.pending && read.printed.empty() && read.routes.empty());
        extended[pos]^=1;
    }
    morph::control_load(read,extended,marked);
    morph::control_load(read,unextended,base);
    VERIFY(read.printed.empty());
    VERIFY(read.project.pending && read.routes.empty());
    morph::control_load(read,extended,marked);
    morph::control_load(read,bytes,len);
    VERIFY(read.printed.empty());
    VERIFY(read.project.pending && read.routes.row[0].pack()==old.row[0].pack());
    for (u32 cut=1;cut<44;++cut) {
        morph::control_load(read,bytes,len-cut);
        VERIFY(!read.project.pending && read.routes.empty());
    }
    for (u32 pos=base;pos<len;++pos) {
        bytes[pos]^=1;
        morph::control_load(read,bytes,len);
        VERIFY(!read.project.pending && read.routes.empty());
        bytes[pos]^=1;
    }
    put32(bytes+base+8,15<<1); // invalid threshold even with a valid checksum
    put32(bytes+len-4, saved_checksum(bytes,len-4));
    morph::control_load(read,bytes,len);
    VERIFY(!read.project.pending && read.routes.empty());
    std::puts("PASS HKN1 + HKN2 + HKN3, 128 slots, dormant routes, unchanged bare record, truncation, checksum and range");
}

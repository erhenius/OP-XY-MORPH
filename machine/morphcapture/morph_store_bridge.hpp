// Morph gui2d28 retained song, pattern and synth identities.
// C++11, zero-initialized POD only: the stock Blackfin loader does not run C++ constructors.
#pragma once
#include <opxy/controller_project.hpp>
namespace opxy { namespace morphport {
inline bool supported(u32 p) {
    return (p>=64u && p<72u) || p<=11u || p==13u || p==15u || (p>=16u && p<=23u) || (p>=32u && p<=35u);
}
using ShiftSchema = opxy::control::project::ShiftRow;
struct Session {
 u32 aux_block;
 u32 filter[8];
 ShiftSchema shift[8];
    u32 project;
    u32 scene;
    u32 blocks[8];
    bool active;
    void clear() { active=false; }
    void begin(u32 p,u32 sc,const u32* b) {
        active=false;
        project=p;scene=sc;
        for(u32 t=0;t<8u;++t)blocks[t]=b[t];
        active=true;
    }
    bool matches(u32 p,u32 sc,const u32* b) const {
        if(!active || !p || project!=p || scene!=sc)return false;
        for(u32 t=0;t<8u;++t)
            if(!b[t] || b[t]!=blocks[t])return false;
        return true;
    }
};
// One GUI latch can wait for a fresh session during a stock scene change.
// Only the current continuous Morph assignment can redeem it.
struct HudSceneLatch {
    u32 project;
    static bool same_project(const Session& old, u32 current, u32 scene, bool playing) {
        return current && old.active && old.project == current && (playing || old.scene != scene);
    }
    bool remember(const Session& old, u32 current, u32 scene, bool playing) {
        // Called only after a failed full session check. During playback allow
        // either ordering of the pattern-block change and the scene number.
        project = same_project(old,current,scene,playing) ? current : 0u;
        return project != 0u;
    }
    bool take(const Session& next, u32 current, u32 scene) {
        const bool resume = project && project == current && next.active &&
                            next.project == current && next.scene == scene;
        project = 0u;
        return resume;
    }
};
}} // namespace opxy::morphport

// Private staging bridge for the gui2d28 retained session and song journal.
extern "C" bool morphcapture_session_context_begin();
extern "C" bool morphcapture_session_context_ok();
extern "C" void morphcapture_session_context_end();
extern "C" bool morphcapture_hud_remember_scene_latch(bool playing);
extern "C" bool morphcapture_hud_take_scene_latch();
extern "C" bool morphcapture_hud_same_project_view(bool playing);
extern "C" opxy::u32 morphcapture_song_owner();
extern "C" bool morphcapture_song_bind(opxy::u32* filters);
extern "C" bool morphcapture_song_dry_read(opxy::u32 track,const opxy::u32* indices,opxy::u32 count,opxy::i32* out);
// Records a successful conditional store in the bound song journal.
extern "C" bool morphcapture_song_write_applied(opxy::u32 track,opxy::u32 index,opxy::i32 before,opxy::i32 after);
// Release ownership of the verified routes after a completed return, or all tracks on SET S.
extern "C" bool morphcapture_song_accept_tracks(opxy::u32 tracks);
extern "C" void morphcapture_song_forget();
// GUI-thread inspection outside control(). Never call from the audio thread.
// Read-only: does not begin sessions or permit stored writes.
extern "C" bool morphcapture_view_context_ok();
extern "C" bool morphcapture_persist_identity(opxy::morphport::ShiftSchema* schemas,opxy::u32* patterns);

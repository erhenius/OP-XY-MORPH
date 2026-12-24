// Shared by the real controller fixture and the standalone scheduler tests.
namespace nh = morphcapture::note;
struct NoteOutput {
    struct Voice { unsigned track, key, velocity, id; };
    Voice voices[512]{};
    unsigned starts{}, ends{}, live{};
    bool refuse{};
    unsigned start(unsigned t, unsigned k, unsigned velocity, bool = false)
    {
        if (refuse) return 0;
        VERIFY(t < 8 && k < 128 && velocity && velocity < 128 && starts < 512);
        voices[starts] = {t, k, velocity, starts+1};
        ++live;
        return ++starts;
    }
    void end(unsigned id)
    {
        VERIFY(id && id <= starts && voices[id-1].id == id && live);
        voices[id-1].id = 0;
        --live;
        ++ends;
    }
};

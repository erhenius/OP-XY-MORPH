/// @file Bind the existing checked print transaction to the active SDK 2 project.
#pragma once
#include <opxy/player/PrintedPatterns.hpp>
#include "pp_writer.hpp"

namespace pp {
/// Use one serialized GUI owner for project selection, publication, undo and save.
/// Only a committed copy earns a mark. Editor receipts expire on project handoff.
template<class Editor>
class SessionWriter : public Writer<Editor> {
    using Base = Writer<Editor>;
    using Marks = opxy::routing::PrintedPatterns;
    static_assert(Tracks == Marks::tracks && MaxSlots == Marks::slots);
    opxy::routing::PrintBinding& binding_;
    U epoch_{}, project_{}, generation_{};
    bool bound_{};

    bool bind(const Scene& scene)
    {
        if (!binding_.current()) {
            reset();
            return false;
        }
        if (!bound_ || epoch_ != binding_.epoch()) {
            reset();
            project_ = scene.project;
            generation_ = scene.generation;
            epoch_ = binding_.epoch();
            bound_ = true;
        }
        if (scene.project == project_ && scene.generation == generation_) return true;
        // A new editor project arrived before the controller's validation callback.
        // Require a fresh controller selection before accepting another transaction.
        binding_.detach();
        reset();
        return false;
    }

public:
    /// Borrow the active controller's project binding for the editor lifetime.
    constexpr explicit SessionWriter(opxy::routing::PrintBinding& binding) : Base{}, binding_(binding) {}

    /// Drop temporary tickets without erasing any committed pattern flags.
    void reset()
    {
        this->pinned = this->undo_mask = 0;
        bound_ = false;
    }

    /// @return Protected destinations for a scene in the bound project.
    unsigned char mask(const Scene& scene)
    {
        return bind(scene) ? binding_.current()->mask(scene.rows) : 0;
    }

    /// Clear a slot before deletion or replacement outside the print transaction.
    bool invalidate(const Scene& scene, U track, U slot)
    {
        if (track>=Tracks || slot>=MaxSlots || !bind(scene)) return false;
        binding_.current()->set(track,slot,false);
        this->pinned = this->undo_mask = 0;
        return true;
    }

    /// Bind before pinning. Never carry an old pin into a restored project.
    void pin(Editor& e)
    {
        Scene current{};
        if (!e.scene(current) || !bind(current)) { this->pinned = 0; return; }
        Base::pin(e);
    }

    /// @return The existing writer's error, or null once the entire group is published.
    const char* write(Editor& e, const Pass* pass, unsigned tracks)
    {
        if (tracks & ~255u) return "Invalid track mask";
        Scene current{};
        if (!e.scene(current) || !bind(current) || !this->pinned) return "Print needs a fresh pin";
        const char* error = Base::write(e,pass,tracks);
        if (error) return error;
        auto& marks = *binding_.current();
        for (U t=0; t<Tracks; ++t) {
            if (!(tracks & (1u<<t))) continue;
            const U slot = this->counts[t];
            marks.set(t,slot,true);
            current.rows[t] = static_cast<unsigned char>(slot);
        }
        binding_.select(marks,current.rows);
        return nullptr;
    }

    /// @return False without removing protection if the copy changed or is now shared.
    bool undo(Editor& e)
    {
        Scene current{};
        if (!e.scene(current) || !bind(current)) return false;
        const auto tracks = this->undo_mask;
        if (!Base::undo(e)) return false;
        auto& marks = *binding_.current();
        for (U t=0; t<Tracks; ++t)
            if (tracks & (1u<<t)) marks.set(t,this->after.rows[t],false);
        binding_.select(marks,this->undo_before.rows);
        return true;
    }
};
} // namespace pp

#pragma once
#include <opxy/ui/Drawing.hpp>

namespace morphcapture {
/// The SDK retains one canvas per binding. Only plain M1 pages leave the
/// four paths blank and the header fixed. Reuse starts after a validated
/// frame was applied to the same screen. All other pages start cold.
struct SweepReuse {
    using U = opxy::u32;
    // M4 has its own slots on the same registered page. Cold frames must
    // park them. Once a plain M1 frame was applied they stay parked.
    static constexpr U morphNodes=282, morphTexts=32;
    U nodes[12], texts[2];
    bool ready, warm, simple;

    template<class F>
    bool begin(F& frame, bool plainM1, bool sameTrack)
    {
        static_assert(F::node_count<=384 && F::text_count<=64, "Review sweep masks");
        simple=plainM1;
        warm=ready && simple && sameTrack;
        ready=false;
        if (!warm) return false;
        // The masks name the previously visible leaves, including any
        // text or marker which disappears on the current frame.
        for (U group=0;group*32<morphNodes;++group)
            for (U bits=nodes[group], n=group*32;bits;bits>>=1,++n)
                if (bits&1u) opxy::draw::hide(frame,n);
        for (U group=0;group*32<morphTexts;++group)
            for (U bits=texts[group], n=group*32;bits;bits>>=1,++n)
                if (bits&1u) opxy::draw::text(frame,n,640*1024,320*1024,1024,"");
        return true;
    }

    // A translated shape is still drawable. Let the extended renderer skip
    // parked nodes altogether. Keep the original coordinates for parity checks.
    template<class F>
    void finish(F& frame) const
    {
        namespace d = opxy::draw;
        const U end = warm ? morphNodes : U(F::node_count);
        for (U i=0;i<end;++i) {
            const auto& n=frame.nodes[i];
            if (n.x==d::hidden_x*d::unit && n.y==d::hidden_y*d::unit &&
                n.paint==d::Paint::keep && !n.shade && n.scale==d::unit &&
                !n.sin && n.cos==d::unit) d::conceal(frame,i);
        }
    }

    /// Called only after binding::display_valid. The common SDK path and
    /// the player renderer still use their original validation.
    template<class Renderer, class Object, class F>
    void applyValidated(Object* object, const F& frame)
    {
        namespace d = opxy::draw;
        for (U i=0;i<F::path_count;++i) Renderer::apply_path(object,frame,i);
        static_assert(F::node_count>=morphNodes && F::text_count>=morphTexts);
        const U endNode = warm ? morphNodes : U(F::node_count);
        const U endText = warm ? morphTexts : U(F::text_count);
        for (U group=0;group*32<endNode;++group) {
            U active=0;
            const U previous=warm ? nodes[group] : ~0u;
            for (U i=group*32, bit=1;bit && i<endNode;++i,bit<<=1) {
                const auto& n=frame.nodes[i];
                if (!simple || n.x!=d::hidden_x*d::unit || n.y!=d::hidden_y*d::unit ||
                    n.paint!=d::Paint::hidden || n.scale!=d::unit || n.sin || n.cos!=d::unit ||
                    n.shade) active|=bit;
                if ((previous|active)&bit) Renderer::apply_node(object,frame,i);
            }
            nodes[group]=active;
        }
        for (U group=0;group*32<endText;++group) {
            U active=0;
            const U previous=warm ? texts[group] : ~0u;
            for (U i=group*32, bit=1;bit && i<endText;++i,bit<<=1) {
                const auto& t=frame.texts[i];
                if (!simple || t.x!=640*d::unit || t.y!=320*d::unit ||
                    t.scale!=d::unit || t.chars[0]) active|=bit;
                if ((previous|active)&bit) Renderer::apply_text(object,frame,i);
            }
            texts[group]=active;
        }
        ready=simple;
    }
};
static_assert(sizeof(SweepReuse)==60,"Review Morph display state");
}

#include "Performance.hpp"
#include "MicController.hpp"
#include "MicAudio.hpp"
#include "MicExchange.hpp"

namespace liminal::performance {
template<class T> struct InstanceStorage {
    alignas(T) unsigned char memory[sizeof(T)];
    T* instance;
};
}

namespace {
using namespace liminal::performance;
InstanceStorage<Controller> workspace{};
InstanceStorage<MicAudio> audioSpace{};
InstanceStorage<MicController> panelSpace{};
}

template<class T> inline void* operator new(__SIZE_TYPE__,
        liminal::performance::InstanceStorage<T>& space) noexcept {
    return space.memory;
}

namespace liminal::performance {
// The controller's serialized initialization phase owns the singleton. No
// constructors at startup, stack allocation of the display or heap calls.
Controller* attach(Keyboard output,TempoPanel stock) {
    if (workspace.instance || !output.note || !stock.forward || !stock.turn ||
        !stock.barBusy || stock.micTriggers) return nullptr;
    auto* service=new(workspace) Controller(output);
    if (!service->attach(stock)) {
        service->~Controller();
        return nullptr;
    }
    workspace.instance=service;
    return service;
}

// Each processor binds its own service in its serialized setup phase.
MicAudio* startAudio(opxy::u32 (*milliseconds)(),micwire::sdk::Critical lock) {
    if (!milliseconds || !lock.enter || !lock.leave || audioSpace.instance) return nullptr;
    auto* audio=new(audioSpace) MicAudio();
    bool bound;
    {
        // Publish the completed listener atomically with respect to the input callback.
        micwire::sdk::Guard guard(lock);
        bound=micExchange.audio(*audio,milliseconds);
    }
    if (!bound) {
        audio->~MicAudio();
        return nullptr;
    }
    audioSpace.instance=audio;
    return audio;
}

MicController* startPanel(Controller& panel) {
    if (&panel!=workspace.instance || panelSpace.instance) return nullptr;
    auto* controller=new(panelSpace) MicController(panel);
    if (!micExchange.panel(*controller)) {
        controller->~MicController();
        return nullptr;
    }
    panelSpace.instance=controller;
    return controller;
}
}

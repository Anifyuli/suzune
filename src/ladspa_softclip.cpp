// LADSPA plugin "suzune_softclip" for the PipeWire filter-chain: ports In, Out and
// a control Enable (0 = plain copy, bit-exact; 1 = softClip()). The LADSPA 1.1 ABI
// is declared here instead of needing the SDK header: it hasn't changed since 2002.
#include "softclip.h"
#include <cstring>

extern "C" {
typedef float LADSPA_Data;
typedef void *LADSPA_Handle;
typedef int LADSPA_Properties;
typedef int LADSPA_PortDescriptor;
typedef int LADSPA_PortRangeHintDescriptor;
struct LADSPA_PortRangeHint { LADSPA_PortRangeHintDescriptor HintDescriptor; LADSPA_Data LowerBound, UpperBound; };
struct LADSPA_Descriptor {
    unsigned long UniqueID;
    const char *Label;
    LADSPA_Properties Properties;
    const char *Name, *Maker, *Copyright;
    unsigned long PortCount;
    const LADSPA_PortDescriptor *PortDescriptors;
    const char *const *PortNames;
    const LADSPA_PortRangeHint *PortRangeHints;
    void *ImplementationData;
    LADSPA_Handle (*instantiate)(const LADSPA_Descriptor *, unsigned long rate);
    void (*connect_port)(LADSPA_Handle, unsigned long port, LADSPA_Data *data);
    void (*activate)(LADSPA_Handle);
    void (*run)(LADSPA_Handle, unsigned long samples);
    void (*run_adding)(LADSPA_Handle, unsigned long samples);
    void (*set_run_adding_gain)(LADSPA_Handle, LADSPA_Data gain);
    void (*deactivate)(LADSPA_Handle);
    void (*cleanup)(LADSPA_Handle);
};
}

namespace {
enum : int { PortInput = 1, PortOutput = 2, PortControl = 4, PortAudio = 8 };
enum : int { HintBelow = 1, HintAbove = 2, HintToggled = 4, HintDefault0 = 0x200 };
enum : int { HardRT = 4 };

struct Clip { LADSPA_Data *in = nullptr, *out = nullptr, *enable = nullptr; };

const LADSPA_PortDescriptor kPorts[] = {PortInput | PortAudio, PortOutput | PortAudio, PortInput | PortControl};
const char *const kNames[] = {"In", "Out", "Enable"};
const LADSPA_PortRangeHint kHints[] = {{0, 0, 0}, {0, 0, 0}, {HintToggled | HintBelow | HintAbove | HintDefault0, 0, 1}};

LADSPA_Handle instantiate(const LADSPA_Descriptor *, unsigned long) { return new Clip; }
void connect(LADSPA_Handle h, unsigned long port, LADSPA_Data *d)
{
    Clip *c = static_cast<Clip *>(h);
    if (port == 0) c->in = d; else if (port == 1) c->out = d; else if (port == 2) c->enable = d;
}
void run(LADSPA_Handle h, unsigned long n)
{
    const Clip *c = static_cast<Clip *>(h);
    if (!c->in || !c->out) return;
    if (c->enable && *c->enable > 0.5f) {
        for (unsigned long i = 0; i < n; ++i) c->out[i] = softClip(c->in[i]);
    } else if (c->out != c->in) {
        std::memmove(c->out, c->in, n * sizeof(LADSPA_Data));
    }
}
void cleanup(LADSPA_Handle h) { delete static_cast<Clip *>(h); }

const LADSPA_Descriptor kDescriptor = {
    0x53757a43, "suzune_softclip", HardRT, "Suzune soft clip", "Suzune Simpletune", "GPL-3.0-or-later",
    3, kPorts, kNames, kHints, nullptr,
    instantiate, connect, nullptr, run, nullptr, nullptr, nullptr, cleanup,
};
} // namespace

extern "C" __attribute__((visibility("default"))) const LADSPA_Descriptor *ladspa_descriptor(unsigned long index)
{
    return index == 0 ? &kDescriptor : nullptr;
}

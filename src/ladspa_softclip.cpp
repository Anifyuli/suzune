// LADSPA plugin "suzune_finish" for the PipeWire filter-chain: Finish (softclip.h) as a
// stereo node with the controls Crossfeed, Balance, Clip and Limit. The LADSPA 1.1 ABI
// is declared here instead of needing the SDK header: it hasn't changed since 2002.
#include "softclip.h"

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

enum : int { InL, InR, OutL, OutR, Crossfeed, Balance, Clip, Limit, Count };

struct Node { LADSPA_Data *port[Count] = {}; Finish finish; };

const LADSPA_PortDescriptor kPorts[] = {PortInput | PortAudio, PortInput | PortAudio, PortOutput | PortAudio, PortOutput | PortAudio,
                                       PortInput | PortControl, PortInput | PortControl, PortInput | PortControl, PortInput | PortControl};
const char *const kNames[] = {"InL", "InR", "OutL", "OutR", "Crossfeed", "Balance", "Clip", "Limit"};
const LADSPA_PortRangeHint kHints[] = {{0, 0, 0}, {0, 0, 0}, {0, 0, 0}, {0, 0, 0},
                                       {HintToggled | HintBelow | HintAbove | HintDefault0, 0, 1},
                                       {HintBelow | HintAbove | HintDefault0, -1, 1},
                                       {HintToggled | HintBelow | HintAbove | HintDefault0, 0, 1},
                                       {HintToggled | HintBelow | HintAbove | HintDefault0, 0, 1}};

LADSPA_Handle instantiate(const LADSPA_Descriptor *, unsigned long rate) { return new Node{{}, Finish(float(rate))}; }
void connect(LADSPA_Handle h, unsigned long port, LADSPA_Data *d)
{
    if (port < Count) static_cast<Node *>(h)->port[port] = d;
}
void run(LADSPA_Handle h, unsigned long n)
{
    Node *c = static_cast<Node *>(h);
    for (const LADSPA_Data *p : c->port)
        if (!p) return;
    const bool crossfeed = *c->port[Crossfeed] > 0.5f, clip = *c->port[Clip] > 0.5f, limit = *c->port[Limit] > 0.5f;
    const float balance = *c->port[Balance];
    for (unsigned long i = 0; i < n; ++i) {
        float l = c->port[InL][i], r = c->port[InR][i];
        c->finish.process(l, r, crossfeed, balance, clip, limit);
        c->port[OutL][i] = l;
        c->port[OutR][i] = r;
    }
}
void cleanup(LADSPA_Handle h) { delete static_cast<Node *>(h); }

const LADSPA_Descriptor kDescriptor = {
    0x53757a46, "suzune_finish", HardRT, "Suzune crossfeed, balance and soft clip", "Suzune Simpletune", "GPL-3.0-or-later",
    Count, kPorts, kNames, kHints, nullptr,
    instantiate, connect, nullptr, run, nullptr, nullptr, nullptr, cleanup,
};
} // namespace

extern "C" __attribute__((visibility("default"))) const LADSPA_Descriptor *ladspa_descriptor(unsigned long index)
{
    return index == 0 ? &kDescriptor : nullptr;
}

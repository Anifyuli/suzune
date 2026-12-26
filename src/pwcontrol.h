#pragma once
#include <functional>
#include <set>
#include <string>
#include <utility>
#include <vector>

// Direct libpipewire connection, in its own module (suzune-pipewire.so) that is loaded
// on PipeWire only: the app itself starts on systems without libpipewire.
class PwControl {
public:
    virtual ~PwControl() = default;
    virtual bool connected() const = 0;
    virtual bool waitForNode(const std::string &name, int ms) = 0;
    // Filter controls ("b3:Gain") of the node, applied while it plays.
    virtual void setParams(const std::string &node, const std::vector<std::pair<std::string, float>> &params) = 0;
    // Plays the stream node on that sink from now on.
    virtual bool moveNode(const std::string &node, const std::string &sink) = 0;
    // Keeps app streams that start on `device` going through `eq`, and excluded apps
    // the other way round, from the moment they are linked. Empty eq: stop.
    virtual void route(const std::string &eq, const std::string &device, const std::set<std::string> &excluded) = 0;
};

using MakePwControl = PwControl *(*)(); // "makePwControl"; null if it can't connect

#include "pwcontrol.h"
#include <pipewire/extensions/metadata.h>
#include <pipewire/pipewire.h>
#include <spa/param/props.h>
#include <spa/pod/builder.h>
#include <spa/utils/result.h>
#include <atomic>
#include <cerrno>
#include <map>

namespace {

struct Global { // the parts of a registry object we use
    std::string type, name, mediaClass, app, serial, client;
    uint32_t from = 0, to = 0; // links
};

class Control final : public PwControl {
    pw_thread_loop *loop = nullptr;
    pw_context *context = nullptr;
    pw_core *core = nullptr;
    pw_registry *registry = nullptr;
    pw_metadata *metadata = nullptr;
    uint32_t metadataId = 0;
    spa_hook coreHook{}, registryHook{};
    std::map<uint32_t, Global> globals;
    std::string eq, device;
    std::set<std::string> excluded;
    std::atomic<bool> alive{false};
    int synced = -1;

    struct Lock {
        pw_thread_loop *l;
        explicit Lock(pw_thread_loop *loop) : l(loop) { pw_thread_loop_lock(l); }
        ~Lock() { pw_thread_loop_unlock(l); }
    };

    static std::string get(const spa_dict *p, const char *key)
    {
        const char *v = p ? spa_dict_lookup(p, key) : nullptr;
        return v ? v : "";
    }

    std::map<uint32_t, Global>::const_iterator find(const std::string &name) const
    {
        auto it = globals.begin();
        while (it != globals.end() && !(it->second.type == PW_TYPE_INTERFACE_Node && it->second.name == name)) ++it;
        return it;
    }

    void setTarget(uint32_t stream, const std::string &sink)
    {
        const auto to = find(sink);
        if (!metadata || to == globals.end()) return;
        // Both keys, like pipewire-pulse: older session managers only know target.node.
        pw_metadata_set_property(metadata, stream, PW_KEY_TARGET_OBJECT, "Spa:Id", to->second.serial.c_str());
        pw_metadata_set_property(metadata, stream, "target.node", "Spa:Id", std::to_string(to->first).c_str());
    }

    void check(const Global &link)
    {
        const auto out = globals.find(link.from), in = globals.find(link.to);
        if (eq.empty() || out == globals.end() || in == globals.end()) return;
        const Global &s = out->second;
        if (s.mediaClass != "Stream/Output/Audio" || s.name.rfind(eq, 0) == 0) return;
        std::string app = s.app;
        if (app.empty() && !s.client.empty())
            if (auto c = globals.find(uint32_t(std::stoul(s.client))); c != globals.end()) app = c->second.app;
        const bool skip = excluded.count(app.empty() ? s.name : app);
        if (!skip && in->second.name == device) setTarget(out->first, eq);
        else if (skip && in->second.name == eq) setTarget(out->first, device);
    }

    void checkAll()
    {
        for (const auto &[id, g] : globals)
            if (g.type == PW_TYPE_INTERFACE_Link) check(g);
    }

    static void onGlobal(void *data, uint32_t id, uint32_t, const char *type, uint32_t, const spa_dict *props)
    {
        auto *c = static_cast<Control *>(data);
        Global g{type, get(props, PW_KEY_NODE_NAME), get(props, PW_KEY_MEDIA_CLASS), get(props, PW_KEY_APP_NAME),
                 get(props, PW_KEY_OBJECT_SERIAL), get(props, PW_KEY_CLIENT_ID)};
        if (g.type == PW_TYPE_INTERFACE_Link) {
            g.from = uint32_t(std::strtoul(get(props, PW_KEY_LINK_OUTPUT_NODE).c_str(), nullptr, 10));
            g.to = uint32_t(std::strtoul(get(props, PW_KEY_LINK_INPUT_NODE).c_str(), nullptr, 10));
        } else if (g.type == PW_TYPE_INTERFACE_Metadata) {
            if (c->metadata || get(props, PW_KEY_METADATA_NAME) != "default") return;
            c->metadata = static_cast<pw_metadata *>(pw_registry_bind(c->registry, id, type, PW_VERSION_METADATA, 0));
            c->metadataId = id;
        } else if (g.type != PW_TYPE_INTERFACE_Node && g.type != PW_TYPE_INTERFACE_Client) {
            return;
        }
        const auto &now = c->globals[id] = std::move(g);
        if (now.type == PW_TYPE_INTERFACE_Link) c->check(now);
        else c->checkAll(); // the EQ sink or the metadata may have come after the stream
        pw_thread_loop_signal(c->loop, false);
    }

    static void onGone(void *data, uint32_t id)
    {
        auto *c = static_cast<Control *>(data);
        c->globals.erase(id);
        if (c->metadata && id == c->metadataId) {
            pw_proxy_destroy(reinterpret_cast<pw_proxy *>(c->metadata));
            c->metadata = nullptr;
        }
    }

    static void onDone(void *data, uint32_t, int seq)
    {
        auto *c = static_cast<Control *>(data);
        c->synced = seq;
        pw_thread_loop_signal(c->loop, false);
    }

    static void onError(void *data, uint32_t id, int, int res, const char *)
    {
        auto *c = static_cast<Control *>(data);
        if (id == PW_ID_CORE && res == -EPIPE) c->alive = false; // the server went away
        pw_thread_loop_signal(c->loop, false);
    }

public:
    Control()
    {
        pw_init(nullptr, nullptr);
        loop = pw_thread_loop_new("suzune-pw", nullptr);
        if (!loop) return;
        context = pw_context_new(pw_thread_loop_get_loop(loop), nullptr, 0);
        if (!context || pw_thread_loop_start(loop) < 0) return;
        Lock lock(loop);
        core = pw_context_connect(context, pw_properties_new(PW_KEY_APP_NAME, "Suzune Simpletune", nullptr), 0);
        if (!core) return;
        static const pw_core_events coreEvents = [] {
            pw_core_events e{};
            e.version = PW_VERSION_CORE_EVENTS;
            e.done = onDone;
            e.error = onError;
            return e;
        }();
        static const pw_registry_events registryEvents = [] {
            pw_registry_events e{};
            e.version = PW_VERSION_REGISTRY_EVENTS;
            e.global = onGlobal;
            e.global_remove = onGone;
            return e;
        }();
        pw_core_add_listener(core, &coreHook, &coreEvents, this);
        registry = pw_core_get_registry(core, PW_VERSION_REGISTRY, 0);
        pw_registry_add_listener(registry, &registryHook, &registryEvents, this);
        alive = true;
        const int seq = pw_core_sync(core, PW_ID_CORE, 0);
        while (alive && synced != seq)
            if (pw_thread_loop_timed_wait(loop, 3) != 0) { alive = false; }
    }

    ~Control() override
    {
        if (loop) pw_thread_loop_stop(loop);
        if (metadata) pw_proxy_destroy(reinterpret_cast<pw_proxy *>(metadata));
        if (registry) pw_proxy_destroy(reinterpret_cast<pw_proxy *>(registry));
        if (core) pw_core_disconnect(core);
        if (context) pw_context_destroy(context);
        if (loop) pw_thread_loop_destroy(loop);
    }

    bool connected() const override { return alive; }

    bool waitForNode(const std::string &name, int ms) override
    {
        Lock lock(loop);
        timespec until;
        pw_thread_loop_get_time(loop, &until, int64_t(ms) * SPA_NSEC_PER_MSEC);
        while (alive && find(name) == globals.end())
            if (pw_thread_loop_timed_wait_full(loop, &until) != 0) break;
        return find(name) != globals.end();
    }

    void setParams(const std::string &name, const std::vector<std::pair<std::string, float>> &params) override
    {
        Lock lock(loop);
        const auto it = find(name);
        if (!alive || it == globals.end() || params.empty()) return;
        std::vector<uint8_t> buffer(1024 + params.size() * 64);
        spa_pod_builder b = SPA_POD_BUILDER_INIT(buffer.data(), uint32_t(buffer.size()));
        spa_pod_frame object, list;
        spa_pod_builder_push_object(&b, &object, SPA_TYPE_OBJECT_Props, SPA_PARAM_Props);
        spa_pod_builder_prop(&b, SPA_PROP_params, 0);
        spa_pod_builder_push_struct(&b, &list);
        for (const auto &[key, value] : params) {
            spa_pod_builder_string(&b, key.c_str());
            spa_pod_builder_float(&b, value);
        }
        spa_pod_builder_pop(&b, &list);
        const auto *pod = static_cast<const spa_pod *>(spa_pod_builder_pop(&b, &object));
        if (!pod) return;
        auto *node = static_cast<pw_node *>(pw_registry_bind(registry, it->first, PW_TYPE_INTERFACE_Node, PW_VERSION_NODE, 0));
        if (!node) return;
        pw_node_set_param(node, SPA_PARAM_Props, 0, pod);
        pw_proxy_destroy(reinterpret_cast<pw_proxy *>(node));
    }

    bool moveNode(const std::string &node, const std::string &sink) override
    {
        Lock lock(loop);
        const auto it = find(node);
        if (!alive || !metadata || it == globals.end() || find(sink) == globals.end()) return false;
        setTarget(it->first, sink);
        return true;
    }

    void route(const std::string &e, const std::string &d, const std::set<std::string> &x) override
    {
        Lock lock(loop);
        eq = e;
        device = d;
        excluded = x;
        if (alive) checkAll();
    }
};

} // namespace

extern "C" __attribute__((visibility("default"))) PwControl *makePwControl()
{
    auto *c = new Control;
    if (c->connected()) return c;
    delete c;
    return nullptr;
}

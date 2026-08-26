#pragma once

#include "lerobot/ipc/publisher.hpp"
#include "lerobot/ipc/subscriber.hpp"
#include <string>
#include <unordered_map>
#include <memory>
#include <mutex>

namespace lerobot::ipc {

class ChannelManager {
public:
    static ChannelManager& instance() {
        static ChannelManager mgr;
        return mgr;
    }

    Publisher* create_publisher(const std::string& channel_name, uint32_t num_slots = DEFAULT_NUM_SLOTS, OverwritePolicy policy = OverwritePolicy::OVERWRITE_OLDEST);
    Subscriber* create_subscriber(const std::string& channel_name, uint32_t timeout_ms = 5000);

    void remove_publisher(const std::string& channel_name);
    void remove_subscriber(const std::string& channel_name);

    void clear_all();

private:
    ChannelManager() = default;
    ~ChannelManager() = default;

    std::mutex mutex_;
    std::unordered_map<std::string, std::unique_ptr<Publisher>> publishers_;
    std::unordered_map<std::string, std::unique_ptr<Subscriber>> subscribers_;
};

} // namespace lerobot::ipc

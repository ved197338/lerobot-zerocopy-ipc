#include "lerobot/ipc/channel_manager.hpp"

namespace lerobot::ipc {

Publisher* ChannelManager::create_publisher(const std::string& channel_name, uint32_t num_slots, OverwritePolicy policy) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto pub = std::make_unique<Publisher>(channel_name, num_slots, policy);
    Publisher* raw_ptr = pub.get();
    publishers_[channel_name] = std::move(pub);
    return raw_ptr;
}

Subscriber* ChannelManager::create_subscriber(const std::string& channel_name, uint32_t timeout_ms) {
    std::lock_guard<std::mutex> lock(mutex_);
    auto sub = std::make_unique<Subscriber>(channel_name, timeout_ms);
    Subscriber* raw_ptr = sub.get();
    subscribers_[channel_name] = std::move(sub);
    return raw_ptr;
}

void ChannelManager::remove_publisher(const std::string& channel_name) {
    std::lock_guard<std::mutex> lock(mutex_);
    publishers_.erase(channel_name);
}

void ChannelManager::remove_subscriber(const std::string& channel_name) {
    std::lock_guard<std::mutex> lock(mutex_);
    subscribers_.erase(channel_name);
}

void ChannelManager::clear_all() {
    std::lock_guard<std::mutex> lock(mutex_);
    publishers_.clear();
    subscribers_.clear();
}

} // namespace lerobot::ipc

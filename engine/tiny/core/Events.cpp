#include "Events.h"

#include <algorithm>

#include "World.h"

namespace tiny {

EventBus::HandlerId EventBus::on(const std::string &name, Handler handler) {
    const HandlerId id = nextId_++;
    handlers_[name].emplace_back(id, std::move(handler));
    return id;
}

void EventBus::off(const HandlerId id) {
    for (auto &[_, list] : handlers_)
        std::erase_if(list, [id](const auto &p) { return p.first == id; });
}

void EventBus::emit(Event event) {
    event.time = world_.time();
    ++counts_[event.name];

    recent_.push_back(event);
    while (recent_.size() > recentCapacity) recent_.pop_front();

    // Copy the lists: a subscriber may subscribe/unsubscribe during dispatch.
    for (const auto &key : {event.name, std::string("*")}) {
        const auto it = handlers_.find(key);
        if (it == handlers_.end()) continue;
        const auto snapshot = it->second;
        for (const auto &[_, handler] : snapshot) handler(event, world_);
    }
}

uint64_t EventBus::count(const std::string &name) const {
    const auto it = counts_.find(name);
    return it == counts_.end() ? 0 : it->second;
}

} // namespace tiny

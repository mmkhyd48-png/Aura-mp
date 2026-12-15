#pragma once
#include <deque>
#include <mutex>
#include <string>
namespace aura {
class DiagnosticLog {
public:
    explicit DiagnosticLog(std::size_t limit=256):limit_(limit){}
    void add(std::string message) { for (const char* key : {"password=","token=","secret="}) { const auto p=message.find(key); if (p!=std::string::npos) message.replace(p+std::char_traits<char>::length(key),std::string::npos,"<redacted>"); } std::lock_guard<std::mutex> lock(mutex_); if (message.size()>512) message.resize(512); if (entries_.size()>=limit_) entries_.pop_front(); entries_.push_back(std::move(message)); }
    std::string copy() const { std::lock_guard<std::mutex> lock(mutex_); std::string out; for (const auto& e:entries_) { out += e; out.push_back('\n'); } return out; }
    std::size_t size() const noexcept { std::lock_guard<std::mutex> lock(mutex_); return entries_.size(); }
private: std::size_t limit_; mutable std::mutex mutex_; std::deque<std::string> entries_;
};
}

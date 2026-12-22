#pragma once
#include "AutoSkinStatus.hpp"
#include <array>
#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <filesystem>
#include <iosfwd>
#include <memory>
#include <mutex>
#include <span>
#include <string>
#include <thread>
#include <vector>

namespace wuwa_auto_skin {
using Point=std::array<float,3>;
struct Section {uint32_t first,count,groups;};
struct Reference {const char* asset;uint32_t family;Point neck,head;std::span<const Section> sections;std::span<const uint8_t> groups;};
struct Run {uint32_t first{},count{};bool selected{};};
struct Plan {
    uint64_t id{};uint32_t family{};std::string label;
    std::vector<unsigned char> indices,tags;
    std::vector<Run> runs;
};
struct Failure {std::string label,error;std::vector<uint32_t> families;};
struct Snapshot {uint64_t revision{};std::vector<Plan> plans;std::vector<uint32_t> families;std::string error;std::vector<Failure> failures;};
std::vector<uint8_t> classify(std::span<const Point> points,std::span<const uint32_t> triangles,
    std::span<const std::array<uint8_t,16>> blend,std::span<const uint8_t> palette,const Point& neck,const Point& head);
class Service {
    std::atomic<std::shared_ptr<const Snapshot>> snapshot_{std::make_shared<const Snapshot>()};
    std::mutex mutex_;std::condition_variable changed_;bool stopping_{};std::thread worker_;
    void run();
public:
    ~Service(){stop();}
    void start();void stop();
    void report(std::ostream&)const;
    auto snapshot()const{return snapshot_.load();}
};
extern Service service;
std::wstring label_for_ui(const std::string& value);
}

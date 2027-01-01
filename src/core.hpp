#pragma once
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cmath>
#include <deque>
#include <filesystem>
#include <format>
#include <fstream>
#include <functional>
#include <iostream>
#include <optional>
#include <sstream>
#include <string_view>
#include <vector>
#include <sqlite3.h>

namespace cm {
inline constexpr char version[]="0.1.0-alpha.1";
using std::string;
using std::vector;
using std::optional;
struct PublicError : std::runtime_error {using std::runtime_error::runtime_error;};
inline string safeError(const std::exception& e){
    return dynamic_cast<const PublicError*>(&e)?e.what():"Operation failed. Check input and file permissions.";
}
namespace fs = std::filesystem;
using Clock = std::chrono::steady_clock;
using namespace std::chrono_literals;
struct Sample {
    string utc, origin, device;
    long long ms = 0;
    optional<double> dbm, noise;
    int channel = 0;
    string band;
    string key() const;
};
struct Frame {
    bool replay=false;
    size_t windowSize=0;
    Sample sample;
    double mean{}, median{}, ema{}, variance{}, sd{}, normalized{}, hz{};
    optional<double> base, score;
    string state = "Measurement unavailable", last;
    int events{};
    long long duration{};
    bool peak{}, outlier{},newEvent{},activeEvent{},endedEvent{};
};
struct Baseline { double mean, sd; };
class Filter {
    std::deque<Sample> window;
    double ema{};
    int streak{}, events{};
    string last;
    long long onset{},lastDuration{};
public:
    Frame push(Sample, optional<Baseline>, double threshold);
};
struct Config {
    int interval_ms=250, retention_days=30, window_seconds=15;
    double threshold=3;
    bool record=false;
    int distance_mm=0;
    string distance() const{
        return distance_mm?std::to_string(distance_mm)+" mm":"Not set";
    }
    string dump() const;
};
fs::path home();
Config config();
void configure(string key,string value);
string now();
string machine();
bool radioBusy();
struct Link;
using LinkUpdate=std::function<void(const Sample&,const Link&)>;
using SampleVisitor=std::function<bool(const Sample&)>;
void visitFile(fs::path,const SampleVisitor&);
vector<Sample> readFile(fs::path);
// The producer borrows the stream and must leave it open.
void atomicExport(const fs::path&,const std::function<void(std::FILE*)>&);
void exportBytesToFile(const fs::path&,std::string_view);
void writeFile(fs::path,const vector<Sample>&);
string jsonEncode(const vector<Sample>&);
vector<Sample> jsonDecode(string);
void validate(const vector<Sample>&);
using Rows=vector<vector<string>>;
class Store {
    sqlite3 *db{};
public:
    enum class Access { Normal, ReadOnly, Authorization };
    explicit Store(Access access=Access::Normal);
    Store(const Store&)=delete;
    ~Store();
    Rows sql(string,vector<string> args={});
    bool allowed();
    void authorize(bool);
    void log(string);
    optional<Baseline> profile(string);
    string save(const vector<Sample>&);
    vector<Sample> load(string id);
    void visitSession(const string& id,const SampleVisitor&);
    string report(string);
};
struct Run {
    string mode="live";
    int count=0;
    bool calibrate=false, doctor=false;
    vector<Sample> replay;
};
using Notify=std::function<void(string)>;
void run(Run,std::atomic_bool&,Notify,std::function<void(Frame)>,LinkUpdate={});
string stats(const Frame&);
}

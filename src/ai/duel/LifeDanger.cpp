#include "LifeDanger.h"
#include "OpponentProfile.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <map>
#include <memory>
#include <mutex>
#include <stdexcept>

namespace duelprov
{
double LifeDanger::At(double l) const
{
    if (life.empty()) { return 0.0; }
    if (l <= life.front()) { return per_point.front(); }
    if (l >= life.back()) { return per_point.back(); }
    for (std::size_t i = 1; i < life.size(); ++i)
    {
        if (l <= life[i])
        {
            const double a = life[i - 1], b = life[i];
            const double t = (l - a) / (b - a);
            return per_point[i - 1] + t * (per_point[i] - per_point[i - 1]);
        }
    }
    return per_point.back();
}

double LifeDanger::Cost(double from, double to) const
{
    if (!(to < from) || life.empty()) { return 0.0; }
    // Integrate the piecewise-linear density over [to, from]: split at the knots, trapezoid per piece (exact).
    std::vector<double> xs{ to };
    for (int k : life) { if (k > to && k < from) { xs.push_back(k); } }
    xs.push_back(from);
    double s = 0.0;
    for (std::size_t i = 1; i < xs.size(); ++i) { s += 0.5 * (At(xs[i - 1]) + At(xs[i])) * (xs[i] - xs[i - 1]); }
    return s;
}

namespace
{
std::mutex g_mx;
std::map<std::string, std::unique_ptr<LifeDanger>>& Pool()
{
    static std::map<std::string, std::unique_ptr<LifeDanger>> p;
    return p;
}
LifeDanger Make(const char* source, std::vector<int> life, std::vector<double> pp)
{
    LifeDanger d;
    d.source = source;
    d.life = std::move(life);
    d.per_point = std::move(pp);
    return d;
}
}  // namespace

const LifeDanger* LoadLifeDanger(const std::string& path)
{
    if (path.empty()) { return nullptr; }
    std::lock_guard<std::mutex> lk(g_mx);
    auto it = Pool().find(path);
    if (it != Pool().end()) { return it->second.get(); }
    std::ifstream in(path);
    if (!in) { return nullptr; }
    nlohmann::json j;
    try { in >> j; }
    catch (const std::exception& e) { throw std::runtime_error("life-danger curve " + path + ": " + e.what()); }
    if (!j.is_object() || j.value("version", 0) != 1 || !j.contains("life") || !j.contains("per_point")
        || !j["life"].is_array() || !j["per_point"].is_array() || j["life"].size() != j["per_point"].size()
        || j["life"].empty())
    { throw std::runtime_error("life-danger curve " + path + ": need version 1 and equal non-empty life / per_point"); }
    std::vector<std::pair<int, double>> kv;
    for (std::size_t i = 0; i < j["life"].size(); ++i)
    { kv.emplace_back(j["life"][i].get<int>(), std::max(0.0, j["per_point"][i].get<double>())); }
    std::sort(kv.begin(), kv.end());
    for (std::size_t i = 1; i < kv.size(); ++i)
    {
        if (kv[i].first == kv[i - 1].first)
        { throw std::runtime_error("life-danger curve " + path + ": duplicate life knot " + std::to_string(kv[i].first)); }
    }
    auto d = std::make_unique<LifeDanger>();
    d->opponent = j.value("opponent", std::string());
    d->source = j.value("source", std::string("file"));
    d->path = path;
    for (const auto& p : kv) { d->life.push_back(p.first); d->per_point.push_back(p.second); }
    const LifeDanger* r = d.get();
    Pool().emplace(path, std::move(d));
    return r;
}

std::string LifeDangerPathBeside(const std::string& profile_path)
{
    const std::filesystem::path p(profile_path);
    std::string name = p.filename().string();
    const std::string suf = ".profile.json";
    if (name.size() <= suf.size() || name.compare(name.size() - suf.size(), suf.size(), suf) != 0) { return std::string(); }
    name.resize(name.size() - suf.size());
    return (p.parent_path() / (name + ".lifedanger.json")).string();
}

const LifeDanger& DefaultLifeDanger(bool pressures_life)
{
    static const LifeDanger pressured = Make("default-pressured", { 2, 20 }, { 0.060, 0.010 });
    static const LifeDanger quiet = Make("default-quiet", { 2, 6, 7 }, { 0.040, 0.010, 0.0 });
    return pressures_life ? pressured : quiet;
}

const LifeDanger& DangerFor(const OpponentProfile& opp)
{
    return opp.life_danger != nullptr ? *opp.life_danger : DefaultLifeDanger(opp.pressures_life);
}
}  // namespace duelprov

#include "population.h"

#include "regions.h"
#include "shp_search.h"

#include <algorithm>
#include <array>
#include <filesystem>
#include <fstream>
#include <map>
#include <mutex>
#include <sstream>

namespace fs = std::filesystem;

namespace site {

std::string Audience::text() const {
    const char* s = sex == 1 ? "남성" : sex == 2 ? "여성" : "남녀";
    return std::string(s) + " " + std::to_string(ageMin) + "~" + std::to_string(ageMax) + "세";
}

namespace {
    struct Pop { std::array<double, 111> male{}, female{}; };
    struct Table {
        std::string path, month;
        std::map<std::string, Pop> byRegion;   // "경기도 용인시 수지구" → 나이별
        std::map<std::string, std::pair<std::string, Pop>> byDong;   // 법정동 코드 10자리 → (이름, 나이별)
    };
    std::mutex g_mu;
    std::vector<std::string> g_folders;
    bool g_loaded = false;
    Table g_table;

    const char* kName = "성별 연령별 주민등록 인구수";

    std::string findFile() {
        std::vector<std::string> folders = g_folders;
        for (const auto& d : downloadFolders()) folders.push_back(d);
        std::string best, bestName;
        for (const auto& folder : folders) {
            std::error_code ec;
            const fs::path root = fs::u8path(folder);
            if (!fs::is_directory(root, ec)) continue;
            for (fs::recursive_directory_iterator it(root, fs::directory_options::skip_permission_denied, ec), end; it != end; it.increment(ec)) {
                if (ec) break;
                if (it.depth() > 1) { it.disable_recursion_pending(); continue; }
                if (!it->is_regular_file(ec)) continue;
                const std::string name = it->path().filename().u8string();
                if (name.find(kName) == std::string::npos || it->path().extension().u8string() != ".csv") continue;
                if (name > bestName) { bestName = name; best = it->path().u8string(); }   // 끝의 _YYYYMMDD 로 새것
            }
        }
        return best;
    }

    void load() {
        g_loaded = true;
        g_table = Table{};
        const std::string path = findFile();
        if (path.empty()) return;
        std::ifstream in(fs::u8path(path), std::ios::binary);
        std::string line;
        if (!std::getline(in, line)) return;   // 머리
        std::vector<std::string> f;
        while (std::getline(in, line)) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            f.clear();
            std::stringstream ss(line);
            std::string cell;
            while (std::getline(ss, cell, ',')) f.push_back(cell);
            if (f.size() < 231) continue;
            if (g_table.month.empty()) g_table.month = f[1].substr(0, 7);
            const std::string sido = cp949ToUtf8(f[2]), sgg = cp949ToUtf8(f[3]);
            const std::string key = sgg.empty() ? sido : sido + " " + sgg;
            Pop& p = g_table.byRegion[key];
            auto& d = g_table.byDong[f[0]];
            const std::string emd = cp949ToUtf8(f[4]), ri = cp949ToUtf8(f[5]);
            d.first = key + (emd.empty() ? "" : " " + emd) + (ri.empty() ? "" : " " + ri);
            for (int a = 0; a <= 110; ++a) {
                p.male[a] += std::atof(f[9 + a].c_str());
                p.female[a] += std::atof(f[120 + a].c_str());
                d.second.male[a] += std::atof(f[9 + a].c_str());
                d.second.female[a] += std::atof(f[120 + a].c_str());
            }
        }
        g_table.path = path;
    }
}  // namespace

void setPopulationFolders(const std::vector<std::string>& folders) {
    std::lock_guard<std::mutex> lk(g_mu);
    if (folders != g_folders) { g_folders = folders; g_loaded = false; }
}

bool populationReady() {
    std::lock_guard<std::mutex> lk(g_mu);
    if (!g_loaded) load();
    return !g_table.byRegion.empty();
}

std::string populationMonth() {
    std::lock_guard<std::mutex> lk(g_mu);
    if (!g_loaded) load();
    return g_table.month;
}

double audienceShare(const std::string& address, const Audience& a, std::string* region) {
    std::lock_guard<std::mutex> lk(g_mu);
    if (!g_loaded) load();
    // 가장 긴 시·군·구 이름이 주소 앞에 맞는 것
    const Pop* best = nullptr;
    std::size_t bestLen = 0;
    for (const auto& [key, pop] : g_table.byRegion) {
        if (key.size() <= bestLen || address.compare(0, key.size(), key) != 0) continue;
        if (address.size() > key.size() && address[key.size()] != ' ') continue;
        best = &pop;
        bestLen = key.size();
        if (region) *region = key;
    }
    if (!best) return -1;
    // 일하는 나이 20~64세 중 고른 성별·연령대
    double all = 0, want = 0;
    for (int age = 20; age <= 64; ++age) {
        all += best->male[age] + best->female[age];
        if (age < a.ageMin || age > a.ageMax) continue;
        if (a.sex != 2) want += best->male[age];
        if (a.sex != 1) want += best->female[age];
    }
    return all > 0 ? want / all : -1;
}

double residentsOf(const std::string& dongCode, const Audience& a, std::string* name) {
    std::lock_guard<std::mutex> lk(g_mu);
    if (!g_loaded) load();
    const auto it = g_table.byDong.find(dongCode);
    if (it == g_table.byDong.end()) return -1;
    if (name) *name = it->second.first;
    const Pop& p = it->second.second;
    double n = 0;
    for (int age = std::max(0, a.ageMin); age <= std::min(110, a.ageMax); ++age) {
        if (a.sex != 2) n += p.male[age];
        if (a.sex != 1) n += p.female[age];
    }
    return n;
}

}  // namespace site

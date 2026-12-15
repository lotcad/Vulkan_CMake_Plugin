#include "geo_tiles.h"

#include "lot_geo_tile.h"
#include "mini_json.h"
#include "regions.h"
#include "shops.h"        // lonLatTo5186
#include "shp_search.h"   // utf8ToCp949

#include <zlib.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <mutex>
#include <set>
#include <sstream>
#include <thread>

#ifdef _WIN32
#include <windows.h>
#else
#include <signal.h>
#include <spawn.h>
#include <sys/wait.h>
extern char** environ;
#endif

namespace fs = std::filesystem;

namespace site::geo {

namespace {

// ── 설정 ─────────────────────────────────────────────────────────────────
std::mutex g_cfgMu;
std::string g_source, g_folder;
std::atomic<int> g_gen{0};
std::recursive_mutex g_mu;   // 받기·엮기 — 한 번에 하나

constexpr const char* kPrj5186 =
    "PROJCS[\"Korea_2000_Korea_Central_Belt_2010\", GEOGCS[\"GCS_Korea_2000\", DATUM[\"D_Korea_2000\", SPHEROID[\"GRS_1980\", 6378137.0, "
    "298.257222101]], PRIMEM[\"Greenwich\", 0.0], UNIT[\"degree\", 0.017453292519943295], AXIS[\"Longitude\", EAST], AXIS[\"Latitude\", "
    "NORTH]], PROJECTION[\"Transverse_Mercator\"], PARAMETER[\"central_meridian\", 127.0], PARAMETER[\"latitude_of_origin\", 38.0], "
    "PARAMETER[\"scale_factor\", 1.0], PARAMETER[\"false_easting\", 200000.0], PARAMETER[\"false_northing\", 600000.0], UNIT[\"m\", 1.0], "
    "AXIS[\"x\", EAST], AXIS[\"y\", NORTH], AUTHORITY[\"EPSG\",\"5186\"]]";
constexpr const char* kPrj4326 =
    "GEOGCS[\"GCS_WGS_1984\",DATUM[\"D_WGS_1984\",SPHEROID[\"WGS_1984\",6378137,298.257223563]],PRIMEM[\"Greenwich\",0],"
    "UNIT[\"Degree\",0.017453292519943295]]";
// 상가(상권)정보 CSV 39칸 — shops.cpp 가 칸 번호로 읽는다
const char* const kShopHeader[39] = {
    "상가업소번호", "상호명", "지점명", "상권업종대분류코드", "상권업종대분류명", "상권업종중분류코드", "상권업종중분류명", "상권업종소분류코드",
    "상권업종소분류명", "표준산업분류코드", "표준산업분류명", "시도코드", "시도명", "시군구코드", "시군구명", "행정동코드", "행정동명", "법정동코드",
    "법정동명", "지번코드", "대지구분코드", "대지구분명", "지번본번지", "지번부번지", "지번주소", "도로명코드", "도로명", "건물본번지",
    "건물부번지", "건물관리번호", "건물명", "도로명주소", "구우편번호", "신우편번호", "동정보", "층정보", "호정보", "경도", "위도"};
// 건물 묶음과 같은 칸(make_data_packs.py KEEP — A0 은 칸 자료에 없고 플러그인도 안 쓴다)
struct BldField { const char* name; bool num; int width, dec; };
const BldField kBld[] = {{"A1", false, 0, 0},  {"A2", false, 0, 0},  {"A3", false, 0, 0},  {"A4", false, 0, 0},  {"A5", false, 0, 0},
                         {"A6", false, 0, 0},  {"A9", false, 0, 0},  {"A12", true, 12, 2}, {"A14", true, 12, 2}, {"A16", true, 8, 2},
                         {"A24", false, 0, 0}, {"A25", false, 0, 0}, {"A26", true, 4, 0}};

std::string folder() { std::lock_guard<std::mutex> lk(g_cfgMu); return g_folder; }
std::string src() { std::lock_guard<std::mutex> lk(g_cfgMu); return g_source; }
bool isUrl(const std::string& s) { return s.rfind("http://", 0) == 0 || s.rfind("https://", 0) == 0; }
fs::path cachePath(const std::string& rel) { return fs::u8path(folder()) / "cache" / fs::u8path(rel); }
fs::path builtPath() { return fs::u8path(folder()) / "built"; }

bool readAll(const fs::path& p, std::string& out) {
    std::ifstream in(p, std::ios::binary);
    if (!in) return false;
    std::ostringstream ss;
    ss << in.rdbuf();
    out = ss.str();
    return true;
}
bool writeAll(const fs::path& p, const std::string& s) {
    std::error_code ec;
    fs::create_directories(p.parent_path(), ec);
    const fs::path tmp = p.u8string() + ".part";
    {
        std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
        out.write(s.data(), static_cast<std::streamsize>(s.size()));
        if (!out) return false;
    }
    fs::rename(tmp, p, ec);
    return !ec;
}

bool gunzip(const std::string& in, std::string& out) {
    if (in.size() < 2 || static_cast<unsigned char>(in[0]) != 0x1f || static_cast<unsigned char>(in[1]) != 0x8b) { out = in; return true; }
    z_stream z{};
    if (inflateInit2(&z, 16 + MAX_WBITS) != Z_OK) return false;
    z.next_in = reinterpret_cast<Bytef*>(const_cast<char*>(in.data()));
    z.avail_in = static_cast<uInt>(in.size());
    out.clear();
    char buf[1 << 16];
    int r = Z_OK;
    while (r == Z_OK) {
        z.next_out = reinterpret_cast<Bytef*>(buf);
        z.avail_out = sizeof buf;
        r = inflate(&z, Z_NO_FLUSH);
        out.append(buf, sizeof buf - z.avail_out);
    }
    inflateEnd(&z);
    return r == Z_STREAM_END;
}

// ── 받기 ─────────────────────────────────────────────────────────────────
// curl 한 번에 여러 파일(-K 설정 파일 · --parallel). 끊으면 죽인다
bool runCurl(const std::string& cfg, const std::atomic<bool>* cancel, std::string* err) {
    std::vector<std::string> args = {"curl", "-f", "-s", "-S", "-L", "--parallel", "--parallel-max", "8", "--retry", "2",
                                     "--connect-timeout", "15", "--create-dirs", "-K", cfg};
    auto watch = [&](const std::function<bool(int*)>& poll, const std::function<void()>& kill) -> bool {
        for (;;) {
            int code = 0;
            if (poll(&code)) {
                if (code != 0 && err) *err = "curl " + std::to_string(code) + (code == 6 || code == 7 ? " (인터넷 연결 없음)" : "");
                return code == 0;
            }
            if (cancel && cancel->load()) { kill(); if (err) *err = "끊음"; return false; }
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }
    };
#ifdef _WIN32
    std::wstring cmd;
    for (std::size_t i = 0; i < args.size(); ++i) {
        const std::string& a = i == 0 ? std::string("curl.exe") : args[i];
        const int n = MultiByteToWideChar(CP_UTF8, 0, a.c_str(), -1, nullptr, 0);
        std::wstring w(static_cast<std::size_t>(n > 0 ? n - 1 : 0), L'\0');
        if (n > 1) MultiByteToWideChar(CP_UTF8, 0, a.c_str(), -1, w.data(), n);
        cmd += (i ? L" \"" : L"\"") + w + L"\"";
    }
    STARTUPINFOW si{};
    si.cb = sizeof si;
    PROCESS_INFORMATION pi{};
    if (!CreateProcessW(nullptr, cmd.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) {
        if (err) *err = "curl 을 못 띄움";
        return false;
    }
    const bool ok = watch(
        [&](int* code) {
            if (WaitForSingleObject(pi.hProcess, 0) != WAIT_OBJECT_0) return false;
            DWORD c = 1;
            GetExitCodeProcess(pi.hProcess, &c);
            *code = static_cast<int>(c);
            return true;
        },
        [&] { TerminateProcess(pi.hProcess, 1); WaitForSingleObject(pi.hProcess, 5000); });
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return ok;
#else
    std::vector<std::vector<char>> store;
    std::vector<char*> argv;
    for (const auto& a : args) { store.emplace_back(a.begin(), a.end()); store.back().push_back(0); }
    for (auto& s : store) argv.push_back(s.data());
    argv.push_back(nullptr);
    pid_t pid = 0;
    if (posix_spawnp(&pid, "curl", nullptr, nullptr, argv.data(), environ) != 0) { if (err) *err = "curl 을 못 띄움"; return false; }
    return watch(
        [&](int* code) {
            int st = 0;
            const pid_t r = waitpid(pid, &st, WNOHANG);
            if (r == 0) return false;
            *code = r < 0 ? -1 : WIFEXITED(st) ? WEXITSTATUS(st) : -1;
            return true;
        },
        [&] { kill(pid, SIGTERM); int st = 0; waitpid(pid, &st, 0); });
#endif
}

// ── 진행(패널 진행바) — 일 하나 = 단계 여러 개(시군구마다 · 인구 · 합치기 · 도로…), 단계 안은 받은 칸 수 ──
std::mutex g_pgMu;
int g_units = 0, g_unitDone = 0;
std::size_t g_fDone = 0, g_fTotal = 0;
bool g_pgOuter = false;   // 미리 받기처럼 바깥 일이 단계를 정했으면 안쪽(ensureSigungu)은 새로 정하지 않는다
void pgJob(int units) { std::lock_guard<std::mutex> lk(g_pgMu); g_units = units; g_unitDone = 0; g_fDone = g_fTotal = 0; }
void pgUnit() { std::lock_guard<std::mutex> lk(g_pgMu); ++g_unitDone; g_fDone = g_fTotal = 0; }
void pgFetch(std::size_t done, std::size_t total) { std::lock_guard<std::mutex> lk(g_pgMu); g_fDone = done; g_fTotal = total; }

// rels 를 캐시에 — 이미 있으면 그대로(force 면 다시). 다 있으면 true, 아니면 못 받은 수를 err 에
bool fetchMany(const std::vector<std::string>& rels, bool force, const std::atomic<bool>* cancel, std::string* err, int* missingOut = nullptr) {
    std::vector<std::string> need;
    std::error_code ec;
    for (const auto& r : rels) if (force || !fs::exists(cachePath(r), ec)) need.push_back(r);
    if (need.size() > 1) pgFetch(0, need.size());
    if (!need.empty()) {
        const std::string base = src();
        if (base.empty()) { if (err) *err = "칸 자료 주소가 없습니다"; return false; }
        if (!isUrl(base)) {
            std::size_t n = 0;
            for (const auto& r : need) {
                if (cancel && cancel->load()) break;
                if (need.size() > 1 && ++n % 20 == 0) pgFetch(n, need.size());
                const fs::path from = fs::u8path(base) / fs::u8path(r), to = cachePath(r);
                fs::create_directories(to.parent_path(), ec);
                const fs::path tmp = to.u8string() + ".part";
                ec.clear();
                fs::copy_file(from, tmp, fs::copy_options::overwrite_existing, ec);
                if (!ec) fs::rename(tmp, to, ec);
            }
        } else {
            std::string b = base;
            while (!b.empty() && b.back() == '/') b.pop_back();
            for (std::size_t i = 0; i < need.size(); i += 100) {   // 한 번에 100개씩(진행바가 움직이게)
                if (need.size() > 1) pgFetch(i, need.size());
                if (cancel && cancel->load()) break;
                const fs::path cfg = fs::u8path(folder()) / "cache" / "fetch.cfg";
                fs::create_directories(cfg.parent_path(), ec);
                std::string text;
                for (std::size_t k = i; k < std::min(need.size(), i + 100); ++k) {
                    text += "url = \"" + b + "/" + need[k] + "\"\n";
                    text += "output = \"" + cachePath(need[k]).u8string() + ".part\"\n";
                }
                if (!writeAll(cfg, text)) { if (err) *err = "받기 목록을 못 씀"; return false; }
                std::string e;
                runCurl(cfg.u8string(), cancel, &e);   // 몇 개 못 받아도 나머지는 남긴다
                for (std::size_t k = i; k < std::min(need.size(), i + 100); ++k) {
                    const fs::path to = cachePath(need[k]), tmp = to.u8string() + ".part";
                    if (fs::exists(tmp, ec) && fs::file_size(tmp, ec) > 0) fs::rename(tmp, to, ec);
                    else fs::remove(tmp, ec);
                }
                if (!e.empty() && err) *err = e;
            }
        }
    }
    int missing = 0;
    for (const auto& r : rels) if (!fs::exists(cachePath(r), ec)) ++missing;
    if (missingOut) *missingOut = missing;
    if (missing && err) {
        const std::string why = err->empty() ? std::string() : " — " + *err;
        *err = "칸 " + std::to_string(missing) + "개를 받지 못했습니다 — 칸 자료에 연결되지 않습니다" + why;
    }
    return missing == 0;
}

bool readJsonGz(const std::string& rel, mj::Value& out, std::string* err) {
    std::string raw, text;
    if (!readAll(cachePath(rel), raw)) { if (err) *err = rel + " 없음"; return false; }
    if (!gunzip(raw, text) || !mj::parse(text, out)) { if (err) *err = rel + " 를 못 읽음"; return false; }
    return true;
}

// ── manifest ─────────────────────────────────────────────────────────────
struct Level { int cpd = 100; std::string path, use; };
struct Layer { std::string id, path, version; std::vector<Level> levels; std::map<std::string, std::string> srcDates; };
struct Table { std::string path, version; std::vector<std::string> parts; };
bool g_manifestTried = false, g_manifestOk = false;
std::map<std::string, Layer> g_layers;
std::map<std::string, Table> g_tables;

bool loadManifest(std::string* err) {
    if (!g_manifestTried) {
        g_manifestTried = true;
        std::string e;
        fetchMany({"manifest.json"}, true, nullptr, &e);   // 새 목록(못 받으면 받아 둔 것)
    }
    if (g_manifestOk) return true;
    std::string text;
    mj::Value m;
    if (!readAll(cachePath("manifest.json"), text) || !mj::parse(text, m)) {
        if (err) *err = "칸 자료 목록(manifest.json)을 못 받았습니다 — 인터넷 연결이나 칸 자료 주소(" + src() + ")를 확인하세요";
        return false;
    }
    for (const auto& l : m.arr("layers")) {
        const mj::Value* lj = l.get("layer");
        if (!lj) continue;
        Layer L;
        L.id = lj->str("id");
        L.path = l.str("path");
        L.version = lj->str("version");
        for (const auto& v : lj->arr("levels")) L.levels.push_back({static_cast<int>(v.num("cellsPerDeg", 100)), v.str("path"), v.str("use")});
        for (const auto& s : lj->arr("sources")) {   // "AL_D010_41_20261209(2)" → 41 → 20261209
            std::string code, date;
            if (parseDataName(s.str("file"), code, date) && date > L.srcDates[code]) L.srcDates[code] = date;
        }
        g_layers[L.id] = std::move(L);
    }
    for (const auto& t : m.arr("tables")) {
        const mj::Value* tj = t.get("table");
        if (!tj) continue;
        Table T;
        T.path = t.str("path");
        T.version = tj->str("version");
        if (const mj::Value* p = tj->get("parts"); p && p->kind == mj::Value::Object)
            for (const auto& kv : p->o) T.parts.push_back(kv.first);
        g_tables[tj->str("id")] = std::move(T);
    }
    g_manifestOk = !g_layers.empty();
    if (!g_manifestOk && err) *err = "칸 자료 목록에 층이 없습니다";
    return g_manifestOk;
}

const Layer* layer(const std::string& id, std::string* err) {
    if (!loadManifest(err)) return nullptr;
    const auto it = g_layers.find(id);
    if (it == g_layers.end()) { if (err) *err = "칸 자료에 " + id + " 층이 없습니다"; return nullptr; }
    return &it->second;
}
const Level* levelOf(const Layer& L, bool far) {
    for (const auto& v : L.levels) if (v.use == (far ? "far" : "near")) return &v;
    return nullptr;
}
const Table* table(const std::string& id, std::string* err) {
    if (!loadManifest(err)) return nullptr;
    const auto it = g_tables.find(id);
    if (it == g_tables.end()) { if (err) *err = "칸 자료에 " + id + " 표가 없습니다"; return nullptr; }
    return &it->second;
}

// 층·단계의 칸 색인(있는 칸만)
std::map<std::string, std::set<std::string>> g_index;
const std::set<std::string>* cellIndex(const Layer& L, const Level& v, std::string* err) {
    const std::string rel = L.path + "/" + v.path + "/index.json";
    auto it = g_index.find(rel);
    if (it != g_index.end()) return &it->second;
    if (!fetchMany({rel}, false, nullptr, err)) return nullptr;
    std::string text;
    mj::Value j;
    if (!readAll(cachePath(rel), text) || !mj::parse(text, j)) { if (err) *err = rel + " 를 못 읽음"; return nullptr; }
    std::set<std::string> keys;
    if (const mj::Value* c = j.get("cells"); c && c->kind == mj::Value::Object)
        for (const auto& kv : c->o) keys.insert(kv.first);
    return &(g_index[rel] = std::move(keys));
}
std::string cellRel(const Layer& L, const Level& v, const std::string& key) { return L.path + "/" + v.path + "/" + key + ".lgt"; }

bool decodeCell(const std::string& rel, lot_geo::Tile& t, std::string* err) {
    std::string raw, bytes;
    if (!readAll(cachePath(rel), raw)) { if (err) *err = rel + " 없음"; return false; }
    if (!gunzip(raw, bytes)) { if (err) *err = rel + " 를 못 풂"; return false; }
    std::string why;
    if (!lot_geo::decode(reinterpret_cast<const uint8_t*>(bytes.data()), bytes.size(), t, &why)) { if (err) *err = rel + ": " + why; return false; }
    return true;
}

// ── 표 ───────────────────────────────────────────────────────────────────
struct RegionCells { std::string name; std::set<std::string> near, bfar, ofar; };   // 100 · 20 · 10
std::map<std::string, RegionCells> g_regions;
std::map<std::string, std::string> g_dongs;   // 법정동 코드 → 이름

bool loadParts(const std::string& id, const std::function<void(const mj::Value&)>& each, const std::atomic<bool>* cancel, std::string* err) {
    const Table* T = table(id, err);
    if (!T) return false;
    std::vector<std::string> rels;
    for (const auto& p : T->parts) rels.push_back(T->path + "/" + p + ".json.gz");
    if (!fetchMany(rels, false, cancel, err)) return false;
    for (const auto& r : rels) {
        mj::Value v;
        if (!readJsonGz(r, v, err)) return false;
        each(v);
    }
    return true;
}
bool loadRegions(std::string* err) {
    if (!g_regions.empty()) return true;
    std::map<std::string, RegionCells> m;
    const bool ok = loadParts("region_cells", [&](const mj::Value& v) {
        const mj::Value* s = v.get("sigungu");
        if (!s || s->kind != mj::Value::Object) return;
        for (const auto& [code, r] : s->o) {
            RegionCells& rc = m[code];
            rc.name = r.str("name");
            if (const mj::Value* c = r.get("cells")) {
                for (const auto& k : c->arr("100")) rc.near.insert(k.s);
                for (const auto& k : c->arr("20")) rc.bfar.insert(k.s);
                for (const auto& k : c->arr("10")) rc.ofar.insert(k.s);
            }
        }
    }, nullptr, err);
    if (ok) g_regions = std::move(m);
    return ok;
}
bool loadDongs(std::string* err) {
    if (!g_dongs.empty()) return true;
    std::map<std::string, std::string> m;
    const bool ok = loadParts("dong_names", [&](const mj::Value& v) {
        if (const mj::Value* d = v.get("dong"); d && d->kind == mj::Value::Object)
            for (const auto& [code, name] : d->o) m[code] = name.s;
    }, nullptr, err);
    if (ok) g_dongs = std::move(m);
    return ok;
}

// ── 엮은 것 기록(built/state.json) ───────────────────────────────────────
struct State { std::map<std::string, std::string> bld, shops; std::string pop; };
State loadState() {
    State s;
    std::string text;
    mj::Value v;
    if (!readAll(builtPath() / "state.json", text) || !mj::parse(text, v)) return s;
    if (const mj::Value* b = v.get("bld"); b && b->kind == mj::Value::Object) for (const auto& kv : b->o) s.bld[kv.first] = kv.second.s;
    if (const mj::Value* b = v.get("shops"); b && b->kind == mj::Value::Object) for (const auto& kv : b->o) s.shops[kv.first] = kv.second.s;
    s.pop = v.str("pop");
    return s;
}
void saveState(const State& s) {
    mj::Value v = mj::Value::object(), b = mj::Value::object(), sh = mj::Value::object();
    for (const auto& [k, x] : s.bld) b.set(k, mj::Value::of(x));
    for (const auto& [k, x] : s.shops) sh.set(k, mj::Value::of(x));
    v.set("bld", b);
    v.set("shops", sh);
    v.set("pop", mj::Value::of(s.pop));
    writeAll(builtPath() / "state.json", mj::dump(v, 1));
}

// ── SHP 쓰기 ─────────────────────────────────────────────────────────────
struct DbfField { std::string name; char type; int width, dec; };
using Ring = std::vector<std::pair<double, double>>;
void putLe32(std::string& o, int32_t v) { o.append(reinterpret_cast<const char*>(&v), 4); }
void putBe32(std::string& o, int32_t v) { const uint32_t u = static_cast<uint32_t>(v); const char b[4] = {char(u >> 24), char(u >> 16), char(u >> 8), char(u)}; o.append(b, 4); }
void putDbl(std::string& o, double v) { o.append(reinterpret_cast<const char*>(&v), 8); }

// geoms[i] = 부분들 · rows[i] = 칸 값(이미 인코딩) — 폴리곤 5 · 선 3
bool writeShp(const fs::path& base, int shapeType, const std::vector<DbfField>& fields, const std::vector<std::vector<Ring>>& geoms,
              const std::vector<std::vector<std::string>>& rows, const std::string& prj, const std::string& cpg, std::string* err) {
    std::string shp(100, '\0'), shx(100, '\0'), dbf;
    double bb[4] = {1e300, 1e300, -1e300, -1e300};
    for (std::size_t i = 0; i < geoms.size(); ++i) {
        std::string c;
        double b[4] = {1e300, 1e300, -1e300, -1e300};
        int32_t np = 0;
        for (const auto& r : geoms[i]) for (const auto& p : r) {
            b[0] = std::min(b[0], p.first); b[1] = std::min(b[1], p.second); b[2] = std::max(b[2], p.first); b[3] = std::max(b[3], p.second);
            ++np;
        }
        putLe32(c, shapeType);
        if (shapeType == 1) {   // 점 — 첫 점 하나
            const auto p = np ? geoms[i].front().front() : std::pair<double, double>{0, 0};
            putDbl(c, p.first);
            putDbl(c, p.second);
        } else {
            for (double x : b) putDbl(c, x);
            putLe32(c, static_cast<int32_t>(geoms[i].size()));
            putLe32(c, np);
            int32_t at = 0;
            for (const auto& r : geoms[i]) { putLe32(c, at); at += static_cast<int32_t>(r.size()); }
            for (const auto& r : geoms[i]) for (const auto& p : r) { putDbl(c, p.first); putDbl(c, p.second); }
        }
        for (int k = 0; k < 2; ++k) { bb[k] = std::min(bb[k], b[k]); bb[k + 2] = std::max(bb[k + 2], b[k + 2]); }
        putBe32(shx, static_cast<int32_t>(shp.size() / 2));
        putBe32(shx, static_cast<int32_t>(c.size() / 2));
        putBe32(shp, static_cast<int32_t>(i + 1));
        putBe32(shp, static_cast<int32_t>(c.size() / 2));
        shp += c;
    }
    if (geoms.empty()) bb[0] = bb[1] = bb[2] = bb[3] = 0;
    auto head = [&](std::string& f) {
        std::string h;
        putBe32(h, 9994);
        h.append(20, '\0');
        putBe32(h, static_cast<int32_t>(f.size() / 2));
        putLe32(h, 1000);
        putLe32(h, shapeType);
        for (double x : bb) putDbl(h, x);
        h.append(32, '\0');
        f.replace(0, 100, h);
    };
    head(shp);
    head(shx);
    // dBASE III — 머리 · 칸 · 레코드
    const uint16_t hlen = static_cast<uint16_t>(32 + 32 * fields.size() + 1);
    uint16_t rlen = 1;
    for (const auto& f : fields) rlen = static_cast<uint16_t>(rlen + f.width);
    dbf.push_back(3);
    dbf.push_back(126); dbf.push_back(12); dbf.push_back(15);
    putLe32(dbf, static_cast<int32_t>(rows.size()));
    dbf.append(reinterpret_cast<const char*>(&hlen), 2);
    dbf.append(reinterpret_cast<const char*>(&rlen), 2);
    dbf.append(20, '\0');
    for (const auto& f : fields) {
        std::string d(32, '\0');
        std::memcpy(d.data(), f.name.data(), std::min<std::size_t>(f.name.size(), 10));
        d[11] = f.type;
        d[16] = static_cast<char>(f.width);
        d[17] = static_cast<char>(f.dec);
        dbf += d;
    }
    dbf.push_back(0x0D);
    for (const auto& row : rows) {
        dbf.push_back(' ');
        for (std::size_t k = 0; k < fields.size(); ++k) {
            std::string v = k < row.size() ? row[k] : std::string();
            const auto w = static_cast<std::size_t>(fields[k].width);
            if (v.size() > w) v.resize(w);
            if (fields[k].type == 'N') dbf += std::string(w - v.size(), ' ') + v;
            else dbf += v + std::string(w - v.size(), ' ');
        }
    }
    dbf.push_back(0x1A);
    const std::string b = base.u8string();
    if (!writeAll(fs::u8path(b + ".dbf"), dbf) || !writeAll(fs::u8path(b + ".shx"), shx) || !writeAll(fs::u8path(b + ".prj"), prj) ||
        !writeAll(fs::u8path(b + ".cpg"), cpg) || !writeAll(fs::u8path(b + ".shp"), shp)) {
        if (err) *err = b + " 를 못 씀";
        return false;
    }
    return true;
}

int fieldIdx(const lot_geo::Tile& t, const std::string& name) {
    for (std::size_t i = 0; i < t.fields.size(); ++i) if (t.fields[i].name == name) return static_cast<int>(i);
    return -1;
}
std::string textOf(const lot_geo::Tile& t, const lot_geo::Record& r, int k) {
    if (k < 0 || static_cast<std::size_t>(k) >= r.values.size() || r.values[k].empty) return {};
    const auto& v = r.values[k];
    if (t.fields[k].type == lot_geo::Text) return v.text;
    char b[64];
    std::snprintf(b, sizeof b, "%.*f", t.fields[k].decimals, v.number);
    return b;
}
double numOf(const lot_geo::Record& r, int k) {
    if (k < 0 || static_cast<std::size_t>(k) >= r.values.size() || r.values[k].empty) return 0;
    return r.values[k].number != 0 ? r.values[k].number : std::atof(r.values[k].text.c_str());
}

// ── 좌표 ─────────────────────────────────────────────────────────────────
void to4326(double x, double y, double& lon, double& lat) {   // 5186 → 경위도(뉴턴)
    lon = 127.0 + (x - 200000.0) / 88000.0;
    lat = 38.0 + (y - 600000.0) / 111000.0;
    for (int it = 0; it < 8; ++it) {
        double px, py, x2, y2, x3, y3;
        lonLatTo5186(lon, lat, px, py);
        lonLatTo5186(lon + 1e-4, lat, x2, y2);
        lonLatTo5186(lon, lat + 1e-4, x3, y3);
        const double a = (x2 - px) / 1e-4, b = (x3 - px) / 1e-4, c = (y2 - py) / 1e-4, d = (y3 - py) / 1e-4, det = a * d - b * c;
        if (std::fabs(det) < 1e-9) break;
        const double dx = x - px, dy = y - py;
        lon += (d * dx - b * dy) / det;
        lat += (a * dy - c * dx) / det;
        if (std::fabs(dx) + std::fabs(dy) < 1e-4) break;
    }
}
// 상자(5186) → 단계 칸들
std::vector<std::string> cellsInBox(double x0, double y0, double x1, double y1, int cpd) {
    double lo[2] = {1e9, 1e9}, hi[2] = {-1e9, -1e9};
    for (double x : {x0, x1}) for (double y : {y0, y1}) {
        double lon, lat;
        to4326(x, y, lon, lat);
        lo[0] = std::min(lo[0], lat); lo[1] = std::min(lo[1], lon); hi[0] = std::max(hi[0], lat); hi[1] = std::max(hi[1], lon);
    }
    std::vector<std::string> out;
    for (int a = lot_geo::cellIndex(lo[0], cpd); a <= lot_geo::cellIndex(hi[0], cpd); ++a)
        for (int b = lot_geo::cellIndex(lo[1], cpd); b <= lot_geo::cellIndex(hi[1], cpd); ++b) out.push_back(lot_geo::cellKey(a, b));
    return out;
}

// ── 엮기 ─────────────────────────────────────────────────────────────────
std::string csvCell(const std::string& s) {
    std::string o = "\"";
    for (char c : s) { if (c == '"') o += '"'; o += c; }
    return o + "\"";
}

// 시군구 건물 → AL_D010 SHP
bool buildBuildings(const std::string& sgg, const std::atomic<bool>* cancel, std::string* err, const Progress& prog) {
    const Layer* L = layer("buildings", err);
    const Level* v = L ? levelOf(*L, false) : nullptr;
    if (!v) { if (err && L) *err = "건물 층에 자세히 단계가 없습니다"; return false; }
    const auto rit = g_regions.find(sgg);
    const std::set<std::string>* idx = cellIndex(*L, *v, err);
    if (rit == g_regions.end() || !idx) return false;
    std::vector<std::string> rels;
    for (const auto& k : rit->second.near) if (idx->count(k)) rels.push_back(cellRel(*L, *v, k));
    if (prog) prog(rit->second.name + " 건물 칸 " + std::to_string(rels.size()) + "개");
    if (!fetchMany(rels, false, cancel, err)) return false;
    std::vector<std::vector<Ring>> geoms;
    std::vector<std::vector<std::string>> rows;
    std::vector<DbfField> fields;
    for (const auto& f : kBld) fields.push_back({f.name, f.num ? 'N' : 'C', f.num ? f.width : 1, f.dec});
    for (const auto& rel : rels) {
        if (cancel && cancel->load()) { if (err) *err = "끊음"; return false; }
        lot_geo::Tile t;
        if (!decodeCell(rel, t, err)) return false;
        int col[std::size(kBld)];
        for (std::size_t k = 0; k < std::size(kBld); ++k) col[k] = fieldIdx(t, kBld[k].name);
        const int a3 = fieldIdx(t, "A3");
        for (const auto& r : t.records) {
            if (textOf(t, r, a3).compare(0, 5, sgg) != 0) continue;   // 그 시군구 건물만(둘레 칸의 옆 시군구 건물은 그쪽 파일에)
            std::vector<Ring> g;
            for (const auto& part : r.parts) {
                Ring ring;
                for (const auto& p : part) { double x, y; lonLatTo5186(p[0], p[1], x, y); ring.push_back({x, y}); }
                g.push_back(std::move(ring));
            }
            std::vector<std::string> row;
            for (std::size_t k = 0; k < std::size(kBld); ++k) {
                if (kBld[k].num) {
                    char b[32];
                    std::snprintf(b, sizeof b, "%.*f", kBld[k].dec, numOf(r, col[k]));
                    row.push_back(b);
                } else {
                    row.push_back(utf8ToCp949(textOf(t, r, col[k])));
                    fields[k].width = std::max(fields[k].width, std::min(254, static_cast<int>(row.back().size())));
                }
            }
            geoms.push_back(std::move(g));
            rows.push_back(std::move(row));
        }
    }
    const std::string sido = normalizeSidoCode(sgg.substr(0, 2));
    std::string date = L->srcDates.count(sido) ? L->srcDates.at(sido) : L->version + "01";
    const std::string stem = "AL_D010_" + sido + "_" + date;
    // 시군구 조각(frag/bld/<판>/<시군구>) — 엮은 파일은 시도마다 하나로 합친다(mergeBuildings). 시군구마다 파일이면 엔진 열기가
    // 한 파일만 열어 시군구 경계 너머 건물이 장면에 안 보인다(지금 묶음은 시도 파일이라 보인다)
    if (!writeShp(fs::u8path(folder()) / "frag" / "bld" / stem / fs::u8path(sgg), 5, fields, geoms, rows, kPrj5186, "EUC-KR", err)) return false;
    if (prog) prog(rit->second.name + " 건물 " + std::to_string(rows.size()) + "동");
    return true;
}

// 시도의 건물 조각(엮어 둔 시군구들)을 엮은 파일 하나로 — built/AL_D010_<시도>_<날짜>/AL_D010_<시도>_<날짜>.shp.
// 조각마다 DBF 칸 폭이 달라(글 길이대로) 칸마다 가장 넓은 폭으로 맞춘다. 다 쓴 뒤 이름을 바꿔 넣는다(읽는 쪽이 반쯤 쓴 파일을 안 보게)
bool mergeBuildings(const std::string& sido, const std::string& stem, const std::vector<std::string>& sggs, std::string* err) {
    struct Frag { std::string shp, dbf; };
    std::vector<Frag> frags;
    for (const auto& c : sggs) {
        const fs::path b = fs::u8path(folder()) / "frag" / "bld" / stem / fs::u8path(c);
        Frag f;
        if (!readAll(fs::u8path(b.u8string() + ".shp"), f.shp) || !readAll(fs::u8path(b.u8string() + ".dbf"), f.dbf) || f.shp.size() < 100 || f.dbf.size() < 33) {
            if (err) *err = "건물 조각 " + c + " 을 못 읽음";
            return false;
        }
        frags.push_back(std::move(f));
    }
    auto le16 = [](const std::string& s, std::size_t at) { return static_cast<uint16_t>(static_cast<unsigned char>(s[at]) | static_cast<unsigned char>(s[at + 1]) << 8); };
    auto le32 = [](const std::string& s, std::size_t at) { int32_t v; std::memcpy(&v, s.data() + at, 4); return v; };
    auto be32 = [](const std::string& s, std::size_t at) {
        return static_cast<int32_t>(static_cast<uint32_t>(static_cast<unsigned char>(s[at])) << 24 | static_cast<uint32_t>(static_cast<unsigned char>(s[at + 1])) << 16 |
                                    static_cast<uint32_t>(static_cast<unsigned char>(s[at + 2])) << 8 | static_cast<unsigned char>(s[at + 3]));
    };
    // DBF 칸 — 이름·종류는 조각이 모두 같다(kBld), 폭은 가장 넓게
    std::vector<DbfField> fields;
    for (const auto& f : frags) {
        std::size_t i = 32;
        for (std::size_t k = 0; i + 32 <= f.dbf.size() && f.dbf[i] != 0x0D; i += 32, ++k) {
            const int w = static_cast<unsigned char>(f.dbf[i + 16]);
            if (k >= fields.size()) fields.push_back({std::string(f.dbf.data() + i, strnlen(f.dbf.data() + i, 11)), f.dbf[i + 11], w, f.dbf[i + 17]});
            else fields[k].width = std::max(fields[k].width, w);
        }
    }
    const fs::path dir = builtPath() / stem;
    std::error_code ec;
    fs::create_directories(dir, ec);
    const std::string base = (dir / fs::u8path(stem)).u8string();
    std::ofstream shp(fs::u8path(base + ".shp.part"), std::ios::binary | std::ios::trunc), dbf(fs::u8path(base + ".dbf.part"), std::ios::binary | std::ios::trunc);
    if (!shp || !dbf) { if (err) *err = base + " 를 못 씀"; return false; }
    std::string shx(100, '\0');
    shp << std::string(100, '\0');
    double bb[4] = {1e300, 1e300, -1e300, -1e300};
    int32_t recNo = 0, rows = 0;
    int64_t at = 100;
    // DBF 머리는 끝에 줄 수를 넣어 다시 쓴다
    const uint16_t hlen = static_cast<uint16_t>(32 + 32 * fields.size() + 1);
    uint16_t rlen = 1;
    for (const auto& f : fields) rlen = static_cast<uint16_t>(rlen + f.width);
    dbf << std::string(hlen, '\0');
    for (const auto& f : frags) {
        for (int k = 0; k < 2; ++k) {
            double lo, hi;
            std::memcpy(&lo, f.shp.data() + 36 + 8 * k, 8);
            std::memcpy(&hi, f.shp.data() + 52 + 8 * k, 8);
            if (lo <= hi && !(lo == 0 && hi == 0)) { bb[k] = std::min(bb[k], lo); bb[k + 2] = std::max(bb[k + 2], hi); }
        }
        for (std::size_t i = 100; i + 8 <= f.shp.size();) {
            const int32_t words = be32(f.shp, i + 4);
            const std::size_t len = 8 + static_cast<std::size_t>(words) * 2;
            if (words < 0 || i + len > f.shp.size()) break;
            putBe32(shx, static_cast<int32_t>(at / 2));
            putBe32(shx, words);
            std::string h;
            putBe32(h, ++recNo);
            putBe32(h, words);
            shp << h;
            shp.write(f.shp.data() + i + 8, static_cast<std::streamsize>(len - 8));
            at += static_cast<int64_t>(len);
            i += len;
        }
        // 이 조각의 칸 폭
        std::vector<int> w;
        for (std::size_t i = 32; i + 32 <= f.dbf.size() && f.dbf[i] != 0x0D; i += 32) w.push_back(static_cast<unsigned char>(f.dbf[i + 16]));
        const int32_t n = le32(f.dbf, 4);
        const std::size_t fh = le16(f.dbf, 8), fr = le16(f.dbf, 10);
        std::string out;
        out.reserve(static_cast<std::size_t>(n) * rlen);
        for (int32_t r = 0; r < n; ++r) {
            const std::size_t row = fh + static_cast<std::size_t>(r) * fr;
            if (row + fr > f.dbf.size()) break;
            out.push_back(f.dbf[row]);
            std::size_t c = row + 1;
            for (std::size_t k = 0; k < fields.size() && k < w.size(); ++k) {
                const std::string v(f.dbf.data() + c, static_cast<std::size_t>(w[k]));
                const std::string pad(static_cast<std::size_t>(fields[k].width - w[k]), ' ');
                out += fields[k].type == 'N' ? pad + v : v + pad;
                c += static_cast<std::size_t>(w[k]);
            }
            ++rows;
        }
        dbf << out;
    }
    dbf.put(0x1A);
    if (recNo == 0) bb[0] = bb[1] = bb[2] = bb[3] = 0;
    auto head = [&](int64_t bytes) {
        std::string h;
        putBe32(h, 9994);
        h.append(20, '\0');
        putBe32(h, static_cast<int32_t>(bytes / 2));
        putLe32(h, 1000);
        putLe32(h, 5);
        for (double x : bb) putDbl(h, x);
        h.append(32, '\0');
        return h;
    };
    shp.seekp(0);
    shp << head(at);
    shx.replace(0, 100, head(static_cast<int64_t>(shx.size())));
    std::string dh;
    dh.push_back(3);
    dh.push_back(126); dh.push_back(12); dh.push_back(15);
    putLe32(dh, rows);
    dh.append(reinterpret_cast<const char*>(&hlen), 2);
    dh.append(reinterpret_cast<const char*>(&rlen), 2);
    dh.append(20, '\0');
    for (const auto& f : fields) {
        std::string d(32, '\0');
        std::memcpy(d.data(), f.name.data(), std::min<std::size_t>(f.name.size(), 10));
        d[11] = f.type;
        d[16] = static_cast<char>(f.width);
        d[17] = static_cast<char>(f.dec);
        dh += d;
    }
    dh.push_back(0x0D);
    dbf.seekp(0);
    dbf << dh;
    shp.close();
    dbf.close();
    if (!shp || !dbf || !writeAll(fs::u8path(base + ".shx.part"), shx)) { if (err) *err = base + " 를 못 씀"; return false; }
    // 옛 판·옛 모양(시군구마다 파일) 은 지운다
    for (const auto& d : fs::directory_iterator(builtPath(), ec)) {
        const std::string nm = d.path().filename().u8string();
        if (nm.rfind("AL_D010_" + sido + "_", 0) == 0 && nm != stem) fs::remove_all(d.path(), ec);
    }
    for (const auto& d : fs::directory_iterator(dir, ec))
        if (d.path().filename().u8string().find('(') != std::string::npos) fs::remove(d.path(), ec);
    for (const char* e : {".shp", ".shx", ".dbf"}) {
        fs::rename(fs::u8path(base + e + std::string(".part")), fs::u8path(base + e), ec);
        if (ec) { if (err) *err = base + e + " 로 못 바꿈: " + ec.message(); return false; }
    }
    writeAll(fs::u8path(base + ".prj"), kPrj5186);
    writeAll(fs::u8path(base + ".cpg"), "EUC-KR");
    return true;
}

// 시군구 가게 → 조각(frag/shops/<시군구>.csv) → 시도마다 한 CSV
bool buildShops(const std::string& sgg, const std::atomic<bool>* cancel, std::string* err, const Progress& prog) {
    const Layer* L = layer("shops", err);
    const Level* v = L ? levelOf(*L, false) : nullptr;
    if (!v) return false;
    const auto rit = g_regions.find(sgg);
    const std::set<std::string>* idx = cellIndex(*L, *v, err);
    if (rit == g_regions.end() || !idx) return false;
    std::vector<std::string> rels;
    for (const auto& k : rit->second.near) if (idx->count(k)) rels.push_back(cellRel(*L, *v, k));
    if (!fetchMany(rels, false, cancel, err)) return false;
    std::string body;
    int n = 0;
    for (const auto& rel : rels) {
        if (cancel && cancel->load()) { if (err) *err = "끊음"; return false; }
        lot_geo::Tile t;
        if (!decodeCell(rel, t, err)) return false;
        int col[39];
        for (int k = 0; k < 39; ++k) col[k] = fieldIdx(t, kShopHeader[k]);
        const int dong = fieldIdx(t, "법정동코드");
        for (const auto& r : t.records) {
            if (textOf(t, r, dong).compare(0, 5, sgg) != 0) continue;
            if (r.parts.empty() || r.parts[0].empty()) continue;
            for (int k = 0; k < 39; ++k) {
                std::string s;
                char b[32];
                if (k == 37) { std::snprintf(b, sizeof b, "%.7f", r.parts[0][0][0]); s = b; }
                else if (k == 38) { std::snprintf(b, sizeof b, "%.7f", r.parts[0][0][1]); s = b; }
                else s = textOf(t, r, col[k]);
                body += (k ? "," : "") + csvCell(s);
            }
            body += "\n";
            ++n;
        }
    }
    const fs::path frag = fs::u8path(folder()) / "frag" / "shops" / (sgg + ".csv");
    if (!writeAll(frag, body)) { if (err) *err = "가게 조각을 못 씀"; return false; }
    // 시도 CSV 를 그 시도 조각들로 다시
    const std::string sido = normalizeSidoCode(sgg.substr(0, 2)), month = L->version.substr(0, 6);
    std::string all;
    for (int k = 0; k < 39; ++k) all += (k ? "," : "") + csvCell(kShopHeader[k]);
    all += "\n";
    std::error_code ec;
    for (const auto& f : fs::directory_iterator(frag.parent_path(), ec)) {
        const std::string name = f.path().stem().u8string();
        if (f.path().extension() != ".csv" || normalizeSidoCode(name.substr(0, 2)) != sido) continue;
        std::string s;
        if (readAll(f.path(), s)) all += s;
    }
    const std::string fileName = "소상공인시장진흥공단_상가(상권)정보_" + sidoShort(sido) + "_" + month + ".csv";
    for (const auto& d : fs::directory_iterator(builtPath() / "shops", ec))   // 같은 시도 옛 달
        if (d.path().filename().u8string() != month) fs::remove(d.path() / fs::u8path("소상공인시장진흥공단_상가(상권)정보_" + sidoShort(sido) + "_" + d.path().filename().u8string() + ".csv"), ec);
    if (!writeAll(builtPath() / "shops" / month / fs::u8path(fileName), all)) { if (err) *err = "가게 CSV 를 못 씀"; return false; }
    if (prog) prog(rit->second.name + " 가게 " + std::to_string(n) + "곳");
    return true;
}

// 인구 표 → 주민등록 인구 CSV(CP949, 231칸) — population.cpp 가 그대로 읽는다
bool buildPopulation(const std::atomic<bool>* cancel, std::string* err, std::string& version) {
    const Table* T = table("population", err);
    if (!T) return false;
    version = T->version;
    std::map<std::string, std::string> rows;
    std::string date;
    const bool ok = loadParts("population", [&](const mj::Value& v) {
        if (date.empty()) date = v.str("date");
        const mj::Value* d = v.get("dong");
        if (!d || d->kind != mj::Value::Object) return;
        for (const auto& [code, x] : d->o) {
            const auto& p = x.arr("p");
            const auto& m = x.arr("m");
            const auto& f = x.arr("f");
            if (p.size() < 4 || m.size() < 111 || f.size() < 111) continue;
            double sm = 0, sf = 0;
            for (const auto& a : m) sm += a.n;
            for (const auto& a : f) sf += a.n;
            std::string line = code + "," + (date.empty() ? v.str("month") : date);
            for (int k = 0; k < 4; ++k) line += "," + utf8ToCp949(p[k].s);
            char b[32];
            std::snprintf(b, sizeof b, ",%.0f,%.0f,%.0f", sm + sf, sm, sf);
            line += b;
            for (const auto& a : m) { std::snprintf(b, sizeof b, ",%.0f", a.n); line += b; }
            for (const auto& a : f) { std::snprintf(b, sizeof b, ",%.0f", a.n); line += b; }
            rows[code] = line + "\r\n";
        }
    }, cancel, err);
    if (!ok) return false;
    if (rows.empty()) { if (err) *err = "인구 표에 시도·시군구 이름(p)이 없습니다 — 칸 자료를 새로 만들어야 합니다"; return false; }
    std::string out = utf8ToCp949("법정동코드,기준연월,시도명,시군구명,읍면동명,리명,계,남자,여자");
    for (int k = 0; k <= 110; ++k) out += utf8ToCp949("," + std::to_string(k) + (k == 110 ? "세이상 남자" : "세남자"));
    for (int k = 0; k <= 110; ++k) out += utf8ToCp949("," + std::to_string(k) + (k == 110 ? "세이상 여자" : "세여자"));
    out += "\r\n";
    for (const auto& [c, l] : rows) out += l;
    std::string ymd;
    for (char c : date) if (std::isdigit(static_cast<unsigned char>(c))) ymd += c;
    if (ymd.size() != 8) ymd = version + "01";
    std::error_code ec;
    fs::remove_all(builtPath() / "population", ec);
    if (!writeAll(builtPath() / "population" / fs::u8path("지역별(법정동) 성별 연령별 주민등록 인구수_" + ymd + ".csv"), out)) {
        if (err) *err = "인구 CSV 를 못 씀";
        return false;
    }
    return true;
}

}  // namespace

// ── 밖으로 ───────────────────────────────────────────────────────────────
void configure(const std::string& source, const std::string& folder) {
    std::lock_guard<std::recursive_mutex> lk(g_mu);
    {
        std::lock_guard<std::mutex> c(g_cfgMu);
        if (source == g_source && folder == g_folder) return;
        g_source = source;
        g_folder = folder;
    }
    g_manifestTried = g_manifestOk = false;
    g_layers.clear();
    g_tables.clear();
    g_index.clear();
    g_regions.clear();
    g_dongs.clear();
    ++g_gen;
}
bool enabled() { return !src().empty() && !folder().empty(); }
std::string source() { return src(); }
std::string builtFolder() { return builtPath().u8string(); }
int generation() { return g_gen.load(); }

bool ensureSigungu(const std::vector<std::string>& codes, const std::atomic<bool>* cancel, std::string* err, const Progress& prog) {
    std::lock_guard<std::recursive_mutex> lk(g_mu);
    if (!enabled()) { if (err) *err = "칸 자료를 쓰지 않습니다"; return false; }
    const Layer* B = layer("buildings", err);
    const Layer* S = layer("shops", err);
    const Table* P = table("population", err);
    if (!B || !S || !P || !loadRegions(err)) return false;
    State st = loadState();
    std::set<std::string> want(codes.begin(), codes.end());
    // 판이 바뀌었으면 엮어 둔 시군구도 모두 다시(인터넷이 없을 때 옛 판만 남지 않게 — 판은 새 목록을 받았을 때만 바뀐다)
    bool stale = false;
    for (const auto& [c, ver] : st.bld) if (ver != B->version) stale = true;
    for (const auto& [c, ver] : st.shops) if (ver != S->version) stale = true;
    if (stale) for (const auto& [c, ver] : st.bld) want.insert(c);
    bool changed = false, ok = true;
    std::string firstErr;
    std::set<std::string> mergeSidos;
    if (!g_pgOuter) {
        int units = st.pop != P->version ? 2 : 1;   // 인구 · 합치기
        for (const auto& c : want) if (st.bld[c] != B->version || st.shops[c] != S->version) ++units;
        pgJob(units);
    }
    // 옛 모양(시군구마다 엮은 파일)이 남아 있으면 그 시도도 합친다
    {
        std::error_code ec;
        for (const auto& d : fs::recursive_directory_iterator(builtPath(), ec))
            if (d.path().extension() == ".shp" && d.path().filename().u8string().find('(') != std::string::npos) {
                const std::string n = d.path().filename().u8string();
                if (n.size() > 10) mergeSidos.insert(n.substr(8, 2));
            }
    }
    for (const auto& c : want) {
        if (cancel && cancel->load()) { if (err) *err = "끊음"; return false; }
        if (!g_regions.count(c)) { if (firstErr.empty()) firstErr = "칸 자료에 시군구 " + c + " 가 없습니다"; ok = false; continue; }
        std::string e;
        const bool bldWork = st.bld[c] != B->version;
        if (bldWork) {
            if (buildBuildings(c, cancel, &e, prog)) { st.bld[c] = B->version; changed = true; mergeSidos.insert(c.substr(0, 2)); }
            else { ok = false; if (firstErr.empty()) firstErr = e; st.bld.erase(c); pgUnit(); continue; }
        }
        const bool work = st.shops[c] != S->version;
        if (work) {
            if (buildShops(c, cancel, &e, prog)) { st.shops[c] = S->version; changed = true; }
            else { ok = false; if (firstErr.empty()) firstErr = e; st.shops.erase(c); }
        }
        if (work || bldWork) pgUnit();
    }
    for (const auto& sd : mergeSidos) {   // 시도마다 엮은 시군구 조각을 한 파일로
        if (cancel && cancel->load()) { if (err) *err = "끊음"; return false; }
        const std::string sido = normalizeSidoCode(sd);
        const std::string date = B->srcDates.count(sido) ? B->srcDates.at(sido) : B->version + "01";
        std::vector<std::string> sggs;
        for (const auto& [c, ver] : st.bld)
            if (ver == B->version && normalizeSidoCode(c.substr(0, 2)) == sido) sggs.push_back(c);
        if (sggs.empty()) continue;
        if (prog) prog(std::string(sido == "11" ? "서울" : sido == "41" ? "경기" : sido.c_str()) + " 건물 파일 합치는 중(" + std::to_string(sggs.size()) + "곳)");
        std::string e;
        if (mergeBuildings(sido, "AL_D010_" + sido + "_" + date, sggs, &e)) changed = true;
        else { ok = false; if (firstErr.empty()) firstErr = e; }
    }
    if (st.pop != P->version) {
        std::string e, ver;
        if (prog) prog("주민등록 인구");
        if (buildPopulation(cancel, &e, ver)) { st.pop = ver; changed = true; }
        else { ok = false; if (firstErr.empty()) firstErr = e; }
        pgUnit();
    }
    pgUnit();   // 합치기까지
    if (changed) { saveState(st); ++g_gen; }
    if (!ok && err) *err = firstErr;
    return ok;
}

std::vector<std::string> sigunguNear(double x, double y, double r, std::string* err) {
    std::lock_guard<std::recursive_mutex> lk(g_mu);
    std::vector<std::string> out;
    if (!loadRegions(err)) return out;
    const auto cells = cellsInBox(x - r, y - r, x + r, y + r, 100);
    for (const auto& [code, rc] : g_regions)
        for (const auto& k : cells) if (rc.near.count(k)) { out.push_back(code); break; }
    return out;
}

std::vector<std::string> missingNear(double x, double y, double r) {
    std::lock_guard<std::recursive_mutex> lk(g_mu);
    std::vector<std::string> out;
    if (!enabled()) return out;
    std::string e;
    const Layer* B = layer("buildings", &e);
    const Layer* S = layer("shops", &e);
    const Table* P = table("population", &e);
    const State st = loadState();
    for (const auto& c : sigunguNear(x, y, r, &e)) {
        const auto b = st.bld.find(c), s = st.shops.find(c);
        if (!B || !S || b == st.bld.end() || b->second != B->version || s == st.shops.end() || s->second != S->version) out.push_back(c);
    }
    if (out.empty() && P && st.pop != P->version) out.push_back("population");
    return out;
}

bool ensureNear(double x, double y, double r, const std::atomic<bool>* cancel, std::string* err, const Progress& prog) {
    auto codes = missingNear(x, y, r);
    codes.erase(std::remove(codes.begin(), codes.end(), "population"), codes.end());
    return ensureSigungu(codes, cancel, err, prog);
}

double progress() {
    std::lock_guard<std::mutex> lk(g_pgMu);
    const double sub = g_fTotal ? static_cast<double>(g_fDone) / static_cast<double>(g_fTotal) : 0.0;
    if (g_units > 0) return std::min(1.0, (g_unitDone + 0.9 * sub) / g_units);
    return g_fTotal ? sub : -1.0;
}

bool readyNear(const std::vector<std::array<double, 3>>& pts) {
    std::unique_lock<std::recursive_mutex> lk(g_mu, std::try_to_lock);
    if (!lk.owns_lock() || !enabled() || !g_manifestOk || g_regions.empty()) return false;
    for (const auto& p : pts) if (!missingNear(p[0], p[1], p[2]).empty()) return false;
    return true;
}

std::vector<std::string> sigunguOfAddress(const std::vector<std::string>& names, const std::string& jibun, bool san,
                                          const std::atomic<bool>* cancel, std::string* err, const Progress& prog) {
    std::lock_guard<std::recursive_mutex> lk(g_mu);
    std::vector<std::string> out;
    if (!g_pgOuter) pgJob(0);   // 주소 색인 받기만 — 받은 칸 수로
    if (!loadDongs(err) || !loadRegions(err)) return out;
    if (names.empty()) { if (err) *err = "동 이름을 함께 적으세요"; return out; }
    // 법정동 이름에 든 낱말(지역 낱말) — 지번이 있으면 모든 낱말이 법정동 이름에 들어야 한다(searchBuildings 와 같은 규칙)
    std::vector<std::string> regionWords;
    for (const auto& w : names)
        for (const auto& [c, n] : g_dongs) if (n.find(w) != std::string::npos) { regionWords.push_back(w); break; }
    if (!jibun.empty() && regionWords.size() != names.size()) { if (err) *err = "그런 법정동이 없습니다"; return out; }
    std::set<std::string> dongs, sggs;
    for (const auto& [c, n] : g_dongs) {
        bool all = true;
        for (const auto& w : regionWords) if (n.find(w) == std::string::npos) { all = false; break; }
        if (all) { dongs.insert(c); sggs.insert(c.substr(0, 5)); }
    }
    if (sggs.empty()) { if (err) *err = "그런 법정동이 없습니다"; return out; }
    if (!jibun.empty() && sggs.size() == 1) return {sggs.begin(), sggs.end()};
    // 주소 색인으로 실제로 있는 시군구만
    const Table* T = table("address", err);
    if (!T) return out;
    std::vector<std::string> rels;
    for (const auto& s : sggs)
        if (std::find(T->parts.begin(), T->parts.end(), s) != T->parts.end()) rels.push_back(T->path + "/" + s + ".json.gz");
    if (prog && rels.size() > 3) prog("주소 색인 " + std::to_string(rels.size()) + "곳");
    int missing = 0;
    std::string fe;
    fetchMany(rels, false, cancel, &fe, &missing);
    for (const auto& rel : rels) {
        if (cancel && cancel->load()) break;
        mj::Value v;
        std::string e;
        if (!readJsonGz(rel, v, &e)) continue;
        const std::string sgg = fs::u8path(rel).stem().stem().u8string();
        for (const auto& row : v.arr("rows")) {
            if (row.a.size() < 5) continue;
            const std::string& pnu = row.a[0].s;
            if (pnu.size() < 10 || !dongs.count(pnu.substr(0, 10))) continue;
            if (!jibun.empty()) {
                if (row.a[1].s != jibun || (row.a[2].s == "2") != san) continue;
            } else {
                const std::string& dn = g_dongs[pnu.substr(0, 10)];
                bool all = true;
                for (const auto& w : names)
                    if (dn.find(w) == std::string::npos && row.a[3].s.find(w) == std::string::npos && row.a[4].s.find(w) == std::string::npos) { all = false; break; }
                if (!all) continue;
            }
            out.push_back(sgg);
            break;
        }
    }
    if (out.empty() && missing && err) *err = fe;
    // 건물 자료에 없는 주소 — 플러그인은 가게 자료(그 주소의 가게 자리)로 찾으니 그 동이 든 시군구를 엮게(많으면 앞 8곳)
    if (out.empty() && !missing)
        for (const auto& s : sggs) { if (out.size() >= 8) break; out.push_back(s); }
    return out;
}

std::string osmFile(const std::string& id, double x0, double y0, double x1, double y1, bool far, std::string* err, int* missingOut, double minArea, double grow) {
    std::lock_guard<std::recursive_mutex> lk(g_mu);
    const Layer* L = layer(id, err);
    if (!L) return {};
    const Level* v = levelOf(*L, far);
    if (!v) v = levelOf(*L, !far);
    const std::set<std::string>* idx = v ? cellIndex(*L, *v, err) : nullptr;
    if (!idx) return {};
    std::vector<std::string> rels;
    for (const auto& k : cellsInBox(x0 - grow, y0 - grow, x1 + grow, y1 + grow, v->cpd)) if (idx->count(k)) rels.push_back(cellRel(*L, *v, k));
    int missing = 0;
    std::string fe;
    fetchMany(rels, false, nullptr, &fe, &missing);   // 못 받은 칸은 빼고
    if (missingOut) *missingOut = missing;
    const bool poly = id == "water";
    std::vector<DbfField> fields = {{"fclass", 'C', 28, 0}, {"name", 'C', 1, 0}, {"tunnel", 'C', 1, 0}, {"bridge", 'C', 1, 0}};
    std::vector<std::vector<Ring>> geoms;
    std::vector<std::vector<std::string>> rows;
    std::error_code ec;
    std::vector<lot_geo::Tile> tiles;
    for (const auto& rel : rels) {
        if (!fs::exists(cachePath(rel), ec)) continue;
        lot_geo::Tile t;
        std::string e;
        if (decodeCell(rel, t, &e)) tiles.push_back(std::move(t));
    }
    // 물 — osm_id 마다 모든 조각 넓이(m², 경위도를 그 위도의 m 로)를 더해 minArea 보다 작은 것만 뺀다(osm_id 가 없는 단계는 조각마다)
    auto recArea = [](const lot_geo::Record& r) {
        double a = 0;
        for (const auto& part : r.parts) {
            if (part.size() < 3) continue;
            const double kx = 111320.0 * std::cos(part[0][1] * M_PI / 180.0), ky = 110540.0;
            double s2 = 0;
            for (std::size_t i = 0, j = part.size() - 1; i < part.size(); j = i++) s2 += part[j][0] * part[i][1] - part[i][0] * part[j][1];
            a += 0.5 * s2 * kx * ky;   // 바깥 고리·구멍은 돌린 방향이 반대라 구멍은 빠진다
        }
        return std::fabs(a);
    };
    std::map<std::string, double> areaOf;
    if (poly && minArea > 0)
        for (const auto& t : tiles)
            if (const int oi = fieldIdx(t, "osm_id"); oi >= 0)
                for (const auto& r : t.records) areaOf[textOf(t, r, oi)] += recArea(r);
    // 상자에 걸친 물(osm_id) — 그 조각은 상자 밖이라도 모두(grow 안에서)
    std::set<std::string> touch;
    double box[4] = {1e9, 1e9, -1e9, -1e9};   // 상자를 경위도로
    for (double x : {x0, x1}) for (double y : {y0, y1}) {
        double lon, lat;
        to4326(x, y, lon, lat);
        box[0] = std::min(box[0], lon); box[1] = std::min(box[1], lat); box[2] = std::max(box[2], lon); box[3] = std::max(box[3], lat);
    }
    auto hits = [&](const lot_geo::Record& r) {
        for (const auto& part : r.parts) for (const auto& p : part)
            if (p[0] >= box[0] && p[0] <= box[2] && p[1] >= box[1] && p[1] <= box[3]) return true;
        return false;
    };
    if (poly && grow > 0)
        for (const auto& t : tiles)
            if (const int oi = fieldIdx(t, "osm_id"); oi >= 0)
                for (const auto& r : t.records) if (hits(r)) touch.insert(textOf(t, r, oi));
    for (const auto& t : tiles) {
        const int fc = fieldIdx(t, "fclass"), nm = fieldIdx(t, "name"), tu = fieldIdx(t, "tunnel"), br = fieldIdx(t, "bridge");
        const int oi = fieldIdx(t, "osm_id");
        for (const auto& r : t.records) {
            if (poly && grow > 0 && !(oi >= 0 ? touch.count(textOf(t, r, oi)) > 0 : hits(r))) continue;
            if (poly && minArea > 0 && (oi >= 0 ? areaOf[textOf(t, r, oi)] : recArea(r)) < minArea) continue;
            std::vector<Ring> g;
            for (const auto& part : r.parts) {
                Ring ring;
                for (const auto& p : part) ring.push_back({p[0], p[1]});
                if (ring.size() >= 2) g.push_back(std::move(ring));
            }
            if (g.empty()) continue;
            std::vector<std::string> row = {textOf(t, r, fc), textOf(t, r, nm), textOf(t, r, tu), textOf(t, r, br)};
            fields[1].width = std::max(fields[1].width, std::min(254, static_cast<int>(row[1].size())));
            geoms.push_back(std::move(g));
            rows.push_back(std::move(row));
        }
    }
    char name[160];
    std::snprintf(name, sizeof name, "gis_osm_%s_%s_%s", id.c_str(), v->path.c_str(), std::to_string(std::hash<std::string>{}(
        std::to_string(x0) + std::to_string(y0) + std::to_string(x1) + std::to_string(y1))).c_str());
    const fs::path base = fs::u8path(folder()) / "osm" / name;
    if (!writeShp(base, poly ? 5 : 3, fields, geoms, rows, kPrj4326, "UTF-8", err)) return {};
    if (missing && err) *err = fe;
    return base.u8string() + ".shp";
}

bool accessFiles(double x0, double y0, double x1, double y1, AccessFiles& out, std::string* err) {
    std::lock_guard<std::recursive_mutex> lk(g_mu);
    out = AccessFiles{};
    // 상자 안 칸을 받아 풀기 — 층이 없으면 그 층만 빠짐(err 에 이유)
    auto cells = [&](const char* id, std::vector<lot_geo::Tile>& tiles) {
        std::string le;
        const Layer* L = layer(id, &le);
        const Level* v = L ? levelOf(*L, false) : nullptr;
        if (L && !v) v = levelOf(*L, true);
        const std::set<std::string>* idx = v ? cellIndex(*L, *v, &le) : nullptr;
        if (!idx) { if (err) *err += std::string(err->empty() ? "" : " · ") + id + " 층 없음" + (le.empty() ? "" : "(" + le + ")"); return false; }
        std::vector<std::string> rels;
        for (const auto& k : cellsInBox(x0, y0, x1, y1, v->cpd)) if (idx->count(k)) rels.push_back(cellRel(*L, *v, k));
        int missing = 0;
        std::string fe;
        fetchMany(rels, false, nullptr, &fe, &missing);   // 못 받은 칸은 빼고
        out.missing += missing;
        std::error_code ec;
        for (const auto& rel : rels) {
            if (!fs::exists(cachePath(rel), ec)) continue;
            lot_geo::Tile t;
            std::string e;
            if (decodeCell(rel, t, &e)) tiles.push_back(std::move(t));
        }
        if (missing && err) *err += std::string(err->empty() ? "" : " · ") + id + " 칸 " + std::to_string(missing) + "개 못 받음" + (fe.empty() ? "" : "(" + fe + ")");
        return true;
    };
    auto pointOf = [](const lot_geo::Record& r, double& lon, double& lat) {
        if (r.parts.empty() || r.parts[0].empty()) return false;
        lon = r.parts[0][0][0]; lat = r.parts[0][0][1];
        return true;
    };
    char tag[64];
    std::snprintf(tag, sizeof tag, "%.0f_%.0f_%.0f_%.0f", x0, y0, x1, y1);
    const fs::path dir = fs::u8path(folder()) / "access";
    std::error_code ec;
    fs::create_directories(dir, ec);
    // 정류장·역 — 점 SHP(fclass · name), 지금 gis_osm_transport_free_1 과 같은 칸
    std::vector<lot_geo::Tile> tt;
    if (cells("transport", tt)) {
        std::vector<DbfField> fields = {{"fclass", 'C', 28, 0}, {"name", 'C', 1, 0}};
        std::vector<std::vector<Ring>> geoms;
        std::vector<std::vector<std::string>> rows;
        for (const auto& t : tt) {
            const int fc = fieldIdx(t, "fclass"), nm = fieldIdx(t, "name");
            for (const auto& r : t.records) {
                double lon, lat;
                if (!pointOf(r, lon, lat)) continue;
                geoms.push_back({Ring{{lon, lat}}});
                rows.push_back({textOf(t, r, fc), textOf(t, r, nm)});
                fields[1].width = std::max(fields[1].width, std::min(254, static_cast<int>(rows.back()[1].size())));
            }
        }
        const fs::path base = dir / (std::string("transport_") + tag);
        if (writeShp(base, 1, fields, geoms, rows, kPrj4326, "UTF-8", err)) out.transport = base.u8string() + ".shp";
    }
    // 주차장 — src 마다: osm_point = 점 SHP · osm_area = 점 SHP + area_m2(넓이로 면수 어림) · public = 표준데이터 CSV 모양
    std::vector<lot_geo::Tile> pt;
    if (cells("parking", pt)) {
        std::vector<DbfField> fp = {{"fclass", 'C', 28, 0}, {"name", 'C', 1, 0}}, fa = {{"fclass", 'C', 28, 0}, {"name", 'C', 1, 0}, {"area_m2", 'N', 14, 1}};
        std::vector<std::vector<Ring>> gp, ga;
        std::vector<std::vector<std::string>> rp, ra;
        auto csvCell = [](std::string v) {
            if (v.find_first_of(",\"\n") == std::string::npos) return v;
            std::string q = "\"";
            for (char c : v) { if (c == '"') q += '"'; q += c; }
            return q + "\"";
        };
        std::string csv = "\xEF\xBB\xBF주차장명,주차장구분,주차장유형,주차구획수,위도,경도,요금정보,소재지지번주소,데이터기준일자\n";
        std::string day;
        for (const auto& t : pt) {
            const int sr = fieldIdx(t, "src"), fc = fieldIdx(t, "fclass"), nm = fieldIdx(t, "name"), ar = fieldIdx(t, "area_m2"), sp = fieldIdx(t, "spaces");
            const int gu = fieldIdx(t, "구분"), ty = fieldIdx(t, "유형"), fee = fieldIdx(t, "요금"), ad = fieldIdx(t, "주소"), dt = fieldIdx(t, "기준일");
            for (const auto& r : t.records) {
                double lon, lat;
                if (!pointOf(r, lon, lat)) continue;
                const std::string src = textOf(t, r, sr), name = textOf(t, r, nm);
                if (src == "public") {
                    char ll[64];
                    std::snprintf(ll, sizeof ll, "%.7f,%.7f", lat, lon);
                    const std::string d = textOf(t, r, dt);
                    if (d > day) day = d;
                    csv += csvCell(name) + "," + csvCell(textOf(t, r, gu)) + "," + csvCell(textOf(t, r, ty)) + "," + textOf(t, r, sp) + "," + ll + "," +
                           csvCell(textOf(t, r, fee)) + "," + csvCell(textOf(t, r, ad)) + "," + csvCell(d) + "\n";
                } else if (src == "osm_area") {
                    ga.push_back({Ring{{lon, lat}}});
                    char a[32];
                    std::snprintf(a, sizeof a, "%.1f", numOf(r, ar));
                    ra.push_back({textOf(t, r, fc), name, a});
                    fa[1].width = std::max(fa[1].width, std::min(254, static_cast<int>(name.size())));
                } else if (src == "osm_point") {
                    gp.push_back({Ring{{lon, lat}}});
                    rp.push_back({textOf(t, r, fc), name});
                    fp[1].width = std::max(fp[1].width, std::min(254, static_cast<int>(name.size())));
                }
            }
        }
        const fs::path bp = dir / (std::string("parkpoints_") + tag), ba = dir / (std::string("parkareas_") + tag);
        if (writeShp(bp, 1, fp, gp, rp, kPrj4326, "UTF-8", err)) out.parkPoints = bp.u8string() + ".shp";
        if (writeShp(ba, 1, fa, ga, ra, kPrj4326, "UTF-8", err)) out.parkAreas = ba.u8string() + ".shp";
        const fs::path cp = dir / (std::string("parking_") + tag + ".csv");
        if (std::ofstream f(cp, std::ios::binary); f && (f << csv)) out.parkCsv = cp.u8string();
        out.parkDay = day;
    }
    return !out.transport.empty() || !out.parkCsv.empty();
}

bool groundTiles(double x0, double y0, double x1, double y1, bool far, std::vector<lot_geo::Tile>& out, std::string* err, int* missingOut) {
    std::lock_guard<std::recursive_mutex> lk(g_mu);
    out.clear();
    const Layer* L = layer("ground", err);
    if (!L) return false;
    const Level* v = levelOf(*L, far);
    if (!v) v = levelOf(*L, !far);
    const std::set<std::string>* idx = v ? cellIndex(*L, *v, err) : nullptr;
    if (!idx) return false;
    std::vector<std::string> rels;
    for (const auto& k : cellsInBox(x0, y0, x1, y1, v->cpd)) if (idx->count(k)) rels.push_back(cellRel(*L, *v, k));
    int missing = 0;
    std::string fe;
    fetchMany(rels, false, nullptr, &fe, &missing);   // 못 받은 칸은 빼고
    if (missingOut) *missingOut = missing;
    std::error_code ec;
    for (const auto& rel : rels) {
        if (!fs::exists(cachePath(rel), ec)) continue;
        lot_geo::Tile t;
        std::string e;
        if (decodeCell(rel, t, &e) && t.kind == lot_geo::Grid) out.push_back(std::move(t));
    }
    if (missing && err) *err = fe;
    return true;
}

std::vector<Region> regions(std::string* err) {
    std::lock_guard<std::recursive_mutex> lk(g_mu);
    std::vector<Region> out;
    if (!loadRegions(err)) return out;
    const State st = loadState();
    for (const auto& [c, r] : g_regions) out.push_back({c, r.name, st.bld.count(c) > 0});
    return out;
}

bool prefetch(const std::string& code, const std::atomic<bool>* cancel, std::string* err, const Progress& prog) {
    std::lock_guard<std::recursive_mutex> lk(g_mu);
    if (!loadRegions(err) || !loadDongs(err)) return false;
    const auto rit = g_regions.find(code);
    if (rit == g_regions.end()) { if (err) *err = "칸 자료에 시군구 " + code + " 가 없습니다"; return false; }
    // 그 시군구 + 둘레 3 칸(약 2.7 km) 안에 닿는 이웃 시군구 — 경계 가까운 건물의 반경(최대 2 km: 고객·경쟁·주민)이 옆 시군구로 넘어가도 되게
    std::set<std::string> around;
    for (const auto& k : rit->second.near) {
        int a = 0, b = 0;
        if (!lot_geo::parseCellKey(k, a, b)) continue;
        for (int da = -3; da <= 3; ++da) for (int db = -3; db <= 3; ++db) around.insert(lot_geo::cellKey(a + da, b + db));
    }
    std::vector<std::string> codes = {code};
    for (const auto& [c, r] : g_regions)
        if (c != code && std::any_of(r.near.begin(), r.near.end(), [&](const std::string& k) { return around.count(k) > 0; })) codes.push_back(c);
    if (prog && codes.size() > 1) prog(rit->second.name + " 과 둘레 약 3 km 의 이웃 시군구 " + std::to_string(codes.size() - 1) + "곳");
    {   // 진행바 단계: 엮을 시군구마다 · 인구 · 합치기 · 도로·물·주소 칸
        const State st0 = loadState();
        const Layer* B = layer("buildings", err);
        const Layer* S = layer("shops", err);
        const Table* P = table("population", err);
        int units = 2 + (P && st0.pop != P->version ? 1 : 0);
        for (const auto& c : codes) {
            const auto b = st0.bld.find(c), s = st0.shops.find(c);
            if (!B || !S || b == st0.bld.end() || b->second != B->version || s == st0.shops.end() || s->second != S->version) ++units;
        }
        pgJob(units);
    }
    g_pgOuter = true;
    const bool built = ensureSigungu(codes, cancel, err, prog);
    g_pgOuter = false;
    if (!built) return false;
    // 도로·철길·물 자세히(그 시군구와 둘레 약 3 km 칸) · 멀리(그 시도 모든 시군구 칸 — 패널 바탕이 넓게 보여도) · 건물 멀리 · 주소 색인
    std::vector<std::string> rels;
    std::set<std::string> sidoFar, bldFar = rit->second.bfar;
    for (const auto& [c, r] : g_regions) if (c.compare(0, 2, code, 0, 2) == 0) sidoFar.insert(r.ofar.begin(), r.ofar.end());
    for (const char* id : {"roads", "railways", "water"}) {
        const Layer* L = layer(id, err);
        if (!L) return false;
        for (bool far : {false, true}) {
            const Level* v = levelOf(*L, far);
            const std::set<std::string>* idx = v ? cellIndex(*L, *v, err) : nullptr;
            if (!idx) continue;
            for (const auto& k : far ? sidoFar : around) if (idx->count(k)) rels.push_back(cellRel(*L, *v, k));
        }
    }
    for (const char* id : {"transport", "parking"}) {   // 교통(정류장·역 · 주차장) — 자세히만, 층이 없는 칸 자료면 건너뜀
        std::string ge;
        if (const Layer* L = layer(id, &ge))
            if (const Level* v = levelOf(*L, false))
                if (const std::set<std::string>* idx = cellIndex(*L, *v, &ge))
                    for (const auto& k : around) if (idx->count(k)) rels.push_back(cellRel(*L, *v, k));
    }
    {   // 땅 높이 — 자세히(그 시군구와 둘레) · 멀리(건물 멀리와 같은 칸). 층이 없는 칸 자료면 건너뜀
        std::string ge;
        if (const Layer* L = layer("ground", &ge))
            for (bool far : {false, true})
                if (const Level* v = levelOf(*L, far))
                    if (const std::set<std::string>* idx = cellIndex(*L, *v, &ge))
                        for (const auto& k : far ? bldFar : around) if (idx->count(k)) rels.push_back(cellRel(*L, *v, k));
    }
    if (const Layer* L = layer("buildings", err))
        if (const Level* v = levelOf(*L, true))
            if (const std::set<std::string>* idx = cellIndex(*L, *v, err))
                for (const auto& k : bldFar) if (idx->count(k)) rels.push_back(cellRel(*L, *v, k));
    if (const Table* T = table("address", err))
        for (const auto& c : codes)
            if (std::find(T->parts.begin(), T->parts.end(), c) != T->parts.end()) rels.push_back(T->path + "/" + c + ".json.gz");
    if (prog) prog(rit->second.name + " 도로·철길·물·주소 칸 " + std::to_string(rels.size()) + "개");
    return fetchMany(rels, false, cancel, err);
}

}  // namespace site::geo

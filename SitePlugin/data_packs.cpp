#include "data_packs.h"

#include "mini_json.h"
#include "regions.h"
#include "roads.h"
#include "shops.h"
#include "shp_search.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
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
#include <unistd.h>
extern char** environ;
#endif

namespace fs = std::filesystem;

namespace site {

// 공개 저장소를 만들면 그 주소로(아직 없으면 목록을 못 받아 조용히 넘어간다 — 갖고 있는 자료로 한다)
const char* kDefaultPacksUrl = "https://github.com/kimyuheon/lotcad-site-data/releases/latest/download/";

std::string packsBaseUrl() {
    std::string u = kDefaultPacksUrl;
    if (const char* e = std::getenv("LOTCAD_SITE_DATA_URL")) u = e;
    if (u == "off" || u == "0" || u == "none") return {};
    if (!u.empty() && u.back() != '/') u += '/';
    return u;
}

// ── SHA-256 ────────────────────────────────────────────────────────────────
namespace {
struct Sha256 {
    uint32_t h[8] = {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};
    unsigned char buf[64];
    std::size_t len = 0;
    uint64_t bits = 0;
    static uint32_t rotr(uint32_t x, int n) { return (x >> n) | (x << (32 - n)); }
    void block(const unsigned char* p) {
        static const uint32_t k[64] = {
            0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5, 0xd807aa98, 0x12835b01, 0x243185be,
            0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174, 0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa,
            0x5cb0a9dc, 0x76f988da, 0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967, 0x27b70a85,
            0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85, 0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3,
            0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070, 0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f,
            0x682e6ff3, 0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2};
        uint32_t w[64];
        for (int i = 0; i < 16; ++i)
            w[i] = (uint32_t(p[i * 4]) << 24) | (uint32_t(p[i * 4 + 1]) << 16) | (uint32_t(p[i * 4 + 2]) << 8) | uint32_t(p[i * 4 + 3]);
        for (int i = 16; i < 64; ++i) {
            const uint32_t s0 = rotr(w[i - 15], 7) ^ rotr(w[i - 15], 18) ^ (w[i - 15] >> 3);
            const uint32_t s1 = rotr(w[i - 2], 17) ^ rotr(w[i - 2], 19) ^ (w[i - 2] >> 10);
            w[i] = w[i - 16] + s0 + w[i - 7] + s1;
        }
        uint32_t a = h[0], b = h[1], c = h[2], d = h[3], e = h[4], f = h[5], g = h[6], hh = h[7];
        for (int i = 0; i < 64; ++i) {
            const uint32_t t1 = hh + (rotr(e, 6) ^ rotr(e, 11) ^ rotr(e, 25)) + ((e & f) ^ (~e & g)) + k[i] + w[i];
            const uint32_t t2 = (rotr(a, 2) ^ rotr(a, 13) ^ rotr(a, 22)) + ((a & b) ^ (a & c) ^ (b & c));
            hh = g; g = f; f = e; e = d + t1; d = c; c = b; b = a; a = t1 + t2;
        }
        h[0] += a; h[1] += b; h[2] += c; h[3] += d; h[4] += e; h[5] += f; h[6] += g; h[7] += hh;
    }
    void add(const unsigned char* p, std::size_t n) {
        bits += uint64_t(n) * 8;
        while (n) {
            const std::size_t k = std::min(n, 64 - len);
            std::memcpy(buf + len, p, k);
            len += k; p += k; n -= k;
            if (len == 64) { block(buf); len = 0; }
        }
    }
    std::string hex() {
        const uint64_t b = bits;
        unsigned char pad = 0x80;
        add(&pad, 1);
        const unsigned char z = 0;
        while (len != 56) add(&z, 1);
        unsigned char l[8];
        for (int i = 0; i < 8; ++i) l[i] = static_cast<unsigned char>(b >> (56 - 8 * i));
        add(l, 8);
        char out[65];
        for (int i = 0; i < 8; ++i) std::snprintf(out + i * 8, 9, "%08x", h[i]);
        return std::string(out, 64);
    }
};
}  // namespace

std::string sha256File(const std::string& path) {
    std::ifstream in(fs::u8path(path), std::ios::binary);
    if (!in) return {};
    Sha256 s;
    std::vector<char> b(1 << 20);
    while (in) {
        in.read(b.data(), static_cast<std::streamsize>(b.size()));
        if (in.gcount() > 0) s.add(reinterpret_cast<const unsigned char*>(b.data()), static_cast<std::size_t>(in.gcount()));
    }
    return s.hex();
}

// ── 상태 ───────────────────────────────────────────────────────────────────
namespace {
std::mutex g_mu;
PackProgress g_prog;
std::thread g_thread;
std::atomic<bool> g_running{false}, g_stop{false};

void setProg(const std::function<void(PackProgress&)>& f) {
    std::lock_guard<std::mutex> lk(g_mu);
    f(g_prog);
}

// curl 을 띄워 url → out. 받는 동안 out 크기로 진행을 올린다. 끊으면 죽인다
bool curlGet(const std::string& url, const std::string& out, int maxSeconds, int64_t maxBytes, std::string* err) {
    std::vector<std::string> args = {"curl", "-L", "-f", "-s", "-S", "--retry", "2", "--connect-timeout", "20",
                                     "--speed-limit", "1024", "--speed-time", "60", "-o", out};
    if (maxSeconds > 0) { args.push_back("--max-time"); args.push_back(std::to_string(maxSeconds)); }
    if (maxBytes > 0) { args.push_back("--max-filesize"); args.push_back(std::to_string(maxBytes)); }
    args.push_back(url);
    auto watch = [&](const std::function<bool(int*)>& poll, const std::function<void()>& kill) -> bool {
        for (;;) {
            int code = 0;
            if (poll(&code)) {
                if (code != 0 && err) *err = "curl 이 " + std::to_string(code) + " 로 끝남" + (code == 22 ? " (주소에 파일이 없음)" : "");
                return code == 0;
            }
            if (g_stop) { kill(); if (err) *err = "끊음"; return false; }
            std::error_code ec;
            const auto sz = fs::file_size(fs::u8path(out), ec);
            if (!ec) setProg([&](PackProgress& p) { p.got = static_cast<int64_t>(sz); });
            std::this_thread::sleep_for(std::chrono::milliseconds(150));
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

std::string readFile(const fs::path& p) {
    std::ifstream in(p, std::ios::binary);
    std::stringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

bool writeFile(const fs::path& p, const std::string& s) {
    std::error_code ec;
    const fs::path tmp = p.u8string() + ".tmp";
    {
        std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
        out << s;
        if (!out) return false;
    }
    fs::rename(tmp, p, ec);
    return !ec;
}

// 목록의 경로는 믿지 않는다 — 자료 폴더 아래 정해진 곳만
bool safeRel(const std::string& rel) {
    if (rel.empty() || rel.size() > 300 || rel[0] == '/' || rel[0] == '\\' || rel.find('\\') != std::string::npos ||
        rel.find(':') != std::string::npos)
        return false;
    const fs::path p = fs::u8path(rel);
    for (const auto& part : p) {
        const std::string s = part.u8string();
        if (s.empty() || s == "." || s == ".." || s.find(".part") != std::string::npos) return false;
    }
    const std::string first = p.begin()->u8string();
    return first.rfind("AL_D010_", 0) == 0 || first == "shops" || first == "osm" || first == "population" || first == "parking";
}
bool safeFileName(const std::string& n) {
    if (n.empty() || n.size() > 100 || n[0] == '.') return false;
    for (unsigned char c : n)
        if (!(std::isalnum(c) || c == '.' || c == '-' || c == '_')) return false;
    return true;
}

std::string norm(const std::string& p) {
    std::error_code ec;
    fs::path q = fs::weakly_canonical(fs::u8path(p), ec);
    if (ec) q = fs::u8path(p).lexically_normal();
    return q.u8string();
}

std::string findPopulationCsv(const std::vector<std::string>& folders) {
    std::vector<std::string> all = folders;
    for (const auto& d : downloadFolders()) all.push_back(d);
    for (const auto& folder : all) {
        std::error_code ec;
        const fs::path root = fs::u8path(folder);
        if (!fs::is_directory(root, ec)) continue;
        for (fs::recursive_directory_iterator it(root, fs::directory_options::skip_permission_denied, ec), end; it != end; it.increment(ec)) {
            if (ec) break;
            if (it.depth() > 1) { it.disable_recursion_pending(); continue; }
            if (!it->is_regular_file(ec)) continue;
            const std::string name = it->path().filename().u8string();
            if (name.find("성별 연령별 주민등록 인구수") != std::string::npos && it->path().extension().u8string() == ".csv") return it->path().u8string();
        }
    }
    return {};
}

// 사용자가 직접 넣은 자료(묶음으로 놓은 것이 아닌 파일)가 그 종류·시도에 있나
bool userHasOwn(const std::string& kind, const std::string& sido, const std::vector<std::string>& folders, const std::set<std::string>& installed) {
    auto own = [&](const std::string& path) { return !path.empty() && !installed.count(norm(path)); };
    if (kind == "building") {
        for (const auto& f : findShpFiles(folders)) {
            std::string code, date;
            if (parseDataName(fs::u8path(f.shp).stem().u8string(), code, date) && normalizeSidoCode(code) == sido && own(f.shp)) return true;
        }
        return false;
    }
    if (kind == "shops") {
        for (const auto& f : findShopFiles(folders))
            if (std::find(f.sidos.begin(), f.sidos.end(), sido) != f.sidos.end() && own(f.path)) return true;
        return false;
    }
    if (kind == "roads") return own(findRoadFile(folders));
    if (kind == "population") return own(findPopulationCsv(folders));
    if (kind == "access") return own(findOsmFile(folders, "gis_osm_transport_free_1.shp"));   // 교통(정류장·역·주차장)
    return false;
}

int kindOrder(const std::string& k) { return k == "population" ? 0 : k == "roads" || k == "access" ? 1 : k == "shops" ? 2 : 3; }

void run(const std::string& rootStr, const std::vector<std::string>& folders, const std::string& base,
         const std::function<void(const PacksResult&)>& done) {
    PacksResult res;
    const auto t0 = std::chrono::steady_clock::now();
    auto finish = [&] {
        setProg([](PackProgress& p) { p.on = false; });
        g_running = false;
        if (!g_stop && done) done(res);
    };
    std::error_code ec;
    const fs::path root = fs::u8path(rootStr);
    const fs::path stage = root / ".packs.part";
    fs::create_directories(stage, ec);
    if (ec) { res.error = "자료 폴더를 못 만듦: " + root.u8string(); finish(); return; }

    // 목록
    setProg([](PackProgress& p) { p = PackProgress{}; p.on = true; p.stage = "목록 받는 중"; });
    const fs::path manPath = stage / "manifest.json";
    fs::remove(manPath, ec);
    std::string err;
    if (!curlGet(base + "manifest.json", manPath.u8string(), 60, 4 << 20, &err)) {
        res.error = "자료 묶음 목록을 못 받았습니다(" + err + ")";
        fs::remove_all(stage, ec);
        finish();
        return;
    }
    mj::Value man;
    if (!mj::parse(readFile(manPath), man) || man.num("format") != 1) {
        res.error = "자료 묶음 목록을 못 읽었습니다";
        fs::remove_all(stage, ec);
        finish();
        return;
    }

    // 받아 둔 것
    const fs::path statePath = root / "packs.json";
    mj::Value state;
    if (!mj::parse(readFile(statePath), state) || state.kind != mj::Value::Object) state = mj::Value::object();
    if (!state.get("packs") || state.get("packs")->kind != mj::Value::Object) state.set("packs", mj::Value::object());
    auto installedSet = [&] {
        std::set<std::string> s;
        for (const auto& [id, v] : state.get("packs")->o)
            for (const auto& f : v.arr("files")) s.insert(norm((root / fs::u8path(f.s)).u8string()));
        return s;
    };

    // 받을 것 고르기
    struct Want { const mj::Value* p; std::vector<std::string> files; };
    std::vector<Want> want;
    const auto installed = installedSet();
    for (const auto& p : man.arr("packs")) {
        const std::string id = p.str("id"), file = p.str("file"), kind = p.str("kind"), sha = p.str("sha256");
        const double bytes = p.num("bytes");
        std::vector<std::string> files;
        bool ok = safeFileName(id) && safeFileName(file) && sha.size() == 64 && bytes > 0 && bytes < 4e9;
        for (const auto& f : p.arr("files")) { ok = ok && safeRel(f.s); files.push_back(f.s); }
        if (!ok || files.empty()) { res.lines.push_back("  목록의 묶음 하나를 건너뜀(이상한 항목: " + id + ")"); continue; }
        const mj::Value* have = state.get("packs")->get(id);
        bool present = have && have->str("sha256") == sha;
        if (present)
            for (const auto& f : files) present = present && fs::exists(root / fs::u8path(f), ec);
        if (present) { ++res.upToDate; continue; }
        if (!have && userHasOwn(kind, p.str("sido"), folders, installed)) { ++res.skippedOwn; continue; }
        want.push_back({&p, std::move(files)});
    }
    std::stable_sort(want.begin(), want.end(), [](const Want& a, const Want& b) { return kindOrder(a.p->str("kind")) < kindOrder(b.p->str("kind")); });
    int64_t all = 0;
    for (const auto& w : want) all += static_cast<int64_t>(w.p->num("bytes"));
    setProg([&](PackProgress& g) { g.total = static_cast<int>(want.size()); g.allBytes = all; });

    int64_t doneBytes = 0;
    for (std::size_t i = 0; i < want.size() && !g_stop; ++i) {
        const mj::Value& p = *want[i].p;
        const std::string id = p.str("id"), name = p.str("name", id), sha = p.str("sha256");
        const int64_t size = static_cast<int64_t>(p.num("bytes"));
        setProg([&](PackProgress& g) {
            g.index = static_cast<int>(i) + 1; g.name = name; g.stage = "받는 중"; g.got = 0; g.size = size; g.doneBytes = doneBytes;
            g.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        });
        const fs::path zip = stage / (id + ".zip"), dir = stage / id;
        fs::remove(zip, ec);
        fs::remove_all(dir, ec);
        auto fail = [&](const std::string& why) {
            ++res.failed;
            res.lines.push_back("  " + name + " 못 받음: " + why);
            fs::remove(zip, ec);
            fs::remove_all(dir, ec);
        };
        if (!curlGet(base + p.str("file"), zip.u8string(), 0, size + 1024, &err)) { if (!g_stop) fail(err); continue; }
        setProg([](PackProgress& g) { g.stage = "확인 중"; });
        if (sha256File(zip.u8string()) != sha) { fail("받은 파일이 목록과 다름(sha256)"); continue; }
        setProg([](PackProgress& g) { g.stage = "푸는 중"; });
        if (!unzipInto(zip.u8string(), dir.u8string(), &err)) { fail(err); continue; }
        bool allThere = true;
        for (const auto& f : want[i].files) {
            const auto st = fs::symlink_status(dir / fs::u8path(f), ec);
            allThere = allThere && fs::is_regular_file(st);
        }
        if (!allThere) { fail("zip 안에 목록의 파일이 없음"); continue; }
        // 옛 판의 파일(이번 목록에 없는 것)을 지운다
        if (const mj::Value* old = state.get("packs")->get(id))
            for (const auto& f : old->arr("files"))
                if (std::find(want[i].files.begin(), want[i].files.end(), f.s) == want[i].files.end() && safeRel(f.s)) fs::remove(root / fs::u8path(f.s), ec);
        // 제자리로 — .shp 는 맨 끝(짝 .dbf·.shx 가 먼저 있어야 찾기에 잡힌다)
        std::vector<std::string> order = want[i].files;
        std::stable_partition(order.begin(), order.end(), [](const std::string& f) { return fs::u8path(f).extension() != ".shp"; });
        bool moved = true;
        for (const auto& f : order) {
            const fs::path dst = root / fs::u8path(f);
            fs::create_directories(dst.parent_path(), ec);
            fs::remove(dst, ec);
            fs::rename(dir / fs::u8path(f), dst, ec);
            if (ec) { moved = false; err = ec.message(); break; }
        }
        fs::remove(zip, ec);
        fs::remove_all(dir, ec);
        if (!moved) { fail("옮기지 못함: " + err); continue; }
        mj::Value rec = mj::Value::object();
        rec.set("sha256", mj::Value::of(sha));
        rec.set("name", mj::Value::of(name));
        mj::Value fl = mj::Value::array();
        for (const auto& f : want[i].files) fl.a.push_back(mj::Value::of(f));
        rec.set("files", std::move(fl));
        state.get("packs");
        for (auto& kv : state.o) if (kv.first == "packs") kv.second.set(id, std::move(rec));
        state.set("made", mj::Value::of(man.str("made")));
        writeFile(statePath, mj::dump(state, 1));
        ++res.got;
        res.changed = true;
        res.bytes += size;
        doneBytes += size;
        res.lines.push_back("  " + name + " · " + std::to_string((size + 524288) / 1048576) + " MB");
    }
    fs::remove_all(stage, ec);
    finish();
}
}  // namespace

void startPacks(const std::string& root, const std::vector<std::string>& folders, const std::string& baseUrl,
                std::function<void(const PacksResult&)> done) {
    if (g_running || baseUrl.empty()) return;
    if (g_thread.joinable()) g_thread.join();
    g_stop = false;
    g_running = true;
    g_thread = std::thread([root, folders, baseUrl, done = std::move(done)] { run(root, folders, baseUrl, done); });
}

bool packsRunning() { return g_running; }

PackProgress packProgress() {
    std::lock_guard<std::mutex> lk(g_mu);
    return g_prog;
}

void stopPacks() {
    g_stop = true;
    if (g_thread.joinable()) g_thread.join();
    g_running = false;
}

}  // namespace site

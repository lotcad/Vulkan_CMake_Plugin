// Claude API 직접 부르기. 설명은 claude_ai.h
#include "claude_ai.h"

#include <algorithm>
#include <cctype>
#include <cerrno>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <thread>

#ifdef _WIN32
#include <windows.h>
#else
#include <fcntl.h>
#include <spawn.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
extern char** environ;
#endif

namespace fs = std::filesystem;

namespace site {

namespace {

constexpr const char* kModel = "claude-opus-5-5";
constexpr const char* kUrl = "https://api.anthropic.com/v1/messages";
constexpr const char* kApiVersion = "2026-10-21";
// 안전 분류기가 거절하면 서버가 거절 종류에 맞는 모델로 다시 돌린다(fallbacks: "default")
constexpr const char* kBeta = "server-side-fallback-2026-07-01";

fs::path lotcadDir() {
#ifdef _WIN32
    const char* home = std::getenv("USERPROFILE");
#else
    const char* home = std::getenv("HOME");
#endif
    return fs::u8path(home ? home : ".") / ".lotcad";
}

std::string trim(const std::string& s) {
    const auto a = s.find_first_not_of(" \t\r\n");
    if (a == std::string::npos) return {};
    const auto b = s.find_last_not_of(" \t\r\n");
    return s.substr(a, b - a + 1);
}

bool readFile(const fs::path& p, std::string& out) {
    std::ifstream in(p, std::ios::binary);
    if (!in) return false;
    out.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    return true;
}

// 남만 못 읽는 파일(0600)로 쓴다 — 키·헤더용
bool writePrivate(const fs::path& p, const std::string& text) {
#ifdef _WIN32
    std::ofstream f(p, std::ios::binary | std::ios::trunc);   // 사용자 폴더 안 — 기본 ACL 이 본인만
    return static_cast<bool>(f.write(text.data(), static_cast<std::streamsize>(text.size())));
#else
    const int fd = ::open(p.c_str(), O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0600);
    if (fd < 0) return false;
    ::fchmod(fd, 0600);   // 이미 있던 파일이면 권한이 그대로라서
    std::size_t done = 0;
    while (done < text.size()) {
        const ssize_t n = ::write(fd, text.data() + done, text.size() - done);
        if (n <= 0) { ::close(fd); return false; }
        done += static_cast<std::size_t>(n);
    }
    return ::close(fd) == 0;
#endif
}

bool looksLikeKey(const std::string& k) {
    if (k.size() < 20 || k.size() > 400) return false;
    for (unsigned char c : k) if (!(std::isalnum(c) || c == '-' || c == '_')) return false;
    return true;
}

std::string envKey() {
    const char* k = std::getenv("ANTHROPIC_API_KEY");
    return k ? trim(k) : std::string();
}

std::string fileKey() {
    std::string k;
    if (!readFile(fs::u8path(aiKeyPath()), k)) return {};
    k = trim(k);
    return looksLikeKey(k) ? k : std::string();
}

// PATH 에서 실행 파일 찾기(셸을 거치지 않음)
std::string findInPath(const std::string& name) {
    const char* path = std::getenv("PATH");
    std::string all = path ? path : "";
#ifdef _WIN32
    const char sep = ';';
    const std::vector<std::string> exts = {".exe", ".cmd", ""};
#else
    const char sep = ':';
    all += ":/usr/local/bin:/opt/homebrew/bin";   // Finder 로 띄운 앱은 PATH 가 짧다
    const std::vector<std::string> exts = {""};
#endif
    std::stringstream ss(all);
    std::string dir;
    std::error_code ec;
    while (std::getline(ss, dir, sep)) {
        if (dir.empty()) continue;
        for (const auto& e : exts) {
            const fs::path p = fs::u8path(dir) / (name + e);
            if (fs::is_regular_file(p, ec)) return p.u8string();
        }
    }
    return {};
}

// 프로그램을 띄워 stdout·stderr 를 파일로 받고 끝날 때까지 기다린다. 돌려준 값 = 끝 코드(못 띄우면 −1)
int runToFiles(const std::vector<std::string>& args, const fs::path& outFile, const fs::path& errFile) {
#ifdef _WIN32
    std::wstring cmd;
    for (const auto& a : args) {
        if (!cmd.empty()) cmd += L' ';
        cmd += L'"' + fs::u8path(a).wstring() + L'"';
    }
    SECURITY_ATTRIBUTES sa{sizeof sa, nullptr, TRUE};
    HANDLE ho = CreateFileW(outFile.wstring().c_str(), GENERIC_WRITE, 0, &sa, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    HANDLE he = CreateFileW(errFile.wstring().c_str(), GENERIC_WRITE, 0, &sa, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    STARTUPINFOW si{};
    si.cb = sizeof si;
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdOutput = ho;
    si.hStdError = he;
    si.hStdInput = GetStdHandle(STD_INPUT_HANDLE);
    PROCESS_INFORMATION pi{};
    std::vector<wchar_t> buf(cmd.begin(), cmd.end());
    buf.push_back(0);
    const BOOL ok = CreateProcessW(nullptr, buf.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi);
    CloseHandle(ho);
    CloseHandle(he);
    if (!ok) return -1;
    WaitForSingleObject(pi.hProcess, INFINITE);
    DWORD code = 0;
    GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);
    return static_cast<int>(code);
#else
    std::vector<std::vector<char>> store;
    std::vector<char*> argv;
    for (const auto& a : args) {
        store.emplace_back(a.begin(), a.end());
        store.back().push_back(0);
    }
    for (auto& s : store) argv.push_back(s.data());
    argv.push_back(nullptr);
    posix_spawn_file_actions_t fa;
    posix_spawn_file_actions_init(&fa);
    posix_spawn_file_actions_addopen(&fa, 1, outFile.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0600);
    posix_spawn_file_actions_addopen(&fa, 2, errFile.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0600);
    pid_t pid = 0;
    const int rc = posix_spawn(&pid, argv[0], &fa, nullptr, argv.data(), environ);
    posix_spawn_file_actions_destroy(&fa);
    if (rc != 0) return -1;
    int status = 0;
    while (waitpid(pid, &status, 0) < 0) if (errno != EINTR) return -1;
    return WIFEXITED(status) ? WEXITSTATUS(status) : -1;
#endif
}

// 0700 임시 폴더 — 지우는 건 부른 쪽(TempDir 소멸자)
struct TempDir {
    fs::path path;
    TempDir() {
        std::error_code ec;
        const fs::path base = fs::temp_directory_path(ec);
#ifdef _WIN32
        for (int i = 0; i < 100 && path.empty(); ++i) {
            const fs::path p = base / ("lotcad_ai_" + std::to_string(GetCurrentProcessId()) + "_" + std::to_string(GetTickCount64()) + "_" + std::to_string(i));
            if (fs::create_directory(p, ec)) path = p;
        }
#else
        std::string tmpl = (base / "lotcad_ai_XXXXXX").string();
        std::vector<char> b(tmpl.begin(), tmpl.end());
        b.push_back(0);
        if (::mkdtemp(b.data())) path = b.data();   // mkdtemp 는 0700
#endif
    }
    ~TempDir() {
        if (path.empty()) return;
        std::error_code ec;
        // 키가 든 헤더 파일은 지우기 전에 덮어쓴다
        const fs::path h = path / "h";
        if (fs::exists(h, ec)) {
            const auto n = fs::file_size(h, ec);
            if (!ec) { std::ofstream f(h, std::ios::binary | std::ios::in | std::ios::out); f << std::string(static_cast<std::size_t>(n), '0'); }
        }
        fs::remove_all(path, ec);
    }
    TempDir(const TempDir&) = delete;
    TempDir& operator=(const TempDir&) = delete;
};

// ant 로그인 → 짧게 쓰는 토큰
bool antToken(std::string& token, const fs::path& dir) {
    const std::string ant = findInPath("ant");
    if (ant.empty()) return false;
    const int rc = runToFiles({ant, "auth", "print-credentials", "--access-token"}, dir / "t", dir / "te");
    std::string t;
    if (rc != 0 || !readFile(dir / "t", t)) return false;
    std::error_code ec;
    fs::remove(dir / "t", ec);
    token = trim(t);
    return !token.empty() && token.find('\n') == std::string::npos;
}

// ── 설정표 양식(구조화 출력) ────────────────────────────────────────────────
mj::Value str() { mj::Value v = mj::Value::object(); v.set("type", mj::Value::of("string")); return v; }
mj::Value num() { mj::Value v = mj::Value::object(); v.set("type", mj::Value::of("number")); return v; }
mj::Value integer() { mj::Value v = mj::Value::object(); v.set("type", mj::Value::of("integer")); return v; }
mj::Value boolean() { mj::Value v = mj::Value::object(); v.set("type", mj::Value::of("boolean")); return v; }
mj::Value obj(std::vector<std::pair<std::string, mj::Value>> props) {
    mj::Value v = mj::Value::object();
    v.set("type", mj::Value::of("object"));
    mj::Value p = mj::Value::object(), req = mj::Value::array();
    for (auto& kv : props) {
        req.a.push_back(mj::Value::of(kv.first));
        p.set(kv.first, std::move(kv.second));
    }
    v.set("properties", std::move(p));
    v.set("required", std::move(req));
    v.set("additionalProperties", mj::Value::flag(false));
    return v;
}
mj::Value arrOf(mj::Value item) {
    mj::Value v = mj::Value::object();
    v.set("type", mj::Value::of("array"));
    v.set("items", std::move(item));
    return v;
}
mj::Value enumOf(const std::vector<std::string>& xs) {
    mj::Value v = str(), e = mj::Value::array();
    for (const auto& x : xs) e.a.push_back(mj::Value::of(x));
    v.set("enum", std::move(e));
    return v;
}

mj::Value programSchema() {
    return obj({
        {"recognized", arrOf(enumOf(conceptIndustryWords()))},
        {"hasHall", boolean()},
        {"hall", obj({{"name", str()}, {"w", num()}, {"d", num()}, {"h", num()}, {"clear", num()}, {"want", integer()}})},
        {"rooms", arrOf(obj({{"label", str()}, {"style", enumOf({"bed", "table", "locker", "empty"})}, {"w", num()}, {"d", num()}, {"count", integer()}}))},
        {"lounge", boolean()},
        {"counter", obj({{"name", str()}, {"w", num()}, {"d", num()}, {"h", num()}})},
        {"kitchen", num()},
        {"notes", arrOf(str())},
    });
}

std::string systemPrompt() {
    return
        "You turn a Korean shop owner's one-line description of the store they plan to open into a furniture program for an "
        "automatic floor-plan layout in a CAD tool. The layout engine works like this, so the program must fit it:\n"
        "- Reception counter at the entrance end (counter: name, w×d×h in metres; a cafe uses a bar ~3.0×0.7).\n"
        "- Optional lounge next to reception (lounge: true when the text asks for a rest/waiting/lounge space).\n"
        "- Rooms in a row along the back wall, each with a front corridor. Each room type has a label (Korean, distinct per type), "
        "a style that decides the furniture inside (bed = treatment bed + device + stool, table = table and chairs, locker = lockers "
        "and bench, empty = walls only), width w along the wall and depth d in metres, and count.\n"
        "- One kind of hall furniture tiled on a grid in the remaining open area (hall: name, w×d×h of one unit in metres, clear = gap "
        "between units in metres, want = how many the text asks for, 0 = as many as fit). hasHall false when the business has no "
        "repeated floor equipment; then fill hall with an empty name and zeros.\n"
        "- kitchen: share of the usable floor area for a kitchen at the far end from the entrance (0 = no kitchen). Restaurants "
        "of any kind (식당, 치킨, 국밥, 고깃집, 분식 …) use about 0.30, bars and pubs about 0.20, a cafe with a real food menu 0.15; "
        "shops that do not cook use 0. A restaurant's counter is 계산대 ~1.2×0.6 m and its hall unit is a 4-person table "
        "(4인 식탁 1.2×0.7 m, clear 1.2 m — the clear gap includes the chairs).\n"
        "Read counts carefully: '방 2개를 만들어 피부관리 기기를 두고' means 2 rooms that hold skin-care devices, not 2 hall units. "
        "Name a room for skin care, aesthetics or massage 관리실 even when it holds devices; use 기기실 only when the text says 기기실. Add changing rooms (style locker, usually 2) for "
        "fitness, pilates and yoga businesses unless the text says otherwise. Use the default sizes below for known businesses; for "
        "anything else choose realistic Korean commercial sizes.\n"
        "recognized: pick every industry word from the allowed list that matches the business (used to count nearby competitors), "
        "including the room-based services (e.g. 피부관리 for skin-care rooms).\n"
        "notes: short Korean sentences (at most 4) stating assumptions you made, e.g. sizes you chose for unknown items. No other text.\n\n"
        "Default sizes (Korean):\n" + conceptRulesText();
}

}  // namespace

std::string aiKeyPath() { return (lotcadDir() / "claude_key.txt").u8string(); }

std::string aiCredentialSource() {
    if (!envKey().empty()) return "환경변수 ANTHROPIC_API_KEY";
    if (!fileKey().empty()) return "키 파일";
    if (!findInPath("ant").empty()) return "ant 로그인";
    return {};
}

std::string aiKeyHint() {
    const std::string k = !envKey().empty() ? envKey() : fileKey();
    return k.size() > 8 ? "…" + k.substr(k.size() - 4) : std::string();
}

bool saveAiKey(const std::string& key, std::string* err) {
    const std::string k = trim(key);
    if (!looksLikeKey(k)) { if (err) *err = "키 모양이 아닙니다(sk-ant-… 처럼 글자·숫자·- _ 만)"; return false; }
    std::error_code ec;
    fs::create_directories(lotcadDir(), ec);
    if (!writePrivate(fs::u8path(aiKeyPath()), k + "\n")) { if (err) *err = "못 씀: " + aiKeyPath(); return false; }
    return true;
}

bool clearAiKey(std::string* err) {
    std::error_code ec;
    const fs::path p = fs::u8path(aiKeyPath());
    if (!fs::exists(p, ec)) return true;
    writePrivate(p, std::string(64, '0'));
    if (!fs::remove(p, ec)) { if (err) *err = "못 지움: " + aiKeyPath(); return false; }
    return true;
}

bool readClipboard(std::string& out, std::string* err) {
    TempDir dir;
    if (dir.path.empty()) { if (err) *err = "임시 폴더를 못 만듦"; return false; }
#ifdef _WIN32
    const int rc = runToFiles({"powershell", "-NoProfile", "-Command", "Get-Clipboard"}, dir.path / "c", dir.path / "ce");
#else
    const int rc = runToFiles({"/usr/bin/pbpaste"}, dir.path / "c", dir.path / "ce");
#endif
    if (rc != 0 || !readFile(dir.path / "c", out)) { if (err) *err = "클립보드를 못 읽음"; return false; }
    writePrivate(dir.path / "c", std::string(out.size(), '0'));
    return true;
}

bool aiReadConcept(const std::string& concept, InteriorProgram& out, std::string* err, const std::atomic<bool>* cancel) {
    auto fail = [&](const std::string& e) { if (err) *err = e; return false; };
    TempDir dir;
    if (dir.path.empty()) return fail("임시 폴더를 못 만듦");
    const std::string curl = findInPath("curl");
    if (curl.empty()) return fail("curl 이 없습니다");

    // 자격 → 헤더 파일(0600)
    std::string auth = envKey();
    if (auth.empty()) auth = fileKey();
    if (!auth.empty()) auth = "x-api-key: " + auth;
    else {
        std::string token;
        if (!antToken(token, dir.path)) return fail("Claude 키가 없습니다 — siteai 에서 키를 넣거나 ant auth login");
        auth = "Authorization: Bearer " + token;
    }
    // withFallback = 거절 시 서버가 다른 모델로 다시 돌림(beta). 이 요청과 못 어울린다고 400 이 오면 빼고 한 번 더
    auto prepare = [&](bool withFallback) {
        const std::string headers = auth + "\ncontent-type: application/json\nanthropic-version: " + kApiVersion + "\n" +
                                    (withFallback ? std::string("anthropic-beta: ") + kBeta + "\n" : std::string());
        mj::Value body = mj::Value::object();
        body.set("model", mj::Value::of(kModel));
        body.set("max_tokens", mj::Value::of(16000.0));
        mj::Value oc = mj::Value::object(), format = mj::Value::object();
        oc.set("effort", mj::Value::of("low"));   // 한 줄 글 → 표: 깊이 생각할 일이 아님
        format.set("type", mj::Value::of("json_schema"));
        format.set("schema", programSchema());
        oc.set("format", std::move(format));
        body.set("output_config", std::move(oc));
        if (withFallback) body.set("fallbacks", mj::Value::of("default"));
        body.set("system", mj::Value::of(systemPrompt()));
        mj::Value msgs = mj::Value::array(), m = mj::Value::object();
        m.set("role", mj::Value::of("user"));
        m.set("content", mj::Value::of("할 가게: " + concept));
        msgs.a.push_back(std::move(m));
        body.set("messages", std::move(msgs));
        return writePrivate(dir.path / "h", headers) && writePrivate(dir.path / "b", mj::dump(body));
    };
    bool withFallback = true;
    if (!prepare(withFallback)) return fail("임시 파일을 못 씀");

    std::string resp, code, lastErr;
    for (int attempt = 0; attempt < 4; ++attempt) {
        if (cancel && *cancel) return fail("멈춤");
        if (attempt && lastErr.size()) std::this_thread::sleep_for(std::chrono::seconds(attempt == 1 ? 2 : 6));
        const int rc = runToFiles({curl, "-sS", "--max-time", "180", "-H", "@" + (dir.path / "h").u8string(), "--data-binary",
                                   "@" + (dir.path / "b").u8string(), "-o", (dir.path / "o").u8string(), "-w", "%{http_code}", kUrl},
                                  dir.path / "c", dir.path / "e");
        code.clear();
        readFile(dir.path / "c", code);
        code = trim(code);
        if (rc != 0) {
            std::string e;
            readFile(dir.path / "e", e);
            lastErr = "연결 실패(curl " + std::to_string(rc) + "): " + trim(e);
            continue;   // 네트워크 — 다시
        }
        resp.clear();
        readFile(dir.path / "o", resp);
        if (code == "429" || code == "500" || code == "502" || code == "503" || code == "504" || code == "529") {
            lastErr = "Anthropic 서버 " + code + "(붐빔·한도)";
            continue;
        }
        if (code == "400" && withFallback && resp.find("fallback") != std::string::npos) {
            withFallback = false;   // 곧바로 다시(기다리지 않음)
            if (!prepare(false)) return fail("임시 파일을 못 씀");
            lastErr.clear();
            continue;
        }
        lastErr.clear();
        break;
    }
    if (!lastErr.empty()) return fail(lastErr);

    mj::Value r;
    if (!mj::parse(resp, r) || r.kind != mj::Value::Object) return fail("응답을 못 읽음(HTTP " + code + ")");
    if (code != "200") {
        const mj::Value* e = r.get("error");
        const std::string msg = e ? e->str("type") + ": " + e->str("message") : resp.substr(0, 200);
        if (code == "401") return fail("키가 맞지 않습니다(401) — siteai 에서 다시 넣으세요");
        if (code == "403") return fail("이 키로는 쓸 수 없습니다(403): " + msg);
        return fail("HTTP " + code + " — " + msg);
    }
    const std::string stop = r.str("stop_reason");
    if (stop == "refusal") return fail("Claude 가 이 글을 거절했습니다");
    if (stop == "max_tokens") return fail("답이 길어 잘렸습니다");
    std::string text;
    for (const auto& b : r.arr("content"))
        if (b.str("type") == "text") { text = b.str("text"); break; }
    mj::Value prog;
    if (text.empty() || !mj::parse(trim(text), prog) || prog.kind != mj::Value::Object) return fail("설정표 JSON 을 못 읽음");
    prog.set("source", mj::Value::of("claude"));
    out = programFromJson(prog, concept);
    if (!out.hasHall && out.rooms.empty()) return fail("설정표가 비었습니다");
    return true;
}

// ── 보관 ────────────────────────────────────────────────────────────────────
namespace {
fs::path cachePath() { return lotcadDir() / "site_ai_programs.json"; }

bool loadCache(mj::Value& v) {
    std::string t;
    if (!readFile(cachePath(), t) || !mj::parse(t, v) || v.kind != mj::Value::Object) { v = mj::Value::object(); return false; }
    return true;
}
bool writeCache(const mj::Value& v, std::string* err) {
    std::error_code ec;
    fs::create_directories(lotcadDir(), ec);
    std::ofstream f(cachePath(), std::ios::binary | std::ios::trunc);
    const std::string t = mj::dump(v, 1);
    if (!f.write(t.data(), static_cast<std::streamsize>(t.size()))) { if (err) *err = "못 씀: " + cachePath().u8string(); return false; }
    return true;
}
}  // namespace

bool loadAiPrograms(std::vector<std::pair<std::string, InteriorProgram>>& out) {
    mj::Value v;
    if (!loadCache(v)) return false;
    for (const auto& e : v.arr("items")) {
        const std::string c = e.str("concept");
        const mj::Value* p = e.get("program");
        if (!c.empty() && p && p->kind == mj::Value::Object) out.emplace_back(c, programFromJson(*p, c));
    }
    return true;
}

bool saveAiProgram(const std::string& concept, const InteriorProgram& p, std::string* err) {
    mj::Value v;
    loadCache(v);
    mj::Value items = mj::Value::array();
    for (const auto& e : v.arr("items"))
        if (e.str("concept") != concept) items.a.push_back(e);
    mj::Value e = mj::Value::object();
    e.set("concept", mj::Value::of(concept));
    e.set("model", mj::Value::of(kModel));
    e.set("program", programToJson(p));
    items.a.push_back(std::move(e));
    if (items.a.size() > 50) items.a.erase(items.a.begin(), items.a.end() - 50);
    v = mj::Value::object();
    v.set("version", mj::Value::of(1.0));
    v.set("items", std::move(items));
    return writeCache(v, err);
}

bool clearAiPrograms(std::string* err) {
    std::error_code ec;
    fs::remove(cachePath(), ec);
    if (ec) { if (err) *err = ec.message(); return false; }
    return true;
}

}  // namespace site

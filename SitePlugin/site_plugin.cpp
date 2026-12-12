// SitePlugin — 상권 분석 플러그인의 첫 조각: 주소로 건물 찾기.
//
//   addr      주소(법정동 + 지번, 예: "풍덕천동 1234-5", "역삼동 산12")를 묻고
//             ① 지금 장면에 SHP 건물이 있으면 그 속성(확장 데이터 "SHP")에서 찾는다
//             ② 없으면 자료 폴더의 건물통합정보 .dbf 를 작업 스레드에서 훑고(shp_search),
//                그 건물 자리를 중심으로 엔진 열기(open "x.shp" x,y 반경)를 부른 뒤 다시 ① 로 찾는다
//             → 찾은 건물을 고르고(선택) 비스듬한 각도로 다가간다. 필지가 여럿이면 번호를 묻는다.
//   addrdata  자료 폴더(건물통합정보 .shp·.dbf·.shx 가 든 곳, 여러 개는 ;)를 정한다
//             — ~/.lotcad/site_plugin.txt 에 남는다.
//
// 엔진은 자리 찾기·열기·선택·확대를 이미 갖고 있고, 플러그인은 "주소 → 자리" 만 더한다.
#include "plugin/lot_plugin_sdk.h"
#include "api/LotCAD_API.h"

#include "shp_search.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
#include <memory>
#include <string>
#include <thread>
#include <vector>

namespace {

    unsigned int g_id = 0;
    constexpr std::size_t kMaxHits = 2000;   // 이보다 많으면 묻는 말을 좁히라고
    constexpr std::size_t kMaxList = 20;     // 번호로 고를 필지 수

    // ── 설정: 자료 폴더 ─────────────────────────────────────────────────────
    std::filesystem::path configPath() {
#ifdef _WIN32
        const char* home = std::getenv("USERPROFILE");
#else
        const char* home = std::getenv("HOME");
#endif
        return std::filesystem::u8path(home ? home : ".") / ".lotcad" / "site_plugin.txt";
    }

    std::vector<std::string> splitDirs(const std::string& s) {
        std::vector<std::string> out;
        std::string cur;
        auto flush = [&] {
            while (!cur.empty() && (cur.back() == ' ' || cur.back() == '"')) cur.pop_back();
            std::size_t b = 0;
            while (b < cur.size() && (cur[b] == ' ' || cur[b] == '"')) ++b;
            cur = cur.substr(b);
            if (!cur.empty() && cur[0] == '~') {
                const char* home = std::getenv("HOME");
                if (home) cur = std::string(home) + cur.substr(1);
            }
            if (!cur.empty()) out.push_back(cur);
            cur.clear();
        };
        for (char c : s) {
            if (c == ';' || c == '\n' || c == '\r') flush();
            else cur += c;
        }
        flush();
        return out;
    }

    std::vector<std::string> loadDirs() {
        std::ifstream in(configPath());
        std::string all, line;
        while (std::getline(in, line)) all += line + "\n";
        if (all.empty())
            if (const char* env = std::getenv("LOTCAD_SHP_DIRS")) all = env;
        return splitDirs(all);
    }

    bool saveDirs(const std::vector<std::string>& dirs) {
        std::error_code ec;
        std::filesystem::create_directories(configPath().parent_path(), ec);
        std::ofstream out(configPath(), std::ios::trunc);
        for (const auto& d : dirs) out << d << "\n";
        return static_cast<bool>(out);
    }

    std::string joinDirs(const std::vector<std::string>& dirs) {
        std::string s;
        for (const auto& d : dirs) { if (!s.empty()) s += ";"; s += d; }
        return s;
    }

    // ── 엔진 도우미 ─────────────────────────────────────────────────────────
    void print(const std::string& s) { CAD_EdPrint(s.c_str()); }

    std::string lastError() {
        char buf[512] = {};
        CAD_GetLastError(buf, sizeof buf);
        return buf;
    }

    std::string inputText(const CAD_EdInputResult* r) {
        std::string s(static_cast<std::size_t>(std::max(0, r->textLength)) + 1, '\0');
        const int32_t n = CAD_EdGetInputText(s.data(), static_cast<uint32_t>(s.size()));
        s.resize(n > 0 ? std::min<std::size_t>(static_cast<std::size_t>(n), s.size() - 1) : 0);
        return s;
    }

    std::vector<uint32_t> allObjectIds() {
        const int32_t n = CAD_GetObjectIds(nullptr, 0);
        std::vector<uint32_t> ids(n > 0 ? static_cast<std::size_t>(n) : 0);
        if (!ids.empty()) {
            const int32_t got = CAD_GetObjectIds(ids.data(), static_cast<uint32_t>(ids.size()));
            ids.resize(got > 0 ? std::min<std::size_t>(static_cast<std::size_t>(got), ids.size()) : 0);
        }
        return ids;
    }

    // CAD_GetXData(id, "SHP") 의 JSON([{"s":"A0"},{"s":"값"},…]) → 칸 이름 → 값
    bool readShpAttrs(uint32_t id, std::map<std::string, std::string>& out, std::string& buf) {
        int32_t n = CAD_GetXData(id, "SHP", nullptr, 0);
        if (n <= 0) return false;
        buf.assign(static_cast<std::size_t>(n) + 1, '\0');
        n = CAD_GetXData(id, "SHP", buf.data(), static_cast<uint32_t>(buf.size()));
        if (n <= 0) return false;
        std::vector<std::string> strs;
        const std::string key = "\"s\":\"";
        for (std::size_t p = buf.find(key); p != std::string::npos; p = buf.find(key, p)) {
            p += key.size();
            std::string v;
            for (; p < buf.size() && buf[p] != '"'; ++p) {
                if (buf[p] != '\\' || p + 1 >= buf.size()) { v += buf[p]; continue; }
                const char e = buf[++p];
                switch (e) {
                    case 'n': v += '\n'; break;
                    case 't': v += '\t'; break;
                    case 'r': v += '\r'; break;
                    case 'u': p += 4; break;   // 제어 글자뿐(엔진은 UTF-8 을 그대로 쓴다) — 버림
                    default: v += e; break;
                }
            }
            strs.push_back(std::move(v));
        }
        out.clear();
        for (std::size_t k = 0; k + 1 < strs.size(); k += 2) out[strs[k]] = strs[k + 1];
        return !out.empty();
    }

    // ── 고를 것 ─────────────────────────────────────────────────────────────
    struct Choice {
        std::string label;
        std::string pnu;
        std::vector<uint32_t> sceneIds;   // 장면에 이미 있으면
        site::ShpFile file;               // 없으면 이 파일의
        double box[4] = {0, 0, 0, 0};     //   이 상자 둘레를 연다
    };
    std::vector<Choice> g_choices;

    std::string labelOf(const std::string& dong, const std::string& jibun, const std::string& name,
                        const std::string& usage, std::size_t count) {
        std::string s = dong + " " + jibun;
        if (!name.empty()) s += " · " + name;
        if (!usage.empty()) s += " · " + usage;
        if (count > 1) s += " (건물 " + std::to_string(count) + "동)";
        return s;
    }

    bool matches(const site::AddressQuery& q, const std::map<std::string, std::string>& a) {
        auto get = [&](const char* k) { auto it = a.find(k); return it == a.end() ? std::string() : it->second; };
        const std::string dong = get("A4");
        if (!q.jibun.empty()) {
            if (get("A5") != q.jibun) return false;
            if ((get("A6") == "2") != q.san) return false;
            for (const auto& n : q.names) if (dong.find(n) == std::string::npos) return false;
            return true;
        }
        const std::string name = get("A24"), block = get("A25");
        for (const auto& n : q.names)
            if (dong.find(n) == std::string::npos && name.find(n) == std::string::npos && block.find(n) == std::string::npos)
                return false;
        return !q.names.empty();
    }

    // 지금 장면에서 — 필지(PNU)마다 하나
    std::vector<Choice> findInScene(const site::AddressQuery& q) {
        std::vector<Choice> out;
        std::map<std::string, std::size_t> at;
        std::map<std::string, std::string> attrs;
        std::string buf;
        for (uint32_t id : allObjectIds()) {
            if (!readShpAttrs(id, attrs, buf) || !matches(q, attrs)) continue;
            const std::string pnu = attrs["A2"];
            auto it = at.find(pnu);
            if (it == at.end()) {
                it = at.emplace(pnu, out.size()).first;
                Choice c;
                c.pnu = pnu;
                std::string jibun = attrs["A5"];
                if (attrs["A6"] == "2") jibun = "\xEC\x82\xB0" + jibun;   // 산
                c.label = labelOf(attrs["A4"], jibun, attrs["A24"], attrs["A9"], 0);
                out.push_back(std::move(c));
            }
            out[it->second].sceneIds.push_back(id);
        }
        for (auto& c : out)
            if (c.sceneIds.size() > 1) c.label += " (건물 " + std::to_string(c.sceneIds.size()) + "동)";
        return out;
    }

    std::vector<uint32_t> sceneIdsOfPnu(const std::string& pnu) {
        std::vector<uint32_t> ids;
        std::map<std::string, std::string> attrs;
        std::string buf;
        for (uint32_t id : allObjectIds())
            if (readShpAttrs(id, attrs, buf) && attrs["A2"] == pnu) ids.push_back(id);
        return ids;
    }

    // 고르고 비스듬히 다가가기. 열기가 걸어 둔 "전체 보기" 뒤에 들어가므로 이쪽이 이긴다(엔진 명령 큐는 차례대로).
    void selectAndFocus(const std::vector<uint32_t>& ids, const std::string& label) {
        if (CAD_SetSelection(ids.data(), static_cast<uint32_t>(ids.size()), CAD_SELECT_REPLACE) != CAD_OK) {
            print("[주소] 고르기 실패: " + lastError());
            return;
        }
        CAD_SetView(CAD_VIEW_ISOMETRIC);
        CAD_FocusSelected();
        print("[주소] " + label);
        CAD_ShowMessage(label.c_str(), 5.0);
    }

    // 파일에서 찾은 필지 — 그 둘레를 열고 장면에서 다시 찾는다
    void openChoice(const Choice& c) {
        if (!c.sceneIds.empty()) { selectAndFocus(c.sceneIds, c.label); return; }
        const double cx = 0.5 * (c.box[0] + c.box[2]), cy = 0.5 * (c.box[1] + c.box[3]);
        const double half = 0.5 * std::hypot(c.box[2] - c.box[0], c.box[3] - c.box[1]);
        const double radius = std::max(150.0, std::ceil(half + 100.0));   // 둘레 100~150 m 를 함께
        char cmd[2048];
        std::snprintf(cmd, sizeof cmd, "open \"%s\" %.2f,%.2f %.0f", c.file.shp.c_str(), cx, cy, radius);
        print(std::string("[주소] 여는 중: ") + std::filesystem::u8path(c.file.shp).filename().u8string() +
              " 반경 " + std::to_string(static_cast<int>(radius)) + " m");
        if (CAD_ExecuteCommand(cmd) != CAD_OK) {
            print("[주소] 열기 실패: " + lastError());
            return;
        }
        const auto ids = sceneIdsOfPnu(c.pnu);
        if (ids.empty()) {
            print("[주소] 열었지만 그 필지(PNU " + c.pnu + ")의 건물을 장면에서 못 찾았습니다");
            return;
        }
        selectAndFocus(ids, c.label);
    }

    void gotChoiceNumber(const CAD_EdInputResult* r, void*) {
        if (r->status == CAD_ED_RESULT_CANCEL) { g_choices.clear(); return; }
        const int k = static_cast<int>(r->value);   // 빈 Enter = 기본 1
        if (k < 1 || k > static_cast<int>(g_choices.size())) {
            print("[주소] 1~" + std::to_string(g_choices.size()) + " 중에서 고르세요");
            g_choices.clear();
            return;
        }
        const Choice c = g_choices[static_cast<std::size_t>(k - 1)];
        g_choices.clear();
        openChoice(c);
    }

    void offerChoices(std::vector<Choice> choices, bool more) {
        if (choices.size() == 1) { openChoice(choices[0]); return; }
        if (choices.size() > kMaxList) { choices.resize(kMaxList); more = true; }
        g_choices = std::move(choices);
        std::string list = "[주소] 필지 " + std::to_string(g_choices.size()) + (more ? "개 이상" : "개") + ":";
        for (std::size_t i = 0; i < g_choices.size(); ++i) list += "\n  " + std::to_string(i + 1) + ") " + g_choices[i].label;
        if (more) list += "\n  … 더 있습니다 — 시·구·동을 더 적으면 좁혀집니다";
        print(list);
        CAD_EdInputOptions o = {};
        o.size = sizeof o;
        o.flags = CAD_ED_NO_ZERO | CAD_ED_NO_NEGATIVE;
        o.hasDefault = true;
        o.defaultValue = 1;
        o.onDone = &gotChoiceNumber;
        const std::string prompt = "번호 (1-" + std::to_string(g_choices.size()) + ") <1>:";
        if (CAD_EdGetInteger(prompt.c_str(), &o) != CAD_OK) print("[주소] 번호를 물을 수 없습니다: " + lastError());
    }

    // ── 작업 스레드 ─────────────────────────────────────────────────────────
    std::thread g_worker;
    std::atomic<bool> g_busy{false}, g_cancel{false};

    struct Pending {
        std::vector<site::ShpFile> files;
        site::SearchResult result;
        std::string boundsError;
    };

    // 엔진 스레드(CAD_Post) — 훑은 결과를 고를 것으로
    void onSearchDone(void* user) {
        std::unique_ptr<Pending> p(static_cast<Pending*>(user));
        if (g_worker.joinable()) g_worker.join();
        g_busy = false;
        const auto& r = p->result;
        char t[64];
        std::snprintf(t, sizeof t, "%.1f초", r.seconds);
        if (!r.error.empty()) print("[주소] " + r.error);
        if (r.hits.empty()) {
            print(std::string("[주소] 못 찾았습니다 (") + t + ") — 법정동 이름과 지번을 확인하세요. 도로명 주소는 아직 못 씁니다");
            CAD_ShowMessage("주소: 못 찾았습니다", 4.0);
            return;
        }
        if (!p->boundsError.empty()) print("[주소] 자리 읽기: " + p->boundsError);
        std::vector<Choice> choices;
        for (const auto& parcel : site::groupByParcel(r.hits)) {
            Choice c;
            c.pnu = parcel.pnu;
            c.file = p->files[parcel.file];
            const auto& first = r.hits[parcel.hits.front()];
            std::string name = first.name;
            for (std::size_t i : parcel.hits) if (name.empty()) name = r.hits[i].name;
            c.label = labelOf(parcel.dong, parcel.jibun, name, first.usage, parcel.hits.size());
            c.box[0] = c.box[1] = 1e300;
            c.box[2] = c.box[3] = -1e300;
            for (std::size_t i : parcel.hits) {
                const auto& h = r.hits[i];
                if (h.maxX < h.minX) continue;
                c.box[0] = std::min(c.box[0], h.minX); c.box[1] = std::min(c.box[1], h.minY);
                c.box[2] = std::max(c.box[2], h.maxX); c.box[3] = std::max(c.box[3], h.maxY);
            }
            if (c.box[2] < c.box[0]) continue;   // 자리를 못 읽음
            choices.push_back(std::move(c));
        }
        print("[주소] 건물 " + std::to_string(r.hits.size()) + (r.truncated ? "동 이상" : "동") + " · " + t);
        if (choices.empty()) { print("[주소] 찾은 건물의 자리를 못 읽었습니다"); return; }
        offerChoices(std::move(choices), r.truncated);
    }

    void startFileSearch(const site::AddressQuery& q) {
        const auto dirs = loadDirs();
        auto files = site::findShpFiles(dirs);
        if (files.empty()) {
            print(dirs.empty() ? "[주소] 자료 폴더가 없습니다 — addrdata 로 건물통합정보(AL_D010) 폴더를 정하세요"
                               : "[주소] 자료 폴더에 .shp·.dbf·.shx 묶음이 없습니다: " + joinDirs(dirs));
            return;
        }
        if (g_worker.joinable()) g_worker.join();
        g_busy = true;
        g_cancel = false;
        print("[주소] 파일 " + std::to_string(files.size()) + "개에서 찾는 중…");
        CAD_ShowMessage("주소 찾는 중…", 2.0);
        g_worker = std::thread([q, files = std::move(files)]() mutable {
            auto p = std::make_unique<Pending>();
            p->files = std::move(files);
            p->result = site::searchBuildings(p->files, q, kMaxHits, &g_cancel);
            if (!g_cancel) site::fillBounds(p->files, p->result.hits, &p->boundsError);
            if (g_cancel) { g_busy = false; return; }   // 내려가는 중 — 알리지 않는다
            // 맡긴 뒤 다음 틱 전에 플러그인이 내려가도 엔진이 이 dylib 주소의 함수를 대기열에서 버린다
            // (엔진 1721e954, 12/12 hp — 그 전 엔진에선 사라진 코드를 부를 수 있었다)
            if (CAD_Post(&onSearchDone, p.get()) == CAD_OK) p.release();
            else g_busy = false;
        });
    }

    // ── 명령 ────────────────────────────────────────────────────────────────
    void gotAddress(const CAD_EdInputResult* r, void*) {
        if (r->status == CAD_ED_RESULT_CANCEL) return;
        const std::string text = inputText(r);
        const site::AddressQuery q = site::parseAddressQuery(text);
        if (q.names.empty()) { print("[주소] 법정동 이름을 함께 적으세요 (예: 풍덕천동 1234-5)"); return; }
        auto inScene = findInScene(q);
        if (!inScene.empty()) { offerChoices(std::move(inScene), false); return; }
        startFileSearch(q);
    }

    void onAddr(void*) {
        if (g_busy) { print("[주소] 앞의 찾기가 아직 끝나지 않았습니다"); return; }
        CAD_EdInputOptions o = {};
        o.size = sizeof o;
        o.flags = CAD_ED_ALLOW_SPACES;
        o.onDone = &gotAddress;
        if (CAD_EdGetString("주소 (법정동 지번 — 예: 풍덕천동 1234-5):", &o) != CAD_OK)
            print("[주소] 물을 수 없습니다: " + lastError());
    }

    std::string g_dirsDefault;   // 묻는 동안 기본 글이 살아 있게

    void gotDirs(const CAD_EdInputResult* r, void*) {
        if (r->status == CAD_ED_RESULT_CANCEL) return;
        const std::string text = inputText(r);
        if (r->status == CAD_ED_RESULT_NONE || text.empty() || text == g_dirsDefault) {
            print("[주소] 자료 폴더 그대로: " + (g_dirsDefault.empty() ? std::string("(없음)") : g_dirsDefault));
            return;
        }
        const auto dirs = splitDirs(text);
        if (!saveDirs(dirs)) { print("[주소] 설정을 못 썼습니다: " + configPath().u8string()); return; }
        const auto files = site::findShpFiles(dirs);
        print("[주소] 자료 폴더 " + std::to_string(dirs.size()) + "곳 · .shp " + std::to_string(files.size()) + "개");
        for (const auto& f : files) print("  " + f.shp);
    }

    void onAddrData(void*) {
        g_dirsDefault = joinDirs(loadDirs());
        CAD_EdInputOptions o = {};
        o.size = sizeof o;
        o.flags = CAD_ED_ALLOW_SPACES;
        o.defaultText = g_dirsDefault.c_str();
        o.onDone = &gotDirs;
        const std::string prompt = "건물통합정보 폴더 (여러 개는 ;) <" + (g_dirsDefault.empty() ? std::string("없음") : g_dirsDefault) + ">:";
        if (CAD_EdGetString(prompt.c_str(), &o) != CAD_OK) print("[주소] 물을 수 없습니다: " + lastError());
    }

}  // namespace

extern "C" {

LOT_PLUGIN_ABI_EXPORT unsigned int CAD_PluginAbiVersion(void) {
    return LOT_PLUGIN_ABI_VERSION;
}

LOT_PLUGIN_ABI_EXPORT bool CAD_PluginLoad(unsigned int pluginId) {
    g_id = pluginId;
    if (CAD_RegisterCommand("addr",     "주소 찾기",      &onAddr,     nullptr, g_id) != CAD_OK) return false;
    if (CAD_RegisterCommand("addrdata", "주소 자료 폴더", &onAddrData, nullptr, g_id) != CAD_OK) return false;

    CAD_AddUiItem(0, "상권", "주소 찾기",      "addr",     "", g_id, nullptr);
    CAD_AddUiItem(0, "상권", "주소 자료 폴더", "addrdata", "", g_id, nullptr);
    CAD_AddUiItem(3, "상권/찾기", "주소", "addr", "", g_id, nullptr);

    std::printf("[SitePlugin] 로드됨 (id=%u) · 자료 폴더 %zu곳\n", g_id, loadDirs().size());
    return true;
}

LOT_PLUGIN_ABI_EXPORT void CAD_PluginUnload(void) {
    g_cancel = true;
    if (g_worker.joinable()) g_worker.join();
    g_choices.clear();
    std::printf("[SitePlugin] 언로드됨\n");
}

}  // extern "C"

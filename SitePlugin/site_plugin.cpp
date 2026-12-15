// SitePlugin — 상권 분석 플러그인의 첫 조각: 주소로 건물 찾기.
//
//   addr      주소(법정동 + 지번, 예: "풍덕천동 1234-5", "역삼동 산12")를 묻고 — 층·컨셉도 함께 적을 수 있다
//             ("역삼동 737 3층", 매물식 "2/15층"·"중/15층", 층 뒤의 말 = 컨셉 → 그 층 표시 또는 바로 배치)
//             ① 지금 장면에 SHP 건물이 있으면 그 속성(확장 데이터 "SHP")에서 찾는다
//             ② 없으면 자료 폴더의 건물통합정보 .dbf 를 작업 스레드에서 훑고(shp_search),
//                그 건물 자리를 중심으로 엔진 열기(open "x.shp" x,y 반경)를 부른 뒤 다시 ① 로 찾는다
//             → 찾은 건물을 고르고(선택) 비스듬한 각도로 다가간다. 필지가 여럿이면 번호를 묻는다.
//   around    고른 건물 둘레 반경(기본 500 m) 안 건물을 용도별로 세고, 이름 있는 업무시설(공공·기업)을 고객 후보로
//             연면적 순 목록 → 번호로 고르면 후보지 A·B·C 딱지(type site)로 그 건물에 붙인다(.lot 에 남음).
//             추정 인원 = 연면적 ÷ 15 m²(가정). 장면에 보이는 고객 건물은 강조(보기 상태 — 저장 안 됨).
//   sites · siterm · sitereport  후보지 목록(모든 탭 공통 ~/.lotcad/site_candidates.json) · 빼기 · 비교 보고서 PDF(만든 뒤 기본 앱으로 연다)
//   siteoutline  배치 외곽선 고치기 — 하늘색 외곽선을 그립으로 끌고 선택을 풀면 그 모양으로 다시 배치(R = 원래 윤곽)
//                배치 객체 더블클릭 = 외곽선 고치기 · 우클릭 메뉴 = 고치기·점 넣기(siteptadd)·점 빼기(siteptdel)·원래대로(엔진 요청 #5 뒤)
//   sitego    후보지로 가기 — "A" = 그 건물로 가서 그 층 배치를 보이고 패널 ⑤ 에 자세히, "A 3" = 3층으로 바꿔 다시 배치·분석
//             (패널 ⑤: 순위 줄을 누르면 같은 일 + 보고서 한 장처럼 자세히 · 층 단추 · 고객 체크(끄면 셈에서 뺌) · 목록에서 빼기)
//             (패널 위 탭 ①찾기·④할 가게·⑤후보지 비교 — ⑤ 줄마다 '비교' 체크: 체크한 곳끼리 요인별로 나란히(★ 가장 좋음),
//              보고서도 그곳만 · 체크는 목록 파일 compare 에 남음 · 장면에서 후보지 건물·배치를 누르면 ⑤ 가 그 후보지를 고름)
//             ('누르면 이동' 체크 — 켜면 이름을 누를 때 시점도 그 건물로, 끄면 패널만 · 설정 moveOnPick)
//             (고른 후보지 '인테리어 — 이 후보지만': 홀 가구 수·띄움·방 수·라운지·분위기(바닥·벽 색) → 목록 파일 custom, 그 후보지만 다시 배치
//              · '그 공간만 보기' — 그 층 배치만 남기고 장면의 나머지를 숨김(탭마다 기억, 끄면 되살림)
//              · 상세 맨 위 미니뷰(엔진 view 줄) — 이 탭에 놓인 그 층 배치만(글·치수·표시선 빼고) 따로 그림. 끌면 돌리기,
//                가구를 끌면 옮김(바닥판·벽·외곽선을 끌면 되돌림), ⤢ 로 크게)
//             ('후보지 지도' 단추 — 모든 후보지를 한 탭에: 반경 원·핀·순위·둘레 건물·고객 건물·1위에서 거리·축척. 둘레 건물은 한 자료 파일 ·
//              3 km 안이면 엔진 open 으로 실제 모양·높이·용도 색 그대로(강남역 열 때처럼), 아니면 상자. 핀·건물을 누르면 ⑤ 가 그 후보지,
//              누르면 이동이 켜져 있으면 그 건물 탭으로 — 이미 열린 탭이 있으면 새로 안 열고 그 탭으로)
//   건물 자료에 없는 주소(새 건물): 상가정보에서 그 주소 가게들의 자리를 찾아 가상 상자(전용면적 크기, 주소 뒤 "85㎡"·"30평")를 세우고 후보지로 쓴다
//             (점수 = 표적 고객 35 · 가까움 20 · 규모 15 → 100점, 경쟁·영업은 상가정보가 없어 뺌 — site_report)
//   interior · interiorclear  고른 건물의 몇 층에 인테리어 컨셉대로 가구를 놓는다(가상 — interior_layout) · 지운다
//   siteai    Claude 연동 — 할 가게 글을 Claude API(claude-opus-5-5)로 업종 설정표로 읽는다(claude_ai). 키: 클립보드에서 · 지우기 · 끄기·켜기.
//             키가 없거나 꺼졌거나 실패하면 낱말 표(interior_layout)로. 보내는 것은 가게 글 한 줄뿐.
//   sitepanel 오른쪽 "상권" 패널(위 일을 한 화면에서) 다시 열기
//   대기업: around 가 건물 이름으로 그룹(삼성·SK·LG …)을 알아본다(bigcorp.h) — 고객 구분 "대기업", 후보지 bigCorps
//   addrdata  자료 폴더(건물통합정보 .shp·.dbf·.shx 가 든 곳, 여러 개는 ;)를 정한다
//             — ~/.lotcad/site_plugin.txt 에 남는다(안 정하면 ~/LotCAD_GIS). 있는 시도도 알린다.
//   어느 지역이든(regions): 다운로드 폴더의 AL_D010_<시도>_<날짜>.zip 을 로드 때·못 찾았을 때 자료 폴더에 풀고,
//             주소의 시도·시군 이름으로 그 시도 파일만 훑으며, 없는 시도면 어느 파일이 필요한지 알린다.
//
// 엔진은 자리 찾기·열기·선택·확대를 이미 갖고 있고, 플러그인은 "주소 → 자리" 만 더한다.
#include "plugin/lot_plugin_sdk.h"
#include "api/LotCAD_API.h"

#include "claude_ai.h"
#include "customers.h"
#include "data_packs.h"
#include "geo_tiles.h"
#include "ground.h"
#include "access.h"
#include "region_centers.h"
#include "bigsites.h"
#include "interior_layout.h"
#include "mini_json.h"
#include "regions.h"
#include "roads.h"
#include "shops.h"
#include "shp_search.h"
#include "site_report.h"

#include <tuple>
#include <algorithm>
#include <atomic>
#include <chrono>
#ifndef _WIN32
#include <dlfcn.h>
#endif
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <deque>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <array>
#include <set>
#include <string>
#include <thread>
#include <vector>

#ifdef _WIN32
#include <windows.h>
#include <shellapi.h>
#pragma comment(lib, "shell32.lib")
#else
#include <spawn.h>
#include <sys/wait.h>
extern char** environ;
#endif

namespace {

    unsigned int g_id = 0;
    constexpr std::size_t kMaxHits = 2000;   // 이보다 많으면 묻는 말을 좁히라고
    constexpr std::size_t kMaxList = 20;     // 번호로 고를 필지 수
    constexpr double kOpenRadiusM = 500.0;   // addr 가 여는 반경(도심 1~3천 동)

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
        if (site::geo::enabled()) return {site::geo::builtFolder()};   // 칸 방식 — 받은 칸으로 엮은 파일만(지금 자료 폴더는 안 봄)
        if (const char* only = std::getenv("LOTCAD_SITE_DATA_DIR"); only && *only) return splitDirs(only);   // 시험·이동식 — 이것만
        std::ifstream in(configPath());
        std::string all, line;
        while (std::getline(in, line)) all += line + "\n";
        if (all.empty())
            if (const char* env = std::getenv("LOTCAD_SHP_DIRS")) all = env;
        auto dirs = splitDirs(all);
        if (dirs.empty()) {   // 안 정했으면 ~/LotCAD_GIS (zip 을 풀 자리이기도)
#ifdef _WIN32
            const char* home = std::getenv("USERPROFILE");
#else
            const char* home = std::getenv("HOME");
#endif
            if (home) dirs.push_back((std::filesystem::u8path(home) / "LotCAD_GIS").u8string());
        }
        return dirs;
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
    // 명령줄 기록 + 엔진 로그(표준 출력 — 명령줄 창이 300줄이라 긴 목록은 로그에서도 본다)
    void refreshPanel();   // 아래 패널 — 알림 줄이 바뀔 때마다 다시 그린다
    void syncCompare(const std::vector<mj::Value>& cands, const std::vector<site::Ranked>& ranked);
    void setCompareFlags(const std::function<bool(const std::string&, bool, bool)>& want);
    std::vector<std::size_t> comparedIndices(const std::vector<mj::Value>& cands, const std::vector<site::Ranked>& ranked);
    bool g_keepView = false;      // 패널에서 후보지 인테리어를 고쳐 다시 놓을 땐 시점을 그대로
    void applySolo(bool focus);   // "그 공간만 보기" — 고른 후보지 배치만 남기고 숨김(꺼져 있으면 숨긴 것을 되살리기만)
    mj::Value customOfA1(const std::string& a1);
    bool g_editFirstFit = false;   // 인테리어 편집 탭을 막 열었다 — 첫 배치만 위에서 맞춘다
    bool zoomToBounds(CAD_GeVec3 lo, CAD_GeVec3 hi, double margin);
    void syncLayoutOnTabChange();   // 이 탭에 놓인 후보지 배치가 지금 설정·할 가게와 다르면 다시 배치
    void relayNext(void*);
    std::string layoutPrint(const std::string& a1, const std::string& concept);   // 배치 지문 — 탭마다 놓인 배치가 지금 설정과 같은가
    bool editEnvTag(uint32_t id, mj::Value& t);   // 인테리어 편집 탭의 외벽(건물 대신)
    void applyCut(bool focus);    // "위층 잘라 보기" — 고른 후보지 그 층 천장 위를 엔진 실시간 단면으로 잘라 냄(꺼져 있으면 단면을 끄기만)
    std::string g_status;  // 패널 맨 위 알림(마지막 출력의 첫 줄)

    void print(const std::string& s) {
        CAD_EdPrint(s.c_str());
        std::printf("[SitePlugin] %s\n", s.c_str());
        std::fflush(stdout);
        if (s.rfind("  ", 0) == 0) return;   // 들여 쓴 덧붙임 줄은 알림으로 안 올린다
        g_status = s.substr(0, s.find('\n'));
        refreshPanel();
    }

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
    // 주소와 함께 적은 층(·컨셉) — 건물을 고른 뒤 그 층으로(아래 층 배치 쪽 goToFloor)
    struct PendingFloor { int floor = 0; bool basement = false; int total = 0; std::string word, concept; } g_pendingFloor;
    void goToFloor(const PendingFloor& pf);

    void selectAndFocus(const std::vector<uint32_t>& ids, const std::string& label) {
        if (CAD_SetSelection(ids.data(), static_cast<uint32_t>(ids.size()), CAD_SELECT_REPLACE) != CAD_OK) {
            print("[주소] 고르기 실패: " + lastError());
            return;
        }
        CAD_SetView(CAD_VIEW_ISOMETRIC);
        CAD_FocusSelected();
        print("[주소] " + label);
        CAD_ShowMessage(label.c_str(), 5.0);
        const PendingFloor pf = g_pendingFloor;
        g_pendingFloor = PendingFloor{};
        if (pf.floor > 0 || !pf.word.empty()) goToFloor(pf);
    }

    // 건물 용도 색 — 웹판(WebGPU_CMake src/app/lot_app_shp.cpp shp_build::useColor)과 같은 표: 용도 이름에 든 낱말로 고르고 없으면 회색
    // (12/15 사용자 "색상이 webgpu가 이쁨" → hp 제안 · 사용자 "넵"). 엔진은 이름 해시 12색이라, 열고 나서 용도 도면층 색을 이 표로 바꾼다
    bool webUsageRgb(const std::string& use, site::Rgb3& out) {
        struct Pair { const char* word; site::Rgb3 c; };
        static const Pair kColors[] = {
            {"단독", {0.93, 0.80, 0.55}}, {"공동", {0.95, 0.65, 0.40}}, {"제1종근린", {0.55, 0.80, 0.95}},
            {"제2종근린", {0.45, 0.70, 0.95}}, {"업무", {0.40, 0.55, 0.95}}, {"판매", {0.95, 0.50, 0.65}},
            {"숙박", {0.80, 0.55, 0.90}}, {"교육", {0.55, 0.90, 0.55}}, {"의료", {0.95, 0.45, 0.45}},
            {"공장", {0.70, 0.70, 0.55}}, {"창고", {0.65, 0.60, 0.50}}, {"종교", {0.90, 0.85, 0.45}},
            {"문화", {0.95, 0.75, 0.85}}, {"운동", {0.50, 0.85, 0.80}}, {"노유자", {0.75, 0.90, 0.60}},
            {"자동차", {0.60, 0.65, 0.70}}, {"공공", {0.55, 0.75, 0.70}}, {"위험물", {0.95, 0.35, 0.25}},
        };
        for (const Pair& pr : kColors) if (use.find(pr.word) != std::string::npos) { out = pr.c; return true; }
        out = {0.78, 0.78, 0.80};
        return false;
    }
    // 엔진이 SHP 건물을 열며 만든 용도 도면층(이름 = A9 용도, 용도 없으면 파일 이름) — 색을 위 표로. 용도처럼 보이는 이름만(…시설·…주택·표 낱말·파일 이름)
    void paintUsageLayers(const std::string& shpPath) {
        const std::string stem = std::filesystem::u8path(shpPath).stem().u8string();
        std::vector<uint32_t> ids(512);
        const int32_t n = CAD_GetLayerIds(ids.data(), static_cast<uint32_t>(ids.size()));
        auto ends = [](const std::string& a, const std::string& b) { return a.size() >= b.size() && a.compare(a.size() - b.size(), b.size(), b) == 0; };
        for (int32_t i = 0; i < std::min<int32_t>(n, static_cast<int32_t>(ids.size())); ++i) {
            char buf[256] = {0};
            if (CAD_GetLayerName(ids[i], buf, sizeof buf) <= 0) continue;
            const std::string name = buf;
            site::Rgb3 c;
            const bool known = webUsageRgb(name, c);
            if (!known && name != stem && !ends(name, "시설") && !ends(name, "주택") && name != "기타") continue;
            CAD_SetLayerColor(ids[i], CAD_Color{c.r, c.g, c.b});
        }
    }

    // 파일에서 찾은 필지 — 그 둘레를 열고 장면에서 다시 찾는다
    void openChoice(const Choice& c) {
        if (!c.sceneIds.empty()) { selectAndFocus(c.sceneIds, c.label); return; }
        const double cx = 0.5 * (c.box[0] + c.box[2]), cy = 0.5 * (c.box[1] + c.box[3]);
        const double half = 0.5 * std::hypot(c.box[2] - c.box[0], c.box[3] - c.box[1]);
        const double radius = std::max(kOpenRadiusM, std::ceil(half + 100.0));   // 주변 고객까지 보이게(카메라는 그 건물로)
        char cmd[2048];
        std::snprintf(cmd, sizeof cmd, "open \"%s\" %.2f,%.2f %.0f", c.file.shp.c_str(), cx, cy, radius);
        print(std::string("[주소] 여는 중: ") + std::filesystem::u8path(c.file.shp).filename().u8string() +
              " 반경 " + std::to_string(static_cast<int>(radius)) + " m");
        if (CAD_ExecuteCommand(cmd) != CAD_OK) {
            print("[주소] 열기 실패: " + lastError());
            return;
        }
        paintUsageLayers(c.file.shp);
        const auto ids = sceneIdsOfPnu(c.pnu);
        if (ids.empty()) {
            print("[주소] 열었지만 그 필지(PNU " + c.pnu + ")의 건물을 장면에서 못 찾았습니다");
            return;
        }
        selectAndFocus(ids, c.label);
    }

    void gotChoiceNumber(const CAD_EdInputResult* r, void*) {
        if (r->status == CAD_ED_RESULT_CANCEL) { g_choices.clear(); g_pendingFloor = PendingFloor{}; return; }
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
    // job 은 작업 스레드에서 돌고, 돌려준 Finish 는 엔진 스레드(CAD_Post)에서 돈다 — 장면 함수는 Finish 안에서만.
    using Finish = std::function<void()>;
    std::thread g_worker;
    std::atomic<bool> g_busy{false}, g_cancel{false};

    void runFinish(void* user) {
        std::unique_ptr<Finish> f(static_cast<Finish*>(user));
        if (g_worker.joinable()) g_worker.join();
        g_busy = false;
        (*f)();
    }

    void runInBackground(std::function<Finish()> job) {
        if (g_worker.joinable()) g_worker.join();
        g_busy = true;
        g_cancel = false;
        g_worker = std::thread([job = std::move(job)]() {
            Finish fin = job();
            if (g_cancel) { g_busy = false; return; }   // 내려가는 중 — 알리지 않는다
            // 맡긴 뒤 다음 틱 전에 플러그인이 내려가도 엔진이 이 dylib 주소의 함수를 대기열에서 버린다
            // (엔진 1721e954, 12/12 hp — 그 전 엔진에선 사라진 코드를 부를 수 있었다)
            auto* f = new Finish(std::move(fin));
            if (CAD_Post(&runFinish, f) != CAD_OK) { delete f; g_busy = false; }
        });
    }

    // ── 시도별 자료(regions) ────────────────────────────────────────────────
    std::string g_dataSummary;     // 패널에 보이는 "서울 · 경기"
    bool g_importing = false;      // zip 푸는 중

    site::DataIndex dataIndex() {
        auto idx = site::indexData(site::findShpFiles(loadDirs()));
        g_dataSummary = idx.summary();
        return idx;
    }

    std::string busyText() { return g_importing ? "새 지역 자료를 푸는 중입니다 — 끝나면 다시 하세요" : "앞의 일이 아직 끝나지 않았습니다"; }

    // ── 격자 칸 자료(geo_tiles) — 숨김 설정: LOTCAD_SITE_TILES(칸 자료 주소 · 폴더) 또는 ~/.lotcad/site_tiles.txt 첫 줄 ─────
    // 켜져 있으면 지금 자료 묶음 대신 필요한 시군구 칸만 그때그때 받아 같은 모양 파일로 엮어 쓴다(12/15 사용자 "격자로 해서 그때그때" ·
    // "부분적으로 된다 이럼 안됨" — 모든 기능이 칸만으로 되는 게 확인될 때까지 기본은 끔). 기능마다 필요한 둘레를 먼저 엮고,
    // 못 받으면(인터넷 없음 · 미리 받지 않은 지역) 반쪽 결과 없이 멈추고 알린다
    void configureTiles() {
        std::string src, dir;
        if (const char* e = std::getenv("LOTCAD_SITE_TILES"); e && *e) src = e;
        else {
            std::ifstream in(configPath().parent_path() / "site_tiles.txt");
            std::getline(in, src);
            std::getline(in, dir);
        }
        if (const char* e = std::getenv("LOTCAD_SITE_TILES_DIR"); e && *e) dir = e;
        auto trim = [](std::string& t) {
            while (!t.empty() && (t.back() == ' ' || t.back() == '\r' || t.back() == '"')) t.pop_back();
            while (!t.empty() && (t.front() == ' ' || t.front() == '"')) t.erase(t.begin());
            if (!t.empty() && t[0] == '~') if (const char* h = std::getenv("HOME")) t = h + t.substr(1);
        };
        trim(src);
        trim(dir);
        if (src.empty()) { site::geo::configure("", ""); return; }
        if (dir.empty()) {
#ifdef _WIN32
            const char* home = std::getenv("USERPROFILE");
#else
            const char* home = std::getenv("HOME");
#endif
            dir = (std::filesystem::u8path(home ? home : ".") / "LotCAD_GIS" / std::filesystem::u8path("칸")).u8string();
        }
        site::geo::configure(src, dir);
    }

    int g_tilesGen = -1;
    // 엮은 파일이 바뀌었으면 색인·인구를 다시(엔진 스레드)
    void syncTiles() {
        if (!site::geo::enabled()) return;
        const int g = site::geo::generation();
        if (g == g_tilesGen) return;
        g_tilesGen = g;
        dataIndex();
        site::setPopulationFolders({});
        site::setPopulationFolders(loadDirs());
    }

    std::mutex g_tileMsgMu;
    std::string g_tileMsg;
    std::atomic<bool> g_tileWorking{false};
    bool g_tilePosted = false, g_tilesJustReady = false;
    void tileProg(const std::string& s) {   // 작업 스레드
        std::printf("[SitePlugin] 칸 자료: %s\n", s.c_str());
        std::lock_guard<std::mutex> lk(g_tileMsgMu);
        g_tileMsg = s;
    }
    std::chrono::steady_clock::time_point g_tilePainted;
    void tilesTick(void*) {   // 받는 동안 패널 진행바를 0.4 초마다 다시(12/15 사용자 "받을 때는 진행바 뜨게")
        g_tilePosted = false;
        if (g_cancel || !g_tileWorking) return;
        const auto now = std::chrono::steady_clock::now();
        if (now - g_tilePainted >= std::chrono::milliseconds(400)) { g_tilePainted = now; refreshPanel(); }
        if (CAD_Post(&tilesTick, nullptr) == CAD_OK) g_tilePosted = true;
    }
    std::string tilesOfflineHint() {
        return ". 인터넷 연결을 확인하세요 — 인터넷 없이 쓰려면, 인터넷이 될 때 그 지역을 미리 받아 두세요(패널 ① '이 지역 미리 받기' · sitetiles 명령)";
    }
    // 칸 자료 일 — job 은 작업 스레드. 되면 then(엔진 스레드), 못 되면 알리고 멈춘다
    void tileWork(const std::string& tag, std::function<bool(std::string*)> job, std::function<void()> then) {
        if (g_busy) { print(tag + " " + busyText()); return; }
        print(tag + " 칸 자료를 받는 중… (패널 맨 위 진행바에 얼마나 받았는지)");
        CAD_ShowMessage("칸 자료 받는 중…", 2.0);
        { std::lock_guard<std::mutex> lk(g_tileMsgMu); g_tileMsg.clear(); }
        g_tileWorking = true;
        g_tilePainted = std::chrono::steady_clock::now();
        refreshPanel();
        if (!g_tilePosted && CAD_Post(&tilesTick, nullptr) == CAD_OK) g_tilePosted = true;
        runInBackground([job = std::move(job), then = std::move(then), tag]() -> Finish {
            auto err = std::make_shared<std::string>();
            const bool ok = job(err.get());
            return [ok, err, then, tag] {
                g_tileWorking = false;
                syncTiles();
                if (!ok) {
                    print(tag + " 이 지역 칸 자료가 없습니다: " + (err->empty() ? std::string("알 수 없음") : *err) + tilesOfflineHint());
                    CAD_ShowMessage("칸 자료를 못 받았습니다 — 명령줄을 보세요", 5.0);
                    refreshPanel();
                    return;
                }
                print(tag + " 칸 자료 준비됨 — 있는 시도: " + g_dataSummary);
                g_tilesJustReady = true;
                if (then) then();
                g_tilesJustReady = false;
                refreshPanel();
            };
        });
    }
    // 점들({x, y, 반경 m})의 둘레 시군구가 다 엮여 있으면 true(그대로 계속). 아니면 받으러 가고 false — 끝나면 again 을 다시 부른다
    bool tilesReady(const std::string& tag, const std::vector<std::array<double, 3>>& pts, std::function<void()> again) {
        if (!site::geo::enabled() || pts.empty()) return true;
        if (g_tilesJustReady || site::geo::readyNear(pts)) { syncTiles(); return true; }
        tileWork(tag, [pts](std::string* e) {
            std::set<std::string> codes;
            for (const auto& p : pts)
                for (const auto& c : site::geo::missingNear(p[0], p[1], p[2])) if (c != "population") codes.insert(c);
            return site::geo::ensureSigungu({codes.begin(), codes.end()}, &g_cancel, e, &tileProg);
        }, std::move(again));
        return false;
    }

    std::string needFileText(const std::string& code) {
        if (site::geo::enabled()) return "칸 자료에 " + site::sidoShort(code) + " 건물이 아직 없습니다(지금은 서울·경기)";
        return site::sidoShort(code) + " 자료가 없습니다 — 국가공간정보포털의 GIS건물통합정보 '" + site::sidoFull(code) +
               "' (AL_D010_" + code + "_날짜.zip)를 받아 다운로드 폴더에 두면 다음 찾기 때 자동으로 풉니다";
    }

    // zip 들을 자료 폴더(첫 폴더)에 풀고 then 을 부른다(엔진 스레드)
    void startImport(std::vector<site::ZipFound> zips, std::function<void()> then) {
        if (zips.empty()) { if (then) then(); return; }
        const std::string root = loadDirs().front();
        std::string names;
        for (const auto& z : zips) names += (names.empty() ? "" : " · ") + site::sidoShort(z.code) + "(" + z.date + ")";
        print("[자료] 새 지역 자료를 푸는 중: " + names + " → " + root);
        CAD_ShowMessage(("새 지역 자료 푸는 중: " + names).c_str(), 4.0);
        g_importing = true;
        runInBackground([zips = std::move(zips), root, then = std::move(then)]() -> Finish {
            auto lines = std::make_shared<std::vector<std::string>>();
            for (const auto& z : zips) {
                if (g_cancel) break;
                std::string dir, err;
                if (site::extractZip(z, root, &dir, &err)) lines->push_back("  " + site::sidoShort(z.code) + " → " + dir);
                else lines->push_back("  " + site::sidoShort(z.code) + " 못 풂: " + err + " (" + z.path + ")");
            }
            return [lines, then] {
                g_importing = false;
                const auto idx = dataIndex();
                print("[자료] 다 풀었습니다 — 있는 시도: " + g_dataSummary);
                for (const auto& l : *lines) print(l);
                if (then) then();
                else refreshPanel();
            };
        });
    }

    // ── 지도 자료 묶음 받기(data_packs) ────────────────────────────────────
    // 로드 때 GitHub Releases 의 목록과 견주어 없거나 바뀐 묶음만 받아 자료 폴더(첫 폴더)에 둔다 — 따로 스레드(g_busy 아님).
    // 사용자가 직접 넣은 자료가 있는 종류·시도는 받지 않는다. 받는 동안 패널에 진행바, 다 받으면 색인·인구를 다시 읽는다
    bool g_packsPosted = false;
    std::chrono::steady_clock::time_point g_packsPainted;
    void packsTick(void*) {
        g_packsPosted = false;
        if (g_cancel || !site::packsRunning()) { refreshPanel(); return; }
        const auto now = std::chrono::steady_clock::now();
        if (now - g_packsPainted >= std::chrono::milliseconds(400)) { g_packsPainted = now; refreshPanel(); }
        if (CAD_Post(&packsTick, nullptr) == CAD_OK) g_packsPosted = true;
    }
    void packsDone(void* user) {
        std::unique_ptr<site::PacksResult> r(static_cast<site::PacksResult*>(user));
        if (!r->error.empty()) { std::printf("[SitePlugin] %s — 갖고 있는 자료로 합니다\n", r->error.c_str()); refreshPanel(); return; }
        if (r->changed) {
            dataIndex();
            site::setPopulationFolders({});   // 같은 폴더라도 다시 읽게
            site::setPopulationFolders(loadDirs());
        }
        if (r->got || r->failed) {
            print("[자료] 지도 자료를 받았습니다: " + std::to_string(r->got) + "묶음 · " + std::to_string((r->bytes + 524288) / 1048576) + " MB" +
                  (r->failed ? " · 못 받음 " + std::to_string(r->failed) : std::string()) + " — 있는 시도: " + g_dataSummary);
            for (const auto& l : r->lines) print(l);
            CAD_ShowMessage(r->failed ? "지도 자료 일부를 못 받았습니다 — 명령줄을 보세요" : "지도 자료를 다 받았습니다", 4.0);
        }
        std::printf("[SitePlugin] 자료 묶음: 받음 %d · 그대로 %d · 직접 넣은 자료라 건너뜀 %d · 못 받음 %d\n", r->got, r->upToDate, r->skippedOwn, r->failed);
        refreshPanel();
    }
    void startDataPacks() {
        if (site::geo::enabled()) return;   // 칸 방식 — 묶음은 안 받는다
        const std::string base = site::packsBaseUrl();
        if (base.empty() || site::packsRunning()) return;
        const auto dirs = loadDirs();
        site::startPacks(dirs.front(), dirs, base, [](const site::PacksResult& r) {
            auto* p = new site::PacksResult(r);
            if (CAD_Post(&packsDone, p) != CAD_OK) delete p;
        });
        g_packsPainted = std::chrono::steady_clock::now();
        if (!g_packsPosted && CAD_Post(&packsTick, nullptr) == CAD_OK) g_packsPosted = true;
    }

    // 자료 파일 — 없으면 안내하고 빈 목록
    std::vector<site::ShpFile> dataFiles(const char* tag) {
        auto files = dataIndex().all();
        if (files.empty())
            print(std::string(tag) + " 자료 폴더에 건물통합정보(.shp·.dbf·.shx)가 없습니다: " + joinDirs(loadDirs()) +
                  " — AL_D010_<시도>_날짜.zip 을 다운로드 폴더에 두거나 addrdata 로 폴더를 정하세요");
        return files;
    }

    double g_pendingArea = 0;   // 주소에 적은 전용면적 m²(0 = 안 적음) — 건물 자료에 없는 건물의 가상 상자 크기

    void sayNotFound(const std::string& t, const std::string& where) {
        print("[주소] 못 찾았습니다 (" + t + ", " + where + ") — 법정동 이름과 지번을 확인하세요. 도로명 주소는 아직 못 씁니다");
        if (where.find("전체") != std::string::npos)
            print("  다른 시도라면 시·군 이름을 앞에 붙이세요(예: 해운대구 우동 1234) — 그 시도 자료가 없으면 어느 파일이 필요한지 알려 줍니다");
        CAD_ShowMessage("주소: 못 찾았습니다", 4.0);
        g_pendingFloor = PendingFloor{};
        g_pendingArea = 0;
    }
    // 건물 자료에 없으면 상가정보의 그 주소 가게 자리로(아래 가상 상자)
    void startShopPlaceSearch(const site::AddressQuery& q, const std::vector<std::string>& codes, const std::string& t, const std::string& where);

    // 엔진 스레드 — 훑은 결과를 고를 것으로
    void onSearchDone(const std::vector<site::ShpFile>& files, const site::SearchResult& r, const std::string& boundsError,
                      const std::string& where, const site::AddressQuery& q, const std::vector<std::string>& codes) {
        char t[64];
        std::snprintf(t, sizeof t, "%.1f초", r.seconds);
        if (!r.error.empty()) print("[주소] " + r.error);
        if (r.hits.empty()) { startShopPlaceSearch(q, codes, t, where); return; }
        if (!boundsError.empty()) print("[주소] 자리 읽기: " + boundsError);
        std::vector<Choice> choices;
        for (const auto& parcel : site::groupByParcel(r.hits)) {
            Choice c;
            c.pnu = parcel.pnu;
            c.file = files[parcel.file];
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

    // 주소의 시도·시군 이름으로 훑을 파일을 고른다. 없는 시도면 다운로드 폴더의 zip 을 풀고 다시, 그래도 없으면 필요한 파일을 알린다.
    void startFileSearch(site::AddressQuery q, bool triedImport = false, bool tilesDone = false) {
        if (site::geo::enabled() && !tilesDone) {   // 칸 방식 — 그 주소가 든 시군구를 먼저 엮는다
            std::vector<std::string> rest;
            for (const auto& n : q.names) if (site::sidoOfWord(n).empty()) rest.push_back(n);
            if (rest.empty()) { print("[주소] 시도 말고 동 이름이나 건물 이름도 적으세요 (예: 부산 우동 1234)"); return; }
            const auto sidos = site::regionsOfWords(q.names);
            tileWork("[주소]", [rest, sidos, q](std::string* e) {
                auto codes = site::geo::sigunguOfAddress(rest, q.jibun, q.san, &g_cancel, e, &tileProg);
                if (!sidos.empty())
                    codes.erase(std::remove_if(codes.begin(), codes.end(), [&](const std::string& c) {
                        return std::none_of(sidos.begin(), sidos.end(), [&](const std::string& s) { return c.compare(0, s.size(), s) == 0; });
                    }), codes.end());
                if (codes.empty()) {
                    if (e->empty()) *e = "칸 자료에 그런 주소가 없습니다(지금은 서울·경기) — 법정동 이름과 지번을 확인하세요";
                    return false;
                }
                return site::geo::ensureSigungu(codes, &g_cancel, e, &tileProg);
            }, [q] { startFileSearch(q, true, true); });
            return;
        }
        const auto idx = dataIndex();
        const auto regions = site::regionsOfWords(q.names);
        // 시도 이름 낱말은 뺀다 — 자료(A4)는 "강원특별자치도"인데 "강원도"·"부산시"로 적어도 찾게(시도는 파일로 가린다)
        std::vector<std::string> rest;
        for (const auto& n : q.names) if (site::sidoOfWord(n).empty()) rest.push_back(n);
        if (rest.empty() && q.jibun.empty()) { print("[주소] 시도 말고 동 이름이나 건물 이름도 적으세요 (예: 부산 우동 1234)"); return; }
        if (!rest.empty()) q.names = rest;
        else q.names.clear();
        std::vector<std::string> have, missing;
        for (const auto& c : regions) (idx.has(c) ? have : missing).push_back(c);
        if (!missing.empty() && !triedImport && !site::geo::enabled()) {
            auto zips = site::findNewZips(idx, loadDirs());
            std::vector<site::ZipFound> want;
            for (const auto& z : zips) if (std::find(missing.begin(), missing.end(), z.code) != missing.end()) want.push_back(z);
            if (!want.empty()) {
                startImport(std::move(want), [q] { startFileSearch(q, true); });
                return;
            }
        }
        if (!regions.empty() && have.empty()) {
            for (const auto& c : missing) print("[주소] " + needFileText(c));
            print("  있는 시도: " + g_dataSummary);
            CAD_ShowMessage(("주소: " + site::sidoShort(missing.front()) + " 자료가 없습니다").c_str(), 5.0);
            return;
        }
        for (const auto& c : missing) print("  (" + needFileText(c) + ")");
        if (q.names.empty()) { print("[주소] 동 이름을 함께 적으세요 (예: 우동 1234)"); return; }
        auto files = idx.forRegions(have);
        if (files.empty()) { dataFiles("[주소]"); return; }
        std::string where;
        if (have.empty()) where = "전체 " + g_dataSummary;
        else for (const auto& c : have) where += (where.empty() ? "" : " · ") + site::sidoShort(c);
        print("[주소] " + where + " · 파일 " + std::to_string(files.size()) + "개에서 찾는 중…");
        CAD_ShowMessage("주소 찾는 중…", 2.0);
        runInBackground([q, files = std::move(files), where, have]() -> Finish {
            auto r = std::make_shared<site::SearchResult>(site::searchBuildings(files, q, kMaxHits, &g_cancel));
            auto boundsError = std::make_shared<std::string>();
            if (!g_cancel) site::fillBounds(files, r->hits, boundsError.get());
            return [files, r, boundsError, where, q, have] { onSearchDone(files, *r, *boundsError, where, q, have); };
        });
    }

    // ── 주변 고객(around) ───────────────────────────────────────────────────
    // 고른 건물을 중심으로 반경 안 건물을 모아 용도별로 세고, 이름 있는 업무시설을 고객 후보로 보인다.
    // 고른 고객은 후보지 딱지(owner SitePlugin, type site — .lot 에 남는다)로 그 건물에 붙인다.
    constexpr double kOfficeM2PerPerson = 15.0;   // 가정: 업무시설 연면적 15 m² 에 1명
    constexpr std::size_t kMaxCustomers = 20;
    const char* kOwner = "SitePlugin";
#ifdef CAD_EVENT_OBJECT_DOUBLE_CLICKED
    constexpr uint32_t kEventDoubleClick = CAD_EVENT_OBJECT_DOUBLE_CLICKED;
#else
    constexpr uint32_t kEventDoubleClick = 2048;   // 엔진 51cc8c18(요청 #5) 의 값 — 헤더가 아직 없는 엔진에서도 빌드되게
#endif

    using site::withCommas;

    using site::Customer;   // 구분·추정 인원은 customers.cpp

    struct PanelUi {
        uint32_t item = 0, listener = 0;
        bool drawing = false;
        std::string addr;
        double radius = 500;
        std::string floorText = "1";
        std::string sel, confirmRm;   // ⑤ 고른 후보지 글자 · 빼기를 한 번 누른 후보지(두 번 눌러야 뺀다)
        std::vector<std::string> candOrder;   // ⑤ 후보지 리스트 줄 차례 → 글자(줄을 누르면 번호가 옴)
        std::string tab;              // 위 탭: "find"(①②③) · "store"(④) · "sites"(⑤) — 빈 글이면 후보지가 있으면 sites
        std::set<std::string> cmp;    // ⑤ 비교에 체크한 후보지 글자 — 목록 파일 "compare" 를 syncCompare 가 읽어 둔 것
        std::map<std::string, double> ciLive;   // 끄는 중인 인테리어 슬라이더(ci:…) 값 — 놓으면 목록 파일 custom 에
        bool solo = false;            // 그 공간만 보기
        bool cut = false;             // 위층 잘라 보기
        double cmpAnim = 1.0;         // ⑤ 비교 분석 막대가 차오르는 정도(0 → 1) — 비교를 바꾸면 0 에서 다시
        std::chrono::steady_clock::time_point cmpAnimStart;
        site::Settings settings;   // 가중치 · 표적 비율 · 가입률(~/.lotcad/site_settings.json)
        std::vector<site::IndustryMatch> indChoices;   // ④ 업종 칸에 친 말에 맞는 소분류가 여럿일 때 — 단추로 고른다
        std::string indWord;                           // 그때 친 말
    } g_ui;

    struct AroundState {
        uint32_t anchor = 0;   // 딱지를 붙일 객체
        std::string label;     // 그 건물 주소 · 이름
        double radius = 500;
        std::vector<std::string> centreA1s;   // 중심 건물들 — 고객에서 뺀다
        std::vector<Customer> list;
        // 보고서에 남길 요약
        double officeArea = 0, centre[2] = {0, 0};
        std::size_t buildings = 0;
        std::vector<std::pair<std::string, std::pair<int, double>>> uses;   // 용도 · (동 수, 연면적) 상위
        std::vector<std::pair<std::string, int>> bigCorps;                  // 반경 안 대기업 그룹 · 곳 수
        std::vector<std::pair<std::string, int>> kinds;                     // 구분 · 곳 수
        bool fromPanel = false;   // 패널에서 불렀으면 번호를 묻지 않고 패널 체크로 고른다
        std::vector<bool> picked; // 패널 체크
    } g_around;

    // 고른 객체 중 SHP 건물 — A1 들과 첫 객체
    std::map<std::string, std::vector<uint32_t>> sceneIdsByA1();
    std::string tagText(int32_t (*get)(uint32_t, char*, uint32_t), uint32_t id);
    std::vector<uint32_t> sceneIdsOfKey(const std::string& a1);
    bool vsiteKeyLabel(uint32_t id, uint32_t& marker, std::string& key, std::string& label, int* floors = nullptr);

    bool selectedBuildings(std::vector<std::string>& a1s, uint32_t& anchor, std::string& label) {
        const int32_t n = CAD_GetSelection(nullptr, 0);
        std::vector<uint32_t> ids(n > 0 ? static_cast<std::size_t>(n) : 0);
        if (!ids.empty()) {
            const int32_t got = CAD_GetSelection(ids.data(), static_cast<uint32_t>(ids.size()));
            ids.resize(got > 0 ? std::min<std::size_t>(static_cast<std::size_t>(got), ids.size()) : 0);
        }
        std::map<std::string, std::string> a;
        std::string buf;
        // 층 표시·배치 객체를 골랐으면(주소+층 뒤에는 그것이 골라져 있다) 그 건물로
        {
            std::vector<uint32_t> more;
            for (uint32_t id : ids) {
                if (readShpAttrs(id, a, buf)) continue;
                bool has = false;
                if (CAD_HasPluginTag(id, &has) != CAD_OK || !has) continue;
                if (tagText(&CAD_GetPluginTagOwner, id) != kOwner || tagText(&CAD_GetPluginTagType, id) != "interior") continue;
                mj::Value v;
                if (!mj::parse(tagText(&CAD_GetPluginTagData, id), v)) continue;
                const auto found = sceneIdsOfKey(v.str("a1"));
                more.insert(more.end(), found.begin(), found.end());
            }
            for (uint32_t id : more) if (std::find(ids.begin(), ids.end(), id) == ids.end()) ids.push_back(id);
        }
        anchor = 0;
        bool named = false;
        for (uint32_t id : ids) {
            if (!readShpAttrs(id, a, buf) || a["A1"].empty()) continue;
            a1s.push_back(a["A1"]);
            // 딱지는 이름 있는 동에 — 한 필지에 여러 동이면 이름 없는 부속동이 먼저 올 수 있다(기흥구청사)
            if (!anchor || (!named && !a["A24"].empty())) {
                anchor = id;
                named = !a["A24"].empty();
                std::string jibun = a["A5"];
                if (a["A6"] == "2") jibun = "\xEC\x82\xB0" + jibun;
                label = a["A4"] + " " + jibun + (a["A24"].empty() ? std::string() : " · " + a["A24"]);
                if (a1s.size() > 1) std::swap(a1s.front(), a1s.back());   // 첫 A1 = 딱지 붙는 건물(목록에서 같은 건물 찾기)
            }
        }
        if (!anchor)   // 건물 자료에 없는 건물의 가상 상자
            for (uint32_t id : ids) {
                uint32_t marker = 0;
                std::string key;
                if (vsiteKeyLabel(id, marker, key, label)) { anchor = marker; a1s = {key}; break; }
            }
        return anchor != 0;
    }

    std::string tagText(int32_t (*get)(uint32_t, char*, uint32_t), uint32_t id) {
        const int32_t n = get(id, nullptr, 0);
        if (n <= 0) return {};
        std::string s(static_cast<std::size_t>(n) + 1, '\0');
        const int32_t m = get(id, s.data(), static_cast<uint32_t>(s.size()));
        s.resize(m > 0 ? std::min<std::size_t>(static_cast<std::size_t>(m), s.size() - 1) : 0);
        return s;
    }

    // 이 객체의 후보지 글자(없으면 "")
    std::string siteLetterOf(uint32_t id) {
        bool has = false;
        if (CAD_HasPluginTag(id, &has) != CAD_OK || !has) return {};
        if (tagText(&CAD_GetPluginTagOwner, id) != kOwner || tagText(&CAD_GetPluginTagType, id) != "site") return {};
        const std::string d = tagText(&CAD_GetPluginTagData, id);
        const std::string key = "\"letter\":\"";
        const std::size_t p = d.find(key);
        if (p == std::string::npos) return {};
        const std::size_t e = d.find('"', p + key.size());
        return d.substr(p + key.size(), e == std::string::npos ? std::string::npos : e - p - key.size());
    }

    // 건물(a1)마다 고른 층 — 주소에 적은 층·층 배치가 남기고, 후보지 저장·목록이 가져간다
    struct FloorInfo { int floor = 0, floors = 0; std::string concept, summary; };
    std::map<std::string, FloorInfo> g_siteFloors;

    void attachFloor(mj::Value& v, const std::string& a1) {
        for (const char* k : {"floor", "concept", "interior"}) v.erase(k);   // floors(건물 층수)는 남긴다 — 패널 층 단추
        auto it = g_siteFloors.find(a1);
        if (it == g_siteFloors.end() || it->second.floor <= 0) return;
        v.set("floor", mj::Value::of(static_cast<double>(it->second.floor)));
        v.set("floors", mj::Value::of(static_cast<double>(it->second.floors)));
        if (!it->second.concept.empty()) v.set("concept", mj::Value::of(it->second.concept));
        if (!it->second.summary.empty()) v.set("interior", mj::Value::of(it->second.summary));
    }

    // 이미 후보지인 건물이면 목록(과 그 건물의 딱지)에 층을 바로 반영
    void updateCandidateFloor(const std::string& a1, uint32_t building) {
        std::vector<mj::Value> registry;
        std::string err;
        if (a1.empty() || !site::loadCandidates(registry, &err)) return;
        std::string letters;
        for (auto& c : registry) {
            if (c.str("a1") != a1) continue;
            attachFloor(c, a1);
            letters += c.str("letter");
            if (!siteLetterOf(building).empty()) CAD_SetPluginTag(building, kOwner, "site", mj::dump(c).c_str());
        }
        if (letters.empty()) return;
        if (!site::saveCandidates(registry, &err)) { print("[후보지] " + err); return; }
        auto it = g_siteFloors.find(a1);
        print("  후보지 " + letters + " 에 반영: " + (it == g_siteFloors.end() ? std::string("층 없음") : std::to_string(it->second.floor) + "층"));
    }

    // 다음 글자 — 지금 탭의 딱지와 후보지 목록(모든 탭) 둘 다 피한다
    std::string nextSiteLetter(const std::vector<mj::Value>& registry) {
        std::string used;
        for (uint32_t id : allObjectIds()) used += siteLetterOf(id);
        for (const auto& c : registry) used += c.str("letter");
        for (char c = 'A'; c <= 'Z'; ++c) if (used.find(c) == std::string::npos) return std::string(1, c);
        return "Z";
    }

    // 장면에서 A1 → 객체 id
    std::map<std::string, std::vector<uint32_t>> sceneIdsByA1() {
        std::map<std::string, std::vector<uint32_t>> m;
        std::map<std::string, std::string> a;
        std::string buf;
        mj::Value t;
        for (uint32_t id : allObjectIds()) {
            if (readShpAttrs(id, a, buf) && !a["A1"].empty()) m[a["A1"]].push_back(id);
            else if (editEnvTag(id, t) && !t.str("a1").empty()) m[t.str("a1")].push_back(id);   // 인테리어 편집 탭 외벽
        }
        return m;
    }


    // ── 건물 자료에 없는 건물 — 상가정보 자리에 세운 가상 상자(vsite) ─────────
    // 새로 지은 건물은 건물통합정보에 늦게 들어간다(동탄 영천동 849 등). 상가정보에서 그 주소 가게들의 가운데를 얻어
    // 전용면적 크기 상자를 세우고 딱지 type "vsite"(글은 "vsitetext")로 남긴다. 키 "v<x>_<y>"(EPSG:5186 m)가 후보지·층 배치에서 A1 자리를 대신한다.
    struct VSite {
        std::string key, label, building, sido, month;
        double x = 0, y = 0, w = 10, d = 10;   // 가운데 · 상자 동서·남북 길이 m
        int floors = 1, shops = 0;
    };
    bool isVirtualKey(const std::string& a1) { return a1.size() > 1 && a1[0] == 'v'; }

    mj::Value vsiteJson(const VSite& v) {
        mj::Value j = mj::Value::object();
        j.set("key", mj::Value::of(v.key));
        j.set("label", mj::Value::of(v.label));
        if (!v.building.empty()) j.set("building", mj::Value::of(v.building));
        j.set("sido", mj::Value::of(v.sido));
        if (!v.month.empty()) j.set("month", mj::Value::of(v.month));
        j.set("x", mj::Value::of(std::round(v.x * 100) / 100));
        j.set("y", mj::Value::of(std::round(v.y * 100) / 100));
        j.set("w", mj::Value::of(std::round(v.w * 100) / 100));
        j.set("d", mj::Value::of(std::round(v.d * 100) / 100));
        j.set("floors", mj::Value::of(static_cast<double>(v.floors)));
        j.set("shops", mj::Value::of(static_cast<double>(v.shops)));
        return j;
    }
    VSite vsiteFrom(const mj::Value& j) {
        VSite v;
        v.key = j.str("key");
        v.label = j.str("label");
        v.building = j.str("building");
        v.sido = j.str("sido");
        v.month = j.str("month");
        v.x = j.num("x");
        v.y = j.num("y");
        v.w = std::max(2.0, j.num("w", 10));
        v.d = std::max(2.0, j.num("d", 10));
        v.floors = std::max(1, static_cast<int>(j.num("floors", 1)));
        v.shops = static_cast<int>(j.num("shops"));
        return v;
    }
    uint32_t vsiteMarker(const std::string& key, VSite* out = nullptr);
    // 이 객체가 가상 상자(또는 그 글)면 상자 id(글이면 그 상자를 찾아서), 아니면 0
    uint32_t vsiteAt(uint32_t id, VSite* out) {
        bool has = false;
        if (CAD_HasPluginTag(id, &has) != CAD_OK || !has || tagText(&CAD_GetPluginTagOwner, id) != kOwner) return 0;
        const std::string type = tagText(&CAD_GetPluginTagType, id);
        if (type != "vsite" && type != "vsitetext" && type != "site") return 0;
        mj::Value v;
        if (!mj::parse(tagText(&CAD_GetPluginTagData, id), v)) return 0;
        if (type == "vsitetext") return vsiteMarker(v.str("key"), out);
        // around 가 후보지로 삼으면 상자 딱지가 "site" 로 바뀌고 상자 정보는 그 안 "virtual" 에 남는다
        if (type == "site") {
            const mj::Value* vv = v.get("virtual");
            if (!vv) return 0;
            if (out) *out = vsiteFrom(*vv);
            return id;
        }
        if (out) *out = vsiteFrom(v);
        return id;
    }
    uint32_t vsiteMarker(const std::string& key, VSite* out) {
        if (key.empty()) return 0;
        for (uint32_t id : allObjectIds()) {
            bool has = false;
            if (CAD_HasPluginTag(id, &has) != CAD_OK || !has) continue;
            const std::string type = tagText(&CAD_GetPluginTagType, id);
            if (type != "vsite" && type != "site") continue;
            VSite v;
            if (vsiteAt(id, &v) && v.key == key) { if (out) *out = v; return id; }
        }
        return 0;
    }
    site::BuildingShape vsiteShape(const VSite& v) {
        site::BuildingShape sh;
        const double x0 = v.x - v.w / 2, x1 = v.x + v.w / 2, y0 = v.y - v.d / 2, y1 = v.y + v.d / 2;
        sh.rings = {{{x0, y0}, {x1, y0}, {x1, y1}, {x0, y1}}};
        sh.box[0] = x0; sh.box[1] = y0; sh.box[2] = x1; sh.box[3] = y1;
        return sh;
    }
    // 후보지·배치의 건물 키(A1 또는 가상 키) → 장면 객체들
    std::vector<uint32_t> sceneIdsOfKey(const std::string& a1) {
        if (a1.empty()) return {};
        if (isVirtualKey(a1)) {
            mj::Value t;
            for (uint32_t id : allObjectIds()) if (editEnvTag(id, t) && t.str("a1") == a1) return {id};   // 인테리어 편집 탭
            const uint32_t m = vsiteMarker(a1);
            return m ? std::vector<uint32_t>{m} : std::vector<uint32_t>{};
        }
        auto byA1 = sceneIdsByA1();
        auto it = byA1.find(a1);
        return it == byA1.end() ? std::vector<uint32_t>{} : it->second;
    }
    // 가상 상자의 윤곽 — 장면에 없으면 후보지 목록의 "virtual" 에서
    bool virtualShapeOf(const std::string& key, site::BuildingShape& out, int* floors = nullptr) {
        VSite v;
        if (!vsiteMarker(key, &v)) {
            std::vector<mj::Value> reg;
            std::string e;
            bool found = false;
            if (site::loadCandidates(reg, &e))
                for (const auto& c : reg)
                    if (c.str("a1") == key && c.get("virtual")) { v = vsiteFrom(*c.get("virtual")); found = true; break; }
            if (!found) return false;
        }
        out = vsiteShape(v);
        if (floors) *floors = v.floors;
        return true;
    }
    // 건물 객체의 지상 층수 — SHP A26 또는 가상 상자(모르면 0)
    int floorsOf(uint32_t id) {
        mj::Value t;
        if (editEnvTag(id, t)) return std::max(1, static_cast<int>(t.num("floors", 1)));
        VSite v;
        if (vsiteAt(id, &v)) return v.floors;
        std::map<std::string, std::string> a;
        std::string buf;
        return readShpAttrs(id, a, buf) ? std::max(1, std::atoi(a["A26"].c_str())) : 0;
    }

    // .shp 머리의 상자(Xmin Ymin Xmax Ymax, 작은 끝 double — 36바이트부터)
    bool shpBox(const std::string& path, double box[4]) {
        std::ifstream f(std::filesystem::u8path(path), std::ios::binary);
        unsigned char h[100];
        if (!f.read(reinterpret_cast<char*>(h), sizeof h)) return false;
        for (int i = 0; i < 4; ++i) std::memcpy(&box[i], h + 36 + 8 * i, 8);
        return box[2] > box[0] && box[3] > box[1];
    }

    bool vsiteKeyLabel(uint32_t id, uint32_t& marker, std::string& key, std::string& label, int* floors) {
        VSite v;
        marker = vsiteAt(id, &v);
        if (!marker) return false;
        key = v.key;
        label = v.label;
        if (floors) *floors = v.floors;
        return true;
    }

    int highlightCustomers(const std::vector<Customer>& cs) {
        CAD_ClearHighlight();
        const auto byA1 = sceneIdsByA1();
        std::vector<uint32_t> ids;
        for (const auto& c : cs) {
            for (const auto& a1 : c.a1s) {
                auto it = byA1.find(a1);
                if (it != byA1.end()) ids.insert(ids.end(), it->second.begin(), it->second.end());
            }
        }
        if (!ids.empty()) CAD_SetHighlight(ids.data(), static_cast<uint32_t>(ids.size()), true);
        return static_cast<int>(ids.size());
    }

    // 엔진 스레드 — 반경 안 건물 → 요약 + 고객 후보 목록 → 번호 묻기
    void gotCustomerNumbers(const CAD_EdInputResult* r, void*);
    void saveCustomers(const std::vector<std::size_t>& pick);

    std::string customerLine(const Customer& c);   // 아래 패널과 같이 쓴다

    void onAroundDone(const std::vector<site::Building>& all, const std::string& err, double seconds) {
        if (!err.empty()) print("[주변] " + err);
        if (all.empty()) { if (err.empty()) print("[주변] 반경 안에 건물이 없습니다"); return; }
        site::CustomerScan sc = site::scanCustomers(all, g_around.centreA1s, kMaxCustomers);
        std::string corpText, kindText;
        int corpCount = 0;
        for (const auto& g : sc.bigCorps) {
            corpCount += g.second;
            corpText += (corpText.empty() ? "" : " · ") + g.first + (g.second > 1 ? " " + std::to_string(g.second) : std::string());
        }
        for (const auto& k : sc.kinds) kindText += (kindText.empty() ? "" : " · ") + k.first + " " + std::to_string(k.second);

        char t[32];
        std::snprintf(t, sizeof t, "%.1f초", seconds);
        std::string s = "[주변] " + g_around.label + " · 반경 " + std::to_string(static_cast<int>(g_around.radius)) + " m · 건물 " +
                        withCommas(static_cast<double>(sc.buildings)) + "동 · " + t;
        s += "\n  용도(연면적 순):";
        for (std::size_t i = 0; i < sc.uses.size() && i < 6; ++i)
            s += "\n    " + sc.uses[i].first + " " + std::to_string(sc.uses[i].second.first) + "동 · " + withCommas(sc.uses[i].second.second) + " m²";
        s += "\n  업무시설 연면적 " + withCommas(sc.officeArea) + " m² → 추정 근무 인원 약 " + withCommas(sc.officeArea / kOfficeM2PerPerson) +
             "명 (가정: 15 m²에 1명)";
        s += corpCount ? "\n  주변 대기업 " + std::to_string(corpCount) + "곳 (건물 이름 기준): " + corpText
                       : std::string("\n  주변 대기업: 건물 이름으로는 못 찾았습니다(세 든 회사는 자료에 없음)");
        if (!kindText.empty()) s += "\n  고객 구분: " + kindText;
        if (sc.list.empty()) {
            g_around.list.clear();
            print(s + "\n  고객 후보(청사·대기업·연구소·병원·대형 사업장·이름 있는 업무시설)가 없습니다 — 반경을 넓혀 보세요");
            return;
        }
        s += "\n  고객 후보(청사·대기업·연구소·병원·대형 사업장 먼저, 추정 인원 순):";
        for (std::size_t i = 0; i < sc.list.size(); ++i) s += "\n    " + std::to_string(i + 1) + ") " + customerLine(sc.list[i]);
        print(s);
        g_around.list = std::move(sc.list);
        g_around.bigCorps = std::move(sc.bigCorps);
        g_around.kinds = std::move(sc.kinds);
        g_around.officeArea = sc.officeArea;
        g_around.buildings = sc.buildings;
        g_around.uses.assign(sc.uses.begin(), sc.uses.begin() + static_cast<std::ptrdiff_t>(std::min<std::size_t>(6, sc.uses.size())));
        g_around.picked.assign(g_around.list.size(), true);
        const int lit = highlightCustomers(g_around.list);
        if (lit) print("  (장면에 보이는 " + std::to_string(lit) + "개를 강조했습니다)");
        if (g_around.fromPanel) { refreshPanel(); return; }   // 패널 체크로 고른다

        CAD_EdInputOptions o = {};
        o.size = sizeof o;
        o.flags = CAD_ED_ALLOW_SPACES;
        o.onDone = &gotCustomerNumbers;
        if (CAD_EdGetString("고를 고객 번호 (예: 1 3 5-7 · Enter = 전부 · 0 = 고르지 않음):", &o) != CAD_OK)
            print("[주변] 번호를 물을 수 없습니다: " + lastError());
    }

    // "1 3 5-7" → 0부터 번호들. 0 이 있으면 빈 목록. 틀린 글이면 false
    bool parseNumbers(const std::string& text, std::size_t count, std::vector<std::size_t>& out) {
        std::string s = text;
        for (char& c : s) if (c == ',') c = ' ';
        std::vector<std::string> tok;
        std::string t;
        for (char c : s) { if (c == ' ') { if (!t.empty()) tok.push_back(t), t.clear(); } else t += c; }
        if (!t.empty()) tok.push_back(t);
        std::vector<bool> on(count, false);
        for (const auto& w : tok) {
            if (w == "0") { out.clear(); return true; }
            const std::size_t dash = w.find('-');
            char* e1 = nullptr; char* e2 = nullptr;
            const long a = std::strtol(w.substr(0, dash).c_str(), &e1, 10);
            const long b = dash == std::string::npos ? a : std::strtol(w.substr(dash + 1).c_str(), &e2, 10);
            if (!e1 || *e1 || (dash != std::string::npos && (!e2 || *e2)) || a < 1 || b < a || b > static_cast<long>(count)) return false;
            for (long k = a; k <= b; ++k) on[static_cast<std::size_t>(k - 1)] = true;
        }
        out.clear();
        for (std::size_t i = 0; i < count; ++i) if (on[i]) out.push_back(i);
        return true;
    }

    void gotCustomerNumbers(const CAD_EdInputResult* r, void*) {
        if (r->status == CAD_ED_RESULT_CANCEL) { CAD_ClearHighlight(); return; }
        const std::string text = inputText(r);
        std::vector<std::size_t> pick;
        if (r->status == CAD_ED_RESULT_NONE || text.empty()) {
            for (std::size_t i = 0; i < g_around.list.size(); ++i) pick.push_back(i);
        } else if (!parseNumbers(text, g_around.list.size(), pick)) {
            print("[주변] 번호는 1~" + std::to_string(g_around.list.size()) + " (예: 1 3 5-7) — around 를 다시 하세요");
            return;
        }
        saveCustomers(pick);
    }

    // 아래 가게 분석 — only = 그 후보지만, layoutOnly = 배치만 다시(경쟁 가게는 그대로)
    void startAnalysis(bool quiet, const std::string& only = {}, bool layoutOnly = false);

    void saveCustomers(const std::vector<std::size_t>& pick) {
        if (pick.empty()) { CAD_ClearHighlight(); print("[주변] 고객을 고르지 않았습니다(저장 안 함)"); return; }

        bool exists = false;
        if (CAD_ObjectExists(g_around.anchor, &exists) != CAD_OK || !exists) { print("[주변] 중심 건물이 장면에 없습니다(탭을 바꿨나요?)"); return; }
        std::vector<mj::Value> registry;
        std::string err;
        if (!site::loadCandidates(registry, &err)) { print("[주변] " + err + " — 고치거나 지운 뒤 다시"); return; }
        const std::string anchorA1 = g_around.centreA1s.empty() ? std::string() : g_around.centreA1s.front();
        // 글자: 이 건물에 붙은 딱지 → 목록에서 같은 건물 → 새 글자
        std::string letter = siteLetterOf(g_around.anchor);
        if (letter.empty())
            for (const auto& c : registry)
                if (!anchorA1.empty() && c.str("a1") == anchorA1) letter = c.str("letter");
        if (letter.empty()) letter = nextSiteLetter(registry);

        std::vector<Customer> chosen;
        double people = 0;
        mj::Value v = mj::Value::object();
        v.set("letter", mj::Value::of(letter));
        v.set("address", mj::Value::of(g_around.label));
        v.set("a1", mj::Value::of(anchorA1));
        v.set("radius", mj::Value::of(std::round(g_around.radius)));
        v.set("m2PerPerson", mj::Value::of(kOfficeM2PerPerson));
        mj::Value list = mj::Value::array();
        for (std::size_t k : pick) {
            const Customer& c = g_around.list[k];
            chosen.push_back(c);
            people += static_cast<double>(c.people);
            mj::Value cu = mj::Value::object();
            cu.set("kind", mj::Value::of(c.kind));
            if (!c.group.empty()) cu.set("group", mj::Value::of(c.group));
            cu.set("name", mj::Value::of(c.name));
            cu.set("a1", mj::Value::of(c.a1));
            cu.set("area", mj::Value::of(std::round(c.area)));
            cu.set("floors", mj::Value::of(static_cast<double>(c.floors)));
            cu.set("dist", mj::Value::of(std::round(c.dist)));
            cu.set("walk", mj::Value::of(static_cast<double>(site::walkMinutes(c.dist))));
            if (c.buildings > 1) cu.set("buildings", mj::Value::of(static_cast<double>(c.buildings)));
            cu.set("people", mj::Value::of(static_cast<double>(c.people)));
            list.a.push_back(std::move(cu));
        }
        v.set("customers", std::move(list));
        v.set("people", mj::Value::of(people));
        v.set("officeArea", mj::Value::of(std::round(g_around.officeArea)));
        v.set("buildings", mj::Value::of(static_cast<double>(g_around.buildings)));
        mj::Value uses = mj::Value::array();
        for (const auto& u : g_around.uses) {
            mj::Value e = mj::Value::object();
            e.set("name", mj::Value::of(u.first));
            e.set("count", mj::Value::of(static_cast<double>(u.second.first)));
            e.set("area", mj::Value::of(std::round(u.second.second)));
            uses.a.push_back(std::move(e));
        }
        v.set("uses", std::move(uses));
        mj::Value corps = mj::Value::array();
        for (const auto& g : g_around.bigCorps) {
            mj::Value e = mj::Value::object();
            e.set("group", mj::Value::of(g.first));
            e.set("count", mj::Value::of(static_cast<double>(g.second)));
            corps.a.push_back(std::move(e));
        }
        v.set("bigCorps", std::move(corps));
        mj::Value kinds = mj::Value::object();
        for (const auto& k : g_around.kinds) kinds.set(k.first, mj::Value::of(static_cast<double>(k.second)));
        v.set("kinds", std::move(kinds));
        mj::Value centre = mj::Value::array();
        centre.a = {mj::Value::of(std::round(g_around.centre[0] * 100) / 100), mj::Value::of(std::round(g_around.centre[1] * 100) / 100)};
        v.set("centre", std::move(centre));
        v.set("epsg", mj::Value::of(5186.0));
        v.set("savedAt", mj::Value::of(site::nowText("%Y-%m-%d %H:%M")));
        {
            VSite vs;
            if (isVirtualKey(anchorA1) && vsiteAt(g_around.anchor, &vs)) v.set("virtual", vsiteJson(vs));
            const int floors = floorsOf(g_around.anchor);
            if (floors > 0) v.set("floors", mj::Value::of(static_cast<double>(floors)));
        }
        attachFloor(v, anchorA1);

        if (CAD_SetPluginTag(g_around.anchor, kOwner, "site", mj::dump(v).c_str()) != CAD_OK) {
            print("[주변] 후보지 딱지를 못 붙였습니다: " + lastError());
            return;
        }
        // 목록(모든 탭 공통)에 넣거나 바꾼다
        bool replaced = false;
        for (auto& c : registry) if (c.str("letter") == letter) { c = v; replaced = true; }
        if (!replaced) registry.push_back(v);
        if (!site::saveCandidates(registry, &err)) print("[주변] 후보지 목록을 못 썼습니다: " + err);
        highlightCustomers(chosen);
        const std::string msg = "후보지 " + letter + " — " + site::addressWithFloor(v) + " · 고객 " + std::to_string(chosen.size()) + "곳 · 추정 " +
                                withCommas(static_cast<double>(people)) + "명";
        g_ui.tab = "sites";   // 패널을 후보지 비교로
        print("[주변] " + msg + " — 후보지 목록에 " + (replaced ? "고침" : "더함") + "(sites · sitereport), 딱지는 저장하면 .lot 에 남습니다");
        CAD_ShowMessage(msg.c_str(), 5.0);
        startAnalysis(true);   // 할 가게를 이 후보지에도 배치하고 경쟁 가게를 센다
    }

    void startAround(double wantRadius, bool fromPanel) {
        if (g_busy) { print("[주변] " + busyText()); return; }
        g_around.radius = wantRadius > 0 ? wantRadius : 500.0;
        g_ui.radius = g_around.radius;   // 명령으로 바꾼 반경도 패널 슬라이더에
        g_around.fromPanel = fromPanel;
        std::vector<std::string> a1s;
        uint32_t anchor = 0;
        std::string label;
        if (!selectedBuildings(a1s, anchor, label)) { print("[주변] 중심 건물을 먼저 고르세요 — addr 로 찾거나 SHP 건물을 클릭"); return; }
        g_around.anchor = anchor;
        g_around.label = label;
        g_around.centreA1s = a1s;
        VSite vs;
        const bool virt = a1s.size() == 1 && isVirtualKey(a1s.front()) && vsiteAt(anchor, &vs);
        // 좌표계가 같은 파일끼리만 — 중심 건물이 든 묶음에서 반경을 잰다(시도 경계를 넘는 반경도 같은 좌표계면 이어진다)
        auto groups = site::filesByProjection(dataIndex());
        if (groups.empty()) { dataFiles("[주변]"); return; }
        print("[주변] 반경 " + std::to_string(static_cast<int>(g_around.radius)) + " m 안 건물을 모으는 중…");
        const double radius = g_around.radius;
        runInBackground([groups0 = std::move(groups), a1s, radius, virt, vx = vs.x, vy = vs.y]() -> Finish {
            const auto t0 = std::chrono::steady_clock::now();
            auto err = std::make_shared<std::string>();
            auto bs = std::make_shared<std::vector<site::Building>>();
            double box[4] = {0, 0, 0, 0};
            auto groups = groups0;
            // 칸 방식 — 중심을 찾은 뒤 반경에 닿는 시군구를 엮고(새로 엮었으면 다시 모음), 못 엮으면 반쪽 결과 없이 멈춘다
            for (int pass = 0; pass < 2; ++pass) {
            if (pass == 1) {
                if (!site::geo::enabled() || g_cancel || (!virt && box[2] == 0 && box[0] == 0)) break;
                const int gen = site::geo::generation();
                std::string e;
                const double cx0 = virt ? vx : 0.5 * (box[0] + box[2]), cy0 = virt ? vy : 0.5 * (box[1] + box[3]);
                if (!site::geo::ensureNear(cx0, cy0, radius, &g_cancel, &e, &tileProg)) {
                    bs->clear();
                    *err = "반경이 닿는 지역의 칸 자료가 없습니다: " + e + tilesOfflineHint();
                    break;
                }
                if (site::geo::generation() == gen) break;
                groups = site::filesByProjection(site::indexData(site::findShpFiles({site::geo::builtFolder()})));
                bs->clear();
                err->clear();
            }
            for (const auto& files : groups) {
                if (virt) {   // 가상 상자 — 가운데를 안다
                    box[0] = box[2] = vx;
                    box[1] = box[3] = vy;
                    *bs = site::buildingsWithin(files, vx, vy, radius, &g_cancel, err.get());
                    if (!bs->empty()) break;
                    continue;
                }
                std::string e;
                if (!site::locateBuildings(files, a1s, box, &g_cancel, &e)) { if (groups.size() == 1) *err = e; continue; }
                *bs = site::buildingsWithin(files, 0.5 * (box[0] + box[2]), 0.5 * (box[1] + box[3]), radius, &g_cancel, err.get());
                break;
            }
            }
            const double secs = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
            const double cx = 0.5 * (box[0] + box[2]), cy = 0.5 * (box[1] + box[3]);
            return [bs, err, secs, cx, cy] {
                syncTiles();
                g_around.centre[0] = cx;
                g_around.centre[1] = cy;
                onAroundDone(*bs, *err, secs);
            };
        });
    }

    void gotRadius(const CAD_EdInputResult* r, void*) {
        if (r->status == CAD_ED_RESULT_CANCEL) return;
        startAround(r->value, false);   // 빈 Enter = 기본 500
    }

    void onAround(void*) {
        if (g_busy) { print("[주변] " + busyText()); return; }
        std::vector<std::string> a1s;
        uint32_t anchor = 0;
        std::string label;
        if (!selectedBuildings(a1s, anchor, label)) {
            print("[주변] 중심 건물을 먼저 고르세요 — addr 로 찾거나 SHP 건물을 클릭");
            return;
        }
        CAD_EdInputOptions o = {};
        o.size = sizeof o;
        o.flags = CAD_ED_NO_ZERO | CAD_ED_NO_NEGATIVE;
        o.hasDefault = true;
        o.defaultValue = 500;
        o.onDone = &gotRadius;
        if (CAD_EdGetInteger(("[" + label + "] 반경 m <500>:").c_str(), &o) != CAD_OK) print("[주변] 물을 수 없습니다: " + lastError());
    }

    // ── 후보지 목록 · 보고서 ───────────────────────────────────────────────
    //   sites       후보지 목록(모든 탭 공통 — ~/.lotcad/site_candidates.json)을 점수 차례로
    //   siterm      목록에서 뺀다(글자, all = 전부). 건물에 붙은 딱지는 .lot 에 그대로
    //   sitereport  비교 보고서 PDF — 순위·이유·요인 표·후보지마다 용도와 고객
    bool loadRegistry(std::vector<mj::Value>& cands, const char* tag) {
        std::string err;
        if (!site::loadCandidates(cands, &err)) { print(std::string(tag) + " " + err); return false; }
        if (cands.empty()) { print(std::string(tag) + " 후보지가 없습니다 — addr 로 건물을 찾고 around 로 고객을 고르면 생깁니다"); return false; }
        return true;
    }

    void onSites(void*) {
        std::vector<mj::Value> cands;
        if (!loadRegistry(cands, "[후보지]")) return;
        const auto ri = site::rankInfo(cands);
        std::string s = "[후보지] " + std::to_string(cands.size()) + "곳 · 할 가게: " + g_ui.settings.concept + " (점수 차례 — 표적 고객" +
                        (ri.comp ? "·경쟁 적음" : "") + "·가까움·" + (ri.capacity ? "규모(들어가는 기구)" : "규모(업무시설 밀도)") + (ri.access ? "·교통" : "") + "):";
        int k = 0;
        for (const auto& r : site::rankCandidates(cands, g_ui.settings)) {
            const auto& c = cands[r.index];
            s += "\n  " + std::to_string(++k) + "위 " + c.str("letter") + " " + withCommas(r.score) + "점 · " + site::addressWithFloor(c) +
                 " · 고객 " + std::to_string(site::activeCustomers(c).size()) + "곳 · 표적 " + withCommas(r.targetPeople) + "명";
            s += "\n      " + r.reason;
        }
        print(s);
    }

    void gotRemove(const CAD_EdInputResult* r, void*) {
        if (r->status == CAD_ED_RESULT_CANCEL) return;
        std::string text = inputText(r);
        std::vector<mj::Value> cands;
        if (!loadRegistry(cands, "[후보지]")) return;
        for (char& c : text) if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');   // 영문만(한글 UTF-8 은 그대로)
        std::vector<mj::Value> keep;
        std::string gone;
        const bool all = text == "ALL" || text == "*" || text == "\xEC\xA0\x84\xEB\xB6\x80";   // 전부
        for (const auto& c : cands) {
            const std::string L = c.str("letter");
            if (all || (!L.empty() && text.find(L) != std::string::npos)) gone += L;
            else keep.push_back(c);
        }
        if (gone.empty()) { print("[후보지] 뺄 것이 없습니다: " + text); return; }
        std::string err;
        if (!site::saveCandidates(keep, &err)) { print("[후보지] " + err); return; }
        print("[후보지] 뺐습니다: " + gone + " · 남은 " + std::to_string(keep.size()) + "곳 (건물 딱지는 .lot 에 그대로)");
    }

    void onSiteRemove(void*) {
        std::vector<mj::Value> cands;
        if (!loadRegistry(cands, "[후보지]")) return;
        std::string letters;
        for (const auto& c : cands) letters += c.str("letter");
        CAD_EdInputOptions o = {};
        o.size = sizeof o;
        o.flags = CAD_ED_ALLOW_SPACES;
        o.onDone = &gotRemove;
        CAD_EdGetString(("뺄 후보지 글자 (" + letters + " 중, 여럿은 붙여 쓰기 · all = 전부):").c_str(), &o);
    }

    // 보고서 글꼴 — 엔진 실행 폴더의 fonts/(어느 플랫폼이든 같이 배포), 없으면 시스템 글꼴
    std::string reportFont() {
        const char* tries[] = {"fonts/NotoSansKR-Regular.ttf",
#ifdef _WIN32
                               "C:/Windows/Fonts/malgun.ttf",
#elif defined(__APPLE__)
                               "/System/Library/Fonts/Supplemental/AppleGothic.ttf",
#else
                               "/usr/share/fonts/truetype/nanum/NanumGothic.ttf",
#endif
        };
        std::error_code ec;
        for (const char* t : tries) if (std::filesystem::exists(std::filesystem::u8path(t), ec)) return t;
        return tries[0];
    }

    // 기본 보고서 자리 — 첫 자료 폴더 안 reports/(없으면 ~/.lotcad/reports)
    std::string defaultReportPath() {
        const auto dirs = loadDirs();
        std::filesystem::path base = dirs.empty() ? configPath().parent_path() : std::filesystem::u8path(dirs.front());
        if (site::geo::enabled()) base = std::filesystem::u8path(site::geo::builtFolder()).parent_path();   // 엮은 파일 폴더 말고 칸 폴더
        return (base / "reports" / std::filesystem::u8path("상권비교_" + site::nowText("%Y%m%d_%H%M") + ".pdf")).u8string();
    }

    std::string g_reportDefault;
    void writeReportTo(const std::string& path);

    void gotReportPath(const CAD_EdInputResult* r, void*) {
        if (r->status == CAD_ED_RESULT_CANCEL) return;
        std::string path = inputText(r);
        if (r->status == CAD_ED_RESULT_NONE || path.empty()) path = g_reportDefault;
        while (!path.empty() && (path.front() == '"' || path.front() == ' ')) path.erase(path.begin());
        while (!path.empty() && (path.back() == '"' || path.back() == ' ')) path.pop_back();
        if (!path.empty() && path[0] == '~') if (const char* h = std::getenv("HOME")) path = h + path.substr(1);
        std::string lower = path;
        for (char& c : lower) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        if (lower.size() < 4 || lower.compare(lower.size() - 4, 4, ".pdf") != 0) path += ".pdf";
        writeReportTo(path);
    }

    // 만든 PDF 를 기본 앱(미리보기 · Acrobat …)으로 연다. LOTCAD_SITE_NO_OPEN 이 있으면 안 연다(자동 시험)
    void openWithDefaultApp(const std::string& path) {
        if (std::getenv("LOTCAD_SITE_NO_OPEN")) return;
#ifdef _WIN32
        const std::wstring w = std::filesystem::u8path(path).wstring();
        if (reinterpret_cast<INT_PTR>(ShellExecuteW(nullptr, L"open", w.c_str(), nullptr, nullptr, SW_SHOWNORMAL)) <= 32) print("  (PDF 를 열지 못했습니다 — 위 경로에서 여세요)");
#else
#ifdef __APPLE__
        const char* tool = "/usr/bin/open";
#else
        const char* tool = "xdg-open";
#endif
        std::string p = path;
        char* argv[] = {const_cast<char*>(tool), p.data(), nullptr};
        pid_t pid = 0;
        if (posix_spawnp(&pid, tool, nullptr, nullptr, argv, environ) != 0) { print("  (PDF 를 열지 못했습니다 — 위 경로에서 여세요)"); return; }
        int st = 0;
        waitpid(pid, &st, 0);   // open 은 앱에 맡기고 바로 끝난다
#endif
    }

    void writeReportTo(const std::string& path) {
        std::vector<mj::Value> cands;
        if (!loadRegistry(cands, "[보고서]")) return;
        // 패널 ⑤ 에서 2곳 이상 비교에 체크했으면 그곳들만(점수도 그곳들끼리)
        {
            const auto ranked = site::rankCandidates(cands, g_ui.settings);
            syncCompare(cands, ranked);
            const auto pick = comparedIndices(cands, ranked);
            if (pick.size() >= 2 && pick.size() < cands.size()) {
                std::vector<mj::Value> sub;
                for (std::size_t i : pick) sub.push_back(cands[i]);
                print("[보고서] 비교에 체크한 " + std::to_string(sub.size()) + "곳만 (전체 " + std::to_string(cands.size()) + "곳)");
                cands.swap(sub);
            }
        }
        std::string err;
        if (!site::writeReport(cands, reportFont(), path, "상권 비교 보고서", &err)) { print("[보고서] 못 만들었습니다: " + err); return; }
        const auto rs = site::rankCandidates(cands);
        const std::string msg = "보고서 PDF: 후보지 " + std::to_string(cands.size()) + "곳 · 1위 " + cands[rs.front().index].str("letter") + " " +
                                withCommas(rs.front().score) + "점";
        print("[보고서] " + msg + "\n  " + path);
        CAD_ShowMessage(msg.c_str(), 5.0);
        openWithDefaultApp(path);
    }

    void onSiteReport(void*) {
        std::vector<mj::Value> cands;
        if (!loadRegistry(cands, "[보고서]")) return;
        g_reportDefault = defaultReportPath();
        CAD_EdInputOptions o = {};
        o.size = sizeof o;
        o.flags = CAD_ED_ALLOW_SPACES;
        o.defaultText = g_reportDefault.c_str();
        o.onDone = &gotReportPath;
        CAD_EdGetString(("보고서 PDF 경로 <" + g_reportDefault + ">:").c_str(), &o);
    }


    // ── 층 배치(interior) ───────────────────────────────────────────────────
    // 고른 SHP 건물의 몇 층에 컨셉대로 가구를 놓는다(가상). 윤곽은 자료 .shp 에서 A1 로 읽고(interior_layout),
    // 장면 좌표는 그 건물 객체의 범위 ↔ 레코드 상자로 맞춘다(엔진 열기의 원점 옮김이 저장되지 않으므로).
    // 만든 객체: 도면층 "인테리어(가상)", 딱지(type interior, {"a1","floor"} — 바닥판에는 업종 설정표까지) → .lot 에 남음.
    // 같은 건물·층에 다시 놓으면 앞의 것을 지우고 새로. 건물은 반투명(0.25)으로, 다 지우면 원래 불투명도로.
    const char* kInteriorLayer = "인테리어(가상)";
    constexpr double kDefaultFloorMm = 3500.0;   // 높이·층수를 모르면

    struct InteriorState {
        uint32_t building = 0;
        std::string a1, label;
        int floors = 1;
        int floor = 1;
        std::string concept = "필라테스 리포머 8대 + 피부관리 방 3개 + 휴식 라운지";
        std::string summary;   // 마지막 배치
    } g_int;

    bool tagOf(uint32_t id, const char* type, std::string& data) {
        bool has = false;
        if (CAD_HasPluginTag(id, &has) != CAD_OK || !has) return false;
        if (tagText(&CAD_GetPluginTagOwner, id) != kOwner || tagText(&CAD_GetPluginTagType, id) != type) return false;
        data = tagText(&CAD_GetPluginTagData, id);
        return true;
    }

    // 고른 것 → 대상 건물(SHP 건물이면 그것, 배치 객체면 그 딱지의 A1 건물)
    bool interiorTarget(uint32_t& building, std::string& a1, std::string& label, int& floors) {
        const int32_t n = CAD_GetSelection(nullptr, 0);
        std::vector<uint32_t> ids(n > 0 ? static_cast<std::size_t>(n) : 0);
        if (!ids.empty()) {
            const int32_t got = CAD_GetSelection(ids.data(), static_cast<uint32_t>(ids.size()));
            ids.resize(got > 0 ? std::min<std::size_t>(static_cast<std::size_t>(got), ids.size()) : 0);
        }
        std::map<std::string, std::string> a;
        std::string buf, data;
        auto take = [&](uint32_t id) {
            building = id;
            a1 = a["A1"];
            std::string jibun = a["A5"];
            if (a["A6"] == "2") jibun = "\xEC\x82\xB0" + jibun;
            label = a["A4"] + " " + jibun + (a["A24"].empty() ? std::string() : " · " + a["A24"]);
            floors = std::max(1, std::atoi(a["A26"].c_str()));
            return true;
        };
        // 한 필지 여러 동이면 가장 높은 동(이름 있으면 그쪽) — 기흥구청사 필지의 1층 부속동이 먼저 오기도 한다
        uint32_t best = 0;
        int bestFloors = -1;
        bool bestNamed = false;
        for (uint32_t id : ids) {
            if (!readShpAttrs(id, a, buf) || a["A1"].empty()) continue;
            const int f = std::atoi(a["A26"].c_str());
            const bool named = !a["A24"].empty();
            if (f > bestFloors || (f == bestFloors && named && !bestNamed)) { best = id; bestFloors = f; bestNamed = named; }
        }
        if (best && readShpAttrs(best, a, buf)) return take(best);
        auto takeVirtual = [&](uint32_t id) {
            uint32_t marker = 0;
            if (!vsiteKeyLabel(id, marker, a1, label, &floors)) return false;
            building = marker;
            return true;
        };
        for (uint32_t id : ids) if (takeVirtual(id)) return true;
        for (uint32_t id : ids) {
            if (!tagOf(id, "interior", data)) continue;
            mj::Value v;
            if (!mj::parse(data, v)) continue;
            const auto found = sceneIdsOfKey(v.str("a1"));
            if (found.empty()) continue;
            if (takeVirtual(found.front())) return true;
            if (readShpAttrs(found.front(), a, buf)) return take(found.front());
        }
        return false;
    }

    // 설정표의 색을 화면에 그 값 그대로 보이게 — 엔진은 객체 색을 선형 빛으로 보고 화면(sRGB)에 낼 때 한 번 더 밝힌다. 표의 색을 그냥 주면
    // 나무 식탁(0.72, 0.55, 0.40)이 뿌연 살구색이 되어 흰 바닥에 묻혔다(웹판은 그대로 낸다). 배치 자료·딱지·보고서의 색은 표 그대로 둔다
    CAD_Color screenColor(double r, double g, double b) {
        auto lin = [](double c) { return c <= 0.04045 ? c / 12.92 : std::pow((c + 0.055) / 1.055, 2.4); };
        return CAD_Color{lin(r), lin(g), lin(b)};
    }

    uint32_t interiorLayer() {
        uint32_t id = 0;
        if (CAD_FindLayer(kInteriorLayer, &id) == CAD_OK) return id;
        if (CAD_CreateLayer(kInteriorLayer, &id) == CAD_OK) return id;
        return 0;
    }

    // ── 고친 외곽선(사용자가 그립으로 보정한 그 층 매장 윤곽) — ~/.lotcad/site_outlines.json, 키 "<A1>#<층>", 파일 좌표 m ──
    using Ring = std::vector<std::pair<double, double>>;
    std::string outlinesPath() { return (std::filesystem::u8path(site::candidatesPath()).parent_path() / "site_outlines.json").u8string(); }
    mj::Value loadOutlines() {
        std::ifstream in(std::filesystem::u8path(outlinesPath()), std::ios::binary);
        mj::Value root;
        if (in) {
            const std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
            if (!mj::parse(text, root) || root.kind != mj::Value::Object) root = mj::Value::object();
        } else root = mj::Value::object();
        if (!root.get("outlines")) root.set("outlines", mj::Value::object());
        return root;
    }
    std::string outlineKey(const std::string& a1, int floor) { return a1 + "#" + std::to_string(floor); }
    bool loadOutline(const std::string& a1, int floor, Ring& out) {
        out.clear();
        const mj::Value root = loadOutlines();
        const mj::Value* o = root.get("outlines");
        const mj::Value* r = o ? o->get(outlineKey(a1, floor)) : nullptr;
        if (!r || r->kind != mj::Value::Array) return false;
        for (const auto& pt : r->a)
            if (pt.kind == mj::Value::Array && pt.a.size() >= 2) out.emplace_back(pt.a[0].n, pt.a[1].n);
        return out.size() >= 3;
    }
    bool saveOutline(const std::string& a1, int floor, const Ring* ring) {   // ring NULL = 지우기(원래 건물 윤곽으로)
        mj::Value root = loadOutlines();
        mj::Value outs = *root.get("outlines");
        if (ring) {
            mj::Value arr = mj::Value::array();
            for (const auto& [x, y] : *ring) {
                mj::Value pt = mj::Value::array();
                pt.a = {mj::Value::of(std::round(x * 1000) / 1000), mj::Value::of(std::round(y * 1000) / 1000)};
                arr.a.push_back(std::move(pt));
            }
            outs.set(outlineKey(a1, floor), std::move(arr));
        } else outs.erase(outlineKey(a1, floor));
        root.set("version", mj::Value::of(1.0));
        root.set("outlines", std::move(outs));
        std::error_code ec;
        std::filesystem::create_directories(std::filesystem::u8path(outlinesPath()).parent_path(), ec);
        std::ofstream f(std::filesystem::u8path(outlinesPath()), std::ios::binary | std::ios::trunc);
        const std::string text = mj::dump(root, 1);
        return static_cast<bool>(f.write(text.data(), static_cast<std::streamsize>(text.size())));
    }
    double ringArea(const Ring& r) {
        double a = 0;
        for (std::size_t i = 0; i < r.size(); ++i) {
            const auto& p = r[i];
            const auto& q = r[(i + 1) % r.size()];
            a += p.first * q.second - q.first * p.second;
        }
        return std::abs(a) / 2;
    }
    // 그 건물·층의 고칠 수 있는 외곽선(폴리선)
    std::vector<uint32_t> outlineIds(const std::string& a1, int floor) {
        std::vector<uint32_t> out;
        std::string data;
        for (uint32_t id : allObjectIds()) {
            if (!tagOf(id, "interior", data)) continue;
            mj::Value t;
            if (mj::parse(data, t) && t.get("outline") && t.str("a1") == a1 && static_cast<int>(t.num("floor")) == floor) out.push_back(id);
        }
        return out;
    }
    std::vector<uint32_t> g_hlOutline;   // 강조 중인 외곽선
    std::string g_hlKey;                 // 그 외곽의 "<A1>#<층>" — 다시 배치해도 새 외곽선을 이어서 강조·선택
    bool g_olRelayout = false;           // 외곽을 고쳐 다시 놓는 중 — 보기(시점)를 바꾸지 않는다
    void highlightOutline(const std::vector<uint32_t>& ids, const std::string& key) {
        std::vector<uint32_t> alive;
        for (uint32_t id : g_hlOutline) {
            bool ex = false;
            if (CAD_ObjectExists(id, &ex) == CAD_OK && ex) alive.push_back(id);
        }
        if (!alive.empty()) CAD_SetHighlight(alive.data(), static_cast<uint32_t>(alive.size()), false);
        g_hlOutline = ids;
        g_hlKey = key;
        if (!ids.empty()) CAD_SetHighlight(ids.data(), static_cast<uint32_t>(ids.size()), true);
    }

    // 그 건물(a1)의 배치 객체 지우기 — floor 0 = 모든 층. 지운 수, 바닥판에 적어 둔 건물의 원래 불투명도
    int removeInterior(const std::string& a1, int floor, double* prevOpacity) {
        int removed = 0;
        std::string data;
        for (uint32_t id : allObjectIds()) {
            if (!tagOf(id, "interior", data)) continue;
            mj::Value v;
            if (!mj::parse(data, v) || v.str("a1") != a1) continue;
            if (floor != 0 && static_cast<int>(v.num("floor")) != floor) continue;
            if (prevOpacity && v.get("prevOpacity")) *prevOpacity = v.num("prevOpacity", 1.0);
            if (CAD_DeleteObject(id) == CAD_OK) ++removed;
        }
        return removed;
    }

    bool interiorLeft(const std::string& a1) {
        std::string data;
        for (uint32_t id : allObjectIds()) {
            mj::Value v;
            if (tagOf(id, "interior", data) && mj::parse(data, v) && v.str("a1") == a1) return true;
        }
        return false;
    }

    // 엔진 스레드 — 배치 결과를 장면에
    void placeInterior(uint32_t building, const std::string& a1, const std::string& label, int floor, int floors,
                       const site::InteriorProgram& prog, const site::FloorPlan& fp, const site::BuildingShape& shape) {
        bool exists = false;
        if (CAD_ObjectExists(building, &exists) != CAD_OK || !exists) { print("[층 배치] 건물이 장면에 없습니다(탭을 바꿨나요?)"); return; }
        CAD_GeVec3 mn{}, mx{};
        if (CAD_EntityGetExtents(building, &mn, &mx) != CAD_OK) { print("[층 배치] 건물 범위를 못 읽었습니다: " + lastError()); return; }
        // 파일 m → 장면 mm (레코드 상자 ↔ 건물 범위)
        const double bw = shape.box[2] - shape.box[0], bh = shape.box[3] - shape.box[1];
        const double sx = bw > 0.1 ? (mx.x - mn.x) / bw : 1000.0, sy = bh > 0.1 ? (mx.y - mn.y) / bh : 1000.0;
        auto scene = [&](double u, double v, double z) {
            const auto p = fp.toFile(u, v);
            return CAD_GeVec3{mn.x + (p.first - shape.box[0]) * sx, mn.y + (p.second - shape.box[1]) * sy, z};
        };
        const double height = mx.z - mn.z;
        double floorH = height > 1000.0 ? height / floors : kDefaultFloorMm;
        double baseZ = mn.z + (floor - 1) * floorH + 15.0;   // 바닥판이 건물 면과 겹쳐 깜빡이지 않게 조금 띄움
        mj::Value envT;
        const bool editEnv = editEnvTag(building, envT);   // 인테리어 편집 탭 — 외벽은 그 층 하나뿐(바닥 = 외벽 밑)
        if (editEnv) { floorH = envT.num("floorH", floorH); baseZ = mn.z + 15.0; }

        double prevOpacity = -1;
        removeInterior(a1, floor, &prevOpacity);   // 같은 층 다시
        if (prevOpacity < 0) {
            double now = 1.0;
            prevOpacity = CAD_GetObjectOpacity(building, &now) == CAD_OK ? now : 1.0;
            if (interiorLeft(a1)) prevOpacity = 1.0;   // 다른 층 배치가 이미 반투명으로 바꿔 놓았다
        }
        const uint32_t layer = interiorLayer();
        mj::Value small = mj::Value::object();
        small.set("a1", mj::Value::of(a1));
        small.set("floor", mj::Value::of(static_cast<double>(floor)));
        const std::string smallText = mj::dump(small);
        std::vector<uint32_t> made;
        auto finish = [&](uint32_t id, const site::Rgb3& c, const std::string& name, const std::string& tag) {
            CAD_SetColor(id, CAD_Color{c.r, c.g, c.b});
            if (layer) CAD_SetObjectLayer(id, layer);
            if (!name.empty()) CAD_SetObjectName(id, name.c_str());   // 이름이 겹치면 엔진이 거절 — 이름 없이 둔다
            CAD_SetPluginTag(id, kOwner, "interior", tag.c_str());
            made.push_back(id);
        };
        // 상자 → 메시(돌아간 상자라 CAD_CreateBox 대신 꼭짓점 8 · 삼각형 12)
        static const uint32_t kIdx[36] = {0, 2, 1, 0, 3, 2, 4, 5, 6, 4, 6, 7, 0, 1, 5, 0, 5, 4,
                                          1, 2, 6, 1, 6, 5, 2, 3, 7, 2, 7, 6, 3, 0, 4, 3, 4, 7};
        bool first = true;
        int failed = 0;
        // 지역(u, v m) ↔ 장면(mm) 짝 — 가구를 옮기면 그 자리를 지역 좌표로 되읽어 고정(pins)으로 남긴다
        const CAD_GeVec3 f0 = scene(0, 0, 0), fu = scene(1, 0, 0), fv = scene(0, 1, 0);
        auto num3 = [](double x) { return mj::Value::of(std::round(x * 1000.0) / 1000.0); };
        for (const auto& b : fp.boxes) {
            const double z0 = baseZ + b.z0 * 1000.0, z1 = z0 + std::max(b.h * 1000.0, 5.0);
            const double us[4] = {b.u - b.w / 2, b.u + b.w / 2, b.u + b.w / 2, b.u - b.w / 2};
            const double vs[4] = {b.v - b.d / 2, b.v - b.d / 2, b.v + b.d / 2, b.v + b.d / 2};
            std::vector<CAD_GeVec3> pts(8);
            for (int k = 0; k < 4; ++k) { pts[k] = scene(us[k], vs[k], z0); pts[k + 4] = scene(us[k], vs[k], z1); }
            std::vector<uint32_t> idx(kIdx, kIdx + 36);
            for (const auto& c : site::chairsOf(fp, b)) {   // 식탁 의자 — 식탁과 한 메시(옮기고 돌리면 같이, 개수·고정은 식탁 하나로)
                const uint32_t base = static_cast<uint32_t>(pts.size());
                const double cz = baseZ + (b.z0 + c.z0) * 1000.0;
                for (int top = 0; top < 2; ++top)
                    for (int k = 0; k < 4; ++k)
                        pts.push_back(scene(c.u + (k == 1 || k == 2 ? 0.5 : -0.5) * c.w, c.v + (k >= 2 ? 0.5 : -0.5) * c.d, cz + top * c.h * 1000.0));
                for (uint32_t i : kIdx) idx.push_back(base + i);
            }
            uint32_t id = 0;
            if (CAD_CreateMesh(pts.data(), static_cast<uint32_t>(pts.size()), idx.data(), static_cast<uint32_t>(idx.size()), nullptr, nullptr, &id) != CAD_OK) { ++failed; continue; }
            std::string tag = smallText;
            std::string objName;
            if (!first && !b.cat.empty()) {   // 미니뷰에서 끌어 옮길 때 가구만 옮기게(바닥·벽은 제자리로)
                mj::Value t = small;
                t.set("cat", mj::Value::of(b.cat));
                mj::Value bx = mj::Value::array();
                bx.a = {num3(b.u), num3(b.v), num3(b.w), num3(b.d), num3(b.h)};
                t.set("box", std::move(bx));   // 만들 때 자리(지역 m) — 벽은 맞추기의 장애물, 가구는 옮긴 자리 계산의 기준
                if (b.key.empty() && !b.label.empty()) t.set("label", mj::Value::of(b.label));   // 방 바닥 = 방 이름 · 칸막이(끌면 방 크기)
                if (!b.key.empty()) {
                    t.set("key", mj::Value::of(b.key));
                    const CAD_GeVec3 c = scene(b.u, b.v, 0.5 * (z0 + z1));
                    mj::Value c0 = mj::Value::array();
                    c0.a = {mj::Value::of(c.x), mj::Value::of(c.y), mj::Value::of(c.z)};
                    t.set("c0", std::move(c0));
                    mj::Value rgb = mj::Value::array();
                    rgb.a = {num3(b.color.r), num3(b.color.g), num3(b.color.b)};
                    t.set("rgb", std::move(rgb));
                    if (b.pinned) t.set("pinned", mj::Value::flag(true));
                    objName = b.key + (b.pinned ? " · 고정" : "");
                }
                tag = mj::dump(t);
            }
            if (first) {   // 바닥판 — 업종 설정표와 결과를 남긴다
                mj::Value full = small;
                full.set("label", mj::Value::of(label));
                full.set("program", site::programToJson(prog));
                full.set("summary", mj::Value::of(fp.summary));
                mj::Value notes = mj::Value::array();
                for (const auto& n : fp.notes) notes.a.push_back(mj::Value::of(n));
                full.set("notes", std::move(notes));
                full.set("prevOpacity", mj::Value::of(prevOpacity));
                full.set("note", mj::Value::of("가상 배치 — 실제 도면 아님"));
                mj::Value fr = mj::Value::array();
                fr.a = {mj::Value::of(f0.x), mj::Value::of(f0.y), mj::Value::of(fu.x - f0.x), mj::Value::of(fu.y - f0.y),
                        mj::Value::of(fv.x - f0.x), mj::Value::of(fv.y - f0.y)};
                full.set("frame", std::move(fr));
                mj::Value us = mj::Value::array();
                us.a = {num3(fp.u0), num3(fp.v0), num3(fp.u1), num3(fp.v1)};
                full.set("usable", std::move(us));
                full.set("cv", mj::Value::of(layoutPrint(a1, {})));
                full.set("shop", mj::Value::of(g_ui.settings.concept));   // 놓을 때의 ④ 할 가게 — 바뀌면 다른 탭도 다시 배치(syncLayoutOnTabChange)
                tag = mj::dump(full);
                first = false;
            }
            finish(id, b.color, objName, tag);
            CAD_SetColor(id, screenColor(b.color.r, b.color.g, b.color.b));
        }
        // 윤곽선(그 층 높이) — 고칠 수 있는 외곽선: 그립으로 끌고(점 넣기 pinsert · 빼기 pdelete) 선택을 풀면 그 모양으로 다시 배치.
        // 딱지에 장면 ↔ 파일 좌표 짝(map)과 지금 점(pts)을 남겨, 바뀐 것을 알아보고 파일 좌표로 되돌린다.
        Ring saved;
        const bool corrected = loadOutline(a1, floor, saved);
        std::vector<uint32_t> outlineMade;
        for (const auto& ring : fp.ringsLocal) {
            std::vector<CAD_GeVec3> pts;
            for (const auto& p : ring) pts.push_back(scene(p.first, p.second, baseZ + 30.0));
            uint32_t id = 0;
            if (pts.size() < 3 || CAD_CreatePolyline(pts.data(), static_cast<uint32_t>(pts.size()), true, nullptr, &id) != CAD_OK) continue;
            mj::Value t = small;
            t.set("outline", mj::Value::flag(true));
            t.set("corrected", mj::Value::flag(corrected));
            mj::Value map = mj::Value::array();
            map.a = {mj::Value::of(mn.x), mj::Value::of(mn.y), mj::Value::of(sx), mj::Value::of(sy), mj::Value::of(shape.box[0]), mj::Value::of(shape.box[1])};
            t.set("map", std::move(map));
            mj::Value pv = mj::Value::array();
            for (const auto& q : pts) { pv.a.push_back(mj::Value::of(q.x)); pv.a.push_back(mj::Value::of(q.y)); }
            t.set("pts", std::move(pv));
            finish(id, corrected ? site::Rgb3{0.95, 0.45, 0.1} : site::Rgb3{0.1, 0.75, 0.95}, "", mj::dump(t));
            outlineMade.push_back(id);
        }
        std::vector<site::PlanText> texts = fp.texts;
        texts.push_back({std::to_string(floor) + "층 · " + prog.concept + " — 가상 배치(실제 도면 아님)", fp.u0, fp.v0 - 1.2, 0.6});
        for (const auto& t : texts) {
            uint32_t id = 0;
            if (CAD_CreateText(scene(t.u, t.v, baseZ + 40.0), t.text.c_str(), t.size * 1000.0, nullptr, &id) == CAD_OK)
                finish(id, {0.10, 0.12, 0.35}, "", smallText);
        }
        if (prevOpacity > 0.3) CAD_SetObjectOpacity(building, 0.25);
        const bool editing = !editEnv && !outlineMade.empty() && g_hlKey == outlineKey(a1, floor);
        if (editing) {   // 외곽을 보는·고치는 중 — 외곽선을 강조하고 골라 둔다(바로 그립). 고친 뒤 다시 놓을 땐 보기를 그대로
            highlightOutline(outlineMade, g_hlKey);
            CAD_SetSelection(outlineMade.data(), static_cast<uint32_t>(outlineMade.size()), CAD_SELECT_REPLACE);
            if (!g_olRelayout && !g_keepView) { CAD_SetView(CAD_VIEW_ISOMETRIC); CAD_FocusSelected(); }
        } else if (editEnv) {   // 편집 탭 — 아무것도 고르지 않고(바닥판을 끌지 않게) 처음 열 때만 그 층을 위에서(다시 배치할 땐 보던 시점 그대로)
            CAD_SetSelection(nullptr, 0, CAD_SELECT_REPLACE);
            if (g_editFirstFit && !made.empty()) {
                g_editFirstFit = false;
                CAD_GeVec3 a{}, b{};
                if (CAD_GetBoundsWorld(made.front(), &a, &b) == CAD_OK) {
                    CAD_SetView(CAD_VIEW_TOP);
                    zoomToBounds(a, b, 0.08);
                }
            }
        } else if (!made.empty()) {   // 바닥판 하나만 고른다(전부 고르면 손잡이가 가구를 덮는다) — 다시 interior 하면 이 딱지로 건물을 찾는다
            CAD_SetSelection(made.data(), 1, CAD_SELECT_REPLACE);
            if (!g_keepView) {
                CAD_SetView(CAD_VIEW_ISOMETRIC);
                CAD_FocusSelected();
            }
        }
        g_olRelayout = false;
        applySolo(false);   // 그 공간만 보는 중이면 새 배치를 기준으로 다시
        applyCut(false);    // 위층을 잘라 보는 중이면 새 바닥판 높이로
        g_int.summary = std::to_string(floor) + "층 · " + fp.summary;
        g_siteFloors[a1] = FloorInfo{floor, floors, prog.concept, fp.summary};
        updateCandidateFloor(a1, building);
        char fh[32];
        std::snprintf(fh, sizeof fh, "%.1f m", floorH / 1000.0);
        std::string s = "[층 배치] " + label + " · " + std::to_string(floor) + "/" + std::to_string(floors) + "층(층높이 " + fh + ")\n  " + fp.summary +
            "\n  업종 설정표: " + mj::dump(site::programToJson(prog)) + "\n  객체 " + std::to_string(made.size()) + "개 · 도면층 " + kInteriorLayer +
            (failed ? " · 못 만든 상자 " + std::to_string(failed) : std::string());
        for (const auto& n : fp.notes) s += "\n  ※ " + n;
        s += "\n  가상 배치입니다 — 실제 평면(기둥·코어·창·입구)은 모릅니다. 지우기: interiorclear";
        print(s);
        CAD_ShowMessage((std::to_string(floor) + "층 가상 배치 — " + fp.summary).c_str(), 6.0);
        refreshPanel();
    }

    // ── Claude 로 가게 글 읽기(claude_ai) ────────────────────────────────────
    // 키가 있고 켜져 있으면 글을 Claude 에 보내 설정표로 받는다(작업 스레드). 받는 동안은 nullopt 를 돌려주고,
    // 다 받으면 again() 으로 부른 쪽을 처음부터 다시 돌린다. 키가 없거나 꺼졌거나 실패하면 낱말 표(parseConcept).
    std::map<std::string, site::InteriorProgram> g_aiProg;   // 받은 설정표(~/.lotcad/site_ai_programs.json 에도)
    std::set<std::string> g_aiFailed;                          // 방금 실패한 글 — 다음 한 번은 낱말 표로
    bool g_aiLoaded = false;
    std::string g_aiLast;   // 패널 한 줄: 마지막 설정표를 누가 읽었나

    std::string programLine(const site::InteriorProgram& p) {
        std::string s;
        auto add = [&](const std::string& x) { s += (s.empty() ? "" : " · ") + x; };
        if (p.hasHall) add("홀 " + p.hallUnit.name + (p.hallWant > 0 ? " " + std::to_string(p.hallWant) : std::string(" 들어가는 만큼")));
        for (const auto& r : p.rooms) add(r.label + " " + std::to_string(r.count));
        if (p.lounge) add("라운지");
        if (p.kitchen > 0) add("주방 " + std::to_string(static_cast<int>(std::lround(p.kitchen * 100))) + " %");
        add(p.counter.name);
        return s;
    }

    std::optional<site::InteriorProgram> conceptProgram(const std::string& concept, const std::string& tag, std::function<void()> again) {
        if (!g_aiLoaded) {
            g_aiLoaded = true;
            std::vector<std::pair<std::string, site::InteriorProgram>> saved;
            site::loadAiPrograms(saved);
            for (auto& e : saved) g_aiProg[e.first] = std::move(e.second);
        }
        const bool want = g_ui.settings.useClaude && !site::aiCredentialSource().empty();
        if (want) {
            const auto it = g_aiProg.find(concept);
            if (it != g_aiProg.end()) { g_aiLast = "Claude 가 읽은 설정표(보관)"; return it->second; }
        }
        if (!want || g_aiFailed.erase(concept)) {
            g_aiLast = want ? "낱말 표로 읽음(Claude 실패)" : g_ui.settings.useClaude ? "낱말 표로 읽음(Claude 키 없음)" : "낱말 표로 읽음(Claude 꺼짐)";
            return site::parseConcept(concept);
        }
        if (g_busy) { print(tag + " " + busyText()); return std::nullopt; }
        print(tag + " Claude(" + site::aiCredentialSource() + ")에게 가게 글을 보내 설정표로 받는 중… (보내는 것: 가게 글 한 줄)");
        CAD_ShowMessage("Claude 가 가게 글을 읽는 중…", 3.0);
        runInBackground([concept, tag, again]() -> Finish {
            auto prog = std::make_shared<site::InteriorProgram>();
            auto err = std::make_shared<std::string>();
            const bool ok = site::aiReadConcept(concept, *prog, err.get(), &g_cancel);
            return [=] {
                if (ok) {
                    g_aiProg[concept] = *prog;
                    std::string e;
                    if (!site::saveAiProgram(concept, *prog, &e)) print(tag + " 설정표를 못 남김: " + e);
                    std::string s = tag + " Claude 가 읽은 설정표: " + programLine(*prog);
                    for (const auto& n : prog->notes) s += "\n  ※ " + n;
                    print(s);
                } else {
                    g_aiFailed.insert(concept);
                    print(tag + " Claude 를 못 썼습니다 — " + *err + " → 낱말 표로 읽습니다");
                }
                if (again) again();
            };
        });
        return std::nullopt;
    }

    // ── 후보지마다 고친 인테리어(목록 파일 후보지 "custom") ────────────────────
    // {hallWant, hallClear, lounge, rooms:{방 이름: 개수}, theme} — 가게 글 설정표 위에 덮는다. 패널 ⑤ 에서 바꾼다
    site::InteriorProgram withCustom(site::InteriorProgram p, const mj::Value* cu) {
        if (!cu || cu->kind != mj::Value::Object) return p;
        if (const mj::Value* h = cu->get("hallWant"); h && h->kind == mj::Value::Number) p.hallWant = std::clamp(static_cast<int>(std::lround(h->n)), 0, 60);
        if (const mj::Value* h = cu->get("hallClear"); h && h->kind == mj::Value::Number) p.hallClear = std::clamp(h->n, 0.3, 3.0);
        if (const mj::Value* l = cu->get("lounge"); l && l->kind == mj::Value::Bool) p.lounge = l->b;
        if (const mj::Value* rs = cu->get("rooms"); rs && rs->kind == mj::Value::Object)
            for (auto& r : p.rooms)
                if (const mj::Value* n = rs->get(r.label); n && n->kind == mj::Value::Number) r.count = std::clamp(static_cast<int>(std::lround(n->n)), 0, 12);
        p.theme = cu->str("theme", p.theme);
        // 방 크기(인테리어 편집 탭 — 칸막이 끌기·슬라이더): 깊이는 방 줄 하나라 모든 방에, 폭은 방 이름마다
        if (const mj::Value* d = cu->get("roomD"); d && d->kind == mj::Value::Number)
            for (auto& r : p.rooms) r.d = std::clamp(d->n, 1.8, 8.0);
        if (const mj::Value* ws = cu->get("roomW"); ws && ws->kind == mj::Value::Object)
            for (auto& r : p.rooms)
                if (const mj::Value* w = ws->get(r.label); w && w->kind == mj::Value::Number) r.w = std::clamp(w->n, 1.2, 10.0);
        if (const mj::Value* o = cu->get("orient"); o && o->kind == mj::Value::Object) {   // 배치 방향(인테리어 편집 탭)
            p.entrySide = std::clamp(static_cast<int>(std::lround(o->num("entry", -1))), -1, 3);
            p.roomsFlip = o->get("flip") && o->get("flip")->kind == mj::Value::Bool && o->get("flip")->b;
            p.hallDir = std::clamp(static_cast<int>(std::lround(o->num("hall", 0))), 0, 2);
        }
        return p;
    }

    mj::Value customOfA1(const std::string& a1) {
        std::vector<mj::Value> reg;
        std::string e;
        if (!a1.empty() && site::loadCandidates(reg, &e))
            for (const auto& c : reg)
                if (c.str("a1") == a1) { if (const mj::Value* cu = c.get("custom")) return *cu; }
        return mj::Value();
    }

    // 후보지 custom 의 "pins": {"층": {가구 열쇠: …}} — 손으로 고친 가구(층마다)
    site::Pins pinsOf(const mj::Value& custom, int floor) {
        const mj::Value* all = custom.kind == mj::Value::Object ? custom.get("pins") : nullptr;
        const mj::Value* f = all && all->kind == mj::Value::Object ? all->get(std::to_string(floor)) : nullptr;
        return f ? site::pinsFromJson(*f) : site::Pins{};
    }

    // 패널에 보일 가게 글 설정표 — Claude 를 부르지 않는다(받아 둔 것이 있으면 그것, 없으면 낱말 표)
    site::InteriorProgram panelProgram() {
        if (!g_aiLoaded) {
            g_aiLoaded = true;
            std::vector<std::pair<std::string, site::InteriorProgram>> saved;
            site::loadAiPrograms(saved);
            for (auto& e : saved) g_aiProg[e.first] = std::move(e.second);
        }
        const std::string& concept = g_ui.settings.concept;
        if (g_ui.settings.useClaude && !site::aiCredentialSource().empty()) {
            const auto it = g_aiProg.find(concept);
            if (it != g_aiProg.end()) return it->second;
        }
        return site::parseConcept(concept);
    }

    void startInterior(uint32_t building, const std::string& a1, const std::string& label, int floor, int floors, const std::string& concept) {
        if (g_busy) { print("[층 배치] " + busyText()); return; }
        site::BuildingShape vshape;
        const bool virt = isVirtualKey(a1);
        if (virt && !virtualShapeOf(a1, vshape)) { print("[층 배치] 가상 상자 " + label + " 의 자리를 못 찾았습니다"); return; }
        std::vector<site::ShpFile> files;
        if (!virt) {
            files = dataFiles("[층 배치]");
            if (files.empty()) return;
        }
        const auto read = conceptProgram(concept, "[층 배치]", [=] { startInterior(building, a1, label, floor, floors, concept); });
        if (!read) return;
        const mj::Value custom = customOfA1(a1);   // 패널 ⑤ 에서 이 후보지만 고친 것
        const site::InteriorProgram mine = withCustom(*read, &custom);
        const site::Pins pins = pinsOf(custom, floor);   // 손으로 옮긴·돌린·뺀·복제한 가구
        g_int.building = building;
        g_int.a1 = a1;
        g_int.label = label;
        g_int.floors = floors;
        g_int.floor = floor;
        g_int.concept = concept;
        g_ui.floorText = std::to_string(floor);
        print("[층 배치] " + label + " " + std::to_string(floor) + "층 윤곽을 읽는 중…");
        Ring outline;
        loadOutline(a1, floor, outline);   // 사용자가 고친 외곽이 있으면 그 모양으로
        runInBackground([files = std::move(files), building, a1, label, floor, floors, p = mine, virt, vshape, outline, pins]() -> Finish {
            auto shape = std::make_shared<site::BuildingShape>(vshape);
            auto err = std::make_shared<std::string>();
            const bool ok = virt || site::readBuildingShape(files, a1, *shape, &g_cancel, err.get());
            if (ok && outline.size() >= 3) shape->rings = {outline};
            auto prog = std::make_shared<site::InteriorProgram>(p);
            auto fp = std::make_shared<site::FloorPlan>();
            if (ok) *fp = site::layoutFloor(shape->rings, *prog);
            if (ok && fp->ok && !pins.empty()) site::applyPins(*fp, pins, prog->hasHall ? prog->hallUnit.name : std::string());
            return [=] {
                if (!ok) { print("[층 배치] " + *err); return; }
                if (!fp->ok) { print("[층 배치] " + fp->error); return; }
                placeInterior(building, a1, label, floor, floors, *prog, *fp, *shape);
            };
        });
    }

    void gotConcept(const CAD_EdInputResult* r, void*) {
        if (r->status == CAD_ED_RESULT_CANCEL) return;
        std::string text = inputText(r);
        if (r->status == CAD_ED_RESULT_NONE || text.empty()) text = g_int.concept;
        startInterior(g_int.building, g_int.a1, g_int.label, g_int.floor, g_int.floors, text);
    }

    void gotFloor(const CAD_EdInputResult* r, void*) {
        if (r->status == CAD_ED_RESULT_CANCEL) return;
        const int f = static_cast<int>(r->value);
        if (f < 1 || f > g_int.floors) { print("[층 배치] 층은 1~" + std::to_string(g_int.floors) + " (지상 층수 A26)"); return; }
        g_int.floor = f;
        CAD_EdInputOptions o = {};
        o.size = sizeof o;
        o.flags = CAD_ED_ALLOW_SPACES;
        o.defaultText = g_int.concept.c_str();
        o.onDone = &gotConcept;
        print("[층 배치] 아는 업종: " + site::knownConceptWords() + " — 개수는 낱말 뒤에(리포머 8대, 방 3개)");
        if (CAD_EdGetString(("인테리어 컨셉 <" + g_int.concept + ">:").c_str(), &o) != CAD_OK) print("[층 배치] 물을 수 없습니다: " + lastError());
    }

    void onInterior(void*) {
        if (g_busy) { print("[층 배치] " + busyText()); return; }
        uint32_t building = 0;
        std::string a1, label;
        int floors = 1;
        if (!interiorTarget(building, a1, label, floors)) { print("[층 배치] 건물을 먼저 고르세요 — addr 로 찾거나 SHP 건물을 클릭"); return; }
        if (a1 != g_int.a1) g_int.floor = 1;
        g_int.building = building;
        g_int.a1 = a1;
        g_int.label = label;
        g_int.floors = floors;
        CAD_EdInputOptions o = {};
        o.size = sizeof o;
        o.flags = CAD_ED_NO_ZERO | CAD_ED_NO_NEGATIVE;
        o.hasDefault = true;
        o.defaultValue = std::min(g_int.floor, floors);
        o.onDone = &gotFloor;
        const std::string prompt = "[" + label + "] 층 (1-" + std::to_string(floors) + ") <" + std::to_string(static_cast<int>(o.defaultValue)) + ">:";
        if (CAD_EdGetInteger(prompt.c_str(), &o) != CAD_OK) print("[층 배치] 물을 수 없습니다: " + lastError());
    }

    // 층 표시 — 그 층 바닥·천장 높이에 건물 윤곽선 + "N층" 글(도면층 인테리어(가상), 딱지 interior → interiorclear 로 지워진다)
    void markFloor(uint32_t building, const std::string& a1, const std::string& label, int floor, int floors,
                   const site::BuildingShape& shape) {
        bool exists = false;
        if (CAD_ObjectExists(building, &exists) != CAD_OK || !exists) return;
        CAD_GeVec3 mn{}, mx{};
        if (CAD_EntityGetExtents(building, &mn, &mx) != CAD_OK) return;
        const double bw = shape.box[2] - shape.box[0], bh = shape.box[3] - shape.box[1];
        const double sx = bw > 0.1 ? (mx.x - mn.x) / bw : 1000.0, sy = bh > 0.1 ? (mx.y - mn.y) / bh : 1000.0;
        auto scene = [&](double x, double y, double z) { return CAD_GeVec3{mn.x + (x - shape.box[0]) * sx, mn.y + (y - shape.box[1]) * sy, z}; };
        const double height = mx.z - mn.z;
        const double floorH = height > 1000.0 ? height / floors : kDefaultFloorMm;
        const double z0 = mn.z + (floor - 1) * floorH, z1 = z0 + floorH;
        double prevOpacity = -1;
        removeInterior(a1, floor, &prevOpacity);
        if (prevOpacity < 0) {
            double now = 1.0;
            prevOpacity = CAD_GetObjectOpacity(building, &now) == CAD_OK ? now : 1.0;
            if (interiorLeft(a1)) prevOpacity = 1.0;
        }
        const uint32_t layer = interiorLayer();
        std::vector<uint32_t> made;
        auto tagged = [&](uint32_t id, bool first) {
            CAD_SetColor(id, CAD_Color{0.95, 0.35, 0.10});
            if (layer) CAD_SetObjectLayer(id, layer);
            mj::Value t = mj::Value::object();
            t.set("a1", mj::Value::of(a1));
            t.set("floor", mj::Value::of(static_cast<double>(floor)));
            t.set("marker", mj::Value::flag(true));
            if (first) { t.set("label", mj::Value::of(label)); t.set("prevOpacity", mj::Value::of(prevOpacity)); }
            CAD_SetPluginTag(id, kOwner, "interior", mj::dump(t).c_str());
            made.push_back(id);
        };
        for (double z : {z0 + 30.0, z1 - 30.0}) {
            for (const auto& ring : shape.rings) {
                std::vector<CAD_GeVec3> pts;
                for (const auto& p : ring) pts.push_back(scene(p.first, p.second, z));
                uint32_t id = 0;
                if (pts.size() >= 3 && CAD_CreatePolyline(pts.data(), static_cast<uint32_t>(pts.size()), true, nullptr, &id) == CAD_OK)
                    tagged(id, made.empty());
            }
        }
        const double textH = std::clamp(std::min(mx.x - mn.x, mx.y - mn.y) * 0.08, 800.0, 4000.0);
        uint32_t tid = 0;
        if (CAD_CreateText(CAD_GeVec3{mn.x, mn.y - textH * 1.6, z0 + 30.0}, (std::to_string(floor) + "층").c_str(), textH, nullptr, &tid) == CAD_OK)
            tagged(tid, made.empty());
        if (prevOpacity > 0.3) CAD_SetObjectOpacity(building, 0.25);
        if (!made.empty()) {
            CAD_SetSelection(made.data(), 1, CAD_SELECT_REPLACE);
            CAD_SetView(CAD_VIEW_ISOMETRIC);
            CAD_FocusSelected();
        }
        char fh[96];
        std::snprintf(fh, sizeof fh, "바닥 높이 %.1f m · 층높이 %.1f m", (z0 - mn.z) / 1000.0, floorH / 1000.0);
        print("[층] " + label + " · " + std::to_string(floor) + "/" + std::to_string(floors) + "층 표시(" + fh + ")\n  컨셉을 적으면(패널 ③ 또는 interior) 이 층에 가구를 놓습니다");
        CAD_ShowMessage((std::to_string(floor) + "층").c_str(), 4.0);
        g_siteFloors[a1] = FloorInfo{floor, floors, {}, {}};
        updateCandidateFloor(a1, building);
        refreshPanel();
    }

    void goToFloor(const PendingFloor& pf) {
        uint32_t building = 0;
        std::string a1, label;
        int floors = 1;
        if (!interiorTarget(building, a1, label, floors)) { print("[층] 고른 건물의 속성(A1)을 못 읽었습니다"); return; }
        if (!pf.word.empty()) {
            const int f = pf.word == "\xEC\xA0\x80" ? 1 : pf.word == "\xEA\xB3\xA0" ? floors : std::max(1, (floors + 1) / 2);
            print("[층] 매물이 층을 '" + pf.word + "'으로만 적었습니다 — 건물 " + std::to_string(floors) + "층 중 " + std::to_string(f) +
                  "층으로 가정합니다. 정확한 층을 알면 \"… " + std::to_string(f) + "층\"처럼 적으세요");
            PendingFloor exact = pf;
            exact.word.clear();
            exact.floor = f;
            goToFloor(exact);
            return;
        }
        if (pf.basement) {
            print("[층] 지하 " + std::to_string(pf.floor) + "층 — 건물 자료에 지하 윤곽·높이가 없어 아직 표시·배치를 못 합니다(지상층만)");
            return;
        }
        if (pf.total > 0 && pf.total != floors)
            print("  (적은 총층 " + std::to_string(pf.total) + "층 ≠ 건물 자료 지상 " + std::to_string(floors) + "층 — 매물 표기나 같은 필지의 다른 동일 수 있습니다)");
        if (pf.floor > floors) {
            print("[층] " + std::to_string(pf.floor) + "층은 없습니다 — " + label + " · 지상 " + std::to_string(floors) + "층까지(건물 자료 A26)");
            return;
        }
        if (g_busy) { print("[층] " + busyText()); return; }
        g_ui.floorText = std::to_string(pf.floor);
        g_int.building = building;
        g_int.a1 = a1;
        g_int.label = label;
        g_int.floors = floors;
        g_int.floor = pf.floor;
        if (!pf.concept.empty()) { startInterior(building, a1, label, pf.floor, floors, pf.concept); return; }
        site::BuildingShape vshape;
        const bool virt = isVirtualKey(a1);
        if (virt && !virtualShapeOf(a1, vshape)) { print("[층] 가상 상자의 자리를 못 찾았습니다"); return; }
        std::vector<site::ShpFile> files;
        if (!virt) {
            files = dataFiles("[층]");
            if (files.empty()) return;
        }
        const int floor = pf.floor;
        runInBackground([files = std::move(files), building, a1, label, floor, floors, virt, vshape]() -> Finish {
            auto shape = std::make_shared<site::BuildingShape>(vshape);
            auto err = std::make_shared<std::string>();
            const bool ok = virt || site::readBuildingShape(files, a1, *shape, &g_cancel, err.get());
            return [=] {
                if (!ok) { print("[층] 윤곽을 못 읽었습니다: " + *err); return; }
                markFloor(building, a1, label, floor, floors, *shape);
            };
        });
    }

    void clearInteriorOf(uint32_t building, const std::string& a1, const std::string& label) {
        double prev = -1;
        const int n = removeInterior(a1, 0, &prev);
        bool exists = false;
        if (n > 0 && CAD_ObjectExists(building, &exists) == CAD_OK && exists) CAD_SetObjectOpacity(building, prev > 0 ? prev : 1.0);
        print(n ? "[층 배치] " + label + " 배치 " + std::to_string(n) + "개를 지웠습니다" : "[층 배치] " + label + " 에 배치가 없습니다");
        if (g_int.a1 == a1) g_int.summary.clear();
        if (n > 0) { g_siteFloors.erase(a1); updateCandidateFloor(a1, building); }
        refreshPanel();
    }

    void onInteriorClear(void*) {
        uint32_t building = 0;
        std::string a1, label;
        int floors = 1;
        if (!interiorTarget(building, a1, label, floors)) { print("[층 배치] 지울 건물(또는 배치 객체)을 고르세요"); return; }
        clearInteriorOf(building, a1, label);
    }

    // ── 가게 분석 — 모든 후보지에 같은 가게(예시 HTML 의 접근) ───────────────
    // 설정의 가게 컨셉(g_ui.settings.concept)을 후보지마다 그 층(안 정했으면 1층)에 가상 배치해 홀 가구 대수를 세고(규모),
    // 상가정보로 반경 안 같은 업종 가게를 센다(경쟁) → 후보지 store · competition. 장면에 열린 후보지 건물에는 실제로 배치한다.
    struct AnalysisItem {
        std::string letter, a1, sido, label;
        int floor = 1, floors = 0;
        double cx = 0, cy = 0, radius = 500;
        bool virt = false;              // 건물 자료에 없는 건물 — 가상 상자 윤곽
        site::BuildingShape vshape;
        Ring outline;                   // 사용자가 고친 그 층 외곽(없으면 비움)
        site::Pins pins;                // 손으로 고친 가구(그 층)
        site::InteriorProgram prog;     // 가게 글 설정표 + 이 후보지만 고친 것(custom)
        std::vector<site::ShpFile> resFiles;   // 주민 몫을 잴 건물 자료(비면 이미 있음 — 다시 안 잼)
        bool access = false;                   // 교통(버스·전철·주차·언덕)을 잰다
        site::access::Sources acc;             // 그 자료(땅 높이는 작업 스레드에서 받는다)
    };
    // 주민 표적의 몫 — 반경 안 주거 연면적 ÷ 그 법정동 전체 주거 연면적(동마다). 몫만 남기고 사람 수는 셀 때 인구 자료로(성·연령을 바꿔도 다시 안 훑게)
    struct ResidentShare { std::string code; double inArea = 0, allArea = 0; };
    struct ResidentScan { bool ok = false; std::vector<ResidentShare> dongs; double dist = 0, area = 0; std::string err; };
    ResidentScan scanResidents(const std::vector<site::ShpFile>& files, double cx, double cy, double r) {
        ResidentScan rs;
        std::string e;
        const auto bs = site::buildingsWithin(files, cx, cy, r, &g_cancel, &e);
        std::map<std::string, double> in;
        double wd = 0;
        for (const auto& b : bs) {
            if (!site::isResidentialUsage(b.usage) || b.pnu.size() < 10 || b.area <= 0) continue;
            in[b.pnu.substr(0, 10)] += b.area;
            wd += b.area * b.dist;
            rs.area += b.area;
        }
        rs.dist = rs.area > 0 ? wd / rs.area : 0;
        std::set<std::string> codes;
        for (const auto& kv : in) codes.insert(kv.first);
        const auto all = codes.empty() ? std::map<std::string, double>{} : site::residentialAreaByDong(files, codes, &g_cancel, &e);
        for (const auto& [code, a] : in) {
            const auto f = all.find(code);
            rs.dongs.push_back({code, a, std::max(a, f == all.end() ? a : f->second)});
        }
        rs.ok = !g_cancel;
        rs.err = e;
        return rs;
    }
    mj::Value residentsJson(const ResidentScan& rs, double radius) {
        mj::Value j = mj::Value::object();
        j.set("radius", mj::Value::of(radius));
        j.set("dist", mj::Value::of(std::round(rs.dist)));
        j.set("area", mj::Value::of(std::round(rs.area)));
        mj::Value ds = mj::Value::array();
        for (const auto& d : rs.dongs) {
            mj::Value e = mj::Value::object();
            e.set("code", mj::Value::of(d.code));
            e.set("in", mj::Value::of(std::round(d.inArea)));
            e.set("all", mj::Value::of(std::round(d.allArea)));
            ds.a.push_back(std::move(e));
        }
        j.set("dongs", std::move(ds));
        return j;
    }
    struct AnalysisOut { bool shapeOk = false; site::BuildingShape shape; site::FloorPlan fp, raw; site::Competition comp; std::string err;
                         ResidentScan res; site::access::Scan acc; bool accOk = false; std::string accErr; };   // raw = 고정 반영 전(보고서 평면)
    bool g_shopImportTried = false;
    std::string g_compLabels;   // 마지막 분석에서 경쟁으로 센 업종(④ 에 보임) — "필라테스·요가 · 피부 관리실"
    std::string g_focusAfter;                    // 분석이 끝나면 이 후보지로(패널 층 단추)
    void focusCandidate(const std::string& letter);

    std::string shopNeedText() {
        return "경쟁 가게 자료가 없습니다 — 공공데이터포털 '소상공인시장진흥공단_상가(상권)정보'(data.go.kr 15083033, 로그인 없이 받음) zip 을 "
               "다운로드 폴더에 두면 자동으로 풉니다";
    }

    void finishAnalysis(const std::vector<AnalysisItem>& items, const std::vector<AnalysisOut>& outs, const site::InteriorProgram& prog,
                        const std::vector<site::CompetitorClass>& classes, bool hadShops, bool quiet, bool layoutOnly) {
        std::vector<mj::Value> registry;
        std::string err;
        if (!site::loadCandidates(registry, &err)) { print("[가게] " + err); return; }
        std::string lines;
        for (std::size_t i = 0; i < items.size(); ++i) {
            const auto& it = items[i];
            const auto& o = outs[i];
            for (auto& c : registry) {
                if (c.str("letter") != it.letter || c.str("a1") != it.a1) continue;
                std::string line = "  " + it.letter + " " + std::to_string(it.floor) + "층: ";
                if (o.shapeOk && o.fp.ok) {
                    mj::Value st = mj::Value::object();
                    st.set("concept", mj::Value::of(it.prog.concept));
                    st.set("reader", mj::Value::of(it.prog.source));
                    st.set("floor", mj::Value::of(static_cast<double>(it.floor)));
                    if (it.prog.hasHall) {
                        mj::Value h = mj::Value::object();
                        h.set("name", mj::Value::of(it.prog.hallUnit.name));
                        h.set("count", mj::Value::of(static_cast<double>(o.fp.hallPlaced)));
                        st.set("hall", std::move(h));
                    }
                    mj::Value rooms = mj::Value::array();
                    for (const auto& rp : o.fp.roomsPlaced) {
                        mj::Value e = mj::Value::object();
                        e.set("label", mj::Value::of(rp.first));
                        e.set("count", mj::Value::of(static_cast<double>(rp.second)));
                        rooms.a.push_back(std::move(e));
                    }
                    st.set("rooms", std::move(rooms));
                    st.set("area", mj::Value::of(std::round(o.fp.usableArea)));
                    st.set("zoned", mj::Value::flag(o.fp.zoned));
                    st.set("summary", mj::Value::of(o.fp.summary));
                    if (o.raw.ok) st.set("plan", site::planToJson(o.raw));   // 보고서 평면도 — 고정 가구는 그릴 때 custom pins 로
                    c.set("store", std::move(st));
                    line += o.fp.summary;
                } else {
                    c.erase("store");
                    line += "배치 못 함 — " + (o.shapeOk ? o.fp.error : o.err);
                }
                if (layoutOnly) {
                    // 배치만 다시 — 경쟁 가게는 그대로 둔다
                } else if (o.comp.ok) {
                    mj::Value cp = mj::Value::object();
                    cp.set("month", mj::Value::of(o.comp.month));
                    cp.set("radius", mj::Value::of(it.radius));
                    mj::Value counts = mj::Value::object(), labels = mj::Value::object();
                    std::string ct;
                    for (const auto& cc : classes) {
                        const auto f = o.comp.counts.find(cc.cls);
                        const int n = f == o.comp.counts.end() ? 0 : f->second;
                        counts.set(cc.cls, mj::Value::of(static_cast<double>(n)));
                        labels.set(cc.cls, mj::Value::of(cc.label));
                        ct += (ct.empty() ? "" : " · ") + cc.label + " " + std::to_string(n);
                    }
                    cp.set("counts", std::move(counts));
                    cp.set("labels", std::move(labels));
                    mj::Value list = mj::Value::array();
                    for (const auto& n : o.comp.nearest) {
                        mj::Value e = mj::Value::object();
                        e.set("cls", mj::Value::of(n.cls));
                        e.set("name", mj::Value::of(n.name));
                        e.set("floor", mj::Value::of(n.floor));
                        e.set("where", mj::Value::of(n.where));
                        e.set("dist", mj::Value::of(std::round(n.dist)));
                        list.a.push_back(std::move(e));
                    }
                    cp.set("nearest", std::move(list));
                    c.set("competition", std::move(cp));
                    line += " · 경쟁 " + ct;
                } else {
                    c.erase("competition");
                }
                if (o.accOk) {
                    c.set("access", site::access::toJson(o.acc));
                    const std::string sm = site::access::summary(*c.get("access"));
                    if (!sm.empty()) line += " · 교통 " + sm;
                } else if (!o.accErr.empty()) line += " · 교통 못 잼(" + o.accErr + ")";
                if (o.res.ok) {
                    c.set("residents", residentsJson(o.res, it.radius));
                    const double rt = site::residentTargetOf(c, g_ui.settings);
                    if (rt >= 0) line += " · 주민 표적 " + withCommas(rt) + "명";
                } else if (!o.res.err.empty()) line += " · 주민 못 셈(" + o.res.err + ")";
                lines += "\n" + line;
            }
        }
        if (!site::saveCandidates(registry, &err)) { print("[가게] " + err); return; }
        if (layoutOnly) print("[인테리어] 고친 대로 다시 배치했습니다" + lines);
        else print("[가게] " + prog.concept + " — 후보지 " + std::to_string(items.size()) + "곳에 배치·경쟁 가게를 셌습니다" + lines);
        if (!layoutOnly) {
            g_compLabels.clear();
            for (const auto& cc : classes) g_compLabels += (g_compLabels.empty() ? "" : " · ") + cc.label;
        }
        if (layoutOnly) {}
        else if (classes.empty()) print("  (경쟁으로 셀 업종을 모릅니다 — ④ 업종 칸에 적고 Enter, 예: 치킨 · 편의점 · 국밥 · 입시학원)");
        else if (!hadShops) print("  " + shopNeedText());
        CAD_Post([](void*) { syncLayoutOnTabChange(); }, nullptr);   // 분석하는 동안 탭을 바꿨으면 그 탭도(같은 탭이면 아무것도 안 함)
        // 장면에 열린 후보지 건물에는 실제로 놓는다
        const auto byA1 = sceneIdsByA1();
        int placed = 0;
        for (std::size_t i = 0; i < items.size(); ++i) {
            const auto& o = outs[i];
            if (!o.shapeOk || !o.fp.ok) continue;
            std::vector<uint32_t> ids;
            if (items[i].virt) ids = sceneIdsOfKey(items[i].a1);
            else if (auto f = byA1.find(items[i].a1); f != byA1.end()) ids = f->second;
            if (ids.empty()) continue;
            int floors = items[i].floors;
            if (floors <= 0) floors = floorsOf(ids.front());
            if (items[i].floor > std::max(1, floors)) continue;
            g_keepView = layoutOnly;
            placeInterior(ids.front(), items[i].a1, items[i].label, items[i].floor, std::max(1, floors), items[i].prog, o.fp, o.shape);
            g_keepView = false;
            ++placed;
        }
        if (layoutOnly) {
            if (!placed) print("  이 탭에는 그 건물이 없어 목록에만 남겼습니다 — 이름을 누르면 가서 놓습니다");
            refreshPanel();
            CAD_Post(&relayNext, nullptr);
            return;
        }
        if (placed) print("  장면에 열린 후보지 " + std::to_string(placed) + "곳에는 가구를 놓았습니다(인테리어(가상) 도면층)");
        if (!quiet || placed) CAD_ShowMessage(("가게 분석: 후보지 " + std::to_string(items.size()) + "곳").c_str(), 4.0);
        refreshPanel();
        if (!g_focusAfter.empty()) {   // 패널에서 층을 바꾼 후보지로 돌아간다
            const std::string L = g_focusAfter;
            g_focusAfter.clear();
            focusCandidate(L);
        }
    }

    // 경쟁으로 셀 업종 — ④ 업종 칸에 고른 소분류 > 컨셉 낱말(필라테스·카페 … 8가지 표) > 컨셉 글에서 맞는 소분류(상가정보 247가지)
    std::vector<site::CompetitorClass> competitorClassesFor(const site::InteriorProgram& prog) {
        const std::string& ind = g_ui.settings.industry;
        if (!ind.empty() && site::isShopClass(ind)) return {{ind, ind}};
        auto cl = site::competitorClasses(prog);
        if (!cl.empty()) return cl;
        const std::string g = site::guessIndustry(g_ui.settings.concept);
        if (!g.empty()) return {{g, g}};
        return {};
    }

    std::vector<site::ShpFile> filesAt(const std::string& sido, double x, double y, double margin = 3000.0);
    void startAnalysis(bool quiet, const std::string& only, bool layoutOnly) {
        if (g_busy) { if (!quiet || layoutOnly) print("[가게] " + busyText()); return; }
        std::vector<mj::Value> cands;
        std::string err;
        if (!site::loadCandidates(cands, &err)) { print("[가게] " + err); return; }
        if (cands.empty()) { if (!quiet) print("[가게] 후보지가 없습니다 — 주소로 찾고 주변 고객을 골라 저장하면 생깁니다"); return; }
        if (site::geo::enabled()) {   // 칸 방식 — 후보지마다 반경 둘레(경쟁 가게·주민)를 먼저
            std::vector<std::array<double, 3>> pts;
            for (const auto& c : cands) {
                if (!only.empty() && c.str("letter") != only) continue;
                const auto& ce = c.arr("centre");
                if (ce.size() >= 2 && ce[0].n != 0) pts.push_back({ce[0].n, ce[1].n, c.num("radius", 500)});
            }
            if (!tilesReady(layoutOnly ? "[인테리어]" : "[가게]", pts, [quiet, only, layoutOnly] { startAnalysis(quiet, only, layoutOnly); })) return;
        }
        auto shops = site::findShopFiles(loadDirs());
        if (!g_shopImportTried && !layoutOnly && !site::geo::enabled()) {   // 다운로드 폴더의 새 상가정보 zip — 한 번 풀고 다시
            const std::string zip = site::findNewShopZip(shops, loadDirs());
            if (!zip.empty()) {
                g_shopImportTried = true;
                const std::string root = loadDirs().front();
                print("[가게] 상가정보를 푸는 중: " + std::filesystem::u8path(zip).filename().u8string());
                g_importing = true;
                runInBackground([zip, root, quiet]() -> Finish {
                    auto dir = std::make_shared<std::string>();
                    auto e = std::make_shared<std::string>();
                    const bool ok = site::extractShopZip(zip, root, dir.get(), e.get());
                    return [ok, dir, e, quiet] {
                        g_importing = false;
                        print(ok ? "[가게] 상가정보 → " + *dir : "[가게] 상가정보를 못 풀었습니다: " + *e);
                        startAnalysis(quiet);
                    };
                });
                return;
            }
        }
        const auto read = conceptProgram(g_ui.settings.concept, "[가게]", [quiet, only, layoutOnly] { startAnalysis(quiet, only, layoutOnly); });
        if (!read) return;   // Claude 가 읽는 중 — 끝나면 다시 들어온다
        const site::InteriorProgram prog = *read;
        const auto classes = competitorClassesFor(prog);
        const auto files = dataIndex().all();
        // 교통 자료 — 오픈스트리트맵 정류장·역·주차장(Geofabrik 한국 자료) · 공공 주차장 CSV. 칸 방식이면 작업 스레드에서 후보지 둘레
        // transport·parking 칸을 받아 같은 모양으로 엮는다(geo::accessFiles), 아니면 이 PC 자료 폴더에서
        site::access::Sources accSrc;
        if (!layoutOnly && !site::geo::enabled()) {
            const auto dirs = loadDirs();
            accSrc.transport = site::findOsmFile(dirs, "gis_osm_transport_free_1.shp");
            accSrc.parkPoints = site::findOsmFile(dirs, "gis_osm_traffic_free_1.shp");
            accSrc.parkAreas = site::findOsmFile(dirs, "gis_osm_traffic_a_free_1.shp");
            accSrc.parkCsv = site::access::findParkingCsv(dirs);
        }
        std::vector<AnalysisItem> items;
        for (const auto& c : cands) {
            if (!only.empty() && c.str("letter") != only) continue;
            AnalysisItem it;
            it.prog = withCustom(prog, c.get("custom"));
            it.letter = c.str("letter");
            it.a1 = c.str("a1");
            it.label = c.str("address");
            it.floor = std::max(1, static_cast<int>(c.num("floor", 1)));
            it.floors = static_cast<int>(c.num("floors"));
            const auto& ce = c.arr("centre");
            if (ce.size() >= 2) { it.cx = ce[0].n; it.cy = ce[1].n; }
            it.radius = c.num("radius", 500);
            it.sido = site::sidoOfWord(it.label.substr(0, it.label.find(' ')));
            if (const mj::Value* vj = c.get("virtual")) {
                const VSite vs = vsiteFrom(*vj);
                it.virt = true;
                it.vshape = vsiteShape(vs);
                if (!vs.sido.empty()) it.sido = vs.sido;
                if (it.floors <= 0) it.floors = vs.floors;
            }
            loadOutline(it.a1, it.floor, it.outline);
            if (const mj::Value* cu = c.get("custom")) it.pins = pinsOf(*cu, it.floor);
            {   // 주민 몫 — 없거나 반경이 바뀌었으면
                const mj::Value* rj = c.get("residents");
                if (!layoutOnly && it.cx != 0 && (!rj || std::fabs(rj->num("radius") - it.radius) > 0.5))
                    it.resFiles = filesAt(it.sido, it.cx, it.cy);
            }
            if (!layoutOnly && it.cx != 0) {
                it.access = true;
                it.acc = accSrc;
                it.acc.buildings = filesAt(it.sido, it.cx, it.cy, site::access::kParkR + 200);
            }
            if (!it.a1.empty()) items.push_back(std::move(it));
        }
        if (layoutOnly && items.empty()) { print("[인테리어] " + only + " 가 목록에 없습니다"); return; }
        if (layoutOnly) print("[인테리어] " + only + " — 고친 대로 다시 배치하는 중…");
        else if (!quiet || items.size() > 0)
            print("[가게] " + prog.concept + " → 후보지 " + std::to_string(items.size()) + "곳에 배치하고 경쟁 가게를 세는 중… (설정표: " + g_aiLast + ")");
        const bool hadShops = !shops.empty();
        runInBackground([items, prog, classes, files, shops, hadShops, quiet, layoutOnly]() -> Finish {
            auto outs = std::make_shared<std::vector<AnalysisOut>>(items.size());
            for (std::size_t i = 0; i < items.size() && !g_cancel; ++i) {
                auto& o = (*outs)[i];
                if (items[i].virt) { o.shape = items[i].vshape; o.shapeOk = true; }
                else o.shapeOk = site::readBuildingShape(files, items[i].a1, o.shape, &g_cancel, &o.err);
                if (o.shapeOk && items[i].outline.size() >= 3) o.shape.rings = {items[i].outline};
                if (o.shapeOk) o.fp = site::layoutFloor(o.shape.rings, items[i].prog);
                if (o.shapeOk && o.fp.ok) o.raw = o.fp;
                if (o.shapeOk && o.fp.ok && !items[i].pins.empty())
                    site::applyPins(o.fp, items[i].pins, items[i].prog.hasHall ? items[i].prog.hallUnit.name : std::string());
                if (!items[i].resFiles.empty()) o.res = scanResidents(items[i].resFiles, items[i].cx, items[i].cy, items[i].radius);
                if (items[i].access && !g_cancel) {
                    site::access::Sources src = items[i].acc;
                    site::ground::Grid grid;
                    std::string ge;
                    const double R = std::clamp(items[i].radius, 300.0, 1000.0) + 100;
                    if (site::ground::load(items[i].cx - R, items[i].cy - R, items[i].cx + R, items[i].cy + R, grid, &ge) && !grid.empty()) src.ground = &grid;
                    if (site::geo::enabled()) {   // 칸 방식 — 정류장·역(역은 3 km 까지 찾음) · 주차장 칸
                        const double B = site::access::kRailZero * 2 + 100;
                        site::geo::AccessFiles af;
                        std::string ae;
                        site::geo::accessFiles(items[i].cx - B, items[i].cy - B, items[i].cx + B, items[i].cy + B, af, &ae);
                        src.transport = af.transport;
                        src.parkPoints = af.parkPoints;
                        src.parkAreas = af.parkAreas;
                        src.parkCsv = af.parkCsv;
                        if (!ae.empty()) o.accErr += (o.accErr.empty() ? "" : " · ") + ae;
                    }
                    o.acc = site::access::measure(src, items[i].cx, items[i].cy, items[i].radius, &g_cancel, &o.accErr);
                    o.accOk = !g_cancel && (o.acc.transit || o.acc.parking || o.acc.hill);
                }
                if (!layoutOnly && !classes.empty() && !shops.empty() && items[i].cx != 0)
                    o.comp = site::countCompetitors(site::shopFilesFor(shops, items[i].sido.empty() ? "11" : items[i].sido), classes, items[i].cx,
                                                    items[i].cy, items[i].radius, 10, &g_cancel);
            }
            return [items, outs, prog, classes, hadShops, quiet, layoutOnly] { finishAnalysis(items, *outs, prog, classes, hadShops, quiet, layoutOnly); };
        });
    }

    void gotStoreConcept(const CAD_EdInputResult* r, void*) {
        if (r->status == CAD_ED_RESULT_CANCEL) return;
        const std::string text = inputText(r);
        if (r->status != CAD_ED_RESULT_NONE && !text.empty() && text != g_ui.settings.concept) {
            g_ui.settings.concept = text;
            std::string err;
            if (!site::saveSettings(g_ui.settings, &err)) print("[가게] 설정을 못 썼습니다: " + err);
        }
        startAnalysis(false);
    }

    // "여성 25-49", "남녀 30~59세", "여 20 39" → 고객 성별·연령대
    void gotAudience(const CAD_EdInputResult* r, void*) {
        if (r->status == CAD_ED_RESULT_CANCEL) return;
        const std::string t = inputText(r);
        site::Audience& au = g_ui.settings.audience;
        if (r->status != CAD_ED_RESULT_NONE && !t.empty()) {
            if (t.find("남녀") != std::string::npos || t.find("모두") != std::string::npos || t.find("전체") != std::string::npos) au.sex = 0;
            else if (t.find("여") != std::string::npos) au.sex = 2;
            else if (t.find("남") != std::string::npos) au.sex = 1;
            std::vector<int> nums;
            for (std::size_t i = 0; i < t.size();) {
                if (!std::isdigit(static_cast<unsigned char>(t[i]))) { ++i; continue; }
                std::size_t j = i;
                while (j < t.size() && std::isdigit(static_cast<unsigned char>(t[j]))) ++j;
                nums.push_back(std::atoi(t.substr(i, j - i).c_str()));
                i = j;
            }
            if (nums.size() >= 2) { au.ageMin = std::min(nums[0], nums[1]); au.ageMax = std::max(nums[0], nums[1]); }
            else if (nums.size() == 1) { au.ageMin = nums[0]; au.ageMax = nums[0] + 9; }   // "30대" 처럼 하나면 그 10년
            std::string err;
            if (!site::saveSettings(g_ui.settings, &err)) print("[고객] 설정을 못 썼습니다: " + err);
        }
        std::vector<mj::Value> cands;
        std::string err, s = "[고객] " + au.text();
        if (site::loadCandidates(cands, &err))
            for (const auto& c : cands) {
                std::string region;
                const double share = site::audienceShareOf(c, g_ui.settings, &region);
                s += "\n  " + c.str("letter") + " " + (share >= 0 ? region + " 20~64세 중 " + withCommas(share * 100) + " % → 표적 " +
                                                                  withCommas(site::targetOf(c, g_ui.settings)) + "명"
                                                            : std::string("인구 자료에서 시·군·구를 못 찾음 — 가정 비율"));
            }
        print(s);
        refreshPanel();
    }

    void onSiteAudience(void*) {
        CAD_EdInputOptions o = {};
        o.size = sizeof o;
        o.flags = CAD_ED_ALLOW_SPACES;
        o.onDone = &gotAudience;
        const std::string now = g_ui.settings.audience.text();
        if (CAD_EdGetString(("고객 성별·연령대 (예: 여성 25-49, 남녀 30~59, 여 30대) <" + now + ">:").c_str(), &o) != CAD_OK)
            print("[고객] 물을 수 없습니다: " + lastError());
    }

    void onSiteAnalyze(void*) {
        CAD_EdInputOptions o = {};
        o.size = sizeof o;
        o.flags = CAD_ED_ALLOW_SPACES;
        o.defaultText = g_ui.settings.concept.c_str();
        o.onDone = &gotStoreConcept;
        print("[가게] 할 가게를 한 줄로 — 모든 후보지에 같이 배치하고 경쟁 가게를 셉니다. 아는 업종: " + site::knownConceptWords());
        if (CAD_EdGetString(("할 가게 <" + g_ui.settings.concept + ">:").c_str(), &o) != CAD_OK) print("[가게] 물을 수 없습니다: " + lastError());
    }

    // ── siteai — Claude 연동 ────────────────────────────────────────────────
    std::string aiStatus() {
        const std::string src = site::aiCredentialSource();
        return std::string("Claude ") + (g_ui.settings.useClaude ? "켜짐" : "꺼짐") + " · " +
               (src.empty() ? std::string("키 없음") : src + (site::aiKeyHint().empty() ? std::string() : " " + site::aiKeyHint()));
    }

    void saveSettingsOrSay(const char* tag) {
        std::string e;
        if (!site::saveSettings(g_ui.settings, &e)) print(std::string(tag) + " 설정을 못 썼습니다: " + e);
    }

    void aiKeyFromClipboard() {
        std::string clip, e;
        if (!site::readClipboard(clip, &e)) { print("[Claude] " + e); return; }
        if (!site::saveAiKey(clip, &e)) { print("[Claude] 클립보드의 글을 키로 못 씀 — " + e + ". Console 에서 키를 복사한 뒤 다시"); return; }
        g_ui.settings.useClaude = true;
        saveSettingsOrSay("[Claude]");
        print("[Claude] 키를 " + site::aiKeyPath() + " (본인만 읽기)에 저장했습니다 " + site::aiKeyHint() +
              " — 클립보드에는 아직 남아 있으니 다른 글을 복사해 덮어 두세요");
    }

    void gotAi(const CAD_EdInputResult* r, void*) {
        if (r->status == CAD_ED_RESULT_CANCEL) return;
        std::string t = inputText(r);
        while (!t.empty() && t.back() == ' ') t.pop_back();
        while (!t.empty() && t.front() == ' ') t.erase(t.begin());
        if (t.rfind("sk-", 0) == 0 || t.size() > 24) {
            print("[Claude] 명령줄에 친 키는 기록에 남을 수 있어 받지 않았습니다 — 키를 복사한 뒤 siteai → 키");
            return;
        }
        std::string e;
        if (t == "키" || t == "붙여넣기") aiKeyFromClipboard();
        else if (t == "지우기") print(site::clearAiKey(&e) ? "[Claude] 키 파일을 지웠습니다" : "[Claude] " + e);
        else if (t == "끄기") { g_ui.settings.useClaude = false; saveSettingsOrSay("[Claude]"); }
        else if (t == "켜기") { g_ui.settings.useClaude = true; saveSettingsOrSay("[Claude]"); }
        else if (t == "다시") {
            g_aiProg.clear();
            g_aiFailed.clear();
            print(site::clearAiPrograms(&e) ? "[Claude] 보관한 설정표를 지웠습니다 — 다음 분석 때 다시 읽습니다" : "[Claude] " + e);
        } else if (!t.empty()) print("[Claude] 모르는 말: " + t + " (키 · 지우기 · 끄기 · 켜기 · 다시)");
        print("[Claude] " + aiStatus() + (site::aiCredentialSource().empty() ? " — Console(platform.claude.com)에서 API 키를 만들어 복사한 뒤 siteai → 키" : ""));
        refreshPanel();
    }

    void onSiteAi(void*) {
        print("[Claude] " + aiStatus() + "\n  할 가게 글을 Claude(claude-opus-5-5)가 업종 설정표로 읽습니다 — 보내는 것은 가게 글 한 줄뿐(주소·후보지는 안 보냄)."
              "\n  키 = 클립보드의 API 키 저장 · 지우기 = 키 파일 지움 · 끄기/켜기 · 다시 = 보관한 설정표를 지우고 다시 읽기");
        CAD_EdInputOptions o = {};
        o.size = sizeof o;
        o.onDone = &gotAi;
        if (CAD_EdGetString("Claude [키/지우기/끄기/켜기/다시] <상태만>:", &o) != CAD_OK) print("[Claude] 물을 수 없습니다: " + lastError());
    }

    // ── 건물 자료에 없는 건물 — 가상 상자 세우기 ───────────────────────────
    // 그 자리를 담은 건물 자료 파일을 열고(둘레가 보이게), 가까운 실제 건물 하나로 파일 좌표 ↔ 장면 좌표를 맞춰 상자를 세운다.
    const char* kVirtualLayer = "후보지(가상 건물)";
    static const uint32_t kBoxIdx[36] = {0, 2, 1, 0, 3, 2, 4, 5, 6, 4, 6, 7, 0, 1, 5, 0, 5, 4,
                                         1, 2, 6, 1, 6, 5, 2, 3, 7, 2, 7, 6, 3, 0, 4, 3, 4, 7};

    // 그 시도 자료 중 (x,y) 둘레 margin m 안에 걸치는 .shp(머리 상자로) — 받은 묶음은 시·군마다 한 파일이라
    // 경계 가까운 후보지는 반경이 옆 시·군 파일로 넘어간다(옆 파일도 같이). 상자가 겹쳐도 반경 찾기가 거리로 다시 가린다
    std::vector<site::ShpFile> filesAt(const std::string& sido, double x, double y, double margin) {
        const auto idx = dataIndex();
        const auto files = sido.empty() ? idx.all() : idx.forRegions({sido});
        std::vector<site::ShpFile> in, near;   // 그 점을 담은 파일이 앞(열기·지도 범위는 앞 파일부터)
        double b[4];
        for (const auto& f : files) {
            if (!shpBox(f.shp, b)) continue;
            if (x >= b[0] && x <= b[2] && y >= b[1] && y <= b[3]) in.push_back(f);
            else if (x >= b[0] - margin && x <= b[2] + margin && y >= b[1] - margin && y <= b[3] + margin) near.push_back(f);
        }
        in.insert(in.end(), near.begin(), near.end());
        return in;
    }

    bool openAround(const site::ShpFile& f, double x, double y, double r, const char* tag) {
        char cmd[2048];
        std::snprintf(cmd, sizeof cmd, "open \"%s\" %.2f,%.2f %.0f", f.shp.c_str(), x, y, r);
        print(std::string(tag) + " 여는 중: " + std::filesystem::u8path(f.shp).filename().u8string() + " 반경 " +
              std::to_string(static_cast<int>(r)) + " m");
        if (CAD_ExecuteCommand(cmd) != CAD_OK) { print(std::string(tag) + " 열기 실패: " + lastError()); return false; }
        paintUsageLayers(f.shp);
        return true;
    }

    void removeVirtualMarker(const std::string& key) {
        for (uint32_t id : allObjectIds()) {
            bool has = false;
            if (CAD_HasPluginTag(id, &has) != CAD_OK || !has || tagText(&CAD_GetPluginTagOwner, id) != kOwner) continue;
            const std::string type = tagText(&CAD_GetPluginTagType, id);
            if (type != "vsite" && type != "vsitetext" && type != "site") continue;
            mj::Value v;
            if (!mj::parse(tagText(&CAD_GetPluginTagData, id), v)) continue;
            const mj::Value* vv = type == "site" ? v.get("virtual") : &v;
            if (vv && vv->str("key") == key) CAD_DeleteObject(id);
        }
    }

    void placeVirtualSite(const VSite& vs, const site::ShpFile& file, const std::vector<site::Building>& near,
                          const std::vector<site::BuildingShape>& shapes, const std::function<void(uint32_t)>& then) {
        if (shapes.empty()) { print("[주소] 그 자리 2 km 안에 건물 자료가 없어 장면 좌표를 맞출 수 없습니다 — 가상 상자를 못 세웠습니다"); return; }
        auto findRef = [&](uint32_t& id, std::size_t& k) {
            const auto byA1 = sceneIdsByA1();
            for (k = 0; k < shapes.size(); ++k) {
                auto it = byA1.find(near[k].a1);
                if (it != byA1.end() && !it->second.empty()) { id = it->second.front(); return true; }
            }
            return false;
        };
        uint32_t ref = 0;
        std::size_t k = 0;
        if (!findRef(ref, k)) {
            // 기준 건물이 멀면(새 동네) 그 건물까지 닿게 엽니다
            const double r = std::max(kOpenRadiusM, std::ceil((near.empty() ? 0.0 : near.front().dist) + 100.0));
            if (!openAround(file, vs.x, vs.y, r, "[주소]")) return;
            if (!findRef(ref, k)) { print("[주소] 열었지만 둘레 건물을 장면에서 못 찾았습니다 — 가상 상자를 못 세웠습니다"); return; }
        }
        CAD_GeVec3 mn{}, mx{};
        if (CAD_EntityGetExtents(ref, &mn, &mx) != CAD_OK) { print("[주소] 둘레 건물 범위를 못 읽었습니다: " + lastError()); return; }
        const double* sb = shapes[k].box;
        const double bw = sb[2] - sb[0], bh = sb[3] - sb[1];
        const double sx = bw > 0.1 ? (mx.x - mn.x) / bw : 1000.0, sy = bh > 0.1 ? (mx.y - mn.y) / bh : 1000.0;
        auto scene = [&](double x, double y, double z) { return CAD_GeVec3{mn.x + (x - sb[0]) * sx, mn.y + (y - sb[1]) * sy, z}; };
        removeVirtualMarker(vs.key);
        const auto shape = vsiteShape(vs);
        const double* b = shape.box;
        const double z0 = mn.z, z1 = z0 + vs.floors * kDefaultFloorMm;
        const double xs[4] = {b[0], b[2], b[2], b[0]}, ys[4] = {b[1], b[1], b[3], b[3]};
        CAD_GeVec3 pts[8];
        for (int i = 0; i < 4; ++i) { pts[i] = scene(xs[i], ys[i], z0); pts[i + 4] = scene(xs[i], ys[i], z1); }
        uint32_t id = 0;
        if (CAD_CreateMesh(pts, 8, kBoxIdx, 36, nullptr, nullptr, &id) != CAD_OK) { print("[주소] 가상 상자를 못 만들었습니다: " + lastError()); return; }
        uint32_t layer = 0;
        if (CAD_FindLayer(kVirtualLayer, &layer) != CAD_OK) CAD_CreateLayer(kVirtualLayer, &layer);
        CAD_SetColor(id, CAD_Color{0.95, 0.55, 0.15});
        CAD_SetObjectOpacity(id, 0.6);
        if (layer) CAD_SetObjectLayer(id, layer);
        CAD_SetPluginTag(id, kOwner, "vsite", mj::dump(vsiteJson(vs)).c_str());
        mj::Value small = mj::Value::object();
        small.set("key", mj::Value::of(vs.key));
        const double textH = std::clamp(std::min(vs.w, vs.d) * 1000.0 / 14.0, 400.0, 1500.0);   // 상자가 작으면 글도 작게
        uint32_t tid = 0;
        if (CAD_CreateText(scene(b[0], b[1] - 4.0, z1 + 500.0), (vs.label + " — 건물 자료에 없음(가상 상자)").c_str(), textH, nullptr, &tid) == CAD_OK) {
            CAD_SetColor(tid, CAD_Color{0.75, 0.30, 0.05});
            if (layer) CAD_SetObjectLayer(tid, layer);
            CAD_SetPluginTag(tid, kOwner, "vsitetext", mj::dump(small).c_str());
        }
        CAD_SetSelection(&id, 1, CAD_SELECT_REPLACE);
        CAD_SetView(CAD_VIEW_ISOMETRIC);
        CAD_FocusSelected();
        CAD_ShowMessage((vs.label + " (가상 상자)").c_str(), 5.0);
        refreshPanel();
        if (then) then(id);
    }

    void showVirtualSite(const VSite& vs, std::function<void(uint32_t)> then) {
        if (g_busy) { print("[주소] " + busyText()); return; }
        if (!tilesReady("[주소]", {{vs.x, vs.y, 2000.0}}, [vs, then] { showVirtualSite(vs, then); })) return;   // 기준 건물을 2 km 까지 찾는다
        auto files = filesAt(vs.sido, vs.x, vs.y);
        if (files.empty()) {
            print("[주소] 그 자리를 담은 건물 자료 파일이 없습니다(" + (vs.sido.empty() ? std::string("시도 모름") : site::sidoShort(vs.sido)) +
                  ") — 둘레를 열 수 없어 가상 상자를 못 세웁니다");
            return;
        }
        runInBackground([vs, files = std::move(files), then = std::move(then)]() -> Finish {
            auto near = std::make_shared<std::vector<site::Building>>();
            auto shapes = std::make_shared<std::vector<site::BuildingShape>>();
            auto file = std::make_shared<site::ShpFile>(files.front());
            std::string e;
            // 새로 지은 동네는 건물 자료에 둘레가 비어 있을 수 있어 반경을 넓혀 가며 기준 건물을 찾습니다
            for (double r : {150.0, 600.0, 2000.0}) {
                for (const auto& f : files) {
                    *near = site::buildingsWithin({f}, vs.x, vs.y, r, &g_cancel, &e);
                    if (!near->empty()) { *file = f; break; }
                }
                if (!near->empty()) break;
            }
            std::sort(near->begin(), near->end(), [](const site::Building& a, const site::Building& b) { return a.dist < b.dist; });
            if (near->size() > 3) near->resize(3);
            for (const auto& bd : *near) {
                site::BuildingShape sh;
                if (!site::readBuildingShape({*file}, bd.a1, sh, &g_cancel, &e)) break;
                shapes->push_back(std::move(sh));
            }
            return [vs, file, near, shapes, then] { placeVirtualSite(vs, *file, *near, *shapes, then); };
        });
    }

    // ── 주소가 건물 자료에 없을 때 — 상가정보의 그 주소 가게 자리 ──────────
    constexpr double kDefaultUnitM2 = 100.0;   // 전용면적을 모를 때 가상 상자(가정)
    std::vector<site::ShopPlace> g_places;

    void adoptPlace(const site::ShopPlace& p, const std::string& nearNote = {}) {
        VSite vs;
        vs.x = p.x;
        vs.y = p.y;
        vs.key = "v" + std::to_string(std::llround(p.x)) + "_" + std::to_string(std::llround(p.y));
        vs.sido = site::sidoOfWord(p.address.substr(0, p.address.find(' ')));
        vs.label = p.address + (p.building.empty() ? std::string() : " · " + p.building);
        vs.building = p.building;
        vs.month = p.month;
        vs.shops = p.shops;
        const double area = g_pendingArea > 0 ? g_pendingArea : kDefaultUnitM2;
        vs.w = vs.d = std::sqrt(area);
        vs.floors = std::max({1, p.maxFloor, g_pendingFloor.floor, g_pendingFloor.total});
        std::string samples;
        for (const auto& sm : p.samples) samples += "\n    " + sm;
        print("[주소] 건물 자료(건물통합정보)에 없는 건물입니다 — 새로 지어 아직 자료에 없을 수 있습니다.\n  " +
              (nearNote.empty() ? "상가정보 " + p.month + " 에 그 주소 가게가 " + std::to_string(p.shops) + "곳 있어 그 자리로 대신합니다: " + vs.label
                                : nearNote) + samples +
              "\n  가상 상자 " + withCommas(area) + " m²" +
              (g_pendingArea > 0 ? std::string("(적은 전용면적)") : std::string("(전용면적을 몰라 100 m² 가정 — 주소 뒤에 85㎡·30평처럼 적으면 그 크기)")) + " · " +
              std::to_string(vs.floors) + "층 — 실제 건물 모양이 아닙니다");
        g_pendingArea = 0;
        showVirtualSite(vs, [](uint32_t) {
            const PendingFloor pf = g_pendingFloor;
            g_pendingFloor = PendingFloor{};
            if (pf.floor > 0 || !pf.word.empty()) goToFloor(pf);
        });
    }

    void gotPlaceNumber(const CAD_EdInputResult* r, void*) {
        if (r->status == CAD_ED_RESULT_CANCEL) { g_places.clear(); g_pendingFloor = PendingFloor{}; g_pendingArea = 0; return; }
        const int k = static_cast<int>(r->value);
        if (k < 1 || k > static_cast<int>(g_places.size())) { print("[주소] 1~" + std::to_string(g_places.size()) + " 중에서 고르세요"); g_places.clear(); return; }
        const site::ShopPlace p = g_places[static_cast<std::size_t>(k - 1)];
        g_places.clear();
        adoptPlace(p);
    }

    void startShopPlaceSearch(const site::AddressQuery& q, const std::vector<std::string>& codes, const std::string& t, const std::string& where) {
        if (q.jibun.empty()) { sayNotFound(t, where); return; }
        const auto shops = site::findShopFiles(loadDirs());
        std::vector<site::ShopFile> files;
        for (const auto& f : shops) {
            bool want = codes.empty();
            for (const auto& c : f.sidos) if (std::find(codes.begin(), codes.end(), c) != codes.end()) want = true;
            if (want) files.push_back(f);
        }
        if (files.empty()) {
            sayNotFound(t, where);
            print("  (새로 지은 건물은 건물 자료에 늦게 들어갑니다 — 상가정보가 있으면 그 주소 가게 자리로 찾습니다. " + shopNeedText() + ")");
            return;
        }
        print("[주소] 건물 자료에 없습니다 (" + t + ") — 상가정보에서 그 주소의 가게를 찾는 중…");
        runInBackground([q, files, t, where]() -> Finish {
            auto places = std::make_shared<std::vector<site::ShopPlace>>(site::findShopPlaces(files, q.names, q.jibun, q.san, &g_cancel));
            // 그 지번이 상가정보에도 없으면 본번이 같은 이웃 지번(406-6 → 406-5 …) 중 부번이 가장 가까운 자리
            auto nearPlace = std::make_shared<site::ShopPlace>();
            if (places->empty()) {
                const auto subOf = [](const std::string& j) {
                    const auto d = j.rfind('-');
                    return d == std::string::npos ? 0 : std::atoi(j.c_str() + d + 1);
                };
                const int want = subOf(q.jibun);
                int best = -1;
                for (const auto& p : site::findShopPlaces(files, q.names, q.jibun, q.san, &g_cancel, true)) {
                    const std::string j = p.address.substr(p.address.rfind(' ') + 1);
                    const int gap = std::abs(subOf(j) - want);
                    if (best < 0 || gap < best || (gap == best && p.shops > nearPlace->shops)) { best = gap; *nearPlace = p; }
                }
            }
            return [places, nearPlace, q, t, where] {
                if (places->empty() && nearPlace->shops > 0) {
                    site::ShopPlace p = *nearPlace;
                    const std::string nearAddr = p.address;
                    const std::string asked = (q.san ? std::string("\xEC\x82\xB0") : std::string()) + q.jibun;   // 산
                    p.address = nearAddr.substr(0, nearAddr.rfind(' ') + 1) + asked;
                    p.building.clear();
                    adoptPlace(p, asked + " 은 상가정보에도 없어 본번이 같은 옆 지번 " + nearAddr.substr(nearAddr.rfind(' ') + 1) + " 가게 자리(가게 " +
                                      std::to_string(p.shops) + "곳, 상가정보 " + p.month + ")로 대신합니다 — 실제 자리와 수십 m 다를 수 있습니다: " + p.address);
                    return;
                }
                if (places->empty()) { sayNotFound(t, where); return; }
                if (places->size() == 1) { adoptPlace(places->front()); return; }
                g_places = *places;
                if (g_places.size() > kMaxList) g_places.resize(kMaxList);
                std::string list = "[주소] 건물 자료에는 없고 상가정보에 같은 주소가 " + std::to_string(g_places.size()) + "곳:";
                for (std::size_t i = 0; i < g_places.size(); ++i)
                    list += "\n  " + std::to_string(i + 1) + ") " + g_places[i].address + (g_places[i].building.empty() ? "" : " · " + g_places[i].building) +
                            " (가게 " + std::to_string(g_places[i].shops) + "곳)";
                print(list);
                CAD_EdInputOptions o = {};
                o.size = sizeof o;
                o.flags = CAD_ED_NO_ZERO | CAD_ED_NO_NEGATIVE;
                o.hasDefault = true;
                o.defaultValue = 1;
                o.onDone = &gotPlaceNumber;
                const std::string prompt = "번호 (1-" + std::to_string(g_places.size()) + ") <1>:";
                if (CAD_EdGetInteger(prompt.c_str(), &o) != CAD_OK) print("[주소] 번호를 물을 수 없습니다: " + lastError());
            };
        });
    }

    // ── 패널 ⑤ — 후보지 하나를 골라 보고서처럼 보기 ────────────────────────
    bool findCandidate(const std::string& letter, std::vector<mj::Value>& reg, std::size_t& at) {
        std::string err;
        if (letter.empty() || !site::loadCandidates(reg, &err)) return false;
        for (at = 0; at < reg.size(); ++at) if (reg[at].str("letter") == letter) return true;
        return false;
    }

    // 그 건물·층의 배치 바닥판(없으면 층 표시) — 0 = 없음
    uint32_t interiorPlate(const std::string& a1, int floor) {
        uint32_t any = 0;
        std::string data;
        for (uint32_t id : allObjectIds()) {
            if (!tagOf(id, "interior", data)) continue;
            mj::Value v;
            if (!mj::parse(data, v) || v.str("a1") != a1 || static_cast<int>(v.num("floor")) != floor) continue;
            if (v.get("program")) return id;
            if (!any && v.get("label")) any = id;
        }
        return any;
    }

    // ── 그 공간만 보기 ─────────────────────────────────────────────────────
    // 고른 후보지 그 층 배치(바닥판·벽·가구·외곽선·글)만 남기고 나머지를 숨긴다. 숨긴 것은 문서(탭)마다 기억해
    // 끄거나 다른 후보지를 고르면 그 탭에서 되살린다(다른 탭에 남은 것은 그 탭에서 끄거나 패널을 다시 그릴 때).
    struct SoloHidden { std::string target; std::vector<uint32_t> ids; };
    std::map<std::string, SoloHidden> g_soloHidden;   // 문서 열쇠(번호|제목) → 숨긴 것

    std::string docKey() {
        const int32_t d = CAD_GetActiveDocument();
        char t[512] = {0};
        if (CAD_GetDocumentTitle(d, t, sizeof t) < 0) t[0] = 0;
        return std::to_string(d) + "|" + t;
    }

    void soloRestoreHere() {
        if (g_soloHidden.empty()) return;
        const auto it = g_soloHidden.find(docKey());
        if (it == g_soloHidden.end()) return;
        for (uint32_t id : it->second.ids) {
            bool ex = false;
            if (CAD_ObjectExists(id, &ex) == CAD_OK && ex) CAD_SetObjectVisible(id, true);
        }
        g_soloHidden.erase(it);
    }

    // 이 탭에 놓인 그 후보지 그 층 배치(바닥판·벽·가구·외곽선·글) — plate = 바닥판(설정표 꼬리표)
    // shapesOnly = 미니뷰용: 글·치수·건물 밖 표시선(marker)은 빼고 공간 모양만(맞춤이 그것까지 넓혀 잡지 않게)
    std::set<uint32_t> interiorIdsOf(const std::string& a1, int floor, const std::vector<uint32_t>& ids, uint32_t* plate, bool shapesOnly = false) {
        std::set<uint32_t> keep;
        std::string data;
        for (uint32_t id : ids) {
            mj::Value v;
            if (!tagOf(id, "interior", data) || !mj::parse(data, v) || v.str("a1") != a1 || static_cast<int>(v.num("floor")) != floor) continue;
            if (shapesOnly) {
                int32_t kind = -1;
                if (v.get("marker") || (CAD_GetObjectKind(id, &kind) == CAD_OK && (kind == 5 || kind == 6))) continue;
            }
            keep.insert(id);
            if (plate && v.get("program")) *plate = id;
        }
        return keep;
    }

    void applySolo(bool focus) {
        if (!g_ui.solo || g_ui.sel.empty()) { soloRestoreHere(); return; }
        std::vector<mj::Value> reg;
        std::size_t at = 0;
        if (!findCandidate(g_ui.sel, reg, at)) { soloRestoreHere(); return; }
        const std::string a1 = reg[at].str("a1");
        const int floor = std::max(1, static_cast<int>(reg[at].num("floor", 1)));
        const auto ids = allObjectIds();
        uint32_t plate = 0;
        const std::set<uint32_t> keep = interiorIdsOf(a1, floor, ids, &plate);
        soloRestoreHere();
        if (keep.empty()) {
            if (focus) print("[그 공간만] 이 탭에 " + g_ui.sel + " " + std::to_string(floor) + "층 배치가 없습니다 — 이름을 누르면 가서 놓고 그것만 보입니다");
            return;
        }
        SoloHidden h;
        h.target = outlineKey(a1, floor);
        for (uint32_t id : ids) {
            if (keep.count(id)) continue;
            bool vis = false;
            if (CAD_IsObjectVisible(id, &vis) != CAD_OK || !vis) continue;   // 원래 숨긴 것은 건드리지 않는다(끌 때 살리지 않게)
            if (CAD_SetObjectVisible(id, false) == CAD_OK) h.ids.push_back(id);
        }
        const std::size_t n = h.ids.size();
        g_soloHidden[docKey()] = std::move(h);
        if (focus) {
            if (plate) CAD_SetSelection(&plate, 1, CAD_SELECT_REPLACE);
            CAD_SetView(CAD_VIEW_ISOMETRIC);
            CAD_FocusSelected();
            print("[그 공간만] " + g_ui.sel + " " + std::to_string(floor) + "층 배치만 보입니다 — 숨긴 객체 " + std::to_string(n) + "개(끄면 되살림)");
        }
    }

    // ── 위층 잘라 보기 ─────────────────────────────────────────────────────
    // 1층 배치는 그 위 층들(건물 한 덩어리 돌출)에 가려 안 보인다. 엔진 실시간 단면(Z 평면)을 바닥판 + kCutAbove 에 걸어
    // 그 위를 잘라 낸다 — 숨기지 않으니 건물 벽·이웃 건물·도로는 그대로 둘레에 남는다(모두 같은 높이에서 잘림).
    // 단면 상태는 탭마다가 아니라 엔진에 하나라, 탭을 바꾸면(패널 다시 그림) 그 탭 배치 높이로 다시 걸거나 없으면 푼다.
    // 내가 건 것만 푼다(g_cut.on) — 사용자가 section 명령으로 건 단면은 이 기능을 켜지 않으면 건드리지 않는다.
    constexpr double kCutAbove = 2700.0;   // 칸막이 벽 2.4 m 가 통째로 보이게 그 조금 위(mm)
    struct CutState { bool on = false; std::string key; uint32_t plate = 0; double z = 0; };
    CutState g_cut;

    void cutOff() {
        if (!g_cut.on) return;
        CAD_SetSection(CAD_SECTION_OFF, 2, 0.0, false, 0.0);
        g_cut = {};
    }

    void applyCut(bool focus) {
        if (!g_ui.cut || g_ui.sel.empty()) { cutOff(); return; }
        std::vector<mj::Value> reg;
        std::size_t at = 0;
        if (!findCandidate(g_ui.sel, reg, at)) { cutOff(); return; }
        const std::string a1 = reg[at].str("a1");
        const int floor = std::max(1, static_cast<int>(reg[at].num("floor", 1)));
        const std::string key = docKey() + "|" + a1 + "|" + std::to_string(floor);
        if (g_cut.on && g_cut.key == key && !focus) {   // 같은 탭·같은 배치 — 바닥판이 그대로면 다시 찾지 않는다(패널은 자주 다시 그린다)
            bool ex = false;
            CAD_GeVec3 mn{}, mx{};
            if (CAD_ObjectExists(g_cut.plate, &ex) == CAD_OK && ex && CAD_EntityGetExtents(g_cut.plate, &mn, &mx) == CAD_OK &&
                std::fabs(mn.z + kCutAbove - g_cut.z) < 1.0) return;
        }
        uint32_t plate = 0;
        interiorIdsOf(a1, floor, allObjectIds(), &plate);
        CAD_GeVec3 mn{}, mx{};
        if (!plate || CAD_EntityGetExtents(plate, &mn, &mx) != CAD_OK) {
            cutOff();
            if (focus) print("[위층 잘라 보기] 이 탭에 " + g_ui.sel + " " + std::to_string(floor) + "층 배치가 없습니다 — 이름을 누르면 가서 놓고 그 위를 자릅니다");
            return;
        }
        const double z = mn.z + kCutAbove;
        if (!g_cut.on || std::fabs(g_cut.z - z) >= 1.0) {
            CAD_SetSectionOptions(false, false);   // 화살표 없이, 고른 것만이 아니라 장면 전체를
            if (CAD_SetSection(CAD_SECTION_PLANE, 2, z, false, 0.0) != CAD_OK) {
                print("[위층 잘라 보기] 단면을 못 걸었습니다: " + lastError());
                cutOff();
                return;
            }
        }
        g_cut.on = true;
        g_cut.key = key;
        g_cut.plate = plate;
        g_cut.z = z;
        if (focus) {
            CAD_SetSelection(&plate, 1, CAD_SELECT_REPLACE);
            CAD_SetView(CAD_VIEW_ISOMETRIC);
            CAD_FocusSelected();
            char m[64];
            std::snprintf(m, sizeof m, "%.1f m", kCutAbove / 1000.0);
            print("[위층 잘라 보기] " + g_ui.sel + " " + std::to_string(floor) + "층 바닥 위 " + m +
                  " 부터 위를 잘라 냈습니다 — 건물·이웃은 그대로(같은 높이에서 잘림), 끄면 되돌림");
        }
    }

    constexpr const char* kMapTitle = "후보지 지도";
    constexpr const char* kGroundPlainLayer = "땅 높이";                 // 한 가지 색(도면층 색 따름)
    constexpr const char* kGroundBandLayer = "땅 높이 — 높이별 색";
    constexpr const char* kGroundSlopeLayer = "땅 높이 — 경사";
    constexpr const char* kGroundContourLayer = "등고선";
    constexpr const char* kMapDecoLayer = "후보지 지도 · 글";      // 잠금 — 누름 대상 아님
    constexpr const char* kMapRoadNameLayer = "도로 이름";         // 잠금 — 누름 대상 아님

    // 지도 탭 알아보기 — 실제 건물을 엔진 open 으로 열면 탭 이름이 SHP 파일 이름이 되어(후보지 탭과 같은 이름) 이름만으로는 모른다.
    // 지도 제목 글 객체 하나에 이번 실행의 표(g_mapNonce)를 딱지로 남겨 두고, 탭을 켜서 그 객체가 있는지로 본다.
    std::string g_mapNonce;
    uint32_t g_mapMarker = 0;
    bool activeIsMap() {
        char t[512];
        const int32_t cur = CAD_GetActiveDocument();
        if (cur >= 0 && CAD_GetDocumentTitle(cur, t, sizeof t) >= 0 && std::string(t) == kMapTitle) return true;
        bool ok = false;
        std::string data;
        if (!g_mapMarker || CAD_ObjectExists(g_mapMarker, &ok) != CAD_OK || !ok || !tagOf(g_mapMarker, "map", data)) return false;
        return !g_mapNonce.empty() && data.find(g_mapNonce) != std::string::npos;
    }
    bool docIsMap(int32_t i) {
        char t[512];
        if (CAD_GetDocumentTitle(i, t, sizeof t) >= 0 && std::string(t) == kMapTitle) return true;
        if (!g_mapMarker) return false;
        const int32_t cur = CAD_GetActiveDocument();
        if (i != cur && CAD_ActivateDocument(i) != CAD_OK) return false;
        const bool m = activeIsMap();
        if (i != cur) CAD_ActivateDocument(cur);
        return m;
    }
    int findMapDoc() {
        for (int32_t i = CAD_GetDocumentCount() - 1; i >= 0; --i) if (docIsMap(i)) return i;
        return -1;
    }

    // 그 후보지 건물(가상 상자)이 있는 다른 탭으로 — 나중에 연 탭부터(지도 탭은 빼고). 없으면 지금 탭 그대로 -1
    int docWith(const std::string& a1) {
        const int32_t cur = CAD_GetActiveDocument(), n = CAD_GetDocumentCount();
        if (a1.empty() || n <= 1) return -1;
        for (int32_t i = n - 1; i >= 0; --i) {
            if (i == cur) continue;
            if (CAD_ActivateDocument(i) != CAD_OK) continue;
            if (activeIsMap()) continue;
            if (!sceneIdsOfKey(a1).empty()) return i;
        }
        CAD_ActivateDocument(cur);
        return -1;
    }

    // 후보지로 간다 — 장면에 없으면 그 자리를 열고(가상 상자는 다시 세우고), 그 층 배치가 있으면 그 바닥판을, 없으면 놓는다
    void focusCandidate(const std::string& letter) {
        std::vector<mj::Value> reg;
        std::size_t at = 0;
        if (!findCandidate(letter, reg, at)) { print("[후보지] " + letter + " 가 목록에 없습니다"); return; }
        const mj::Value c = reg[at];
        const std::string a1 = c.str("a1"), label = c.str("address");
        const int floor = static_cast<int>(c.num("floor"));
        auto ids = activeIsMap() ? std::vector<uint32_t>{} : sceneIdsOfKey(a1);   // 지도 탭의 건물은 배치할 자리가 아니다
        if (ids.empty() && docWith(a1) >= 0) ids = sceneIdsOfKey(a1);   // 그 후보지가 열린 탭이 있으면 그 탭으로(탭이 쌓이지 않게)
        if (ids.empty() && c.get("virtual")) {
            if (g_busy) { print("[후보지] " + busyText()); return; }
            const std::string L = letter;
            showVirtualSite(vsiteFrom(*c.get("virtual")), [L](uint32_t) { focusCandidate(L); });
            return;
        }
        if (ids.empty()) {
            const auto& ce = c.arr("centre");
            if (ce.size() < 2 || a1.empty()) { print("[후보지] " + letter + " 의 자리를 모릅니다(예전 목록)"); return; }
            if (!tilesReady("[후보지]", {{ce[0].n, ce[1].n, kOpenRadiusM}}, [letter] { focusCandidate(letter); })) return;
            const auto files = filesAt(site::sidoOfWord(label.substr(0, label.find(' '))), ce[0].n, ce[1].n);
            for (const auto& f : files) {
                if (!openAround(f, ce[0].n, ce[1].n, kOpenRadiusM, "[후보지]")) return;
                ids = sceneIdsOfKey(a1);
                if (!ids.empty()) break;
            }
            if (ids.empty()) { print("[후보지] " + letter + " 건물을 장면에서 못 찾았습니다 — 건물 자료 폴더를 확인하세요"); return; }
        }
        const int floors = floorsOf(ids.front());
        if (floors > 0 && static_cast<int>(c.num("floors")) != floors) {
            reg[at].set("floors", mj::Value::of(static_cast<double>(floors)));
            std::string e;
            site::saveCandidates(reg, &e);
        }
        const uint32_t plate = floor > 0 ? interiorPlate(a1, floor) : 0;
        const auto ol = floor > 0 ? outlineIds(a1, floor) : std::vector<uint32_t>{};
        if (!ol.empty()) {   // 외곽선을 골라 두면 바로 그립으로 고칠 수 있다
            highlightOutline(ol, outlineKey(a1, floor));
            CAD_SetSelection(ol.data(), static_cast<uint32_t>(ol.size()), CAD_SELECT_REPLACE);
        } else if (plate) CAD_SetSelection(&plate, 1, CAD_SELECT_REPLACE);
        else CAD_SetSelection(ids.data(), static_cast<uint32_t>(ids.size()), CAD_SELECT_REPLACE);
        CAD_SetView(CAD_VIEW_ISOMETRIC);
        CAD_FocusSelected();
        print("[후보지] " + letter + " — " + site::addressWithFloor(c));
        if (plate || floor <= 0 || floor > std::max(1, floors)) return;
        g_hlKey = outlineKey(a1, floor);   // 배치가 놓이면 그 외곽선을 강조·선택(그립)
        const mj::Value* store = c.get("store");
        if (store) startInterior(ids.front(), a1, label, floor, std::max(1, floors), store->str("concept", g_ui.settings.concept));
        else goToFloor(PendingFloor{floor, false, 0, {}, {}});
    }

    // ── 후보지 지도 ─────────────────────────────────────────────────────────
    // 모든 후보지를 한 탭("후보지 지도")에 실제 자리대로 — 범위는 모든 후보지의 반경 원을 담는 원. 그 원이 한 건물 자료 파일 안 · 3 km 안이면
    // 엔진 open 으로 둘레 건물을 실제 모양·높이·용도 색 그대로(강남역 열 때처럼) 열고, 넓게 흩어졌으면 그 원 전체 건물을 플러그인이
    // 윤곽대로 돌출(엔진과 같은 높이·용도 색 규칙 — 후보지 원 안은 모두, 원 밖은 꼭짓점 한도까지 큰 건물부터). 도로도 원 전체(넓을수록 큰길만, 후보지 원 안은 골목까지).
    // 그 위에 고객 건물(후보지 색, 큰 곳은 이름) · 후보지 건물(순위 색) · 반경 원 · 핀(원기둥) · "1위 A 99점" · 1위에서 거리 · 축척 막대.
    // 도로 — 자료 폴더에 오픈스트리트맵 도로(gis_osm_roads_free_1.shp, Geofabrik 한국 자료)가 있으면 종류마다 폭·색 다른 띠 + 큰길 이름(도면층 "도로", roads.cpp).
    // 다시 열면 앞 지도 탭을 닫고 새로. 핀·건물을 누르면 ⑤ 가 그 후보지(누르면 이동이 켜져 있으면 그 건물 탭으로 — selectCandidateFromScene).
    constexpr double kMapOpenMaxM = 5000.0;   // 이보다 넓으면 실제 건물을 열지 않는다(도형 5만 한도 · 무게)
    constexpr long long kMapOpenMaxCount = 45000;   // 엔진 열기 한도(5만 동)에 닿을 듯하면 열지 않고 플러그인이 윤곽대로 그린다
    constexpr double kMapMarginM = 1000.0;          // 후보지 원 바깥으로 더 보여 줄 거리 — 둘레가 어떤 동네인지 보이게
    // 도로는 범위 제한 없이 — 넓을수록 작은 길부터 빼고(골목·진입로 → 작은 큰길 …) 폭을 키워 보이게
    int roadMaxClass(double r) { return r <= 3500 ? 6 : r <= 7000 ? 4 : r <= 15000 ? 3 : r <= 40000 ? 2 : 1; }
    double roadWidthScale(double r) { return std::max(1.0, r / 2500.0); }
    std::string shortAddress(const mj::Value& c);   // 아래 패널
    struct MapCust { std::string a1, name; double people = 0; };
    struct MapArea { bool ok = false; site::ShpFile file; double cx = 0, cy = 0, r = 0; };
    struct MapSite {
        std::string letter, label, sido, a1;
        int rank = 0;
        double score = 0, target = 0, cx = 0, cy = 0, radius = 500;
        std::vector<MapCust> custs;
        std::vector<site::ShpFile> files;
    };
    struct MapOut { std::vector<site::Building> near; std::string err; };
    std::string g_mapSig, g_mapSigPending;   // 지금 지도 탭을 만든 입력 · 만드는 중인 입력(mapSignature — 같으면 다시 안 만든다)
    // 아파트 단지 — 공동주택 건물을 (법정동, 건물 이름 A24)로 묶은 것. 지도에 "단지 이름 · N개 동" (12/15 사용자 "아파트 같은 것도 표기")
    struct MapApt { std::string name, dong; int n = 0; double area = 0, cx = 0, cy = 0, top = 0; };
    struct MapRoads {
        std::vector<site::Road> roads; std::string file, err;
        std::vector<site::Building> wide; std::string wideErr;   // 엔진으로 못 열 때 — 지도 범위 전체 건물(윤곽)
        std::vector<MapApt> apts;
        site::ground::Grid ground; std::string groundErr;   // 땅 높이(칸 방식에서 ground 층이 있을 때만)
        std::vector<site::Building> engineShapes;   // 엔진이 여는 파일의 건물 윤곽 — 땅 높이가 있을 때만(건물 밑 땅을 바닥 높이로 깎을 때)
    };
    // 동 번호가 아닌 딸린 건물(상가·관리동 등) — 단지의 "N개 동"에서 뺀다
    bool aptSideBlock(const std::string& block) {
        static const char* const kSide[] = {"상가", "관리", "경비", "주민", "유치원", "어린이", "노인", "경로", "커뮤니티", "근린", "주차", "기계", "전기", "펌프", "부속"};
        for (const char* k : kSide) if (block.find(k) != std::string::npos) return true;
        return false;
    }
    // 공동주택을 단지로 — 연면적 8,000 m² 넘는 것만(빌라 몇 동은 빼고 아파트 단지만). 가운데 = 건축면적 무게 평균
    struct AptAcc { std::map<std::string, MapApt> acc; std::map<std::string, double> wsum; std::set<std::string> seen; };
    void addApartments(const std::vector<site::Building>& bs, AptAcc& g) {
        auto& acc = g.acc; auto& wsum = g.wsum;
        for (const auto& b : bs) {
            if (b.usage != "공동주택" || b.name.empty() || !g.seen.insert(b.a1).second) continue;   // 여러 파일에 겹친 건물은 한 번만
            std::string bare;   // 띄어쓰기만 다른 이름("○○마을 주공아파트" · "○○마을주공아파트")은 한 단지
            for (char ch : b.name) if (ch != ' ') bare += ch;
            const std::string key = b.dong + "\t" + bare;
            auto& a = acc[key];
            if (a.name.empty()) { a.name = b.name; a.dong = b.dong; }
            if (!aptSideBlock(b.block)) ++a.n;
            a.area += b.area;
            const double w = std::max(b.footprint, 1.0);
            a.cx += b.cx * w; a.cy += b.cy * w; wsum[key] += w;
            a.top = std::max(a.top, b.height > 0 ? b.height : std::max(b.floors, 1) * 3.0);
        }
    }
    std::vector<MapApt> finishApartments(AptAcc& g) {
        auto& acc = g.acc; auto& wsum = g.wsum;
        std::vector<MapApt> out;
        for (auto& [k, a] : acc) {
            if (a.n < 1 || a.area < 8000.0) continue;
            a.cx /= wsum[k]; a.cy /= wsum[k];
            out.push_back(a);
        }
        std::sort(out.begin(), out.end(), [](const MapApt& x, const MapApt& y) { return x.area > y.area; });
        return out;
    }
    // 넓은 지도 건물 꼭짓점 한도 — 넘으면 후보지 원 밖은 큰 건물부터 이만큼만. 12/13 시험(M 맥 · Vulkan): 서울 남부~용인 반경 17 km
    // 43만 동 = 열기 15초 · 메모리 +1 GB · 돌리며 초당 85 틱. 그보다 넓으면(서울 전체 등) 원 밖 작은 건물부터 뺀다. 시험용 LOTCAD_SITE_MAP_POINTS(0 = 한도 없음)
    constexpr std::size_t kMapWidePoints = 4000000;

    // 지도에서 엔진 열기 없이 그리는 실제 건물 — 엔진(shp_open · gis::buildingHeightM)과 같은 높이·용도 색 규칙
    double mapBuildingHeight(const site::Building& b) {
        const double h = b.height, f = b.floors;
        if (h > 0 && f > 0) return h <= f * 8.0 + 10.0 ? h : f * 3.3;
        if (h > 0) return h;
        if (f > 0) return f * 3.3;
        return 6.0;
    }
    site::Rgb3 usageRgb(const std::string& usage) {   // 넓은 지도에서 직접 그리는 건물 — 엔진이 연 건물과 같은 웹판 표
        site::Rgb3 c;
        webUsageRgb(usage, c);
        return c;
    }
    // 단순 다각형 귀 자르기(점 n 개 → 삼각형 색인). 못 자르면 부채꼴로
    void earClip(const std::vector<std::pair<double, double>>& p, std::vector<uint32_t>& tri) {
        const std::size_t n = p.size();
        if (n < 3) return;
        double area = 0;
        for (std::size_t i = 0; i < n; ++i) area += p[i].first * p[(i + 1) % n].second - p[(i + 1) % n].first * p[i].second;
        const double sgn = area >= 0 ? 1.0 : -1.0;
        std::vector<uint32_t> v(n);
        for (std::size_t i = 0; i < n; ++i) v[i] = static_cast<uint32_t>(i);
        auto cross = [&](uint32_t a, uint32_t b, uint32_t c) {
            return ((p[b].first - p[a].first) * (p[c].second - p[a].second) - (p[b].second - p[a].second) * (p[c].first - p[a].first)) * sgn;
        };
        std::size_t guard = 0;
        while (v.size() > 3 && guard++ < n * n) {
            bool cut = false;
            for (std::size_t i = 0; i < v.size(); ++i) {
                const uint32_t a = v[(i + v.size() - 1) % v.size()], b = v[i], c = v[(i + 1) % v.size()];
                if (cross(a, b, c) <= 1e-12) continue;
                bool inside = false;
                for (uint32_t q : v) {
                    if (q == a || q == b || q == c) continue;
                    if (cross(a, b, q) >= 0 && cross(b, c, q) >= 0 && cross(c, a, q) >= 0) { inside = true; break; }
                }
                if (inside) continue;
                tri.insert(tri.end(), {a, b, c});
                v.erase(v.begin() + static_cast<std::ptrdiff_t>(i));
                cut = true;
                break;
            }
            if (!cut) break;
        }
        if (v.size() == 3) tri.insert(tri.end(), {v[0], v[1], v[2]});
        else for (std::size_t i = 1; i + 1 < v.size(); ++i) tri.insert(tri.end(), {v[0], v[i], v[i + 1]});
    }

    site::Rgb3 rankColor(int rank) {
        static const site::Rgb3 c[] = {{0.95, 0.68, 0.10}, {0.20, 0.55, 0.95}, {0.30, 0.72, 0.38}, {0.90, 0.35, 0.35}, {0.62, 0.45, 0.88}, {0.15, 0.70, 0.72}};
        return c[(std::max(rank, 1) - 1) % 6];
    }

    std::string kmText(double m) {
        char b[32];
        if (m < 1000) std::snprintf(b, sizeof b, "%.0f m", m);
        else std::snprintf(b, sizeof b, "%.1f km", m / 1000.0);
        return b;
    }

    std::vector<uint32_t> g_mapFrame;
    int g_mapFrameTicks = 0;
    void mapFramePost(void*) {
        if (g_mapFrame.empty()) return;
        if (g_mapFrameTicks > 0 && --g_mapFrameTicks > 0) { if (CAD_Post(&mapFramePost, nullptr) != CAD_OK) g_mapFrame.clear(); return; }
        if (g_mapFrameTicks == 0 && activeIsMap()) {   // 고르고 맞추기 — 맞추기도 다음 틱에 되므로 선택은 두 틱 뒤에 푼다
            CAD_SetSelection(g_mapFrame.data(), static_cast<uint32_t>(g_mapFrame.size()), CAD_SELECT_REPLACE);
            CAD_FocusSelected();
            g_mapFrameTicks = -2;
            if (CAD_Post(&mapFramePost, nullptr) != CAD_OK) g_mapFrame.clear();
            return;
        }
        if (g_mapFrameTicks < -1) { ++g_mapFrameTicks; if (CAD_Post(&mapFramePost, nullptr) == CAD_OK) return; }
        if (g_mapFrameTicks < 0 && activeIsMap()) CAD_SetSelection(nullptr, 0, CAD_SELECT_REPLACE);
        g_mapFrame.clear();
    }

    // 엔진 쪽에 상자 맞춤이 있으면 쓴다(옛 엔진에서도 올라가게 이름으로 찾는다)
    bool zoomToBounds(CAD_GeVec3 lo, CAD_GeVec3 hi, double margin) {
#ifndef _WIN32
        using Fn = CAD_Status (*)(CAD_GeVec3, CAD_GeVec3, double);
        static Fn fn = reinterpret_cast<Fn>(dlsym(RTLD_DEFAULT, "CAD_ZoomToBounds"));
        if (hi.z <= lo.z) hi.z = lo.z + 1.0;
        return fn && fn(lo, hi, margin) == CAD_OK;
#else
        (void)lo; (void)hi; (void)margin;
        return false;
#endif
    }

    // 엔진 쪽에 탭 이름 바꾸기가 있으면 쓴다(없는 엔진에서도 플러그인이 올라가게 이름으로 찾는다)
    void renameActiveDoc(const char* title) {
#ifndef _WIN32
        using Fn = CAD_Status (*)(int32_t, const char*);
        static Fn fn = reinterpret_cast<Fn>(dlsym(RTLD_DEFAULT, "CAD_SetDocumentTitle"));
        if (fn) fn(CAD_GetActiveDocument(), title);
#else
        (void)title;
#endif
    }

    // 반경 원 경계 띠 — 원 둘레에 납작한 고리 메시(좌표 mm, 중심선 = 반경). 굵기 = 기본 폭 × 설정 ringWidth(12/15 "선도 조절할 수 있게").
    // 띠 딱지 map {letter, kind band, f}: f = 만든 때의 배수 — 지도 탭에 올 때 설정과 다르면 다시 만든다
    uint32_t makeRingBand(double cx, double cy, double z, double r, double w, const CAD_Color& c) {
        w = std::min(w, r * 0.5);
        if (w <= 0) return 0;
        const double rIn = r - w / 2, rOut = r + w / 2;
        constexpr int kSeg = 96;
        std::vector<CAD_GeVec3> pts;
        std::vector<uint32_t> idx;
        for (int k = 0; k < kSeg; ++k) {
            const double t = 2 * 3.14159265358979 * k / kSeg;
            pts.push_back({cx + rIn * std::cos(t), cy + rIn * std::sin(t), z});
            pts.push_back({cx + rOut * std::cos(t), cy + rOut * std::sin(t), z});
            const uint32_t a = 2 * k, b = 2 * k + 1, cc = 2 * ((k + 1) % kSeg), d = cc + 1;
            for (uint32_t v : {a, b, d, a, d, cc}) idx.push_back(v);
        }
        uint32_t id = 0;
        if (CAD_CreateMesh(pts.data(), static_cast<uint32_t>(pts.size()), idx.data(), static_cast<uint32_t>(idx.size()), nullptr, nullptr, &id) != CAD_OK) return 0;
        CAD_SetColor(id, c);
        return id;
    }
    void tagRingBand(uint32_t id, const std::string& letter, double f) {
        mj::Value t = mj::Value::object();
        t.set("letter", mj::Value::of(letter));
        t.set("kind", mj::Value::of("band"));
        t.set("f", mj::Value::of(f));
        CAD_SetPluginTag(id, kOwner, "map", mj::dump(t).c_str());
    }
    // 지금 지도 탭의 띠를 설정 굵기로 — force 가 아니면 띠가 이미 그 굵기일 때 건너뜀(탭에 올 때)
    // 지금 탭의 땅 보기 — 패널 "지형 색"(한 가지 · 높이별 · 경사) 고른 도면층만 보이고, 등고선은 체크대로. 없는 도면층은 건너뜀
    void applyGroundLayers() {
        const int v = std::clamp(g_ui.settings.groundView, 0, 2);
        const std::pair<const char*, bool> want[] = {{kGroundPlainLayer, v == 0}, {kGroundBandLayer, v == 1}, {kGroundSlopeLayer, v == 2},
                                                     {kGroundContourLayer, g_ui.settings.contours}};
        for (const auto& [nm, on] : want) {
            uint32_t L = 0;
            if (CAD_FindLayer(nm, &L) == CAD_OK) CAD_SetLayerVisible(L, on);
        }
    }

    void applyRingWidth(bool force) {
        if (!activeIsMap()) return;
        const double f = g_ui.settings.ringWidth;
        struct Ring { uint32_t id; std::string letter; double bw; };
        std::vector<Ring> rings;
        std::vector<uint32_t> bands;
        int same = 0;
        std::string data;
        for (uint32_t id : allObjectIds()) {
            if (!tagOf(id, "map", data)) continue;
            mj::Value v;
            if (!mj::parse(data, v)) continue;
            const std::string kind = v.str("kind");
            if (kind == "ring") rings.push_back({id, v.str("letter"), v.num("bw", 0)});
            else if (kind == "band") { bands.push_back(id); if (std::fabs(v.num("f", -1) - f) < 1e-6) ++same; }
        }
        if (rings.empty()) return;
        if (!force && (f <= 0 ? bands.empty() : (same == static_cast<int>(rings.size()) && bands.size() == rings.size()))) return;
        uint32_t deco = 0;
        if (CAD_FindLayer(kMapDecoLayer, &deco) != CAD_OK && CAD_CreateLayer(kMapDecoLayer, &deco) != CAD_OK) deco = 0;
        CAD_BeginTransaction("원 굵기");
        if (deco) CAD_SetLayerLocked(deco, false);
        if (!bands.empty()) CAD_EntityErase(bands.data(), static_cast<uint32_t>(bands.size()));
        int made = 0;
        if (f > 0) {
            for (const auto& rg : rings) {
                CAD_GeVec3 mn{}, mx{};
                if (CAD_EntityGetExtents(rg.id, &mn, &mx) != CAD_OK) continue;
                const double r = (mx.x - mn.x) / 2;
                const double bw = rg.bw > 0 ? rg.bw : r * 0.05;   // 굵기 조절 전에 만든 지도 — 반경 5 %
                CAD_Color col{0.9, 0.7, 0.2};
                CAD_GetColor(rg.id, &col);
                const uint32_t id = makeRingBand((mn.x + mx.x) / 2, (mn.y + mx.y) / 2, mn.z - 200.0, r, bw * f, col);   // 원(1 m)보다 조금 아래
                if (!id) continue;
                if (deco) CAD_SetObjectLayer(id, deco);
                tagRingBand(id, rg.letter, f);
                ++made;
            }
        }
        if (deco) CAD_SetLayerLocked(deco, true);
        CAD_EndTransaction();
        if (force) {
            char buf[16];
            std::snprintf(buf, sizeof buf, "%.1f", f);
            print(f > 0 ? std::string("[지도] 원 굵기 ×") + buf + " — 띠 " + std::to_string(made) + "개" : std::string("[지도] 원 굵기 0 — 가는 선만"));
        }
    }

    // 지도 투명도(12/14 사용자 — 콤보 대신 슬라이더 하나) — 1 = 지도 그대로 · 낮추면 배경 건물·도로가 비쳐(현황판처럼) 후보지·고객 건물·원·핀·글이 도드라짐.
    // 바꾸기 전 불투명도를 남겨 두고 1 로 돌리면 되돌린다. 지도를 새로 만들면(표 g_mapNonce 가 바뀌면) 남긴 것은 버린다
    double g_mapAlpha = 1.0;
    struct MapOrig { double opacity = 1.0; CAD_Color color{}; bool byLayer = false; };
    std::map<uint32_t, MapOrig> g_mapOrig;
    std::string g_mapOrigNonce;
    bool mapFadeable(uint32_t id) {
        std::string data;
        bool has = false;
        if (CAD_HasPluginTag(id, &has) != CAD_OK || !has) return true;   // 엔진이 연 둘레 건물(딱지 없음)
        if (!tagOf(id, "map", data)) return false;
        mj::Value t;
        if (!mj::parse(data, t) || t.get("building")) return false;      // 후보지·고객 건물(색칠한 실제 건물)
        return t.get("road") || t.get("bg");                              // 도로 · 덧그린 배경 건물
    }
    void applyMapTone() {
        if (!activeIsMap()) return;
        if (g_mapOrigNonce != g_mapNonce) { g_mapOrig.clear(); g_mapOrigNonce = g_mapNonce; }
        const bool full = g_mapAlpha >= 0.999;
        if (full && g_mapOrig.empty()) return;
        int n = 0;
        CAD_BeginTransaction("지도 투명도");
        if (!full) {
            for (uint32_t id : allObjectIds()) {
                auto it = g_mapOrig.find(id);
                if (it == g_mapOrig.end()) {
                    if (!mapFadeable(id)) continue;
                    MapOrig o;
                    if (CAD_GetObjectOpacity(id, &o.opacity) != CAD_OK || CAD_GetColor(id, &o.color) != CAD_OK) continue;
                    CAD_GetObjectColorByLayer(id, &o.byLayer);
                    it = g_mapOrig.emplace(id, o).first;
                }
                // 불투명도만으론 겹친 메시가 진하게 남아 — 같은 비율로 색도 회색 쪽으로(둘 다 원래 값에서)
                const MapOrig& o = it->second;
                const double a = g_mapAlpha, g = 0.36;
                CAD_SetObjectOpacity(id, o.opacity * a);
                CAD_SetColor(id, CAD_Color{o.color.r * a + g * (1 - a), o.color.g * a + g * (1 - a), o.color.b * a + g * (1 - a)});
                ++n;
            }
        } else {
            for (const auto& [id, o] : g_mapOrig) {
                bool ok = false;
                if (CAD_ObjectExists(id, &ok) != CAD_OK || !ok) continue;
                CAD_SetObjectOpacity(id, o.opacity);
                CAD_SetColor(id, o.color);
                if (o.byLayer) CAD_SetObjectColorByLayer(id, true);
                ++n;
            }
            g_mapOrig.clear();
        }
        CAD_EndTransaction();
        if (n) print("[지도] 지도 투명도 " + std::to_string(static_cast<int>(std::lround(g_mapAlpha * 100))) + "% — 배경 건물·도로 " + withCommas(n) + "개");
    }

    // 후보지 지도 진행바(12/14 사용자 "오래 걸리면 waiting · 진행바") — 작업 스레드가 단계를 올리고, 엔진 틱이 0.25초마다 패널을 다시 그린다.
    // 마지막 "그리는 중"은 엔진 스레드에서 한 번에 그려 그동안 화면이 멈추므로, 그 단계를 패널에 먼저 보인 뒤 다음 틱에 그린다
    struct MapProg {
        std::atomic<bool> on{false};
        std::atomic<int> step{0};
        int total = 1;
        std::chrono::steady_clock::time_point start, painted;
        std::mutex mu;
        std::string what;
    };
    MapProg g_mapProg;
    bool g_mapProgPosted = false;
    void mapProgSet(int step, const std::string& what) {
        std::lock_guard<std::mutex> lk(g_mapProg.mu);
        g_mapProg.step = step;
        g_mapProg.what = what;
    }
    std::string mapProgWhat() {
        std::lock_guard<std::mutex> lk(g_mapProg.mu);
        return g_mapProg.what;
    }
    void mapProgTick(void*) {
        g_mapProgPosted = false;
        if (g_cancel) g_mapProg.on = false;
        if (!g_mapProg.on) return;
        const auto now = std::chrono::steady_clock::now();
        if (now - g_mapProg.painted >= std::chrono::milliseconds(250)) { g_mapProg.painted = now; refreshPanel(); }
        if (CAD_Post(&mapProgTick, nullptr) == CAD_OK) g_mapProgPosted = true;
    }
    void mapProgBegin(int total, const std::string& what) {
        g_mapProg.total = std::max(1, total);
        g_mapProg.start = g_mapProg.painted = std::chrono::steady_clock::now();
        mapProgSet(0, what);
        g_mapProg.on = true;
        refreshPanel();
        if (!g_mapProgPosted && CAD_Post(&mapProgTick, nullptr) == CAD_OK) g_mapProgPosted = true;
    }
    // 지금 지도 탭의 땅 높이(그릴 높이 m, 과장 곱함) — 지도를 그린 뒤 고르는 후보지 강조 판을 땅에 깔 때 쓴다
    struct MapGround {
        int doc = -1;
        site::ground::Grid grid;
        double ox = 0, oy = 0, gx = 1, gMiss = 0, gLon[3] = {0, 0, 0}, gLat[3] = {0, 0, 0};
        double at(double x, double y) const {   // x,y = 5186 m
            double z = 0;
            const double dx = x - ox, dy = y - oy;
            if (!grid.atLonLat(gLon[0] + gLon[1] * dx + gLon[2] * dy, gLat[0] + gLat[1] * dx + gLat[2] * dy, z)) z = gMiss;
            return z * gx;
        }
    };
    MapGround g_mapGround;

    void placeMap(const std::vector<MapSite>& sites, const std::vector<MapOut>& outs, const MapArea& area, const MapRoads& rd) {
        g_mapProg.on = false;   // 진행바는 여기서 끝(끝에 refreshPanel)
        // 앞 지도 탭은 닫고 새로(실제 건물은 열 때 범위가 정해진다 — 후보지가 바뀌면 범위도 바뀐다)
        if (const int old = findMapDoc(); old >= 0) CAD_CloseDocument(old);
        g_mapSig.clear();
        int32_t made = -1;
        if (CAD_NewDocument(kMapTitle, &made) != CAD_OK) { print("[지도] 새 탭을 못 열었습니다: " + lastError()); return; }
        g_mapSig = g_mapSigPending;
        g_ui.solo = false;   // 지도는 숨기지 않는다
        // 실제 건물 — 빈 새 탭에 엔진 open(중심을 1 m 로 반올림해 원점으로 둔다)
        bool real = false;
        int buildings = 0;
        if (area.ok && openAround(area.file, area.cx, area.cy, area.r, "[지도]")) {
            if (CAD_GetActiveDocument() != made) CAD_CloseDocument(made);   // 빈 탭을 못 쓰고 새 탭을 열었으면 빈 탭은 닫는다
            buildings = std::max(0, CAD_GetObjectIds(nullptr, 0));
            real = buildings > 0;
            if (real) renameActiveDoc(kMapTitle);
        }
        // 원점 = 실제 건물이면 엔진과 같게(열기 중심 1 m), 아니면 후보지 가운데(100 m 단위) · 장면 mm
        double ox = 0, oy = 0, x0 = 1e18, y0 = 1e18, x1 = -1e18, y1 = -1e18;
        for (const auto& m : sites) {
            ox += m.cx / sites.size(); oy += m.cy / sites.size();
            x0 = std::min(x0, m.cx - m.radius); y0 = std::min(y0, m.cy - m.radius);
            x1 = std::max(x1, m.cx + m.radius); y1 = std::max(y1, m.cy + m.radius);
        }
        if (real) { ox = std::round(area.cx); oy = std::round(area.cy); }
        else { ox = std::round(ox / 100) * 100; oy = std::round(oy / 100) * 100; }
        const auto byA1 = real ? sceneIdsByA1() : std::map<std::string, std::vector<uint32_t>>{};
        auto P = [&](double x, double y, double z) { return CAD_GeVec3{(x - ox) * 1000.0, (y - oy) * 1000.0, z * 1000.0}; };
        // 땅 높이(칸 방식 ground 층 — site::ground) — G = 그 자리 표고(m, 해발 그대로 × 높이 과장, 꺼져 있으면 0). PG = 땅 위 z.
        // 표고 그대로 = 웹 엔진 geo 땅과 같은 기준(12/15 m5 와 맞춤 — .lot 를 같이 열어도 높이가 맞고, 땅이 엔진 격자 판(z 0) 위라 빗금이 안 비친다)
        const site::ground::Grid* grd = rd.ground.empty() ? nullptr : &rd.ground;
        if (!rd.groundErr.empty()) print("[지도] 땅 높이 — " + rd.groundErr);
        const double gx = std::clamp(g_ui.settings.groundScale, 1.0, 5.0);   // 높이 과장(패널 "높이 과장")
        const double g0 = 0;   // 표고 기준(0 = 해발 0)
        double gMiss = 0, gLon[3] = {0, 0, 0}, gLat[3] = {0, 0, 0};   // 이 범위(수 km)는 5186 → 경위도를 아핀으로(오차 cm)
        if (grd) {
            double lo, la, lx, ax, ly, ay;
            site::ground::to4326(ox, oy, lo, la);
            site::ground::to4326(ox + 1000, oy, lx, ax);
            site::ground::to4326(ox, oy + 1000, ly, ay);
            gLon[0] = lo; gLon[1] = (lx - lo) / 1000; gLon[2] = (ly - lo) / 1000;
            gLat[0] = la; gLat[1] = (ax - la) / 1000; gLat[2] = (ay - la) / 1000;
            // 자료 없는 점(바다 밖 등)은 범위에서 가장 낮은 땅으로
            double bx0 = x0, by0 = y0, bx1 = x1, by1 = y1;
            if (area.r > 0) { bx0 = std::min(bx0, area.cx - area.r); by0 = std::min(by0, area.cy - area.r); bx1 = std::max(bx1, area.cx + area.r); by1 = std::max(by1, area.cy + area.r); }
            double lowest = 1e9;
            for (int j = 0; j <= 60; ++j)
                for (int i = 0; i <= 60; ++i) {
                    const double dx = bx0 + (bx1 - bx0) * i / 60 - ox, dy = by0 + (by1 - by0) * j / 60 - oy;
                    double z = 0;
                    if (grd->atLonLat(gLon[0] + gLon[1] * dx + gLon[2] * dy, gLat[0] + gLat[1] * dx + gLat[2] * dy, z)) lowest = std::min(lowest, z);
                }
            gMiss = lowest < 1e8 ? lowest : 0.0;
        }
        g_mapGround = MapGround{};
        if (grd) {
            g_mapGround.doc = CAD_GetActiveDocument();
            g_mapGround.grid = *grd;
            g_mapGround.ox = ox; g_mapGround.oy = oy; g_mapGround.gx = gx; g_mapGround.gMiss = gMiss;
            std::copy(gLon, gLon + 3, g_mapGround.gLon);
            std::copy(gLat, gLat + 3, g_mapGround.gLat);
        }
        auto G = [&](double x, double y) -> double {
            if (!grd) return 0.0;
            double z = 0;
            const double dx = x - ox, dy = y - oy;
            if (!grd->atLonLat(gLon[0] + gLon[1] * dx + gLon[2] * dy, gLat[0] + gLat[1] * dx + gLat[2] * dy, z)) z = gMiss;
            return (z - g0) * gx;
        };
        auto PG = [&](double x, double y, double z) { return P(x, y, z + G(x, y)); };
        // 원 둘레에서 가장 높은 땅 — 원·띠를 그 높이에(비탈에서 땅에 묻히지 않게)
        auto ringTop = [&](double cx, double cy, double r) {
            if (!grd) return 0.0;
            double t = -1e9;
            for (int k = 0; k < 96; ++k) t = std::max(t, G(cx + r * std::cos(k * 6.283185307 / 96), cy + r * std::sin(k * 6.283185307 / 96)));
            return std::max(t, G(cx, cy));
        };
        std::map<uint32_t, double> lifted;   // 엔진이 연 건물을 땅 높이로 올린 양(m) — 지붕 높이 읽을 때 뺀다
        const double span = std::max(x1 - x0, y1 - y0);
        const double txt = std::max(40.0, span / 32.0);       // 이름표 높이(m) — 멀리 떨어져도 보이게
        const double pinR = std::max(14.0, span / 220.0), pinH = std::max(120.0, span / 25.0);
        uint32_t layer = 0;
        if (CAD_FindLayer("후보지 지도", &layer) != CAD_OK && CAD_CreateLayer("후보지 지도", &layer) != CAD_OK) layer = 0;
        // 꾸밈 글·선(제목 · 축척 · 대기업 · 1위에서 거리 · 도로 이름)은 잠긴 도면층에 — 누름 대상에서 빠진다(12/14 사용자 "1위 핀 선택시 반응이 없음").
        // 엔진은 글을 화면 상자 안이면 메시보다 먼저 집는데, 비스듬한 보기에서 긴 제목 글의 상자가 A 핀을 덮어 핀 대신 제목이 잡혔다
        uint32_t decoLayer = 0, nameLayer = 0;
        if (CAD_FindLayer(kMapDecoLayer, &decoLayer) != CAD_OK && CAD_CreateLayer(kMapDecoLayer, &decoLayer) != CAD_OK) decoLayer = 0;
        if (CAD_FindLayer(kMapRoadNameLayer, &nameLayer) != CAD_OK && CAD_CreateLayer(kMapRoadNameLayer, &nameLayer) != CAD_OK) nameLayer = 0;
        if (decoLayer) CAD_SetLayerLocked(decoLayer, false);   // 같은 탭을 다시 쓰면 앞에서 잠가 둔 것 — 만드는 동안은 풀고 끝에 잠근다
        if (nameLayer) CAD_SetLayerLocked(nameLayer, false);
        CAD_BeginTransaction("후보지 지도");
        int count = 0;
        std::vector<uint32_t> frame;   // 시점을 맞출 것(원 · 핀 · 축척 막대 — 긴 제목 글은 빼고) — 실제 건물 전체보다 좁게
        auto finish = [&](uint32_t id, const site::Rgb3& c, const std::string& letter, bool bg = false, bool deco = false) {
            CAD_SetColor(id, CAD_Color{c.r, c.g, c.b});
            if (deco && decoLayer) CAD_SetObjectLayer(id, decoLayer);
            else if (layer) CAD_SetObjectLayer(id, layer);
            mj::Value t = mj::Value::object();
            t.set("letter", mj::Value::of(letter));
            if (bg) t.set("bg", mj::Value::flag(true));   // 배경 건물 — "지도는 옅게"에서 옅어짐
            CAD_SetPluginTag(id, kOwner, "map", mj::dump(t).c_str());
            ++count;
        };
        auto text = [&](double x, double y, double z, const std::string& s, double h, const site::Rgb3& c, const std::string& letter, bool deco = false) -> uint32_t {
            uint32_t id = 0;
            if (CAD_CreateText(PG(x, y, z + (grd ? 3.0 : 0.0)), s.c_str(), h * 1000.0, nullptr, &id) == CAD_OK) { finish(id, c, letter, false, deco); return id; }
            return 0;
        };
        // 땅 — 범위 전체를 약 20~30 m 격자로. 보기 셋(도면층 하나씩, 고른 것만 보임 — 패널 "지형 색"):
        //   "땅 높이" 한 가지 색(도면층 색 따름) · "땅 높이 — 높이별 색"(높이 띠마다 메시) · "땅 높이 — 경사"(걷기 힘든 비탈만 칠함)
        // + "등고선"(켜고 끄기). 모두 잠긴 도면층(누름은 위 건물·핀이). 12/15 사용자 "높이별 색이랑 등고선" · "다른 뷰에서 볼 수 있게"
        // 범위 건물을 윤곽대로 그릴 것(엔진이 연 건물은 빼고) — 땅을 만들기 전에 고른다(그 건물 밑 땅을 바닥 높이로 깎으려고)
        const bool wideOn = !rd.wide.empty() && (real || !area.ok);
        std::map<std::string, std::pair<std::size_t, int>> roleOf;   // A1 → (후보지, 1 고객 · 2 후보지 건물)
        std::vector<std::pair<const site::Building*, int>> wideKeep;   // 건물 · 후보지(-1 = 원 밖)
        std::size_t wideSkipped = 0;
        if (wideOn) {
            for (std::size_t i = 0; i < sites.size(); ++i) {
                for (const auto& cu : sites[i].custs) roleOf[cu.a1] = {i, 1};
                roleOf[sites[i].a1] = {i, 2};
            }
            auto siteAt = [&](double x, double y) -> int {
                for (std::size_t i = 0; i < sites.size(); ++i)
                    if (std::hypot(x - sites[i].cx, y - sites[i].cy) <= sites[i].radius) return static_cast<int>(i);
                return -1;
            };
            auto npts = [](const site::Building& b) { std::size_t n = 0; for (const auto& r : b.rings) n += r.size(); return n; };
            std::vector<std::pair<const site::Building*, int>> outside;
            std::size_t used = 0;
            for (const auto& b : rd.wide) {
                if (b.rings.empty() || byA1.count(b.a1)) continue;   // 엔진이 이미 연 건물은 두 번 안 그린다
                const auto rl = roleOf.find(b.a1);
                const int at = rl != roleOf.end() ? static_cast<int>(rl->second.first) : siteAt(b.cx, b.cy);
                if (at >= 0) { wideKeep.push_back({&b, at}); used += npts(b); }
                else outside.push_back({&b, -1});
            }
            std::size_t budget = kMapWidePoints;   // 시험용 LOTCAD_SITE_MAP_POINTS(0 = 한도 없음)
            if (const char* ev = std::getenv("LOTCAD_SITE_MAP_POINTS")) { const long long v = std::atoll(ev); budget = v > 0 ? static_cast<std::size_t>(v) : SIZE_MAX; }
            std::sort(outside.begin(), outside.end(), [](const auto& a, const auto& b) { return a.first->footprint > b.first->footprint; });
            for (const auto& o : outside) {
                const std::size_t n = npts(*o.first);
                if (used + n > budget) { ++wideSkipped; continue; }
                used += n;
                wideKeep.push_back(o);
            }
        }
        int groundPts = 0, contourLines = 0;
        double contourStep = 0;
        // 그린 땅 면(건물 터를 깎은 격자) — 도로는 이 면을 따라간다. 격자 칸 안은 그린 삼각형(a,b,d · a,d,c)과 같게 보간
        std::vector<double> hzD;
        double dX0 = 0, dY0 = 0, dStep = 1;
        int dNx = 0, dNy = 0;
        auto GD = [&](double x, double y) -> double {
            if (hzD.empty()) return G(x, y);
            const double fi = std::clamp((x - dX0) / dStep, 0.0, dNx - 1.000001), fj = std::clamp((y - dY0) / dStep, 0.0, dNy - 1.000001);
            const int i = std::min(static_cast<int>(fi), dNx - 2), j = std::min(static_cast<int>(fj), dNy - 2);
            const double u = fi - i, v = fj - j;
            auto Z = [&](int a, int b) { return hzD[static_cast<std::size_t>(b) * dNx + a]; };
            const double za = Z(i, j), zb = Z(i + 1, j), zc = Z(i, j + 1), zd = Z(i + 1, j + 1);
            return u >= v ? za + u * (zb - za) + v * (zd - zb) : za + v * (zc - za) + u * (zd - zc);
        };
        std::map<const site::Building*, double> wideBase;   // 윤곽대로 그리는 건물의 바닥(그릴 높이 m)
        if (grd) {
            double gx0 = x0 - txt * 3, gy0 = y0 - txt * 3, gx1 = x1 + txt * 3, gy1 = y1 + txt * 3;
            if (area.r > 0) { gx0 = std::min(gx0, area.cx - area.r); gy0 = std::min(gy0, area.cy - area.r); gx1 = std::max(gx1, area.cx + area.r); gy1 = std::max(gy1, area.cy + area.r); }
            const double step = std::max(10.0, std::max(gx1 - gx0, gy1 - gy0) / 400.0);   // 약 400×400 점(좁은 지도는 13 m 안팎 — 건물 터를 깎을 만큼)
            const int nx = static_cast<int>(std::ceil((gx1 - gx0) / step)) + 1, ny = static_cast<int>(std::ceil((gy1 - gy0) / step)) + 1;
            std::vector<double> hz(static_cast<std::size_t>(nx) * ny);   // 그릴 높이(과장 곱함, 가장 낮은 땅 = 0)
            for (int j = 0; j < ny; ++j)
                for (int i = 0; i < nx; ++i) hz[static_cast<std::size_t>(j) * nx + i] = G(gx0 + i * step, gy0 + j * step);
            auto H = [&](int a, int b) { return hz[static_cast<std::size_t>(std::clamp(b, 0, ny - 1)) * nx + std::clamp(a, 0, nx - 1)]; };
            auto real0 = [&](double h) { return h / gx + g0; };   // 그릴 높이 → 실제 표고(m)
            // 건물 바닥 = 윤곽 꼭짓점 자리 땅 중 가장 낮은 곳(비탈에서 뜨지 않게). 그 건물이 걸친 땅 격자는 바닥 높이까지 깎는다 —
            // 30 m 땅 자료와 20 m 격자는 건물 터(비탈을 깎아 만든 평평한 자리)를 못 담아서, 오르막 쪽이 땅에 묻히고 긴 건물은 통째로 묻혔다
            // (12/15 사용자 "높이때문에 건물이 묻혀있는건지 확인" — 동탄 A 2 km 6,799동 중 1 m 넘게 묻힘 2,712동 · 통째로 36동 →
            //  깎은 뒤 169동 · 0동, 벽 밑 틈 2 m 넘게 387동(이웃 건물 바닥 차이를 2 m 안으로 나눈 탓) — 좁은 지도 격자 20 → 13 m).
            // 깎은 땅은 그리는 면(과 도로)에만 — 높이별 색·경사·등고선은 원래 땅 자료로 잰다
            hzD = hz;
            dX0 = gx0; dY0 = gy0; dStep = step; dNx = nx; dNy = ny;
            using Ring = std::vector<std::pair<double, double>>;
            // 건물 터 깎기 — 윤곽 안 격자점은 바닥 높이까지, 윤곽이 지나는 칸의 바깥 꼭짓점도 바닥 높이까지(빈 땅이면) ·
            // 그 점이 다른 건물 밑이면 2 m 까지만(이웃이 뜨지 않게). 모든 건물을 모은 뒤 한 번에(다른 건물 밑인지 알아야 해서)
            const double padOut = 2.0 * gx;
            std::deque<std::vector<Ring>> boxStore;
            std::vector<std::pair<const std::vector<Ring>*, double>> padList;
            std::vector<uint8_t> occ(hz.size(), 0);   // 어느 건물 윤곽 안인 격자점
            std::vector<double> bareLo(hz.size(), 1e300), bareHi(hz.size(), -1e300);   // 빈 땅 점에 걸친 건물들 바닥(가장 낮은 · 높은)
            auto insideOf = [](const std::vector<Ring>& rings, double px, double py) {   // 짝홀 — 구멍 고리는 빠진다
                bool in = false;
                for (const auto& r : rings)
                    for (std::size_t k = 0, m = r.size() - 1; k < r.size(); m = k++)
                        if ((r[k].second > py) != (r[m].second > py) &&
                            px < (r[m].first - r[k].first) * (py - r[k].second) / (r[m].second - r[k].second) + r[k].first) in = !in;
                return in;
            };
            auto boxRange = [&](const std::vector<Ring>& rings, int& i0, int& i1, int& j0, int& j1) {
                double mnx = 1e300, mny = 1e300, mxx = -1e300, mxy = -1e300;
                for (const auto& r : rings) for (const auto& q : r) { mnx = std::min(mnx, q.first); mny = std::min(mny, q.second); mxx = std::max(mxx, q.first); mxy = std::max(mxy, q.second); }
                if (mnx > mxx) return false;
                i0 = std::max(0, static_cast<int>(std::ceil((mnx - gx0) / step))); i1 = std::min(nx - 1, static_cast<int>(std::floor((mxx - gx0) / step)));
                j0 = std::max(0, static_cast<int>(std::ceil((mny - gy0) / step))); j1 = std::min(ny - 1, static_cast<int>(std::floor((mxy - gy0) / step)));
                return true;
            };
            auto padRings = [&](const std::vector<Ring>& rings, double base) {
                padList.push_back({&rings, base});
                int i0 = 0, i1 = -1, j0 = 0, j1 = -1;
                if (boxRange(rings, i0, i1, j0, j1))
                    for (int j = j0; j <= j1; ++j)
                        for (int i = i0; i <= i1; ++i)
                            if (insideOf(rings, gx0 + i * step, gy0 + j * step)) occ[static_cast<std::size_t>(j) * nx + i] = 1;
            };
            auto applyPad = [&](const std::vector<Ring>& rings, double base) {
                auto inside = [&](double px, double py) { return insideOf(rings, px, py); };
                auto lowerAt = [&](int i, int j, bool in) {
                    if (i < 0 || j < 0 || i >= nx || j >= ny) return;
                    const std::size_t at = static_cast<std::size_t>(j) * nx + i;
                    if (in) hzD[at] = std::min(hzD[at], base - 0.3);
                    else if (occ[at]) hzD[at] = std::min(hzD[at], std::max(base - 0.3, hz[at] - padOut));
                    else { bareLo[at] = std::min(bareLo[at], base); bareHi[at] = std::max(bareHi[at], base); }
                };
                for (const auto& r : rings)
                    for (std::size_t k = 0; k < r.size(); ++k) {
                        const auto& a = r[k];
                        const auto& e = r[(k + 1) % r.size()];
                        const int n = static_cast<int>(std::ceil(std::hypot(e.first - a.first, e.second - a.second) / (step * 0.25))) + 1;   // 가장자리가 지나는 칸
                        for (int q = 0; q <= n; ++q) {
                            const int i = static_cast<int>(std::floor((a.first + (e.first - a.first) * q / n - gx0) / step));
                            const int j = static_cast<int>(std::floor((a.second + (e.second - a.second) * q / n - gy0) / step));
                            for (int dj = 0; dj < 2; ++dj)
                                for (int di = 0; di < 2; ++di) lowerAt(i + di, j + dj, inside(gx0 + (i + di) * step, gy0 + (j + dj) * step));
                        }
                    }
                int i0 = 0, i1 = -1, j0 = 0, j1 = -1;
                if (!boxRange(rings, i0, i1, j0, j1)) return;
                for (int j = j0; j <= j1; ++j)
                    for (int i = i0; i <= i1; ++i)
                        if (inside(gx0 + i * step, gy0 + j * step)) lowerAt(i, j, true);
            };
            // 바닥 = 윤곽 꼭짓점 자리 땅(자료 높이 · 그린 면 중 낮은 쪽) 가운데 가장 낮은 곳 — 모든 건물 바닥을 깎기 전 땅으로 먼저 정한다(순서 탓 없이)
            auto lowestUnder = [&](const std::vector<Ring>& rings) {
                double z = 1e300;
                for (const auto& r : rings) for (const auto& q : r) z = std::min({z, G(q.first, q.second), GD(q.first, q.second)});
                return z;
            };
            // 윤곽대로 그릴 건물도 같은 규칙 — 바닥은 아무 터도 깎기 전 땅으로 먼저(순서 탓이 없게)
            for (const auto& [b, at] : wideKeep) wideBase[b] = lowestUnder(b->rings);
            // 땅 객체를 만들기 전에(그때는 장면에 엔진 건물만 있다). 같은 양끼리 한 번에 옮김
            if (real) {
                std::map<uint32_t, const site::Building*> shapeOf;   // 장면 id → 윤곽(엔진 파일을 플러그인이 따로 읽은 것 · A1 로 잇는다)
                {
                    std::map<std::string, const site::Building*> byA;
                    for (const auto& b : rd.engineShapes) if (!b.rings.empty()) byA.emplace(b.a1, &b);
                    for (const auto& [a1, ids] : byA1)
                        if (const auto f = byA.find(a1); f != byA.end()) for (uint32_t id2 : ids) shapeOf[id2] = f->second;
                }
                struct Eng { uint32_t id; CAD_GeVec3 lo, hi; };
                std::vector<Eng> eng;
                for (uint32_t id2 : allObjectIds()) {
                    CAD_GeVec3 lo{}, hi{};
                    if (CAD_GetBoundsWorld(id2, &lo, &hi) != CAD_OK) continue;
                    eng.push_back({id2, lo, hi});
                }
                std::map<long long, std::vector<uint32_t>> byDz;   // 10 cm 단위
                for (const auto& en : eng) {
                    const uint32_t id2 = en.id;
                    const CAD_GeVec3 lo = en.lo, hi = en.hi;
                    const double ax = lo.x / 1000 + ox, ay = lo.y / 1000 + oy, bx = hi.x / 1000 + ox, by = hi.y / 1000 + oy;
                    const auto sf = shapeOf.find(id2);
                    const std::vector<Ring> box{{{ax, ay}, {bx, ay}, {bx, by}, {ax, by}}};
                    const std::vector<Ring>& rings = sf != shapeOf.end() ? sf->second->rings : box;   // 윤곽을 못 찾으면 상자
                    const long long k = std::llround(lowestUnder(rings) * 10);
                    if (sf != shapeOf.end()) padRings(sf->second->rings, lo.z / 1000 + k / 10.0);
                    else { boxStore.push_back(box); padRings(boxStore.back(), lo.z / 1000 + k / 10.0); }
                    if (k != 0) byDz[k].push_back(id2);
                }
                for (const auto& [k, ids] : byDz) {
                    if (CAD_EntityMove(ids.data(), static_cast<uint32_t>(ids.size()), CAD_GeVec3{0, 0, k * 100.0}) != CAD_OK) continue;
                    for (uint32_t id2 : ids) lifted[id2] = k / 10.0;
                }
            }
            for (const auto& [b, at] : wideKeep) padRings(b->rings, wideBase[b]);
            for (const auto& [rings, base] : padList) applyPad(*rings, base);
            // 빈 땅 점 — 걸친 건물 중 낮은 바닥까지 깎되, 높은 건물 바닥보다 2 m 넘게는 안 내린다(높은 쪽 벽 밑이 뜨지 않게 · 낮은 쪽은 조금 묻힘)
            for (std::size_t at = 0; at < hzD.size(); ++at)
                if (bareLo[at] < 1e299) hzD[at] = std::min(hzD[at], std::max(bareLo[at], bareHi[at] - padOut) - 0.3);
            auto HD = [&](int a, int b) { return hzD[static_cast<std::size_t>(std::clamp(b, 0, ny - 1)) * nx + std::clamp(a, 0, nx - 1)]; };
            std::vector<CAD_GeVec3> allPts, allNrm;
            allPts.reserve(hz.size());
            allNrm.reserve(hz.size());
            for (int j = 0; j < ny; ++j)
                for (int i = 0; i < nx; ++i) {
                    allPts.push_back(P(gx0 + i * step, gy0 + j * step, HD(i, j)));
                    const double ddx = (HD(i + 1, j) - HD(i - 1, j)) / (2 * step), ddy = (HD(i, j + 1) - HD(i, j - 1)) / (2 * step), L = std::sqrt(ddx * ddx + ddy * ddy + 1);
                    allNrm.push_back({-ddx / L, -ddy / L, 1 / L});
                }
            groundPts = static_cast<int>(allPts.size());
            auto layerOf = [&](const char* name, const CAD_Color* firstColor) -> uint32_t {
                uint32_t L = 0;
                bool made = false;
                if (CAD_FindLayer(name, &L) != CAD_OK) made = CAD_CreateLayer(name, &L) == CAD_OK;
                if (CAD_FindLayer(name, &L) != CAD_OK) return 0;
                CAD_SetLayerLocked(L, false);
                if (made && firstColor) CAD_SetLayerColor(L, *firstColor);
                return L;
            };
            auto tagGround = [&](uint32_t id, const char* kind) {
                mj::Value t = mj::Value::object();
                t.set("letter", mj::Value::of(""));
                t.set("ground", mj::Value::of(kind));
                CAD_SetPluginTag(id, kOwner, "map", mj::dump(t).c_str());
                ++count;
            };
            // 사각 칸(i,j)마다 두 삼각형 — keep(i,j) 가 고른 칸만 쓰는 점을 새로 번호 매겨 메시 하나로(byLayer = 도면층 색 따름)
            auto cellsMesh = [&](uint32_t L, const std::function<bool(int, int)>& keep, const CAD_Color* col, const char* kind) {
                std::vector<int32_t> remap(allPts.size(), -1);
                std::vector<CAD_GeVec3> pts, nrm;
                std::vector<uint32_t> idx;
                auto use = [&](uint32_t v) {
                    if (remap[v] < 0) { remap[v] = static_cast<int32_t>(pts.size()); pts.push_back(allPts[v]); nrm.push_back(allNrm[v]); }
                    return static_cast<uint32_t>(remap[v]);
                };
                for (int j = 0; j + 1 < ny; ++j)
                    for (int i = 0; i + 1 < nx; ++i) {
                        if (!keep(i, j)) continue;
                        const uint32_t a = static_cast<uint32_t>(j * nx + i), b = a + 1, c = a + static_cast<uint32_t>(nx), d = c + 1;
                        for (uint32_t q : {a, b, d, a, d, c}) idx.push_back(use(q));
                    }
                if (idx.empty()) return;
                uint32_t id = 0;
                if (CAD_CreateMesh(pts.data(), static_cast<uint32_t>(pts.size()), idx.data(), static_cast<uint32_t>(idx.size()), nrm.data(), nullptr, &id) != CAD_OK) return;
                if (L) CAD_SetObjectLayer(id, L);
                if (col) CAD_SetColor(id, *col);
                else if (L) CAD_SetObjectColorByLayer(id, true);
                tagGround(id, kind);
            };
            // 1) 한 가지 색 — 땅 색 = 도면층 색(도면층 창에서 "땅 높이" 색을 바꾸면 따라 바뀜, 12/15 "지형도 색상을 다른 걸로"). 처음 만들 때만 기본 색
            const CAD_Color base{0.17, 0.19, 0.17};
            const uint32_t plainL = layerOf(kGroundPlainLayer, &base);
            cellsMesh(plainL, [](int, int) { return true; }, nullptr, "plain");
            // 2) 높이별 색 — 실제 표고를 보기 좋은 간격(5·10·20·25·50·100 m)으로 6~9 띠, 낮은 초록 → 노랑 → 갈색 → 밝은 회갈색
            double lo = 1e9, hi = -1e9;
            for (double h : hz) { lo = std::min(lo, real0(h)); hi = std::max(hi, real0(h)); }
            auto nice = [](double raw) { for (double c : {5.0, 10.0, 20.0, 25.0, 50.0, 100.0, 200.0}) if (raw <= c) return c; return 500.0; };
            const double band = nice(std::max(1.0, (hi - lo) / 7.0));
            const int b0 = static_cast<int>(std::floor(lo / band)), b1 = static_cast<int>(std::floor(hi / band));
            const uint32_t bandL = layerOf(kGroundBandLayer, nullptr);
            static const double kPal[5][3] = {{0.16, 0.33, 0.20}, {0.36, 0.45, 0.22}, {0.55, 0.50, 0.26}, {0.52, 0.38, 0.24}, {0.62, 0.58, 0.54}};
            for (int b = b0; b <= b1; ++b) {
                const double t = b1 > b0 ? static_cast<double>(b - b0) / (b1 - b0) : 0.0, f = t * 4;
                const int k = std::min(3, static_cast<int>(f));
                const double u = f - k;
                const CAD_Color c{kPal[k][0] + (kPal[k + 1][0] - kPal[k][0]) * u, kPal[k][1] + (kPal[k + 1][1] - kPal[k][1]) * u, kPal[k][2] + (kPal[k + 1][2] - kPal[k][2]) * u};
                cellsMesh(bandL, [&](int i, int j) {
                    const double m = real0((H(i, j) + H(i + 1, j) + H(i, j + 1) + H(i + 1, j + 1)) / 4);
                    return static_cast<int>(std::floor(m / band)) == b;
                }, &c, "band");
            }
            // 3) 경사 — 칸의 실제 기울기(과장 빼고): 5 % 아래 어둡게(한 가지 색과 같은 톤) · 5~10 % 노랑 · 10~15 % 주황 · 15 % 넘음 빨강.
            // 걸어서 오기 힘든 곳이 바로 보이게(12/15 사용자 "교통과 언덕 이런 것도 영향")
            // 칸 하나(20 m)로 재면 평지 도심의 자잘한 들쭉날쭉(건물 지운 자리 등)이 빨갛게 잡혀서, 앞뒤 k 칸씩 약 80~100 m 에 걸쳐 잰다
            const int sk = std::max(1, static_cast<int>(std::lround((80.0 / step - 1) / 2)));
            const double sBase = (2 * sk + 1) * step;
            auto slopeOf = [&](int i, int j) {
                const double dx = ((H(i + 1 + sk, j) + H(i + 1 + sk, j + 1)) - (H(i - sk, j) + H(i - sk, j + 1))) / (2 * sBase) / gx;
                const double dy = ((H(i, j + 1 + sk) + H(i + 1, j + 1 + sk)) - (H(i, j - sk) + H(i + 1, j - sk))) / (2 * sBase) / gx;
                return std::hypot(dx, dy) * 100.0;   // %
            };
            const uint32_t slopeL = layerOf(kGroundSlopeLayer, nullptr);
            static const double kCut[5] = {-1, 5, 10, 15, 1e9};
            static const CAD_Color kSlopeCol[4] = {{0.17, 0.19, 0.17}, {0.62, 0.56, 0.20}, {0.78, 0.45, 0.16}, {0.78, 0.20, 0.16}};
            for (int c = 0; c < 4; ++c)
                cellsMesh(slopeL, [&](int i, int j) { const double sl = slopeOf(i, j); return sl > kCut[c] && sl <= kCut[c + 1]; }, &kSlopeCol[c], "slope");
            // 4) 등고선 — 실제 표고 간격(5·10·20·25·50·100 m, 범위를 12 줄쯤으로), 다섯 번째마다 굵게·밝게 + 높이 숫자. 땅 위 0.6 m
            contourStep = nice(std::max(1.0, (hi - lo) / 12.0));
            const uint32_t conL = layerOf(kGroundContourLayer, nullptr);
            std::vector<std::array<double, 2>> labelsAt;   // 숫자 자리(겹치지 않게)
            for (double lv = std::ceil(lo / contourStep) * contourStep; lv <= hi; lv += contourStep) {
                const double zl = (lv - g0) * gx;   // 그릴 높이
                // 마칭 스퀘어 — 칸 변 위 교차점(변 번호로 이어 붙인다)
                using Key = std::pair<long long, int>;   // (점 번호, 0 가로 변 · 1 세로 변)
                std::map<Key, std::vector<Key>> adj;
                auto edgeKey = [&](int i, int j, int dir) { return Key{static_cast<long long>(j) * nx + i, dir}; };
                auto cross = [&](double a, double b) { return (a < zl) != (b < zl); };
                for (int j = 0; j + 1 < ny; ++j)
                    for (int i = 0; i + 1 < nx; ++i) {
                        std::vector<Key> ks;
                        if (cross(H(i, j), H(i + 1, j))) ks.push_back(edgeKey(i, j, 0));           // 아래 변
                        if (cross(H(i + 1, j), H(i + 1, j + 1))) ks.push_back(edgeKey(i + 1, j, 1));   // 오른 변
                        if (cross(H(i, j + 1), H(i + 1, j + 1))) ks.push_back(edgeKey(i, j + 1, 0));   // 위 변
                        if (cross(H(i, j), H(i, j + 1))) ks.push_back(edgeKey(i, j, 1));           // 왼 변
                        if (ks.size() == 2) { adj[ks[0]].push_back(ks[1]); adj[ks[1]].push_back(ks[0]); }
                        else if (ks.size() == 4) {   // 안장 — 가운데 값으로 짝
                            const bool hiC = (H(i, j) + H(i + 1, j) + H(i, j + 1) + H(i + 1, j + 1)) / 4 >= zl;
                            const bool hiA = H(i, j) >= zl;
                            if (hiC == hiA) { adj[ks[0]].push_back(ks[1]); adj[ks[1]].push_back(ks[0]); adj[ks[2]].push_back(ks[3]); adj[ks[3]].push_back(ks[2]); }
                            else { adj[ks[0]].push_back(ks[3]); adj[ks[3]].push_back(ks[0]); adj[ks[1]].push_back(ks[2]); adj[ks[2]].push_back(ks[1]); }
                        }
                    }
                auto ptOf = [&](const Key& k) {
                    const int i = static_cast<int>(k.first % nx), j = static_cast<int>(k.first / nx);
                    const int i2 = k.second == 0 ? i + 1 : i, j2 = k.second == 0 ? j : j + 1;
                    const double a = H(i, j), b = H(i2, j2), t = std::fabs(b - a) < 1e-9 ? 0.5 : (zl - a) / (b - a);
                    return std::array<double, 2>{gx0 + (i + (i2 - i) * t) * step, gy0 + (j + (j2 - j) * t) * step};
                };
                const bool major = std::fmod(std::fabs(lv), contourStep * 5) < 1e-6;
                const CAD_Color col = major ? CAD_Color{0.86, 0.78, 0.58} : CAD_Color{0.55, 0.50, 0.40};
                std::set<Key> done;
                for (const auto& [k0, nb] : adj) {
                    if (done.count(k0)) continue;
                    // 사슬 끝(이웃 1개)부터 — 고리면 아무 데서나
                    Key start = k0;
                    {
                        std::set<Key> seen{k0};
                        Key prev = k0, cur = k0;
                        while (true) {
                            const auto& n = adj[cur];
                            if (n.size() < 2) { start = cur; break; }
                            const Key nxt = n[0] == prev ? n[1] : n[0];
                            if (seen.count(nxt)) break;
                            seen.insert(nxt);
                            prev = cur;
                            cur = nxt;
                        }
                    }
                    std::vector<std::array<double, 2>> chain;
                    Key prev{-1, -1}, cur = start;
                    while (!done.count(cur)) {
                        done.insert(cur);
                        chain.push_back(ptOf(cur));
                        const auto& n = adj[cur];
                        Key nxt{-1, -1};
                        for (const auto& q : n) if (!(q == prev) && !done.count(q)) { nxt = q; break; }
                        if (nxt.first < 0) {   // 고리면 처음으로 닫기
                            for (const auto& q : n) if (q == start && chain.size() > 2) chain.push_back(chain.front());
                            break;
                        }
                        prev = cur;
                        cur = nxt;
                    }
                    if (chain.size() < 3) continue;
                    std::vector<CAD_GeVec3> pl;
                    pl.reserve(chain.size());
                    for (const auto& q : chain) pl.push_back(P(q[0], q[1], zl + 0.6));
                    uint32_t id = 0;
                    if (CAD_CreatePolyline(pl.data(), static_cast<uint32_t>(pl.size()), false, nullptr, &id) != CAD_OK) continue;
                    if (conL) CAD_SetObjectLayer(id, conL);
                    CAD_SetColor(id, col);
                    if (major) CAD_SetObjectProperty(id, "lineweight", "50");
                    tagGround(id, "contour");
                    ++contourLines;
                    // 굵은 선에 높이 숫자 — 사슬 가운데, 다른 숫자와 지도 폭/15 넘게 떨어진 곳만(최대 40개)
                    if (major && chain.size() > 12 && labelsAt.size() < 40) {
                        const auto& mid = chain[chain.size() / 2];
                        bool near = false;
                        for (const auto& q : labelsAt) if (std::hypot(q[0] - mid[0], q[1] - mid[1]) < std::max(gx1 - gx0, gy1 - gy0) / 15) near = true;
                        if (!near) {
                            uint32_t tid = 0;
                            char lab[32];
                            std::snprintf(lab, sizeof lab, "%.0f m", lv);
                            if (CAD_CreateText(P(mid[0], mid[1], zl + 1.5), lab, std::max(6.0, txt * 0.22) * 1000.0, nullptr, &tid) == CAD_OK) {
                                if (conL) CAD_SetObjectLayer(tid, conL);
                                CAD_SetColor(tid, CAD_Color{0.90, 0.84, 0.66});
                                tagGround(tid, "contour");
                                labelsAt.push_back(mid);
                            }
                        }
                    }
                }
            }
            applyGroundLayers();   // 고른 보기만 보이게
        }
        // 엔진이 연 실제 건물에 색·딱지만(도면층 = 용도 그대로) — 누르면 ⑤ 가 그 후보지
        int tinted = 0;
        auto mark = [&](const std::string& a1, const site::Rgb3& c, const std::string& letter, double* topM) {
            const auto it = byA1.find(a1);
            if (it == byA1.end()) return false;
            mj::Value t = mj::Value::object();
            t.set("letter", mj::Value::of(letter));
            t.set("building", mj::Value::flag(true));
            for (uint32_t id : it->second) {
                CAD_SetColor(id, CAD_Color{c.r, c.g, c.b});
                CAD_SetPluginTag(id, kOwner, "map", mj::dump(t).c_str());
                CAD_GeVec3 lo{}, hi{};
                if (topM && CAD_GetBoundsWorld(id, &lo, &hi) == CAD_OK) {
                    const auto lf = lifted.find(id);   // 땅으로 올린 양은 빼고 건물 높이만(이름표는 그 자리 땅 위에 얹는다)
                    *topM = std::max(*topM, hi.z / 1000.0 - (lf != lifted.end() ? lf->second : 0.0));
                }
                ++tinted;
            }
            return true;
        };
        // 상자 여럿 → 메시 하나
        struct Box { double x, y, half, h; };
        auto boxesMesh = [&](const std::vector<Box>& bs, const site::Rgb3& c, const std::string& letter, bool bg = false) {
            if (bs.empty()) return;
            std::vector<CAD_GeVec3> pts;
            std::vector<uint32_t> idx;
            static const uint32_t k[30] = {4, 5, 6, 4, 6, 7, 0, 1, 5, 0, 5, 4, 1, 2, 6, 1, 6, 5, 2, 3, 7, 2, 7, 6, 3, 0, 4, 3, 4, 7};   // 밑면 없음
            for (const auto& b : bs) {
                const uint32_t base = static_cast<uint32_t>(pts.size());
                const double xs[4] = {b.x - b.half, b.x + b.half, b.x + b.half, b.x - b.half}, ys[4] = {b.y - b.half, b.y - b.half, b.y + b.half, b.y + b.half};
                const double gb = G(b.x, b.y);
                for (int z = 0; z < 2; ++z)
                    for (int q = 0; q < 4; ++q) pts.push_back(P(xs[q], ys[q], z ? gb + b.h : G(xs[q], ys[q]) - (grd ? 1.0 : 0.0)));
                for (uint32_t q : k) idx.push_back(base + q);
            }
            uint32_t id = 0;
            if (CAD_CreateMesh(pts.data(), static_cast<uint32_t>(pts.size()), idx.data(), static_cast<uint32_t>(idx.size()), nullptr, nullptr, &id) == CAD_OK)
                finish(id, c, letter, bg);
        };
        // 실제 윤곽 여럿 → 메시(6만 점마다 하나) — 벽(모서리마다 사각) + 지붕(첫 고리 귀 자르기). 밑면 없음
        int shaped = 0;
        auto prismsMesh = [&](const std::vector<const site::Building*>& bs, const site::Rgb3& c, const std::string& letter, bool bg = false) {
            std::vector<CAD_GeVec3> pts;
            std::vector<uint32_t> idx;
            auto flush = [&] {
                if (idx.empty()) return;
                uint32_t id = 0;
                if (CAD_CreateMesh(pts.data(), static_cast<uint32_t>(pts.size()), idx.data(), static_cast<uint32_t>(idx.size()), nullptr, nullptr, &id) == CAD_OK)
                    finish(id, c, letter, bg);
                pts.clear();
                idx.clear();
            };
            std::vector<uint32_t> tri;
            for (const auto* b : bs) {
                // 땅 높이가 있으면 바닥 = 윤곽 밑 가장 낮은 땅(그 밑 땅은 이 높이까지 깎아 그렸다), 벽 밑은 그린 땅까지(조금 묻음), 지붕은 바닥 + 높이로 평평하게
                const auto wb = wideBase.find(b);
                const double base = grd ? (wb != wideBase.end() ? wb->second : G(b->cx, b->cy)) : 0.0;
                const double h = base + mapBuildingHeight(*b);
                auto foot = [&](double x, double y) { return std::min(base, GD(x, y)) - 0.5; };
                for (const auto& ring : b->rings)
                    for (std::size_t k = 0; k < ring.size(); ++k) {
                        const auto& a = ring[k];
                        const auto& e = ring[(k + 1) % ring.size()];
                        const uint32_t b0 = static_cast<uint32_t>(pts.size());
                        pts.push_back(P(a.first, a.second, grd ? foot(a.first, a.second) : 0));
                        pts.push_back(P(e.first, e.second, grd ? foot(e.first, e.second) : 0));
                        pts.push_back(P(e.first, e.second, h));
                        pts.push_back(P(a.first, a.second, h));
                        for (uint32_t q : {0u, 1u, 2u, 0u, 2u, 3u}) idx.push_back(b0 + q);
                    }
                const auto& outer = b->rings.front();
                tri.clear();
                earClip(outer, tri);
                const uint32_t r0 = static_cast<uint32_t>(pts.size());
                for (const auto& q : outer) pts.push_back(P(q.first, q.second, h));
                for (uint32_t q : tri) idx.push_back(r0 + q);
                ++shaped;
                if (pts.size() > 60000) flush();
            }
            flush();
        };
        // 도로 — 종류마다 폭 있는 띠(땅에 깐 메시, 큰길일수록 조금 위·밝게) + 큰길 이름 몇 개를 길 방향으로. 도면층 "도로"(끄고 켤 수 있다)
        int roadPieces = 0;
        double roadKm = 0;
        if (!rd.roads.empty()) {
            uint32_t roadLayer = 0;
            if (CAD_FindLayer("도로", &roadLayer) != CAD_OK && CAD_CreateLayer("도로", &roadLayer) != CAD_OK) roadLayer = 0;
            static const double kWidth[7] = {22, 16, 13, 10, 6, 4, 1.8};
            static const site::Rgb3 kCol[7] = {{0.78, 0.64, 0.36}, {0.70, 0.68, 0.60}, {0.60, 0.60, 0.60}, {0.52, 0.52, 0.54},
                                               {0.40, 0.41, 0.44}, {0.33, 0.34, 0.37}, {0.30, 0.36, 0.33}};
            const double cut = area.r * area.r;
            for (int cls = 6; cls >= 0; --cls) {
                std::vector<CAD_GeVec3> pts;
                std::vector<uint32_t> idx;
                const double hw = kWidth[cls] * (cls <= roadMaxClass(area.r) ? roadWidthScale(area.r) : 1.0) / 2, z = 0.05 + (6 - cls) * 0.04;   // 겹치는 곳에서 큰길이 위
                auto flush = [&] {
                    if (idx.empty()) return;
                    uint32_t id = 0;
                    if (CAD_CreateMesh(pts.data(), static_cast<uint32_t>(pts.size()), idx.data(), static_cast<uint32_t>(idx.size()), nullptr, nullptr, &id) == CAD_OK) {
                        CAD_SetColor(id, CAD_Color{kCol[cls].r, kCol[cls].g, kCol[cls].b});
                        if (roadLayer) CAD_SetObjectLayer(id, roadLayer);
                        mj::Value t = mj::Value::object();
                        t.set("letter", mj::Value::of(""));
                        t.set("road", mj::Value::flag(true));
                        CAD_SetPluginTag(id, kOwner, "map", mj::dump(t).c_str());
                        ++count;
                        ++roadPieces;
                    }
                    pts.clear();
                    idx.clear();
                };
                for (const auto& r : rd.roads) {
                    if (r.cls != cls) continue;
                    for (std::size_t q = 1; q < r.pts.size(); ++q) {
                        double ax = r.pts[q - 1].first, ay = r.pts[q - 1].second, bx = r.pts[q].first, by = r.pts[q].second;
                        const double L = std::hypot(bx - ax, by - ay);
                        if (L < 0.05) continue;
                        if (std::pow((ax + bx) / 2 - area.cx, 2) + std::pow((ay + by) / 2 - area.cy, 2) > cut) continue;   // 원 밖 조각은 뺀다
                        roadKm += L / 1000.0;
                        const double ux = (bx - ax) / L, uy = (by - ay) / L, nx = -uy * hw, ny = ux * hw;
                        ax -= ux * hw; ay -= uy * hw; bx += ux * hw; by += uy * hw;   // 꺾인 곳 틈을 메우게 양 끝을 반 폭 늘림
                        // 땅 높이가 있으면 10 m 마다 끊어 그린 땅(건물 터 깎은 면)을 따라가게(땅 메시와 꺾이는 자리가 달라 1 m 띄움)
                        const int pieces = grd ? std::max(1, static_cast<int>(std::ceil((L + 2 * hw) / 10.0))) : 1;
                        const double lift = grd ? 1.0 : 0.0;
                        for (int s = 0; s < pieces; ++s) {
                            const double t0 = static_cast<double>(s) / pieces, t1 = static_cast<double>(s + 1) / pieces;
                            const double sx = ax + (bx - ax) * t0, sy = ay + (by - ay) * t0, ex = ax + (bx - ax) * t1, ey = ay + (by - ay) * t1;
                            const double zs = z + lift + GD(sx, sy), ze = z + lift + GD(ex, ey);
                            const uint32_t b0 = static_cast<uint32_t>(pts.size());
                            pts.push_back(P(sx + nx, sy + ny, zs));
                            pts.push_back(P(sx - nx, sy - ny, zs));
                            pts.push_back(P(ex - nx, ey - ny, ze));
                            pts.push_back(P(ex + nx, ey + ny, ze));
                            for (uint32_t k : {0u, 1u, 2u, 0u, 2u, 3u}) idx.push_back(b0 + k);
                        }
                        if (pts.size() > 60000) flush();
                    }
                }
                flush();
            }
            // 큰길 이름 — 같은 이름의 길이를 모아 긴 차례로 10개, 그 이름의 가장 긴 선분 가운데에 길 방향으로
            struct Named { double len = 0, best = 0, mx = 0, my = 0, ang = 0; int cls = 9; };
            std::map<std::string, Named> names;
            for (const auto& r : rd.roads) {
                if (r.name.empty() || r.cls > 3) continue;
                auto& n = names[r.name];
                n.cls = std::min(n.cls, r.cls);
                for (std::size_t q = 1; q < r.pts.size(); ++q) {
                    const double ax = r.pts[q - 1].first, ay = r.pts[q - 1].second, bx = r.pts[q].first, by = r.pts[q].second;
                    const double mx = (ax + bx) / 2, my = (ay + by) / 2;
                    if (std::pow(mx - area.cx, 2) + std::pow(my - area.cy, 2) > cut * 0.8) continue;
                    const double L = std::hypot(bx - ax, by - ay);
                    n.len += L;
                    if (L > n.best) { n.best = L; n.mx = mx; n.my = my; n.ang = std::atan2(by - ay, bx - ax); }
                }
            }
            std::vector<std::pair<double, const std::pair<const std::string, Named>*>> order;
            for (const auto& kv : names) if (kv.second.best > 0) order.push_back({kv.second.len * (kv.second.cls <= 1 ? 2.0 : 1.0), &kv});
            std::sort(order.begin(), order.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
            const double rh = std::max(10.0, txt * 0.28);
            for (std::size_t k = 0; k < order.size() && k < 10; ++k) {
                const auto& [nm, n] = *order[k].second;
                double ang = n.ang;
                if (ang > 1.5708) ang -= 3.14159265358979;   // 글이 거꾸로 서지 않게
                if (ang < -1.5708) ang += 3.14159265358979;
                const double w = rh * 0.9 * static_cast<double>(nm.size()) / 3.0;   // 대충 한 글자 = 3바이트 ≈ 높이 0.9
                const double sx = n.mx - std::cos(ang) * w / 2 + std::sin(ang) * rh / 2, sy = n.my - std::sin(ang) * w / 2 - std::cos(ang) * rh / 2;
                uint32_t id = 0;
                const double nz = 0.6 + (grd ? 1.5 : 0.0);
                if (CAD_CreateText(PG(sx, sy, nz), nm.c_str(), rh * 1000.0, nullptr, &id) != CAD_OK) continue;
                if (std::fabs(ang) > 1e-3) CAD_EntityRotate(&id, 1, PG(sx, sy, nz), CAD_GeVec3{0, 0, 1}, ang);
                CAD_SetColor(id, CAD_Color{0.92, 0.90, 0.80});
                if (nameLayer) CAD_SetObjectLayer(id, nameLayer);   // 잠긴 도면층 — 이름 글이 핀 누름을 가로채지 않게(투명도로 옅어지지도 않음)
                else if (roadLayer) CAD_SetObjectLayer(id, roadLayer);
                mj::Value t = mj::Value::object();
                t.set("letter", mj::Value::of(""));
                t.set("roadName", mj::Value::flag(true));
                CAD_SetPluginTag(id, kOwner, "map", mj::dump(t).c_str());
                ++count;
            }
        } else if (!rd.err.empty()) print("[지도] 도로를 못 읽음 — " + rd.err);
        // 넓은 지도 — 범위 전체 건물을 윤곽대로(엔진과 같은 높이·용도 색). 후보지 원 안은 모두, 원 밖은 꼭짓점 한도까지 큰 건물부터.
        // 고객 건물 = 그 후보지 색, 후보지 건물 = 순위 색, 원 안 건물은 그 후보지 글자 딱지(누르면 ⑤ 가 그 후보지)
        std::map<std::string, double> wideTop;
        if (wideOn) {
            std::map<std::pair<std::string, std::string>, std::vector<const site::Building*>> groups;   // (글자, 색 열쇠)
            std::map<std::string, site::Rgb3> colOf;
            for (const auto& [b, at] : wideKeep) {
                const std::string letter = at >= 0 ? sites[static_cast<std::size_t>(at)].letter : std::string();
                std::string key = "u:" + b->usage;
                const auto rl = roleOf.find(b->a1);
                if (rl != roleOf.end()) {
                    const site::Rgb3 c = rankColor(sites[rl->second.first].rank);
                    key = (rl->second.second == 2 ? "s:" : "c:") + sites[rl->second.first].letter;
                    colOf[key] = rl->second.second == 2 ? c : site::Rgb3{0.55 + c.r * 0.45, 0.55 + c.g * 0.45, 0.55 + c.b * 0.45};
                    if (rl->second.second == 1) wideTop[b->a1] = mapBuildingHeight(*b);
                    ++tinted;
                } else if (!colOf.count(key)) colOf[key] = usageRgb(b->usage);
                groups[{letter, key}].push_back(b);
            }
            for (const auto& [k, v] : groups) prismsMesh(v, colOf[k.second], k.first, k.second.rfind("u:", 0) == 0);
        } else if (!rd.wideErr.empty()) print("[지도] 범위 건물을 못 읽음 — " + rd.wideErr);
        // 글 상자(파일 좌표 m: x0,y0,x1,y1) — 아파트 이름표가 고객·후보지 이름표와 겹치지 않게
        std::vector<std::array<double, 4>> taken;
        auto textW = [](const std::string& s, double h) {   // 넉넉히 — 한글 한 자 ≈ 1.1 h, 그 밖(숫자·영문·기호) ≈ 0.65 h
            double w = 0;
            for (unsigned char ch : s) { if (ch >= 0xE0) w += 1.1 * h; else if (ch < 0x80) w += 0.65 * h; }
            return w;
        };
        for (std::size_t i = 0; i < sites.size(); ++i) {
            const auto& m = sites[i];
            const site::Rgb3 col = rankColor(m.rank);
            std::map<std::string, const MapCust*> custOf;
            for (const auto& cu : m.custs) custOf[cu.a1] = &cu;
            std::vector<Box> bg, cust;
            std::vector<std::pair<double, std::pair<const MapCust*, const site::Building*>>> named;
            for (const auto& b : outs[i].near) {
                const double half = std::clamp(std::sqrt(std::max(b.footprint, 16.0)), 4.0, 70.0) / 2;
                const double h = std::clamp(std::max(b.floors, 1) * 3.5, 3.0, 200.0);
                const auto f = custOf.find(b.a1);
                if (f != custOf.end()) named.push_back({f->second->people, {f->second, &b}});
                if (f == custOf.end()) bg.push_back({b.cx, b.cy, half, h});
                else cust.push_back({b.cx, b.cy, half, h});
            }
            const site::Rgb3 custCol{0.55 + col.r * 0.45, 0.55 + col.g * 0.45, 0.55 + col.b * 0.45};
            std::map<std::string, double> top;   // 실제 건물 지붕 높이(m) — 이름표를 그 위에
            if (real) {
                for (const auto& cu : m.custs) {
                    double z = 0;
                    if (mark(cu.a1, custCol, m.letter, &z)) top[cu.a1] = z;
                    else if (const auto w = wideTop.find(cu.a1); w != wideTop.end()) top[cu.a1] = w->second;   // 다른 파일이라 덧그린 건물
                }
                mark(m.a1, col, m.letter, nullptr);   // 후보지 건물은 순위 색
            } else {
                // 넓은 지도는 위에서 범위 전체를 윤곽대로 그렸다(wideTop = 고객 건물 높이). 못 읽었을 때만 상자로
                for (const auto& cu : m.custs) if (const auto w = wideTop.find(cu.a1); w != wideTop.end()) top[cu.a1] = w->second;
                if (shaped == 0) {
                    boxesMesh(bg, {0.58, 0.60, 0.64}, m.letter, true);
                    boxesMesh(cust, custCol, m.letter);
                }
            }
            std::sort(named.begin(), named.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
            for (std::size_t n = 0; n < named.size() && n < 4; ++n) {
                const auto* b = named[n].second.second;
                const auto tz = top.find(b->a1);
                const std::string lab = named[n].second.first->name + " · " + withCommas(named[n].second.first->people) + "명";
                // 붙은 건물들(오피스텔 몇 채 등)의 이름표가 한데 포개지지 않게 — 겹치면 한 줄씩 위로(최대 5줄)
                const double ch = txt * 0.4, cw = textW(lab, ch);
                double ly = b->cy;
                for (int tries = 0; tries < 5; ++tries) {
                    bool hit = false;
                    for (const auto& t : taken)
                        if (b->cx < t[2] && t[0] < b->cx + cw && ly - ch * 0.4 < t[3] && t[1] < ly + ch * 1.4) { hit = true; break; }
                    if (!hit) break;
                    ly += ch * 1.9;
                }
                text(b->cx, ly, (tz != top.end() && tz->second > 0 ? tz->second : std::clamp(std::max(b->floors, 1) * 3.5, 3.0, 200.0)) + 5,
                     lab, ch, {0.95, 0.88, 0.62}, m.letter);
                taken.push_back({b->cx, ly - ch * 0.4, b->cx + cw, ly + ch * 1.4});
            }
            uint32_t id = 0;
            // 원·핀 딱지에 kind — 패널에서 고른 후보지를 지도에서 강조할 때 찾는다(applySelHighlight)
            auto kindTag = [&](uint32_t oid, const char* kind) {
                mj::Value t = mj::Value::object();
                t.set("letter", mj::Value::of(m.letter));
                t.set("kind", mj::Value::of(kind));
                CAD_SetPluginTag(oid, kOwner, "map", mj::dump(t).c_str());
            };
            // 경계 띠 — 원은 화면에서 1 px 라 멀리서 안 보였다. 원 둘레에 순위 색 납작한 고리(기본 폭 = 반경 5 % · 지도 폭/250 · 5 m 중 큰 것,
            // 반경 15 % 넘지 않게 × 설정 '원 굵기')를 원보다 조금 아래(강조 면보다 위)에. 잠긴 꾸밈 도면층 — 누름은 원·아래 건물이 받는다
            // (12/15 "동그라미 경계 두께" · "선도 조절할 수 있게"). 기본 폭은 원 딱지 bw(mm)에 — 굵기를 바꿀 때 다시 만든다(applyRingWidth)
            const double bw = std::min(std::max({m.radius * 0.05, span / 250.0, 5.0}), m.radius * 0.15) * 1000.0;
            const double rz = ringTop(m.cx, m.cy, m.radius) + (grd ? 2.0 : 0.0);   // 땅 높이가 있으면 둘레 가장 높은 땅 위
            if (CAD_CreateCircle(P(m.cx, m.cy, rz + 1.0), m.radius * 1000.0, CAD_GeVec3{0, 0, 1}, nullptr, &id) == CAD_OK) {
                finish(id, col, m.letter);
                mj::Value t = mj::Value::object();
                t.set("letter", mj::Value::of(m.letter));
                t.set("kind", mj::Value::of("ring"));
                t.set("bw", mj::Value::of(bw));
                CAD_SetPluginTag(id, kOwner, "map", mj::dump(t).c_str());
                frame.push_back(id);
            }
            if (const double f = g_ui.settings.ringWidth; f > 0) {
                const CAD_GeVec3 c = P(m.cx, m.cy, rz + 0.8);
                if ((id = makeRingBand(c.x, c.y, c.z, m.radius * 1000.0, bw * f, CAD_Color{col.r, col.g, col.b}))) {
                    finish(id, col, m.letter, false, true);
                    tagRingBand(id, m.letter, f);
                }
            }
            // 핀 = 땅에서 올라가는 가는 바늘(선, 누름 대상 아님) + 높이 뜬 머리(구, 누르면 그 후보지). 굵은 원기둥은 반투명이어도
            // 후보지 건물을 덮어 전체 지도에서 건물이 안 보였다(12/14 "핀 투명했음" · 12/15 "전체지도로도 보게 하고 싶은데 핀때문에 건물이 안보여서요")
            {
                CAD_GeVec3 needle[2] = {PG(m.cx, m.cy, 0), PG(m.cx, m.cy, pinH)};
                if (CAD_CreatePolyline(needle, 2, false, nullptr, &id) == CAD_OK) { finish(id, col, m.letter, false, true); frame.push_back(id); }
            }
            if (CAD_CreateSphere(PG(m.cx, m.cy, pinH), pinR * 1.6 * 1000.0, nullptr, &id) == CAD_OK) {
                finish(id, col, m.letter);
                CAD_SetObjectOpacity(id, 0.8);
                kindTag(id, "pin");
                frame.push_back(id);
            }
            // 이름표는 원 오른쪽 바깥(건물과 안 겹치게) + 핀 머리 옆에 글자 하나
            text(m.cx + m.radius + txt * 0.4, m.cy + txt * 0.1, 0, std::to_string(m.rank) + "위 " + m.letter + " · " + withCommas(m.score) + "점", txt * 1.6, col, m.letter);
            text(m.cx + m.radius + txt * 0.4, m.cy - txt * 0.9, 0, m.label + " · 표적 " + withCommas(m.target) + "명 · 반경 " + kmText(m.radius), txt * 0.6,
                 {0.85, 0.85, 0.90}, m.letter);
            text(m.cx + pinR * 2.2, m.cy + pinR, pinH, m.letter, txt, col, m.letter);
            taken.push_back({m.cx + m.radius + txt * 0.4, m.cy - txt * 0.9, m.cx + m.radius + txt * 0.4 + txt * 14, m.cy + txt * 1.7});
            if (!outs[i].err.empty()) print("  " + m.letter + ": 둘레 건물을 못 읽음 — " + outs[i].err);
        }
        // 아파트 단지 이름 — 상권에서 둘레 단지가 곧 고객(12/15 사용자 "아파트 같은 것도 표기되었음 좋겠네요 · 상권 볼 땐 이런 게 중요하니깐").
        // 후보지 원 안 단지 먼저, 그다음 큰 단지부터 · 이름표끼리·고객 이름표와 겹치면 건너뜀 · 최대 40곳. 잠긴 꾸밈 도면층(누름은 아래 건물이)
        int aptLabels = 0;
        {
            const double ah = txt * 0.32, pad = ah * 0.6;
            std::vector<std::pair<int, const MapApt*>> order;
            for (const auto& a : rd.apts) {
                bool inside = false;
                for (const auto& m : sites) if (std::hypot(a.cx - m.cx, a.cy - m.cy) <= m.radius) inside = true;
                order.push_back({inside ? 0 : 1, &a});
            }
            std::stable_sort(order.begin(), order.end(), [](const auto& x, const auto& y) { return x.first < y.first; });   // rd.apts 는 이미 큰 차례
            for (const auto& [in, a] : order) {
                if (aptLabels >= 40) break;
                std::string nm = a->name;   // "주공아파트"처럼 짧은 이름은 어디인지 — 법정동 붙임
                if (nm.size() <= 15) {
                    const auto sp = a->dong.rfind(' ');
                    const std::string d = sp == std::string::npos ? a->dong : a->dong.substr(sp + 1);
                    if (!d.empty()) nm += " (" + d + ")";
                }
                const std::string lab = nm + " · " + std::to_string(a->n) + "개 동";
                const double w = textW(lab, ah);
                const std::array<double, 4> bx{a->cx - w / 2, a->cy - ah * 0.6, a->cx + w / 2, a->cy + ah * 0.8};   // 글 밑줄 아래(받침)까지
                bool hit = false;
                for (const auto& t : taken)
                    if (bx[0] < t[2] + pad && t[0] < bx[2] + pad && bx[1] < t[3] + pad && t[1] < bx[3] + pad) { hit = true; break; }
                if (hit) continue;
                if (const uint32_t id = text(bx[0], a->cy - ah / 2, a->top + 4, lab, ah, {0.62, 0.92, 0.78}, "", true)) {
                    mj::Value t = mj::Value::object();
                    t.set("letter", mj::Value::of(""));
                    t.set("apt", mj::Value::flag(true));
                    CAD_SetPluginTag(id, kOwner, "map", mj::dump(t).c_str());
                    taken.push_back(bx);
                    ++aptLabels;
                }
            }
        }
        // 1위에서 다른 곳까지
        for (std::size_t i = 1; i < sites.size(); ++i) {
            const auto& a = sites[0];
            const auto& b = sites[i];
            const double d = std::hypot(b.cx - a.cx, b.cy - a.cy);
            // 땅 높이가 있으면 50 m 마다 땅을 따라(언덕에 묻히지 않게)
            const int nseg = grd ? std::clamp(static_cast<int>(d / 50.0), 1, 400) : 1;
            std::vector<CAD_GeVec3> seg;
            for (int k = 0; k <= nseg; ++k) {
                const double t = static_cast<double>(k) / nseg;
                seg.push_back(PG(a.cx + (b.cx - a.cx) * t, a.cy + (b.cy - a.cy) * t, grd ? 4.0 : 2.0));
            }
            uint32_t id = 0;
            // 선은 1위 핀 밑동에서 시작한다 — 누를 수 있으면 1위 핀 아래를 누를 때 다른 후보지로 가 버린다(잠긴 도면층)
            if (CAD_CreatePolyline(seg.data(), static_cast<uint32_t>(seg.size()), false, nullptr, &id) == CAD_OK) finish(id, {0.45, 0.45, 0.50}, b.letter, false, true);
            text((a.cx + b.cx) / 2, (a.cy + b.cy) / 2, 3, a.letter + "–" + b.letter + " " + kmText(d), txt * 0.55, {0.80, 0.80, 0.86}, b.letter, true);
        }
        // 대기업 사업장(bigsites.h — 삼성 화성·기흥·평택, SK하이닉스 이천·용인 …) — 지도 안이면 그 자리에 원 + 이름,
        // 밖이면(40 km 안) 지도 가장자리에 방향 화살표 + 이름 · 후보지마다 거리. 흐려지지 않는다(bg 아님)
        {
            const site::Rgb3 corpCol{0.82, 0.52, 1.00};
            const double edge = std::max(area.r, 1.0);
            for (const auto& [bs, dc] : site::bigSitesNear(area.cx, area.cy, edge + 40000.0)) {
                std::string dist;
                for (const auto& m : sites) dist += (dist.empty() ? "" : " · ") + m.letter + " " + kmText(std::hypot(bs->x - m.cx, bs->y - m.cy));
                const std::string note = std::string(bs->status) == "운영" ? std::string() : std::string(" (") + bs->status + ")";
                const std::string tail = dist + (bs->approx ? " · 자리 대략" : "");
                uint32_t id = 0;
                if (dc + bs->r * 0.3 <= edge) {
                    if (CAD_CreateCircle(P(bs->x, bs->y, 1.5 + ringTop(bs->x, bs->y, bs->r)), bs->r * 1000.0, CAD_GeVec3{0, 0, 1}, nullptr, &id) == CAD_OK) finish(id, corpCol, "", false, true);
                    text(bs->x - bs->r * 0.7, bs->y + bs->r + txt * 1.3, 0, std::string(bs->name) + note, txt * 1.0, corpCol, "", true);
                    text(bs->x - bs->r * 0.7, bs->y + bs->r + txt * 0.3, 0, tail, txt * 0.65, corpCol, "", true);
                    continue;
                }
                const double ux = (bs->x - area.cx) / dc, uy = (bs->y - area.cy) / dc;
                const double ex = area.cx + ux * edge, ey = area.cy + uy * edge, a = txt * 1.6;
                const double az = 1.5 + G(ex, ey) + (grd ? 3.0 : 0.0);
                CAD_GeVec3 shaft[2] = {P(ex - ux * a * 2, ey - uy * a * 2, az), P(ex, ey, az)};
                CAD_GeVec3 head[3] = {P(ex - ux * a - uy * a * 0.5, ey - uy * a + ux * a * 0.5, az), P(ex, ey, az),
                                      P(ex - ux * a + uy * a * 0.5, ey - uy * a - ux * a * 0.5, az)};
                if (CAD_CreatePolyline(shaft, 2, false, nullptr, &id) == CAD_OK) finish(id, corpCol, "", false, true);
                if (CAD_CreatePolyline(head, 3, false, nullptr, &id) == CAD_OK) finish(id, corpCol, "", false, true);
                // 글은 화살 끝 바깥 — 왼쪽으로 가는 화살이면 글 폭만큼 왼쪽에서 시작(글은 왼쪽 맞춤)
                const std::string line1 = std::string(bs->name) + note + " · " + kmText(dc - edge) + " 밖";
                auto widthOf = [](const std::string& t, double h) {
                    double w = 0;
                    for (std::size_t k = 0; k < t.size();) {
                        const unsigned char ch = static_cast<unsigned char>(t[k]);
                        const std::size_t n = ch < 0x80 ? 1 : ch < 0xE0 ? 2 : ch < 0xF0 ? 3 : 4;
                        w += n >= 3 ? h * 0.95 : h * 0.55;
                        k += n;
                    }
                    return w;
                };
                const double h1 = txt * 0.85, h2 = txt * 0.6, gap = txt * 0.6;
                const double w = std::max(widthOf(line1, h1), widthOf(tail, h2));
                const double tx = ux >= 0 ? ex + ux * gap : ex + ux * gap - w, ty = ey + uy * gap;
                text(tx, ty + h2 * 0.4, 0, line1, h1, corpCol, "", true);
                text(tx, ty - h1 * 1.1, 0, tail, h2, corpCol, "", true);
            }
        }
        // 축척 막대 + 제목(왼쪽 아래 · 위)
        {
            const double bar = span > 8000 ? 5000 : span > 3000 ? 1000 : 500;
            const double bx = x0, by = y0 - txt * 2.5;
            const double bz = grd ? std::max(G(bx, by), G(bx + bar, by)) + 3.0 : 0.0;
            CAD_GeVec3 seg[4] = {P(bx, by + txt * 0.4, bz), P(bx, by, bz), P(bx + bar, by, bz), P(bx + bar, by + txt * 0.4, bz)};
            uint32_t id = 0;
            if (CAD_CreatePolyline(seg, 4, false, nullptr, &id) == CAD_OK) { finish(id, {0.80, 0.80, 0.86}, "", false, true); frame.push_back(id); }
            text(bx + bar + txt * 0.4, by, 0, kmText(bar), txt * 0.5, {0.80, 0.80, 0.86}, "", true);
            const uint32_t title = text(x0, y1 + txt * 1.5, 0, "후보지 지도 — 점수 차례 (핀·건물을 누르면 ⑤ 가 그 후보지 · '누르면 이동'이 켜져 있으면 그 건물 탭으로)", txt * 0.6,
                                        {0.85, 0.88, 0.95}, "", true);
            if (title) {   // 이 탭이 지도라는 표(activeIsMap)
                if (g_mapNonce.empty()) g_mapNonce = std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());
                mj::Value t = mj::Value::object();
                t.set("letter", mj::Value::of(""));
                t.set("mapdoc", mj::Value::of(g_mapNonce));
                CAD_SetPluginTag(title, kOwner, "map", mj::dump(t).c_str());
                g_mapMarker = title;
            }
        }
        CAD_EndTransaction();
        g_mapOrig.clear();
        g_mapOrigNonce = g_mapNonce;
        applyMapTone();   // 고른 지도 색(옅게)이면 새 지도에도
        if (decoLayer) CAD_SetLayerLocked(decoLayer, true);   // 딱지·색을 다 붙인 뒤에 잠근다(잠긴 객체는 못 고친다)
        if (nameLayer) CAD_SetLayerLocked(nameLayer, true);
        for (const char* nm : {kGroundPlainLayer, kGroundBandLayer, kGroundSlopeLayer, kGroundContourLayer}) {   // 땅은 누름 대상 아님
            uint32_t L = 0;
            if (CAD_FindLayer(nm, &L) == CAD_OK) CAD_SetLayerLocked(L, true);
        }
        CAD_SetSelection(nullptr, 0, CAD_SELECT_REPLACE);
        CAD_SetView(real || shaped ? CAD_VIEW_ISOMETRIC : CAD_VIEW_TOP);
        // 실제 건물이면 원들에 맞춘다(전체 보기는 둘레 건물까지라 후보지가 작다). 3개 이상 골라야 핀 누름으로 안 읽힌다(selectCandidateFromScene)
        // 엔진 open 이 다음 틱에 전체 보기를 예약해 두므로 몇 틱 뒤에(mapFramePost)
        CAD_ZoomExtents();
        if ((real || shaped) && frame.size() >= 3) {
            // 엔진에 상자 맞춤(CAD_ZoomToBounds — 명령 큐 뒤라 open 의 전체 보기보다 나중)이 있으면 원들의 범위에 바로, 없으면 고르고 맞추는 옛 길
            CAD_GeVec3 lo{1e300, 1e300, 1e300}, hi{-1e300, -1e300, -1e300};
            for (uint32_t id : frame) {
                CAD_GeVec3 a{}, b{};
                if (CAD_GetBoundsWorld(id, &a, &b) != CAD_OK) continue;
                lo = {std::min(lo.x, a.x), std::min(lo.y, a.y), std::min(lo.z, a.z)};
                hi = {std::max(hi.x, b.x), std::max(hi.y, b.y), std::max(hi.z, b.z)};
            }
            if (hi.x > lo.x && hi.y > lo.y && zoomToBounds(lo, hi, 0.05)) {}
            else {
                g_mapFrame = frame;
                g_mapFrameTicks = 3;
                if (CAD_Post(&mapFramePost, nullptr) != CAD_OK) g_mapFrame.clear();
            }
        }
        std::string s = "[지도] 후보지 " + std::to_string(sites.size()) + "곳 — 객체 " + std::to_string(count) + "개" +
                        (real ? " · 실제 건물 " + withCommas(buildings + shaped) + "동(반경 " + kmText(area.r) +
                                    (shaped ? " — 다른 자료 파일의 " + withCommas(shaped) + "동 덧그림" : std::string()) + ") · 고객·후보지 건물 " +
                                    std::to_string(tinted) + "동 색칠"
                              : shaped ? " · 실제 건물 " + withCommas(shaped) + "동(반경 " + kmText(area.r) + " 전체 윤곽·높이 — 범위가 넓어 엔진 열기 대신" +
                                             (wideSkipped ? ", 후보지 원 밖 작은 건물 " + withCommas(static_cast<double>(wideSkipped)) + "동 생략" : std::string()) + ")"
                                       : std::string(area.ok ? " · 실제 건물을 못 열어 상자로" : "")) +
                        (roadPieces ? " · 도로 " + kmText(roadKm * 1000.0) : rd.file.empty() ? std::string(" · 도로 자료 없음(gis_osm_roads_free_1.shp 를 자료 폴더에)") : std::string());
        if (groundPts) s += " · 땅 높이 점 " + withCommas(groundPts) + "개" + (contourLines ? " · 등고선 " + withCommas(contourLines) + "줄(" + std::to_string(static_cast<int>(contourStep)) + " m 간격)" : std::string()) + (gx > 1 ? " · 높이 " + std::to_string(static_cast<int>(gx)) + "배 과장" : std::string()) + (lifted.empty() ? std::string() : " · 건물 " + withCommas(static_cast<double>(lifted.size())) + "동 땅 위로");
        if (aptLabels) s += " · 아파트 단지 이름 " + std::to_string(aptLabels) + "곳(범위 안 단지 " + std::to_string(rd.apts.size()) + "곳)";
        for (std::size_t i = 1; i < sites.size(); ++i) s += " · " + sites[0].letter + "–" + sites[i].letter + " " + kmText(std::hypot(sites[i].cx - sites[0].cx, sites[i].cy - sites[0].cy));
        print(s);
        refreshPanel();
    }

    std::string mapSignature(const std::vector<MapSite>& sites) {
        char b[160];
        std::string s = g_dataSummary;
        std::snprintf(b, sizeof b, "|g%.1f", g_ui.settings.groundScale);   // 높이 과장이 바뀌면 다시 그린다
        s += b;
        for (const auto& m : sites) {
            std::snprintf(b, sizeof b, "|%s,%d,%.1f,%.0f,%.1f,%.1f,%.0f", m.letter.c_str(), m.rank, m.score, m.target, m.cx, m.cy, m.radius);
            s += b + m.label;
            for (const auto& c : m.custs) { std::snprintf(b, sizeof b, ",%.0f", c.people); s += ";" + c.a1 + b; }
        }
        return s;
    }

    void startMap() {
        if (g_busy) { print("[지도] " + busyText()); return; }
        std::vector<mj::Value> cands;
        std::string err;
        if (!site::loadCandidates(cands, &err)) { print("[지도] " + err); return; }
        if (cands.empty()) { print("[지도] 후보지가 없습니다 — ① 에서 주소로 찾고 고객을 골라 저장하세요"); return; }
        if (site::geo::enabled()) {   // 칸 방식 — 후보지 원 + 1 km 둘레, 실제 건물을 열 만큼 좁으면 그 범위 전체도
            std::vector<std::array<double, 3>> pts;
            double x0 = 1e18, y0 = 1e18, x1 = -1e18, y1 = -1e18;
            for (const auto& c : cands) {
                const auto& ce = c.arr("centre");
                if (ce.size() < 2) continue;
                const double r = c.num("radius", 500);
                pts.push_back({ce[0].n, ce[1].n, r + kMapMarginM});
                x0 = std::min(x0, ce[0].n - r); y0 = std::min(y0, ce[1].n - r);
                x1 = std::max(x1, ce[0].n + r); y1 = std::max(y1, ce[1].n + r);
            }
            if (!pts.empty()) {
                const double ax = (x0 + x1) / 2, ay = (y0 + y1) / 2;
                double ar = 0;
                for (const auto& p : pts) ar = std::max(ar, std::hypot(p[0] - ax, p[1] - ay) + p[2]);
                if (ar <= kMapOpenMaxM) pts.push_back({ax, ay, ar});
            }
            if (!tilesReady("[지도]", pts, [] { startMap(); })) return;
        }
        const auto ranked = site::rankCandidates(cands, g_ui.settings);
        std::vector<MapSite> sites;
        int k = 0;
        for (const auto& r : ranked) {
            const auto& c = cands[r.index];
            ++k;
            const auto& ce = c.arr("centre");
            if (ce.size() < 2) continue;
            MapSite m;
            m.letter = c.str("letter");
            m.label = shortAddress(c);
            m.a1 = c.str("a1");
            m.rank = k;
            m.score = r.score;
            m.target = r.targetPeople;
            m.cx = ce[0].n;
            m.cy = ce[1].n;
            m.radius = c.num("radius", 500);
            const std::string addr = c.str("address");
            m.sido = site::sidoOfWord(addr.substr(0, addr.find(' ')));
            if (const mj::Value* vj = c.get("virtual")) { const std::string vs = vj->str("sido"); if (!vs.empty()) m.sido = vs; }
            for (const auto& cu : site::activeCustomers(c)) m.custs.push_back({cu.str("a1"), cu.str("name"), cu.num("people")});
            m.files = filesAt(m.sido, m.cx, m.cy);
            sites.push_back(std::move(m));
        }
        if (sites.empty()) { print("[지도] 자리를 아는 후보지가 없습니다(예전 목록)"); return; }
        // 바뀐 것이 없으면 다시 만들지 않고 만든 지도 탭으로(12/14 사용자 "변경된거 없음 탭변경함 되지 않나요") —
        // 후보지 자리·반경·순위·점수·고객과 있는 자료(시도)가 같으면 같은 지도
        g_mapSigPending = mapSignature(sites);
        if (const int doc = findMapDoc(); doc >= 0 && g_mapSigPending == g_mapSig) {
            if (CAD_GetActiveDocument() == doc) print("[지도] 바뀐 후보지가 없어 지금 지도 그대로입니다");
            else if (CAD_ActivateDocument(doc) == CAD_OK) print("[지도] 바뀐 후보지가 없어 만들어 둔 지도 탭으로 갑니다");
            refreshPanel();
            return;
        }
        // 실제 건물을 열 범위 — 모든 후보지가 같은 파일 안 · 원들을 담는 원이 3 km 이하일 때
        MapArea area;
        {
            double x0 = 1e18, y0 = 1e18, x1 = -1e18, y1 = -1e18;
            for (const auto& m : sites) {
                x0 = std::min(x0, m.cx - m.radius); y0 = std::min(y0, m.cy - m.radius);
                x1 = std::max(x1, m.cx + m.radius); y1 = std::max(y1, m.cy + m.radius);
            }
            area.cx = (x0 + x1) / 2; area.cy = (y0 + y1) / 2;
            for (const auto& m : sites) area.r = std::max(area.r, std::hypot(m.cx - area.cx, m.cy - area.cy) + m.radius);
            area.r = std::ceil((area.r + kMapMarginM) / 50.0) * 50.0;   // 원 바깥 1 km 까지
            for (const auto& f : sites.front().files) {
                bool all = true;
                for (const auto& m : sites)
                    all = all && std::any_of(m.files.begin(), m.files.end(), [&](const site::ShpFile& g) { return g.shp == f.shp; });
                if (all) { area.file = f; area.ok = area.r <= kMapOpenMaxM; break; }
            }
        }
        print("[지도] 후보지 " + std::to_string(sites.size()) + "곳 둘레 건물을 읽는 중…" +
              (area.ok ? " (실제 건물 반경 " + kmText(area.r) + ")" : std::string(" (범위가 넓어 " + kmText(area.r) + " 전체 건물을 윤곽대로)")));
        const std::string roadFile = site::geo::enabled() ? std::string() : site::findRoadFile(loadDirs());   // 칸 방식은 작업 스레드에서 그 범위만
        // 단계: (건물 수 세기) · 도로 · 범위 건물 · 후보지마다 둘레 건물 · 그리기
        const int total = (area.ok ? 1 : 0) + 1 + 1 + static_cast<int>(sites.size()) + 1;
        mapProgBegin(total, area.ok ? "범위 안 건물 수 세는 중" : "도로 읽는 중");
        CAD_ShowMessage("후보지 지도 만드는 중… (패널에 진행바)", 2.0);
        runInBackground([sites, area0 = area, roadFile, total]() -> Finish {
            MapArea area = area0;
            int step = 0;
            if (area.ok) {   // 엔진 열기 한도(5만 동) — 넘을 듯하면 엔진에 맡기지 않고 모든 파일을 윤곽대로
                const long long n = site::countWithin(area.file, area.cx, area.cy, area.r, &g_cancel);
                mapProgSet(++step, "도로 읽는 중");
                if (n < 0 || n > kMapOpenMaxCount) area.ok = false;
            }
            auto outs = std::make_shared<std::vector<MapOut>>(sites.size());
            auto rd = std::make_shared<MapRoads>();
            rd->file = roadFile;
            if (site::geo::enabled()) {   // 범위 칸의 도로 — 40 km 넘게 넓으면 큰길만 든 멀리 단계(그때는 고속·큰길만 그린다)
                int miss = 0;
                rd->file = site::geo::osmFile("roads", area.cx - area.r, area.cy - area.r, area.cx + area.r, area.cy + area.r, area.r > 40000, &rd->err, &miss);
                if (miss) rd->err = "도로 칸 " + std::to_string(miss) + "개를 못 받아 빼고 그립니다 — " + rd->err;
            }
            std::vector<site::RoadDetail> detail;   // 후보지 원 안은 골목까지
            for (const auto& m : sites) detail.push_back({m.cx, m.cy, m.radius + 100.0});
            if (!rd->file.empty()) rd->roads = site::roadsWithin(rd->file, area.cx, area.cy, area.r, roadMaxClass(area.r), detail, &g_cancel, &rd->err);
            mapProgSet(++step, "범위 건물 읽는 중");
            {   // 땅 높이 — 지도 범위 + 둘레(제목·축척·이름표 자리)
                const double m = area.r + std::max(1500.0, area.r * 0.3);
                site::ground::load(area.cx - m, area.cy - m, area.cx + m, area.cy + m, rd->ground, &rd->groundErr);
            }
            {   // 범위 전체 건물을 윤곽대로 — 넓게 흩어졌으면 모든 파일, 엔진이 열면 그 파일에 없는 것만(경기처럼 한 시도가 여러 파일로 나뉘어 겹친다)
                std::vector<site::ShpFile> all;
                for (const auto& m : sites)
                    for (const auto& f : m.files)
                        if ((!area.ok || f.shp != area.file.shp) &&
                            std::none_of(all.begin(), all.end(), [&](const site::ShpFile& g) { return g.shp == f.shp; }))
                            all.push_back(f);
                if (!all.empty()) rd->wide = site::buildingsWithin(all, area.cx, area.cy, area.r, &g_cancel, &rd->wideErr, true);
                // 아파트 단지 이름 — 엔진이 여는 파일은 윤곽 없이 이름·용도만 따로 읽는다
                AptAcc acc;
                addApartments(rd->wide, acc);
                if (area.ok && !g_cancel) {   // 땅 높이가 있으면 윤곽까지(건물 밑 땅을 깎을 자리)
                    std::string aerr;
                    auto eb = site::buildingsWithin({area.file}, area.cx, area.cy, area.r, &g_cancel, &aerr, !rd->ground.empty());
                    addApartments(eb, acc);
                    if (!rd->ground.empty()) rd->engineShapes = std::move(eb);
                }
                rd->apts = finishApartments(acc);
            }
            for (std::size_t i = 0; i < sites.size() && !g_cancel; ++i) {
                mapProgSet(++step, sites[i].letter + " 둘레 건물 읽는 중");
                if (!sites[i].files.empty())
                    (*outs)[i].near = site::buildingsWithin(sites[i].files, sites[i].cx, sites[i].cy, sites[i].radius, &g_cancel, &(*outs)[i].err);
                else (*outs)[i].err = "건물 자료 파일이 없음";
            }
            return [sites, outs, area, rd, total] {
                // 그리기는 엔진 스레드에서 한 번에(그동안 화면이 멈춘다) — "그리는 중"을 패널에 먼저 보이고 다음 틱에
                mapProgSet(total - 1, "그리는 중(잠깐 멈춤)");
                g_mapProg.painted = std::chrono::steady_clock::now();
                refreshPanel();
                g_busy = true;   // 다음 틱까지 다른 일이 끼지 않게(runFinish 가 다시 내린다)
                auto* f = new Finish([sites, outs, area, rd] { placeMap(sites, *outs, area, *rd); });
                if (CAD_Post(&runFinish, f) != CAD_OK) { delete f; g_busy = false; placeMap(sites, *outs, area, *rd); }
            };
        });
    }

    // 지도에서 핀을 더블클릭했을 때 — 알림 안에서 탭을 열지 않고 다음 틱에
    std::string g_mapGo;
    void mapGoPost(void*) {
        const std::string L = g_mapGo;
        g_mapGo.clear();
        if (!L.empty()) focusCandidate(L);
    }

    // 층 단추 — 그 후보지의 층을 바꾸고 앞 층 배치를 지운 뒤 모든 후보지를 다시 배치·분석(규모가 바뀐다)
    void setCandidateFloor(const std::string& letter, int n) {
        if (g_busy) { print("[후보지] " + busyText()); return; }
        std::vector<mj::Value> reg;
        std::size_t at = 0;
        if (!findCandidate(letter, reg, at)) return;
        const int floors = static_cast<int>(reg[at].num("floors"));
        if (n < 1 || (floors > 0 && n > floors)) { print("[후보지] 층은 1~" + std::to_string(std::max(1, floors))); return; }
        reg[at].set("floor", mj::Value::of(static_cast<double>(n)));
        std::string e;
        if (!site::saveCandidates(reg, &e)) { print("[후보지] " + e); return; }
        const std::string a1 = reg[at].str("a1");
        g_siteFloors[a1] = FloorInfo{n, floors, {}, {}};
        const auto ids = sceneIdsOfKey(a1);
        double prev = -1;
        if (!ids.empty() && removeInterior(a1, 0, &prev) > 0) CAD_SetObjectOpacity(ids.front(), prev > 0 ? prev : 1.0);
        print("[후보지] " + letter + " → " + std::to_string(n) + "층 — 다시 배치·분석합니다");
        g_focusAfter = letter;
        startAnalysis(true);
        if (!g_busy) { g_focusAfter.clear(); focusCandidate(letter); }   // 분석을 못 했으면(후보지 없음 등) 바로 간다
    }

    void removeCandidate(const std::string& letter) {
        std::vector<mj::Value> reg;
        std::size_t at = 0;
        if (!findCandidate(letter, reg, at)) return;
        reg.erase(reg.begin() + static_cast<std::ptrdiff_t>(at));
        std::string e;
        if (!site::saveCandidates(reg, &e)) { print("[후보지] " + e); return; }
        print("[후보지] 뺐습니다: " + letter + " · 남은 " + std::to_string(reg.size()) + "곳 (건물 딱지·배치는 장면에 그대로)");
    }

    // 고객 체크 — 끄면 셈(표적·가까움·보고서)에서 빠진다
    void toggleCustomer(const std::string& letter, std::size_t i, bool on) {
        std::vector<mj::Value> reg;
        std::size_t at = 0;
        if (!findCandidate(letter, reg, at)) return;
        for (auto& kv : reg[at].o) {
            if (kv.first != "customers" || i >= kv.second.a.size()) continue;
            if (on) kv.second.a[i].erase("off");
            else kv.second.a[i].set("off", mj::Value::flag(true));
        }
        std::string e;
        if (!site::saveCandidates(reg, &e)) print("[후보지] " + e);
    }

    // ── 외곽선 보정 — 배치의 하늘색 외곽선을 그립으로 고치면(점 넣기 pinsert · 빼기 pdelete) 선택을 풀 때 그 모양을 저장하고 다시 배치 ──
    void relayoutOutline(const std::string& a1, int floor) {
        std::vector<mj::Value> reg;
        std::string e;
        if (site::loadCandidates(reg, &e))
            for (const auto& c : reg)
                if (c.str("a1") == a1 && std::max(1, static_cast<int>(c.num("floor", 1))) == floor) { startAnalysis(true); return; }   // 후보지면 점수(규모)까지
        const uint32_t plate = interiorPlate(a1, floor);
        std::string data, label, concept = g_ui.settings.concept;
        mj::Value t;
        if (plate && tagOf(plate, "interior", data) && mj::parse(data, t)) {
            label = t.str("label");
            if (const mj::Value* pg = t.get("program")) concept = pg->str("concept", concept);
        }
        const auto ids = sceneIdsOfKey(a1);
        if (ids.empty()) { print("[외곽] 건물이 장면에 없어 다시 배치하지 못했습니다"); return; }
        startInterior(ids.front(), a1, label.empty() ? a1 : label, floor, std::max(1, floorsOf(ids.front())), concept);
    }

    void checkOutlineEdits() {
        if (g_busy) return;
        std::string data;
        for (uint32_t id : allObjectIds()) {
            if (!tagOf(id, "interior", data)) continue;
            mj::Value t;
            if (!mj::parse(data, t) || !t.get("outline")) continue;
            const int32_t n = CAD_GetPolylinePoints(id, nullptr, 0, nullptr);
            if (n < 3) continue;
            std::vector<CAD_GeVec3> p(static_cast<std::size_t>(n));
            bool closed = false;
            CAD_GetPolylinePoints(id, p.data(), static_cast<uint32_t>(n), &closed);
            const auto& old = t.arr("pts");
            bool same = old.size() == 2 * p.size();
            for (std::size_t i = 0; same && i < p.size(); ++i)
                if (std::abs(old[2 * i].n - p[i].x) > 1.0 || std::abs(old[2 * i + 1].n - p[i].y) > 1.0) same = false;
            if (same) continue;
            const auto& m = t.arr("map");
            if (m.size() < 6 || std::abs(m[2].n) < 1e-9 || std::abs(m[3].n) < 1e-9) continue;
            Ring ring;
            for (const auto& q : p) ring.emplace_back(m[4].n + (q.x - m[0].n) / m[2].n, m[5].n + (q.y - m[1].n) / m[3].n);
            const std::string a1 = t.str("a1");
            const int floor = static_cast<int>(t.num("floor"));
            const double area = ringArea(ring);
            // 다시 알아보지 않게 지금 점을 딱지에
            mj::Value pv = mj::Value::array();
            for (const auto& q : p) { pv.a.push_back(mj::Value::of(q.x)); pv.a.push_back(mj::Value::of(q.y)); }
            t.set("pts", std::move(pv));
            CAD_SetPluginTag(id, kOwner, "interior", mj::dump(t).c_str());
            if (area < 6.0) { print("[외곽] 넓이가 " + withCommas(area) + " m² 라 너무 작습니다 — 저장하지 않았습니다(되돌리기 Ctrl+Z)"); return; }
            if (!saveOutline(a1, floor, &ring)) { print("[외곽] 저장하지 못했습니다: " + outlinesPath()); return; }
            print("[외곽] " + std::to_string(floor) + "층 외곽을 고쳤습니다 — 점 " + std::to_string(ring.size()) + "개 · 넓이 약 " +
                  withCommas(area) + " m² → 그 모양으로 다시 배치합니다 (원래대로: siteoutline → R)");
            g_hlKey = outlineKey(a1, floor);
            g_olRelayout = true;
            relayoutOutline(a1, floor);
            return;   // 한 번에 하나
        }
    }

    // 지금 고른 배치(외곽선·바닥판) 또는 패널에서 고른 후보지 → 건물 키 · 층
    bool outlineTarget(std::string& a1, int& floor) {
        const int32_t n = CAD_GetSelection(nullptr, 0);
        std::vector<uint32_t> sel(static_cast<std::size_t>(std::max(0, n)));
        if (n > 0) CAD_GetSelection(sel.data(), static_cast<uint32_t>(n));
        std::string data;
        for (uint32_t id : sel) {
            mj::Value t;
            if (tagOf(id, "interior", data) && mj::parse(data, t) && !t.str("a1").empty()) {
                a1 = t.str("a1");
                floor = static_cast<int>(t.num("floor"));
                return floor > 0;
            }
        }
        std::vector<mj::Value> reg;
        std::size_t at = 0;
        if (!g_ui.sel.empty() && findCandidate(g_ui.sel, reg, at)) {
            a1 = reg[at].str("a1");
            floor = std::max(1, static_cast<int>(reg[at].num("floor", 1)));
            return true;
        }
        return false;
    }

    std::string g_olA1;
    int g_olFloor = 0;
    void outlineReset(const std::string& a1, int floor) {
        saveOutline(a1, floor, nullptr);
        print("[외곽] " + std::to_string(floor) + "층 외곽을 건물 자료 윤곽으로 되돌리고 다시 배치합니다");
        g_hlKey = outlineKey(a1, floor);
        g_olRelayout = true;
        relayoutOutline(a1, floor);
    }
    void outlineEdit(const std::string& a1, int floor, bool focus) {
        const auto ol = outlineIds(a1, floor);
        if (ol.empty()) { print("[외곽] 그 층에 배치가 없습니다 — 먼저 층 배치(interior 또는 패널 ⑤)"); return; }
        highlightOutline(ol, outlineKey(a1, floor));
        CAD_SetSelection(ol.data(), static_cast<uint32_t>(ol.size()), CAD_SELECT_REPLACE);
        if (focus) CAD_FocusSelected();
        print("[외곽] 외곽선을 골랐습니다 — 그립(점)을 끌어 실제 매장 모양으로 고치세요. 점 넣기·빼기는 우클릭 메뉴(또는 siteptadd · siteptdel).\n"
              "  다 고치고 선택을 풀면(Esc 또는 빈 곳 클릭) 그 모양을 저장하고 가구·점수를 다시 냅니다. 고친 외곽은 주황색으로 보입니다");
    }
    void gotOutline(const CAD_EdInputResult* r, void*) {
        if (r->status == CAD_ED_RESULT_CANCEL) return;
        const std::string t = inputText(r);
        const bool reset = !t.empty() && (t[0] == 'R' || t[0] == 'r' || t.rfind("\xEC\x9B\x90", 0) == 0);   // 원래
        if (reset) outlineReset(g_olA1, g_olFloor);
        else outlineEdit(g_olA1, g_olFloor, true);
    }
    void onOutline(void*) {
        if (!outlineTarget(g_olA1, g_olFloor)) { print("[외곽] 배치(외곽선·바닥판)를 고르거나 패널 ⑤ 에서 후보지를 고르세요"); return; }
        Ring saved;
        const bool corrected = loadOutline(g_olA1, g_olFloor, saved);
        CAD_EdInputOptions o = {};
        o.size = sizeof o;
        o.flags = CAD_ED_ALLOW_SPACES;
        o.onDone = &gotOutline;
        const std::string prompt = std::to_string(g_olFloor) + "층 외곽" + (corrected ? "(고친 것)" : "") + " — 고치기 Enter · 원래대로 R:";
        if (CAD_EdGetString(prompt.c_str(), &o) != CAD_OK) print("[외곽] 물을 수 없습니다: " + lastError());
    }

    // 우클릭 메뉴·명령줄에서 바로(묻지 않음) — 고른 배치 객체의 외곽
    void onOutlineEdit(void*) {
        std::string a1;
        int floor = 0;
        if (!outlineTarget(a1, floor)) { print("[외곽] 배치(외곽선·바닥판)를 고르세요"); return; }
        outlineEdit(a1, floor, false);
    }
    void onOutlineReset(void*) {
        std::string a1;
        int floor = 0;
        if (!outlineTarget(a1, floor)) { print("[외곽] 배치(외곽선·바닥판)를 고르세요"); return; }
        outlineReset(a1, floor);
    }

    // 점 넣기·빼기 — 찍은 자리에 가장 가까운 변에 점을 넣거나, 가장 가까운 점을 뺀다(XY, 높이는 외곽선 그대로)
    uint32_t g_ptLine = 0;
    std::vector<CAD_GeVec3> outlinePoints(uint32_t id) {
        const int32_t n = CAD_GetPolylinePoints(id, nullptr, 0, nullptr);
        std::vector<CAD_GeVec3> p(static_cast<std::size_t>(std::max(0, n)));
        bool closed = false;
        if (n > 0) CAD_GetPolylinePoints(id, p.data(), static_cast<uint32_t>(n), &closed);
        return p;
    }
    void gotPointAdd(const CAD_EdInputResult* r, void*) {
        if (r->status != CAD_ED_RESULT_NORMAL) return;
        auto p = outlinePoints(g_ptLine);
        if (p.size() < 3) return;
        std::size_t best = 0;
        double bd = 1e300;
        CAD_GeVec3 at{};
        for (std::size_t i = 0; i < p.size(); ++i) {
            const CAD_GeVec3 a = p[i], b = p[(i + 1) % p.size()];
            const double dx = b.x - a.x, dy = b.y - a.y, l2 = dx * dx + dy * dy;
            const double t = l2 > 0 ? std::clamp(((r->point.x - a.x) * dx + (r->point.y - a.y) * dy) / l2, 0.0, 1.0) : 0.0;
            const CAD_GeVec3 q{a.x + t * dx, a.y + t * dy, a.z};
            const double d = std::hypot(r->point.x - q.x, r->point.y - q.y);
            if (d < bd) { bd = d; best = i; at = q; }
        }
        p.insert(p.begin() + static_cast<std::ptrdiff_t>(best + 1), at);
        if (CAD_SetPolylinePoints(g_ptLine, p.data(), static_cast<uint32_t>(p.size()), true) != CAD_OK) { print("[외곽] 점을 못 넣었습니다: " + lastError()); return; }
        print("[외곽] 점을 넣었습니다(점 " + std::to_string(p.size()) + "개) — 그 점을 끌어 모양을 맞추고 선택을 풀면 다시 배치합니다");
        CAD_SetSelection(&g_ptLine, 1, CAD_SELECT_REPLACE);
    }
    void gotPointDel(const CAD_EdInputResult* r, void*) {
        if (r->status != CAD_ED_RESULT_NORMAL) return;
        auto p = outlinePoints(g_ptLine);
        if (p.size() <= 3) { print("[외곽] 점이 3개라 더 뺄 수 없습니다"); return; }
        std::size_t best = 0;
        double bd = 1e300;
        for (std::size_t i = 0; i < p.size(); ++i) {
            const double d = std::hypot(r->point.x - p[i].x, r->point.y - p[i].y);
            if (d < bd) { bd = d; best = i; }
        }
        p.erase(p.begin() + static_cast<std::ptrdiff_t>(best));
        if (CAD_SetPolylinePoints(g_ptLine, p.data(), static_cast<uint32_t>(p.size()), true) != CAD_OK) { print("[외곽] 점을 못 뺐습니다: " + lastError()); return; }
        print("[외곽] 점을 뺐습니다(점 " + std::to_string(p.size()) + "개) — 선택을 풀면 그 모양으로 다시 배치합니다");
        CAD_SetSelection(&g_ptLine, 1, CAD_SELECT_REPLACE);
    }
    void askOutlinePoint(bool add) {
        std::string a1;
        int floor = 0;
        if (!outlineTarget(a1, floor)) { print("[외곽] 배치(외곽선·바닥판)를 고르세요"); return; }
        const auto ol = outlineIds(a1, floor);
        if (ol.empty()) { print("[외곽] 그 층에 배치가 없습니다"); return; }
        g_ptLine = ol.front();
        highlightOutline(ol, outlineKey(a1, floor));
        CAD_SetSelection(ol.data(), static_cast<uint32_t>(ol.size()), CAD_SELECT_REPLACE);
        CAD_EdInputOptions o = {};
        o.size = sizeof o;
        o.onDone = add ? &gotPointAdd : &gotPointDel;
        if (CAD_EdGetPoint(add ? "점을 넣을 자리(외곽선 위) 클릭:" : "뺄 점 클릭:", &o) != CAD_OK) print("[외곽] 점을 물을 수 없습니다: " + lastError());
    }
    void onPointAdd(void*) { askOutlinePoint(true); }
    void onPointDel(void*) { askOutlinePoint(false); }

    // 더블클릭(엔진 CAD_EVENT_OBJECT_DOUBLE_CLICKED) — 배치 객체면 그 층 외곽선을 골라 고치기
    void onObjectDoubleClick(int, uint32_t id, void*) {
        std::string data;
        mj::Value t;
        // 후보지 지도의 핀·반경 원·이름 — 더블클릭하면 그 후보지 건물 탭으로(한 번 누름은 패널만, selectCandidateFromScene)
        if (tagOf(id, "map", data) && mj::parse(data, t) && !t.str("letter").empty()) {
            const std::string L = t.str("letter");
            if (L != g_ui.sel) g_ui.ciLive.clear();
            g_ui.sel = L;
            g_ui.tab = "sites";
            g_ui.confirmRm.clear();
            if (g_mapGo.empty()) {
                g_mapGo = L;
                if (CAD_Post(&mapGoPost, nullptr) != CAD_OK) g_mapGo.clear();
            }
            refreshPanel();
            return;
        }
        if (!tagOf(id, "interior", data) || !mj::parse(data, t) || t.str("a1").empty()) return;
        const int floor = static_cast<int>(t.num("floor"));
        if (floor > 0) outlineEdit(t.str("a1"), floor, false);
    }

    // sitego — 패널 ⑤ 와 같은 일을 명령줄로: "A" = 그 후보지로 가서 자세히 · "A 3" = 3층으로 바꿔 다시 배치·분석
    void gotSiteGo(const CAD_EdInputResult* r, void*) {
        if (r->status == CAD_ED_RESULT_CANCEL) return;
        std::string t = inputText(r);
        std::string letter;
        int floor = 0;
        for (std::size_t i = 0; i < t.size(); ++i) {
            const unsigned char ch = static_cast<unsigned char>(t[i]);
            const bool ascii = ch < 0x80;
            if (letter.empty() && ascii && std::isalpha(ch)) letter = std::string(1, static_cast<char>(std::toupper(ch)));
            else if (ascii && std::isdigit(ch)) { floor = std::atoi(t.c_str() + i); break; }
        }
        if (letter.empty()) letter = g_ui.sel;
        if (letter.empty()) { print("[후보지] 글자를 적으세요 (예: A · A 3)"); return; }
        g_ui.sel = letter;
        g_ui.tab = "sites";
        g_ui.confirmRm.clear();
        if (floor > 0) setCandidateFloor(letter, floor);
        else focusCandidate(letter);
        refreshPanel();
    }

    void onSiteGo(void*) {
        std::vector<mj::Value> cands;
        if (!loadRegistry(cands, "[후보지]")) return;
        std::string letters;
        for (const auto& c : cands) letters += c.str("letter");
        CAD_EdInputOptions o = {};
        o.size = sizeof o;
        o.flags = CAD_ED_ALLOW_SPACES;
        o.onDone = &gotSiteGo;
        CAD_EdGetString(("후보지 글자 [층] (" + letters + " 중 — 예: A · A 3 = 3층으로 다시 배치):").c_str(), &o);
    }

    // ── 명령 ────────────────────────────────────────────────────────────────
    // "85㎡" · "85m2" · "85 m²" · "30평" → m²(글에서 뺀다). 없으면 0
    double takeArea(std::string& text) {
        static const std::vector<std::pair<std::string, double>> units = {
            {"\xE3\x8E\xA1", 1.0}, {"m\xC2\xB2", 1.0}, {"m2", 1.0}, {"M2", 1.0}, {"\xED\x8F\x89", 3.305785}};   // ㎡ m² 평
        for (const auto& [u, k] : units) {
            const std::size_t at = text.find(u);
            if (at == std::string::npos) continue;
            std::size_t e = at;
            while (e > 0 && text[e - 1] == ' ') --e;
            std::size_t b = e;
            while (b > 0 && (std::isdigit(static_cast<unsigned char>(text[b - 1])) || text[b - 1] == '.')) --b;
            if (b == e) continue;
            const double v = std::atof(text.substr(b, e - b).c_str()) * k;
            text.erase(b, at + u.size() - b);
            if (v > 3 && v < 100000) return v;
        }
        return 0;
    }

    void startAddress(std::string text) {
        if (g_busy) { print("[주소] " + busyText()); return; }
        g_ui.tab = "find";   // 패널을 찾기로
        g_pendingArea = takeArea(text);
        const site::AddressQuery q = site::parseAddressQuery(text);
        if (q.names.empty()) { print("[주소] 법정동 이름을 함께 적으세요 (예: 풍덕천동 1234-5 3층)"); return; }
        g_pendingFloor = PendingFloor{q.floor, q.basement, q.totalFloors, q.floorWord, q.concept};
        auto inScene = findInScene(q);
        if (!inScene.empty()) { offerChoices(std::move(inScene), false); return; }
        startFileSearch(q);
    }

    void gotAddress(const CAD_EdInputResult* r, void*) {
        if (r->status == CAD_ED_RESULT_CANCEL) return;
        startAddress(inputText(r));
    }

    void onAddr(void*) {
        if (g_busy) { print("[주소] " + busyText()); return; }
        CAD_EdInputOptions o = {};
        o.size = sizeof o;
        o.flags = CAD_ED_ALLOW_SPACES;
        o.onDone = &gotAddress;
        if (CAD_EdGetString("주소 [층] [컨셉] (예: 풍덕천동 1234-5 3층 · 역삼동 737 2/20층 필라테스):", &o) != CAD_OK)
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
        site::setPopulationFolders(dirs);
        const auto files = site::findShpFiles(dirs);
        print("[주소] 자료 폴더 " + std::to_string(dirs.size()) + "곳 · .shp " + std::to_string(files.size()) + "개");
        for (const auto& f : files) print("  " + f.shp);
    }

    // ── 이 지역 미리 받기(sitetiles · 패널 ① 칸) — 인터넷 없이 쓸 시군구의 건물·가게·도로·철길·물 칸과 표를 모두 받아 둔다 ──
    std::string g_tilesPre;   // 패널 칸에 친 글
    void startPrefetch(const std::string& text) {
        if (!site::geo::enabled()) { print("[칸] 칸 방식이 꺼져 있습니다 — 지금은 자료 묶음(자료 폴더)을 씁니다"); return; }
        std::vector<std::string> words;
        {
            std::string w;
            for (char ch : text + " ") {
                if (ch == ' ' || ch == ',') { if (!w.empty()) words.push_back(w); w.clear(); }
                else w += ch;
            }
        }
        auto done = std::make_shared<std::string>();
        const bool list = words.empty() || words.front() == "?";
        tileWork("[칸]", [words, list, done](std::string* e) {
            const auto all = site::geo::regions(e);
            if (all.empty()) return false;
            if (list) {
                for (const auto& r : all) if (r.built) *done += (done->empty() ? "" : " · ") + r.name;
                return true;
            }
            std::vector<site::geo::Region> want;
            for (const auto& r : all) {
                bool ok = !r.name.empty();
                for (const auto& w : words) ok = ok && (r.name.find(w) != std::string::npos || r.code == w);
                if (ok) want.push_back(r);
            }
            if (want.empty()) {
                *e = "칸 자료에 그런 시군구가 없습니다(지금은 서울·경기) — 예: 송파구 · 화성시 · 수원시 장안구";
                return false;
            }
            if (want.size() > 12) { *e = "맞는 시군구가 " + std::to_string(want.size()) + "곳이라 많습니다 — 시도·시 이름을 같이 적으세요"; return false; }
            for (const auto& r : want) {
                if (!site::geo::prefetch(r.code, &g_cancel, e, &tileProg)) return false;
                *done += (done->empty() ? "" : " · ") + r.name;
            }
            return true;
        }, [list, done] {
            if (list) { print("[칸] 엮어 둔 시군구: " + (done->empty() ? std::string("없음") : *done)); return; }
            print("[칸] 미리 받았습니다: " + *done + " — 이제 인터넷 없이도 이 지역의 주소·고객·분석·지도를 씁니다");
            CAD_ShowMessage(("미리 받음: " + *done).c_str(), 5.0);
        });
    }
    void gotTilesRegion(const CAD_EdInputResult* r, void*) {
        if (r->status == CAD_ED_RESULT_CANCEL) return;
        startPrefetch(r->status == CAD_ED_RESULT_NONE ? std::string("?") : inputText(r));
    }
    void onSiteTiles(void*) {
        if (!site::geo::enabled()) { print("[칸] 칸 방식이 꺼져 있습니다 — 지금은 자료 묶음(자료 폴더)을 씁니다"); return; }
        CAD_EdInputOptions o = {};
        o.size = sizeof o;
        o.flags = CAD_ED_ALLOW_SPACES;
        o.onDone = &gotTilesRegion;
        if (CAD_EdGetString("미리 받을 시군구 (예: 송파구 · 화성시, Enter = 받아 둔 목록):", &o) != CAD_OK) print("[칸] 물을 수 없습니다: " + lastError());
    }

    void onAddrData(void*) {
        if (site::geo::enabled()) {
            const auto idx = dataIndex();
            print("[자료] 칸 방식 — 칸 자료 " + site::geo::source() + " · 받은 칸 " +
                  std::filesystem::u8path(site::geo::builtFolder()).parent_path().u8string() + " · 엮은 시도: " + g_dataSummary +
                  " (주소·분석·지도를 할 때 필요한 시군구를 그때그때 받습니다. 인터넷 없이 쓰려면 sitetiles 로 미리 받기)");
            return;
        }
        const auto idx = dataIndex();
        print("[자료] 있는 시도: " + g_dataSummary);
        for (const auto& set : idx.sets)
            print("  " + site::sidoShort(set.code) + (set.date.empty() ? "" : " " + set.date) + " · .shp " + std::to_string(set.files.size()) + "개");
        for (const auto& old : idx.superseded) print("  (더 새 날짜가 있어 안 씀) " + old);
        const auto zips = site::findNewZips(idx, loadDirs());
        if (!zips.empty()) startImport(zips, nullptr);
        g_dirsDefault = joinDirs(loadDirs());
        CAD_EdInputOptions o = {};
        o.size = sizeof o;
        o.flags = CAD_ED_ALLOW_SPACES;
        o.defaultText = g_dirsDefault.c_str();
        o.onDone = &gotDirs;
        const std::string prompt = "건물통합정보 폴더 (여러 개는 ;) <" + (g_dirsDefault.empty() ? std::string("없음") : g_dirsDefault) + ">:";
        if (CAD_EdGetString(prompt.c_str(), &o) != CAD_OK) print("[주소] 물을 수 없습니다: " + lastError());
    }

    // ── 패널 "상권" (오른쪽) ────────────────────────────────────────────────
    // 명령과 같은 일을 한 화면에서: 주소 찾기 → 반경·주변 고객(체크로 고름) → 후보지로 저장 → 층 배치 → 후보지 순위·보고서.
    // 엔진 입력 칸은 Enter 로만 값을 보내므로 주소 칸 Enter = 찾기, 컨셉 칸 Enter = 배치.

    mj::Value row(const char* t, const std::string& s = {}, const char* id = nullptr) {
        mj::Value v = mj::Value::object();
        v.set("t", mj::Value::of(t));
        if (id) v.set("id", mj::Value::of(id));
        if (!s.empty() || std::string(t) != "sep") v.set("s", mj::Value::of(s));
        return v;
    }

    // 패널 줄 — 단계 차례로 차는 막대 + 무엇을 하는지 · 몇 초째
    mj::Value mapProgRow() {
        const int secs = static_cast<int>(std::chrono::duration<double>(std::chrono::steady_clock::now() - g_mapProg.start).count());
        const int st = std::clamp(g_mapProg.step.load(), 0, g_mapProg.total - 1);
        // 단계·초를 앞에 — 패널이 좁아 뒤가 잘려도 살아 있는 게 보이게
        mj::Value pr = row("progress", "지도 만드는 중 " + std::to_string(st + 1) + "/" + std::to_string(g_mapProg.total) + " · " + std::to_string(secs) + "초 — " +
                                           mapProgWhat());
        pr.set("v", mj::Value::of((st + 0.5) / g_mapProg.total));
        return pr;
    }

    // ── 패널 지도(canvas 줄, 엔진 ⑩) ────────────────────────────────────────
    // 건물을 열지 않는 가벼운 상황판 지도 — 지역 이름(시·구 또는 동, region_centers.h) + 후보지 반경 원·핀(순위 색, 고른 것은 강조)·축척.
    // 핀·원을 누르면 ⑤ 가 그 후보지, 두 번 누르면 그 건물로(12/14 사용자 "지역명만 있는 미니뷰와 핀을 패널에 · html 처럼 ·
    // 선택된 후보핀이 클릭도 되고 하이라이트도"). 엔진이 canvas 를 모르면 그 줄을 빼고 그린다(g_noCanvas)
    bool g_noCanvas = false;
    std::string hexOf(const site::Rgb3& c, int alpha = -1) {
        char b[16];
        auto u = [](double v) { return static_cast<int>(std::lround(std::clamp(v, 0.0, 1.0) * 255)); };
        if (alpha < 0) std::snprintf(b, sizeof b, "#%02X%02X%02X", u(c.r), u(c.g), u(c.b));
        else std::snprintf(b, sizeof b, "#%02X%02X%02X%02X", u(c.r), u(c.g), u(c.b), std::clamp(alpha, 0, 255));
        return b;
    }
    // ── 패널 지도 바탕 — 큰길·철길·강·호수(12/15 사용자 "지도윤곽선은 있어야") ─────────────────
    // 오픈스트리트맵 자료(도로·철길·물)를 그 상자만 읽어 줄인 선·면을 canvas 항목으로. 읽기는 따로 스레드(4~6초), 다 되면 패널을
    // 다시 그린다. 상자가 같으면 다시 안 읽고(~/.lotcad/panel_basemap.json 에도 남겨 다음 실행 때 바로)
    std::string g_baseKey, g_baseBusyKey;
    mj::Value g_baseItems = mj::Value::array();
    std::thread g_baseThread;
    std::atomic<bool> g_baseCancel{false};
    struct BaseDone { std::string key; mj::Value items; bool partial = false; };
    std::string basePath() { return (std::filesystem::u8path(site::candidatesPath()).parent_path() / "panel_basemap.json").u8string(); }
    void baseFinish(void* user) {
        std::unique_ptr<BaseDone> d(static_cast<BaseDone*>(user));
        if (g_baseThread.joinable()) g_baseThread.join();
        g_baseBusyKey.clear();
        g_baseKey = d->key;
        g_baseItems = std::move(d->items);
        if (d->partial) { refreshPanel(); return; }   // 칸을 다 못 받았다(인터넷 없음) — 이번 실행만 쓰고 남기지 않는다
        mj::Value v = mj::Value::object();
        v.set("key", mj::Value::of(g_baseKey));
        v.set("items", g_baseItems);
        std::ofstream(std::filesystem::u8path(basePath()), std::ios::trunc) << mj::dump(v);
        refreshPanel();
    }
    // 그 상자의 바탕 항목 — 없으면 읽기를 걸고 빈 것(다 되면 패널을 다시 그림)
    const mj::Value* baseItemsFor(double x0, double y0, double x1, double y1) {
        char kb[96];
        std::snprintf(kb, sizeof kb, "v2:%.0f,%.0f,%.0f,%.0f", std::round(x0 / 100), std::round(y0 / 100), std::round(x1 / 100), std::round(y1 / 100));
        const std::string key = kb;
        if (g_baseKey == key) return &g_baseItems;
        static bool diskTried = false;
        if (!diskTried) {   // 지난 실행에 만든 것
            diskTried = true;
            std::ifstream in(std::filesystem::u8path(basePath()), std::ios::binary);
            mj::Value v;
            if (in && mj::parse(std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>()), v) && v.str("key") == key) {
                if (const mj::Value* it = v.get("items"); it && it->kind == mj::Value::Array) { g_baseKey = key; g_baseItems = *it; return &g_baseItems; }
            }
        }
        if (!g_baseBusyKey.empty()) return nullptr;   // 다른 상자를 읽는 중 — 끝나면 다시 그리며 이 상자를 건다
        const auto dirs = loadDirs();
        const bool tiles = site::geo::enabled();   // 칸 방식 — 파일은 작업 스레드에서 그 상자 칸으로
        const std::string roadF0 = tiles ? "" : site::findRoadFile(dirs), waterF0 = tiles ? "" : site::findOsmFile(dirs, "gis_osm_water_a_free_1.shp"),
                          railF0 = tiles ? "" : site::findOsmFile(dirs, "gis_osm_railways_free_1.shp");
        if (!tiles && roadF0.empty() && waterF0.empty() && railF0.empty()) { g_baseKey = key; g_baseItems = mj::Value::array(); return &g_baseItems; }
        if (g_baseThread.joinable()) g_baseThread.join();
        g_baseBusyKey = key;
        g_baseCancel = false;
        g_baseThread = std::thread([=]() {
            // 패널 칸은 지도 상자(1.5 : 1)보다 가로로 넓을 때가 많다 — 좌우 빈자리까지 가로 1.9 배로 읽는다
            const double W0 = x1 - x0, H = y1 - y0, cx = (x0 + x1) / 2, cy = (y0 + y1) / 2;
            const double W = W0 * 1.9, rx0 = cx - W / 2, rx1 = cx + W / 2;
            const double tol = std::max(W0, H) / 600.0, r = std::hypot(W, H) / 2;
            std::string roadF = roadF0, waterF = waterF0, railF = railF0;
            const double waterMin = std::pow(std::max(W0, H) / 120.0, 2);
            const double waterGrow = std::max(W, H) * 0.5;   // 칸 방식 — 가장자리에 걸친 호수·강을 통째로 그리려고 둘레까지 받는다
            int miss = 0;
            if (tiles) {   // 가로 30 km 까지는 자세히 칸(작은 길·물까지 지금 묶음과 같게), 넘으면 큰길·큰 물만 든 멀리 칸
                const bool far = W0 > 30000;
                std::string e;
                int m = 0;
                waterF = site::geo::osmFile("water", rx0, y0, rx1, y1, far, &e, &m, waterMin, waterGrow);
                miss += m;
                if (!g_baseCancel) { railF = site::geo::osmFile("railways", cx - r, cy - r, cx + r, cy + r, far, &e, &m); miss += m; }
                if (!g_baseCancel) { roadF = site::geo::osmFile("roads", cx - r, cy - r, cx + r, cy + r, far, &e, &m); miss += m; }
                if (miss) std::printf("[SitePlugin] 패널 지도 바탕: 칸 %d개를 못 받아 빼고 그림 — %s\n", miss, e.c_str());
            }
            // 끝이 맞닿은(1 m 안) 같은 종류 토막을 잇는다 — 오픈스트리트맵 도로는 짧은 토막이 많아 굵은 선이 끊겨 보인다
            auto chain = [](std::vector<site::Road> in) {
                std::vector<site::Road> out;
                auto keyOf = [](const std::pair<double, double>& p) { return std::make_pair(std::llround(p.first), std::llround(p.second)); };
                std::multimap<std::pair<long long, long long>, std::size_t> starts;
                for (std::size_t i = 0; i < in.size(); ++i) starts.insert({keyOf(in[i].pts.front()), i});
                std::vector<char> used(in.size(), 0);
                for (std::size_t i = 0; i < in.size(); ++i) {
                    if (used[i]) continue;
                    used[i] = 1;
                    site::Road cur = std::move(in[i]);
                    for (bool grew = true; grew;) {
                        grew = false;
                        auto [a, b] = starts.equal_range(keyOf(cur.pts.back()));
                        for (auto it = a; it != b; ++it) {
                            const std::size_t j = it->second;
                            if (used[j] || in[j].cls != cur.cls) continue;
                            used[j] = 1;
                            cur.pts.insert(cur.pts.end(), in[j].pts.begin() + 1, in[j].pts.end());
                            grew = true;
                            break;
                        }
                    }
                    out.push_back(std::move(cur));
                }
                return out;
            };
            mj::Value items = mj::Value::array();
            auto ptsOf = [](const std::vector<std::pair<double, double>>& pts) {
                mj::Value a = mj::Value::array();
                for (const auto& [x, y] : pts) {
                    mj::Value pt = mj::Value::array();
                    pt.a.push_back(mj::Value::of(std::round(x)));
                    pt.a.push_back(mj::Value::of(std::round(y)));
                    a.a.push_back(std::move(pt));
                }
                return a;
            };
            std::string err;
            if (!waterF.empty())   // 물(면) — 맨 아래
                for (auto& ring : tiles ? site::ringsWithin(waterF, rx0 - waterGrow, y0 - waterGrow, rx1 + waterGrow, y1 + waterGrow, 0.0, &g_baseCancel, &err)
                                        : site::ringsWithin(waterF, rx0, y0, rx1, y1, waterMin, &g_baseCancel, &err)) {
                    auto pts = site::simplifyLine(ring, tol);
                    if (pts.size() < 4) continue;
                    mj::Value v = mj::Value::object();
                    v.set("k", mj::Value::of("poly"));
                    v.set("pts", ptsOf(pts));
                    v.set("fill", mj::Value::of("#24384C"));
                    v.set("c", mj::Value::of(tiles ? "#24384C" : "#2E4A63"));   // 칸 방식은 물이 칸 경계에서 잘려 있다 — 테두리를 채움색으로(이음매가 안 보이게)
                    v.set("w", mj::Value::of(0.8));
                    items.a.push_back(std::move(v));
                }
            if (!railF.empty() && !g_baseCancel)   // 철길 — 점선(굴은 뺌)
                for (auto& rd : chain(site::roadsWithin(railF, cx, cy, r, 99, {}, &g_baseCancel, &err))) {
                    auto pts = site::simplifyLine(rd.pts, tol);
                    if (pts.size() < 2) continue;
                    mj::Value v = mj::Value::object();
                    v.set("k", mj::Value::of("line"));
                    v.set("pts", ptsOf(pts));
                    v.set("c", mj::Value::of("#5C6573"));
                    v.set("w", mj::Value::of(1.0));
                    v.set("dash", mj::Value::flag(true));
                    items.a.push_back(std::move(v));
                }
            if (!roadF.empty() && !g_baseCancel) {   // 큰길 — 넓으면 고속·큰길만, 좁으면 중간 길까지. 작은 것부터 그려 큰길이 위에
                const int maxCls = W0 > 15000 ? 1 : 2;
                auto roads = site::roadsWithin(roadF, cx, cy, r, maxCls, {}, &g_baseCancel, &err);
                roads.erase(std::remove_if(roads.begin(), roads.end(), [&](const site::Road& rd) { return rd.cls > maxCls || rd.pts.size() < 2; }), roads.end());
                roads = chain(std::move(roads));
                std::stable_sort(roads.begin(), roads.end(), [](const site::Road& a, const site::Road& b) { return a.cls > b.cls; });
                for (auto& rd : roads) {
                    if (rd.cls > maxCls) continue;
                    auto pts = site::simplifyLine(rd.pts, tol);
                    if (pts.size() < 2) continue;
                    mj::Value v = mj::Value::object();
                    v.set("k", mj::Value::of("line"));
                    v.set("pts", ptsOf(pts));
                    v.set("c", mj::Value::of(rd.cls == 0 ? "#7A6A45" : rd.cls == 1 ? "#5E636B" : "#474C54"));
                    v.set("w", mj::Value::of(rd.cls == 0 ? 2.2 : rd.cls == 1 ? 1.4 : 0.9));
                    items.a.push_back(std::move(v));
                }
            }
            if (g_baseCancel) return;
            auto* d = new BaseDone{key, std::move(items), miss > 0};
            if (CAD_Post(&baseFinish, d) != CAD_OK) delete d;
        });
        return nullptr;
    }

    mj::Value candMapRow(const std::vector<mj::Value>& cands, const std::vector<site::Ranked>& ranked) {
        struct P { std::string L, addr; int rank; double score, x, y, r; };
        std::vector<P> ps;
        int k = 0;
        for (const auto& rk : ranked) {
            const auto& c = cands[rk.index];
            ++k;
            const auto& ce = c.arr("centre");
            if (ce.size() < 2) continue;
            ps.push_back({c.str("letter"), shortAddress(c), k, rk.score, ce[0].n, ce[1].n, c.num("radius", 500)});
        }
        if (ps.empty()) return {};
        double x0 = 1e300, y0 = 1e300, x1 = -1e300, y1 = -1e300;
        for (const auto& p : ps) {
            x0 = std::min(x0, p.x - p.r); y0 = std::min(y0, p.y - p.r);
            x1 = std::max(x1, p.x + p.r); y1 = std::max(y1, p.y + p.r);
        }
        const double pad = std::max(600.0, 0.18 * std::max(x1 - x0, y1 - y0));
        x0 -= pad; y0 -= pad; x1 += pad; y1 += pad;
        {   // 패널 칸 비율(가로 1.5 : 세로 1)로 넓혀 이름 자리를 얻는다
            const double cx = (x0 + x1) / 2, cy = (y0 + y1) / 2;
            double w = x1 - x0, h = y1 - y0;
            if (w < h * 1.5) w = h * 1.5; else h = w / 1.5;
            x0 = cx - w / 2; x1 = cx + w / 2; y0 = cy - h / 2; y1 = cy + h / 2;
        }
        const double W = x1 - x0, H = y1 - y0;
        mj::Value items = mj::Value::array();
        auto item = [&](const char* kind) { mj::Value v = mj::Value::object(); v.set("k", mj::Value::of(kind)); return v; };
        if (const mj::Value* base = baseItemsFor(x0, y0, x1, y1)) items.a = base->a;   // 바탕(물·철길·큰길) 맨 아래
        // 반경 원(아래) — 누르면 그 후보지
        for (const auto& p : ps) {
            const site::Rgb3 col = rankColor(p.rank);
            mj::Value c = item("circle");
            c.set("x", mj::Value::of(p.x)); c.set("y", mj::Value::of(p.y)); c.set("rd", mj::Value::of(p.r));
            c.set("c", mj::Value::of(hexOf(col))); c.set("fill", mj::Value::of(hexOf(col, p.L == g_ui.sel ? 0x40 : 0x22)));
            c.set("w", mj::Value::of(p.L == g_ui.sel ? 2.5 : 1.2));
            c.set("id", mj::Value::of(p.L));
            c.set("tip", mj::Value::of(std::to_string(p.rank) + "위 " + p.L + " · " + withCommas(p.score) + "점 · 반경 " + kmText(p.r)));
            items.a.push_back(std::move(c));
        }
        // 지역 이름 — 넓으면 시·구, 좁으면 동. 건물 많은 곳부터, 칸(6×4)마다 하나, 핀 가까이는 뺀다
        {
            const bool wide = W > 25000;   // 25 km 까지는 동 이름
            // 글 상자(자료 m) — 칸 높이 230 px 에 상자 높이를 맞춘다고 보고 글 폭을 어림(한글 = 글 크기, 빈칸·숫자 = 0.55)
            const double pxPerM = 230.0 / H;
            struct Bx { double x0, y0, x1, y1; };
            std::vector<Bx> taken;
            auto textBox = [&](double x, double y, const std::string& str, double size, char anchor = 'c') {
                double wpx = 0;
                for (std::size_t i = 0; i < str.size();) {
                    const unsigned char c = static_cast<unsigned char>(str[i]);
                    const std::size_t n = c < 0x80 ? 1 : c < 0xE0 ? 2 : c < 0xF0 ? 3 : 4;
                    wpx += n >= 3 ? size : size * 0.55;
                    i += n;
                }
                const double w = (wpx + 6) / pxPerM, h = (size + 4) / pxPerM;
                const double left = anchor == 'l' ? x : x - w / 2;
                return Bx{left, y - h / 2, left + w, y + h / 2};
            };
            auto hits = [&](const Bx& b) {
                for (const Bx& t : taken)
                    if (b.x0 < t.x1 && t.x0 < b.x1 && b.y0 < t.y1 && t.y0 < b.y1) return true;
                return false;
            };
            for (const auto& p : ps) {   // 핀 + 오른쪽 "A 1위"
                const double rr = 13 / pxPerM;
                taken.push_back({p.x - rr, p.y - rr, p.x + rr, p.y + rr});
                taken.push_back(textBox(p.x + W * 0.022, p.y, p.L + " " + std::to_string(p.rank) + "위", 12, 'l'));
            }
            struct Lb { const site::RegionCenter* rc; };
            std::vector<const site::RegionCenter*> in;
            for (const auto& rc : site::kRegionCenters) {
                const std::size_t len = std::strlen(rc.code);
                if ((wide ? 5u : 8u) != len) continue;
                if (rc.x < x0 + W * 0.04 || rc.x > x1 - W * 0.04 || rc.y < y0 + H * 0.06 || rc.y > y1 - H * 0.06) continue;
                in.push_back(&rc);
            }
            std::sort(in.begin(), in.end(), [](const site::RegionCenter* a, const site::RegionCenter* b) { return a->n > b->n; });
            // 시 이름(동 이름일 때) — 보이는 동들을 시·구(코드 앞 5자리)로 묶어, 그 동들 가운데(건물 수 무게)에 크게
            // (12/15 사용자 "시명이라도 기재" — 경계선 자료는 안 받기로)
            std::vector<std::pair<double, double>> cityAt;
            if (!wide) {
                struct Acc { double sx = 0, sy = 0, n = 0; };
                std::map<std::string, Acc> acc;
                for (const auto* rc : in) {
                    Acc& a = acc[std::string(rc->code, 5)];
                    a.sx += rc->x * rc->n; a.sy += rc->y * rc->n; a.n += rc->n;
                }
                std::map<std::string, const char*> nameOf;
                for (const auto& rc : site::kRegionCenters)
                    if (std::strlen(rc.code) == 5 && acc.count(rc.code)) nameOf[rc.code] = rc.name;
                std::vector<std::pair<double, std::string>> order;
                for (const auto& [code, a] : acc) if (a.n > 0 && nameOf.count(code)) order.push_back({a.n, code});
                std::sort(order.rbegin(), order.rend());
                for (const auto& [n, code] : order) {
                    const Acc& a = acc[code];
                    double cx = a.sx / a.n, cy = a.sy / a.n;
                    cx = std::clamp(cx, x0 + W * 0.12, x1 - W * 0.12);
                    cy = std::clamp(cy, y0 + H * 0.10, y1 - H * 0.10);
                    // 핀·다른 시 이름과 겹치면 조금 위아래로 옮겨 보고, 그래도 겹치면 뺀다
                    bool ok = false;
                    for (double dy : {0.0, -0.09, 0.09, -0.18, 0.18}) {
                        const double ty = cy + dy * H;
                        if (ty < y0 + H * 0.08 || ty > y1 - H * 0.08) continue;
                        const Bx b = textBox(cx, ty, nameOf[code], 15);
                        if (hits(b)) continue;
                        taken.push_back(b);
                        cy = ty;
                        ok = true;
                        break;
                    }
                    if (!ok) continue;
                    cityAt.push_back({cx, cy});
                    mj::Value t = item("text");
                    t.set("x", mj::Value::of(cx)); t.set("y", mj::Value::of(cy));
                    t.set("s", mj::Value::of(nameOf[code])); t.set("size", mj::Value::of(15.0)); t.set("bold", mj::Value::flag(true));
                    t.set("c", mj::Value::of("#C9D3DE")); t.set("halo", mj::Value::flag(true));
                    items.a.push_back(std::move(t));
                    if (cityAt.size() >= 4) break;
                }
            }
            std::set<int> used;
            int shown = 0;
            for (const auto* rc : in) {
                const int cell = static_cast<int>((rc->x - x0) / W * 6) * 10 + static_cast<int>((rc->y - y0) / H * 4);
                if (used.count(cell)) continue;
                const Bx b = textBox(rc->x, rc->y, rc->name, wide ? 12.0 : 11.0);
                if (hits(b)) continue;   // 핀·시 이름·다른 동 이름과 겹침
                taken.push_back(b);
                used.insert(cell);
                mj::Value t = item("text");
                t.set("x", mj::Value::of(rc->x)); t.set("y", mj::Value::of(rc->y));
                t.set("s", mj::Value::of(rc->name)); t.set("size", mj::Value::of(wide ? 12.0 : 11.0));
                t.set("c", mj::Value::of("#9AA3AE")); t.set("halo", mj::Value::flag(true));
                items.a.push_back(std::move(t));
                if (++shown >= 16) break;
            }
        }
        // 축척 막대(왼쪽 아래)
        {
            double len = W / 5;
            for (double nice : {100.0, 200.0, 500.0, 1000.0, 2000.0, 5000.0, 10000.0, 20000.0, 50000.0})
                if (nice <= W / 4) len = nice;
            const double bx = x0 + W * 0.05, by = y0 + H * 0.08;
            mj::Value l = item("line");
            mj::Value pts = mj::Value::array();
            for (double dx : {0.0, len}) {
                mj::Value pt = mj::Value::array();
                pt.a.push_back(mj::Value::of(bx + dx)); pt.a.push_back(mj::Value::of(by));
                pts.a.push_back(std::move(pt));
            }
            l.set("pts", std::move(pts)); l.set("c", mj::Value::of("#C8CDD3")); l.set("w", mj::Value::of(2.0));
            items.a.push_back(std::move(l));
            mj::Value t = item("text");
            t.set("x", mj::Value::of(bx + len / 2)); t.set("y", mj::Value::of(by + H * 0.05));
            t.set("s", mj::Value::of(kmText(len))); t.set("size", mj::Value::of(10.0)); t.set("c", mj::Value::of("#C8CDD3"));
            items.a.push_back(std::move(t));
        }
        // 핀 + 글자(맨 위) — 고른 후보지는 sel(엔진이 강조), 나중에 그려 위에
        std::stable_sort(ps.begin(), ps.end(), [](const P& a, const P& b) { return a.L != g_ui.sel && b.L == g_ui.sel; });
        for (const auto& p : ps) {
            const site::Rgb3 col = rankColor(p.rank);
            mj::Value d = item("dot");
            d.set("x", mj::Value::of(p.x)); d.set("y", mj::Value::of(p.y)); d.set("r", mj::Value::of(7.0));
            d.set("c", mj::Value::of(hexOf(col))); d.set("ring", mj::Value::of("#FFFFFF"));
            d.set("id", mj::Value::of(p.L));
            d.set("tip", mj::Value::of(std::to_string(p.rank) + "위 " + p.L + " · " + withCommas(p.score) + "점 · " + p.addr +
                                       (g_ui.settings.moveOnPick ? " — 누르면 그 건물로" : " — 누르면 패널, 두 번 누르면 그 건물로")));
            if (p.L == g_ui.sel) d.set("sel", mj::Value::flag(true));
            items.a.push_back(std::move(d));
            mj::Value t = item("text");
            t.set("x", mj::Value::of(p.x + W * 0.022)); t.set("y", mj::Value::of(p.y));
            t.set("s", mj::Value::of(p.L + " " + std::to_string(p.rank) + "위")); t.set("anchor", mj::Value::of("l"));
            t.set("size", mj::Value::of(12.0)); t.set("bold", mj::Value::flag(true)); t.set("halo", mj::Value::flag(true));
            t.set("c", mj::Value::of(p.L == g_ui.sel ? "#FFFFFF" : "#DDE2E8"));
            items.a.push_back(std::move(t));
        }
        mj::Value cv = row("canvas", {}, "mmap");
        cv.erase("s");
        mj::Value box = mj::Value::array();
        for (double v : {x0, y0, x1, y1}) box.a.push_back(mj::Value::of(std::round(v)));
        cv.set("box", std::move(box));
        cv.set("h", mj::Value::of(230.0));
        cv.set("bg", mj::Value::of("#1E2227"));
        cv.set("items", std::move(items));
        cv.set("tip", mj::Value::of(std::string("후보지 지도(가벼운 판) — ") +
                                    (g_ui.settings.moveOnPick ? "핀·원을 누르면 그 건물로('누르면 이동' 끄면 패널만, 두 번 누르면 건물로)"
                                                              : "핀·원을 누르면 그 후보지, 두 번 누르면 그 건물로") +
                                    ". 건물·도로까지 보려면 아래 '후보지 지도'"));
        return cv;
    }

    // 지도 자료 받기 진행바(12/14 사용자 "다운로드 시 시간 좀 걸리니 진행바도") — 받은 MB 를 앞에(좁아도 차는 게 보이게)
    mj::Value packsProgRow() {
        const auto p = site::packProgress();
        auto mb = [](int64_t b) { return std::to_string((b + 524288) / 1048576); };
        const int64_t now = p.doneBytes + std::min(p.got, p.size);
        std::string s = "지도 자료 받는 중 " + std::to_string(p.index) + "/" + std::to_string(p.total) + " · " + mb(now) + "/" + mb(p.allBytes) +
                        " MB — " + p.name + (p.stage == "받는 중" || p.stage.empty() ? "" : " " + p.stage);
        mj::Value pr = row("progress", s);
        pr.set("v", mj::Value::of(p.allBytes > 0 ? std::clamp(static_cast<double>(now) / static_cast<double>(p.allBytes), 0.0, 1.0) : -1.0));
        pr.set("tip", mj::Value::of("건물·가게·도로·인구 자료를 GitHub 에서 받아 자료 폴더(" + loadDirs().front() +
                                    ")에 둡니다. 받는 동안에도 다른 일을 할 수 있고, 다 받으면 바로 씁니다."));
        return pr;
    }

    // 칸 자료 받기 진행바 — 몇 % · 지금 받는 곳(시군구 · 칸 수)
    mj::Value tilesProgRow() {
        std::string m;
        { std::lock_guard<std::mutex> lk(g_tileMsgMu); m = g_tileMsg; }
        const double f = site::geo::progress();
        std::string s = "칸 자료 받는 중";
        if (f >= 0) s += " " + std::to_string(static_cast<int>(std::lround(f * 100))) + "%";
        if (!m.empty()) s += " — " + m;
        mj::Value pr = row("progress", s);
        pr.set("v", mj::Value::of(f >= 0 ? std::clamp(f, 0.0, 1.0) : -1.0));
        pr.set("tip", mj::Value::of("필요한 시군구의 건물·가게·도로·인구 칸을 받아 이 PC 에 둡니다(" + site::geo::source() +
                                    "). 한 번 받은 곳은 다시 받지 않고, 인터넷이 없어도 씁니다. 다 받으면 하던 일을 이어서 합니다."));
        return pr;
    }

    mj::Value textRow(const std::string& s, const char* c = nullptr) {
        mj::Value v = row("text", s);
        if (c) v.set("c", mj::Value::of(c));
        return v;
    }
    mj::Value buttonRow(const char* id, const std::string& s, bool en = true, bool same = false) {
        mj::Value v = row("button", s, id);
        if (!en) v.set("en", mj::Value::flag(false));
        if (same) v.set("same", mj::Value::flag(true));
        return v;
    }
    // 툴팁 — 버튼·체크·슬라이더 글은 짧게, 설명은 마우스를 올리면(엔진이 "tip" 을 그리면)
    mj::Value tipped(mj::Value v, const std::string& tip) {
        v.set("tip", mj::Value::of(tip));
        return v;
    }
    mj::Value fieldRow(const char* id, const std::string& s, const std::string& value, double w = 0) {
        mj::Value v = row("field", s, id);
        v.set("v", mj::Value::of(value));
        if (w > 0) v.set("w", mj::Value::of(w));
        return v;
    }

    std::string customerLine(const Customer& c) {
        return "[" + c.kind + (c.group.empty() ? "" : " " + c.group) + "] " + c.name + " · " + withCommas(c.area) + " m² · " +
               std::to_string(static_cast<int>(c.dist)) + " m(걸어서 " + std::to_string(site::walkMinutes(c.dist)) + "분) · 약 " +
               withCommas(static_cast<double>(c.people)) + "명";
    }

    // ⑤ 비교 체크 — 없어진 후보지는 빼고, 처음 보는 후보지는 체크가 3곳보다 적으면 넣는다(점수 차례로)
    // 체크는 후보지 목록 파일에 "compare" 로 남긴다(다시 켜도 그대로). 아직 정하지 않은 후보지(새로 저장한 곳)는 점수 차례로 3곳까지 체크
    void syncCompare(const std::vector<mj::Value>& cands, const std::vector<site::Ranked>& ranked) {
        g_ui.cmp.clear();
        std::vector<std::string> undecided;
        for (const auto& r : ranked) {
            const auto& c = cands[r.index];
            if (const mj::Value* f = c.get("compare")) { if (f->b) g_ui.cmp.insert(c.str("letter")); }
            else undecided.push_back(c.str("letter"));
        }
        if (undecided.empty()) return;
        std::map<std::string, bool> decide;
        for (const auto& L : undecided) {
            decide[L] = g_ui.cmp.size() < 3;
            if (decide[L]) g_ui.cmp.insert(L);
        }
        setCompareFlags([&](const std::string& L, bool cur, bool has) { auto it = decide.find(L); return it != decide.end() ? it->second : (has && cur); });
    }

    // 목록 파일의 비교 체크를 바꿔 저장 — want(글자, 지금 값, 정해져 있나) → 새 값
    void setCompareFlags(const std::function<bool(const std::string&, bool, bool)>& want) {
        std::vector<mj::Value> reg;
        std::string e;
        if (!site::loadCandidates(reg, &e)) return;
        for (auto& c : reg) {
            const mj::Value* f = c.get("compare");
            c.set("compare", mj::Value::flag(want(c.str("letter"), f && f->b, f != nullptr)));
        }
        if (!site::saveCandidates(reg, &e)) print("[후보지] " + e);
    }

    // 순위 단추용 짧은 주소 — 앞의 시·도 · 시·군·구 낱말을 뺀다("경기도 화성시 동탄구 능동 1080-2 · 1/3층" → "능동 1080-2 · 1/3층")
    // 후보지에서 가까운 대기업 사업장(bigsites.h) n곳 — "삼성전자 화성캠퍼스 1.0 km · SK하이닉스 용인 클러스터(건설 중) 9.8 km"
    std::string nearBigSitesText(const mj::Value& c, std::size_t n) {
        const auto& ce = c.arr("centre");
        if (ce.size() < 2) return {};
        std::string out;
        std::size_t k = 0;
        for (const auto& [bs, d] : site::bigSitesNear(ce[0].n, ce[1].n, 30000.0)) {
            if (k++ >= n) break;
            out += (out.empty() ? "" : " · ") + std::string(bs->name) +
                   (std::string(bs->status) == "운영" ? std::string() : std::string("(") + bs->status + ")") + " " + kmText(d);
        }
        return out;
    }
    std::string shortAddress(const mj::Value& c) {
        const std::string full = site::addressWithFloor(c);
        const std::size_t cut = full.find(" · ");
        std::string head = full.substr(0, cut), tail = cut == std::string::npos ? std::string() : full.substr(cut);
        auto endsWith = [](const std::string& w, const char* suf) {
            const std::size_t n = std::strlen(suf);
            return w.size() > n && w.compare(w.size() - n, n, suf) == 0;
        };
        std::size_t pos = 0;
        while (true) {
            const std::size_t sp = head.find(' ', pos);
            if (sp == std::string::npos) break;
            const std::string w = head.substr(pos, sp - pos);
            if (!(endsWith(w, "도") || endsWith(w, "시") || endsWith(w, "구") || endsWith(w, "군"))) break;
            pos = sp + 1;
        }
        return head.substr(pos) + tail;
    }

    // 체크한 후보지 — 점수 차례 (보고서도 이 차례)
    std::vector<std::size_t> comparedIndices(const std::vector<mj::Value>& cands, const std::vector<site::Ranked>& ranked) {
        std::vector<std::size_t> out;
        for (const auto& r : ranked)
            if (g_ui.cmp.count(cands[r.index].str("letter"))) out.push_back(r.index);
        return out;
    }

    // ⑤ 비교 분석 막대 애니메이션 — 비교를 바꾸면 2.6초 동안 '데이터 분석 중' 막대가 차고 요인 막대가 자란다(틱마다 패널 다시)
    constexpr double kCmpAnimSec = 2.6;
    bool g_cmpAnimPosted = false;
    void cmpAnimTick(void*) {
        g_cmpAnimPosted = false;
        const double t = std::chrono::duration<double>(std::chrono::steady_clock::now() - g_ui.cmpAnimStart).count() / kCmpAnimSec;
        g_ui.cmpAnim = std::clamp(t, 0.0, 1.0);
        refreshPanel();
        if (g_ui.cmpAnim < 1.0 && CAD_Post(&cmpAnimTick, nullptr) == CAD_OK) g_cmpAnimPosted = true;
    }
    void startCmpAnim() {
        g_ui.cmpAnimStart = std::chrono::steady_clock::now();
        g_ui.cmpAnim = 0.0;
        if (!g_cmpAnimPosted && CAD_Post(&cmpAnimTick, nullptr) == CAD_OK) g_cmpAnimPosted = true;
        if (!g_cmpAnimPosted) g_ui.cmpAnim = 1.0;
    }

    // ⑤ 비교 — 체크한 후보지를 요인마다 한 줄에 나란히(★ = 그 요인에서 가장 좋은 곳, ● = 지금 고른 곳)
    // 점수는 체크한 곳끼리 다시 매긴다(요인 점수가 '후보 중 최대'에 맞춘 값이라) — 보고서도 체크한 곳만, 같은 점수
    void addCompare(mj::Value& rows, const std::vector<mj::Value>& all, const std::vector<site::Ranked>& ranked) {
        std::vector<mj::Value> sub;
        for (std::size_t i : comparedIndices(all, ranked)) sub.push_back(all[i]);
        if (sub.size() < 2) {
            rows.a.push_back(textRow("비교: 2곳 이상 체크하면 여기에 나란히 보입니다", "muted"));
            return;
        }
        const std::vector<mj::Value>& cands = sub;
        const auto rk = site::rankCandidates(sub, g_ui.settings);
        std::vector<const site::Ranked*> rs;
        for (const auto& r : rk) rs.push_back(&r);
        // 분석 대시보드 — 근거 자료 → 분석 중 막대 → 종합 점수 → 요인마다 후보지별 막대(★ 가장 좋음) → 결론
        const double anim = g_ui.cmpAnim;
        const double grow = 1.0 - std::pow(1.0 - std::clamp(anim / 0.85, 0.0, 1.0), 3.0);   // 막대가 자라는 정도(끝에 느려짐)
        auto letterOf = [&](const site::Ranked& r) { return cands[r.index].str("letter"); };
        auto colorOf = [&](std::size_t i) {
            const site::Rgb3 c = rankColor(static_cast<int>(i) + 1);
            char b[8];
            std::snprintf(b, sizeof b, "#%02X%02X%02X", int(c.r * 255), int(c.g * 255), int(c.b * 255));
            return std::string(b);
        };
        auto bar = [&](double v, const std::string& label) {
            mj::Value pr = row("progress", label);
            pr.set("v", mj::Value::of(std::clamp(v, 0.0, 1.0) * grow));
            rows.a.push_back(std::move(pr));
        };
        rows.a.push_back(textRow("분석 결과 — " + std::to_string(rs.size()) + "곳 비교 (체크한 곳끼리 점수 매김 · ★ 가장 좋음 · ● 지금 고른 곳)", "accent"));
        // 근거 자료 — 후보지마다 읽은 건물·고객·경쟁 가게·근무 인원
        for (std::size_t i = 0; i < rs.size(); ++i) {
            const auto& c = cands[rs[i]->index];
            rows.a.push_back(textRow(std::string(letterOf(*rs[i]) == g_ui.sel ? "● " : "") + letterOf(*rs[i]) + " 자료: 반경 " + withCommas(c.num("radius", 500)) + " m 건물 " +
                                         withCommas(c.num("buildings")) + "동 · 고객 건물 " + std::to_string(site::activeCustomers(c).size()) + "곳 · 경쟁 가게 " +
                                         (rs[i]->compCount >= 0 ? withCommas(rs[i]->compCount) + "곳" : std::string("-")) + " · 근무 " + withCommas(site::peopleOf(c)) + "명",
                                     colorOf(i).c_str()));
        }
        if (anim < 1.0) {
            static const char* steps[] = {"건물 자료 읽는 중", "표적 고객 세는 중", "경쟁 가게 견주는 중", "고객까지 거리 재는 중", "규모·배치 견주는 중", "점수 매기는 중"};
            const int k = std::min(5, static_cast<int>(anim * 6));
            mj::Value pr = row("progress", std::string("데이터 분석 중 — ") + steps[k] + "…");
            pr.set("v", mj::Value::of(anim));
            rows.a.push_back(std::move(pr));
        }
        const site::Settings& w = g_ui.settings;
        const bool accOn = site::rankInfo(cands).access;
        const double wSum = std::max(1e-9, w.wTarget + w.wComp + w.wNear + w.wScale + (accOn ? w.wAccess : 0.0));
        auto pct = [&](double x) { return std::to_string(static_cast<int>(std::round(x / wSum * 100))) + "%"; };
        // 한 요인 — 제목 줄 + 후보지마다 막대(raw 값 ÷ 가장 큰 값) · 글 = 값 · 요인 점수
        auto factor = [&](const std::string& title, auto valueOf, bool higherBetter, auto textOf, auto subOf) {
            std::vector<double> v;
            double mx = 0;
            bool any = false;
            for (const auto* r : rs) { v.push_back(valueOf(*r)); if (!std::isnan(v.back())) { any = true; mx = std::max(mx, v.back()); } }
            if (!any) return;
            double best = higherBetter ? -1e300 : 1e300;
            for (double x : v) if (!std::isnan(x)) best = higherBetter ? std::max(best, x) : std::min(best, x);
            int nBest = 0;
            for (double x : v) nBest += !std::isnan(x) && std::abs(x - best) < 1e-9;
            rows.a.push_back(textRow(title + (higherBetter ? " — 많을수록 좋음" : " — 적을수록 좋음")));
            for (std::size_t i = 0; i < rs.size(); ++i) {
                const bool star = !std::isnan(v[i]) && nBest < static_cast<int>(rs.size()) && std::abs(v[i] - best) < 1e-9;
                const double sub = subOf(*rs[i]);
                bar(std::isnan(v[i]) || mx <= 0 ? 0.0 : v[i] / mx,
                    letterOf(*rs[i]) + "  " + (std::isnan(v[i]) ? std::string("자료 없음") : textOf(*rs[i], v[i])) +
                        (std::isnan(sub) ? std::string() : "  ·  요인 " + std::to_string(static_cast<int>(std::round(sub * 100))) + "점") + (star ? "  ★" : ""));
            }
        };
        const double nan = std::nan("");
        auto none = [&](const site::Ranked&) { return nan; };
        // 종합 점수
        rows.a.push_back(textRow("종합 점수 (표적 " + pct(w.wTarget) + " · 경쟁 " + pct(w.wComp) + " · 가까움 " + pct(w.wNear) + " · 규모 " + pct(w.wScale) +
                                 (accOn ? " · 교통 " + pct(w.wAccess) : std::string()) + ")", "accent"));
        for (std::size_t i = 0; i < rs.size(); ++i)
            bar(rs[i]->score / 100.0, std::to_string(i + 1) + "위  " + letterOf(*rs[i]) + "  " + withCommas(rs[i]->score) + "점" + (i == 0 ? "  ★" : ""));
        // 결론 — 1위가 2위보다 나은 점(배수)
        if (anim >= 1.0 && rs.size() >= 2) {
            const auto& a = *rs[0];
            const auto& b = *rs[1];
            std::vector<std::string> why;
            char t[64];
            if (a.targetPeople > 0 && b.targetPeople > 0 && a.targetPeople > b.targetPeople * 1.1) { std::snprintf(t, sizeof t, "표적 고객 %.1f배", a.targetPeople / b.targetPeople); why.push_back(t); }
            if (a.compCount >= 0 && b.compCount >= 0 && a.compPer > 0 && b.compPer > a.compPer * 1.1) { std::snprintf(t, sizeof t, "경쟁 1/%.1f", b.compPer / a.compPer); why.push_back(t); }
            if (a.walk > 0 && b.walk > a.walk * 1.1) why.push_back("걸어서 " + std::to_string(static_cast<int>(a.walk + 0.5)) + "분 vs " + std::to_string(static_cast<int>(b.walk + 0.5)) + "분");
            if (a.hall > b.hall && b.hall >= 0) why.push_back("기구 " + std::to_string(a.hall) + "대 vs " + std::to_string(b.hall) + "대");
            if (accOn && a.access >= 0 && b.access >= 0 && a.access > b.access + 0.05)
                why.push_back("교통 " + std::to_string(static_cast<int>(std::round(a.access * 100))) + "점 vs " + std::to_string(static_cast<int>(std::round(b.access * 100))) + "점");
            std::string s = "결론 → " + letterOf(a) + " 를 권합니다 (" + withCommas(a.score) + "점 vs " + withCommas(b.score) + "점";
            for (const auto& x : why) s += " · " + x;
            rows.a.push_back(textRow(s + ")", "ok"));
            for (std::size_t i = 1; i < rs.size(); ++i) {   // 진 곳이 더 나은 요인
                const auto& r = *rs[i];
                std::vector<std::string> plus;
                if (r.targetPeople > a.targetPeople) plus.push_back("표적 고객");
                if (r.compCount >= 0 && a.compCount >= 0 && r.compPer < a.compPer) plus.push_back("경쟁");
                if (r.walk > 0 && a.walk > 0 && r.walk < a.walk) plus.push_back("가까움");
                if (r.hall > a.hall) plus.push_back("규모");
                if (accOn && r.access >= 0 && r.access > a.access + 0.05) plus.push_back("교통");
                if (!plus.empty()) {
                    std::string q;
                    for (const auto& x : plus) q += (q.empty() ? "" : "·") + x;
                    rows.a.push_back(textRow("   " + letterOf(r) + " 가 나은 점: " + q, "muted"));
                }
            }
        }
        factor("표적 고객(" + pct(w.wTarget) + ")", [](const site::Ranked& r) { return r.targetPeople; }, true,
               [](const site::Ranked&, double x) { return withCommas(x) + "명"; }, [](const site::Ranked& r) { return r.target; });
        factor("경쟁 — 표적 1천 명당 가게(" + pct(w.wComp) + ")", [&](const site::Ranked& r) { return r.compCount >= 0 ? r.compPer : nan; }, false,
               [](const site::Ranked& r, double x) {
                   char b[32];
                   std::snprintf(b, sizeof b, "%.1f곳", x);
                   return std::string(b) + " (반경 안 " + withCommas(r.compCount) + "곳)";
               },
               [&](const site::Ranked& r) { return r.compCount >= 0 ? r.comp : nan; });
        factor("고객까지 걸어서(" + pct(w.wNear) + ")", [&](const site::Ranked& r) { return r.walk > 0 ? r.walk : nan; }, false,
               [](const site::Ranked& r, double x) { return std::to_string(static_cast<int>(x + 0.5)) + "분 (평균 " + withCommas(r.avgDist) + " m)"; },
               [](const site::Ranked& r) { return r.near; });
        factor("들어가는 기구 — 규모(" + pct(w.wScale) + ")", [&](const site::Ranked& r) { return r.hall >= 0 ? static_cast<double>(r.hall) : nan; }, true,
               [&](const site::Ranked& r, double x) {
                   const mj::Value* st = cands[r.index].get("store");
                   const mj::Value* h = st ? st->get("hall") : nullptr;
                   return (h ? h->str("name") + " " : std::string()) + withCommas(x) + "대";
               },
               [](const site::Ranked& r) { return r.scale; });
        // 교통 — 종합(요인 점수) + 버스·역 · 주차 · 언덕 따로(12/15 사용자 "교통(가기 쉬운지, 주차가 되는지 등)")
        auto accOf = [&](const site::Ranked& r) { return cands[r.index].get("access"); };
        factor("교통 — 버스·전철·주차·언덕(" + (accOn ? pct(w.wAccess) : std::string("점수에 안 넣음 — 못 잰 후보지 있음")) + ")",
               [&](const site::Ranked& r) { return r.access >= 0 ? r.access * 100 : nan; }, true,
               [&](const site::Ranked& r, double x) { return std::to_string(static_cast<int>(std::round(x))) + "점 (" + site::access::summary(*accOf(r)) + ")"; },
               [&](const site::Ranked& r) { return r.access >= 0 ? r.access : nan; });
        factor("   버스 정류장(" + withCommas(site::access::kBusR) + " m 안)", [&](const site::Ranked& r) {
                   const mj::Value* a = accOf(r);
                   return a && a->get("transit") ? a->get("transit")->num("bus") : nan;
               }, true,
               [&](const site::Ranked& r, double x) {
                   const mj::Value* t = accOf(r)->get("transit");
                   const double rl = t->num("rail", -1);
                   return withCommas(x) + "곳" + (rl >= 0 ? " · " + (t->str("railName").empty() ? std::string("역") : t->str("railName")) + " " + kmText(rl) : std::string(" · 역 멂"));
               },
               [&](const site::Ranked& r) { const mj::Value* a = accOf(r); const double v = a ? site::access::transitScore(*a) : -1; return v >= 0 ? v : nan; });
        factor("   주차(" + withCommas(site::access::kParkR) + " m 안 어림 면수)", [&](const site::Ranked& r) {
                   const mj::Value* a = accOf(r);
                   return a && a->get("parking") ? a->get("parking")->num("spaces") : nan;
               }, true,
               [&](const site::Ranked& r, double x) {
                   const mj::Value* p = accOf(r)->get("parking");
                   return "약 " + withCommas(x) + "면 (공영·민영 " + withCommas(p->num("public")) + " · 지도 주차장 " + withCommas(p->num("lots")) + " · 주차 건물 " +
                          withCommas(p->num("garages")) + (p->str("nearestName").empty() ? std::string() : " · 가까운 곳 " + p->str("nearestName") + " " + kmText(p->num("nearest"))) + ")";
               },
               [&](const site::Ranked& r) { const mj::Value* a = accOf(r); const double v = a ? site::access::parkingScore(*a) : -1; return v >= 0 ? v : nan; });
        factor("   언덕 — 오르막 때문에 더 걷는 셈", [&](const site::Ranked& r) {
                   const mj::Value* a = accOf(r);
                   return a && a->get("hill") ? site::access::hillExtraWalk(*a) : nan;
               }, false,
               [&](const site::Ranked& r, double x) {
                   const mj::Value* h = accOf(r)->get("hill");
                   char b[96];
                   std::snprintf(b, sizeof b, "%.0f m (둘레보다 %+.0f m · 경사 %.0f%%)", x, h->num("climb"), h->num("slope"));
                   return std::string(b);
               },
               [&](const site::Ranked& r) { const mj::Value* a = accOf(r); const double v = a ? site::access::hillScore(*a) : -1; return v >= 0 ? v : nan; });
        factor("쓸 수 있는 넓이", [&](const site::Ranked& r) {
                   const mj::Value* st = cands[r.index].get("store");
                   return st && st->num("area") > 0 ? st->num("area") : nan;
               }, true, [](const site::Ranked&, double x) { return withCommas(x) + " m²"; }, none);
        factor("근무 인원(반경 안 업무시설)", [&](const site::Ranked& r) { return static_cast<double>(site::peopleOf(cands[r.index])); }, true,
               [](const site::Ranked&, double x) { return withCommas(x) + "명"; }, none);
        // 층 · 대기업은 좋고 나쁨이 없어 ★ 없이
        std::string fl = "층  ", corp = "대기업  ";
        bool anyCorp = false;
        for (std::size_t i = 0; i < rs.size(); ++i) {
            const auto& c = cands[rs[i]->index];
            const std::string L = c.str("letter");
            const std::string ft = site::floorTextOf(c);
            fl += (i ? " · " : "") + L + " " + (ft.empty() ? std::string("-") : ft) + (c.get("virtual") ? "(가상 상자)" : "");
            std::string g;
            for (const auto& b : c.arr("bigCorps")) g += (g.empty() ? "" : "·") + b.str("group");
            anyCorp |= !g.empty();
            corp += (i ? " · " : "") + L + " " + (g.empty() ? std::string("없음") : g);
        }
        rows.a.push_back(textRow(fl, "muted"));
        if (anyCorp) rows.a.push_back(textRow(corp, "muted"));
    }

    // ⑤ 고른 후보지 — 인테리어를 이 후보지만 내 취향대로(목록 파일 custom). 슬라이더는 놓을 때 저장하고 그 후보지만 다시 배치
    // editTab = 인테리어 편집 탭(값·분위기·가구 손질 전부) · 아니면 상권 탭(요약 + [인테리어 편집] + 보기 옵션)
    void addInteriorControls(mj::Value& rows, const mj::Value& c, bool editTab = false) {
        auto add = [&](mj::Value v) { rows.a.push_back(std::move(v)); };
        const site::InteriorProgram base = panelProgram();
        const mj::Value* cu = c.get("custom");
        const site::InteriorProgram eff = withCustom(base, cu);
        if (!editTab) {
            const int fl = std::max(1, static_cast<int>(c.num("floor", 1)));
            std::string t = "인테리어 — ";
            if (base.hasHall) {
                char cl[32];
                std::snprintf(cl, sizeof cl, "%.1f", eff.hallClear);
                t += "홀 " + base.hallUnit.name + " " + (eff.hallWant > 0 ? std::to_string(static_cast<int>(eff.hallWant)) + "대" : std::string("들어가는 만큼")) +
                     " · 띄움 " + cl + " m";
            }
            for (std::size_t i = 0; i < eff.rooms.size(); ++i) t += " · " + eff.rooms[i].label + " " + std::to_string(eff.rooms[i].count);
            if (const mj::Value* o = cu ? cu->get("orient") : nullptr; o && o->kind == mj::Value::Object && !o->o.empty()) t += " · 방향 고침";
            if (cu) {
                const site::Pins pins = pinsOf(*cu, fl);
                if (!pins.empty()) t += " · " + std::to_string(fl) + "층 손질 " + std::to_string(pins.size()) + "개";
            }
            add(textRow(t, "muted"));
            {
                mj::Value ck = tipped(row("check", "그 공간만 보기", "solo"), "이 후보지 배치만 남기고 나머지는 숨김");
                ck.set("v", mj::Value::flag(g_ui.solo));
                add(std::move(ck));
            }
            {
                mj::Value ck = tipped(row("check", "위층 잘라 보기", "cut"), "이 층 천장 위를 잘라 안을 봄 — 건물·이웃은 그대로");
                ck.set("v", mj::Value::flag(g_ui.cut));
                add(std::move(ck));
            }
            return;
        }
        auto live = [&](const std::string& id, double v) {
            const auto f = g_ui.ciLive.find(id);
            return f == g_ui.ciLive.end() ? v : f->second;
        };
        auto slider = [&](const std::string& id, const std::string& label, double v, double lo, double hi, double dec, const std::string& tip = {}) {
            mj::Value sl = row("slider", label, id.c_str());
            if (!tip.empty()) sl.set("tip", mj::Value::of(tip));
            sl.set("v", mj::Value::of(live(id, v)));
            sl.set("min", mj::Value::of(lo));
            sl.set("max", mj::Value::of(hi));
            sl.set("dec", mj::Value::of(dec));
            add(std::move(sl));
        };
        add(textRow("개수·띄움 — 이 후보지만 내 취향대로 (놓으면 다시 배치 · 경쟁 가게는 그대로)", "accent"));
        if (!base.hasHall && base.rooms.empty())
            add(textRow("가게 글에서 알아들은 홀·방이 없습니다 — ④ 에서 가게 글을 고치세요", "muted"));
        if (base.hasHall) {
            slider("ci:hallWant", "홀 " + base.hallUnit.name + " 수", eff.hallWant, 0, 40, 0, "0 = 들어가는 만큼 · 놓으면 다시 배치");
            slider("ci:hallClear", "가구 사이 띄움 m", eff.hallClear, 0.4, 2.0, 1);
        }
        for (std::size_t i = 0; i < base.rooms.size() && i < eff.rooms.size(); ++i)
            slider("ci:room:" + base.rooms[i].label, base.rooms[i].label + " 수", eff.rooms[i].count, 0, 6, 0);
        if (!eff.rooms.empty()) {   // 방 크기 — 칸막이를 끌어도 여기로
            double rowD = 0;
            for (const auto& r : eff.rooms) rowD = std::max(rowD, r.d);
            slider("ci:roomD", "방 깊이 m", rowD, 1.8, 6.0, 1, "편집 탭에서 앞 칸막이를 끌어도 됨");
            for (const auto& r : eff.rooms) slider("ci:roomW:" + r.label, r.label + " 폭 m", r.w, 1.2, 8.0, 1, "편집 탭에서 옆 칸막이를 끌어도 됨");
        }
        {
            mj::Value ck = row("check", "라운지(대기 소파)", "ci:lounge");
            ck.set("v", mj::Value::flag(eff.lounge));
            add(std::move(ck));
        }
        add(textRow("분위기 — 바닥·벽 색"));
        {
            mj::Value ch = row("choice", {}, "ci:theme");
            mj::Value opts = mj::Value::array();
            for (const auto& [val, name] : site::themeOptions()) {
                mj::Value o = mj::Value::array();
                o.a = {mj::Value::of(val), mj::Value::of(name)};
                opts.a.push_back(std::move(o));
            }
            ch.set("opts", std::move(opts));
            ch.set("sel", mj::Value::of(eff.theme));
            add(std::move(ch));
        }
        {   // 손으로 고친 가구
            const int fl = std::max(1, static_cast<int>(c.num("floor", 1)));
            const site::Pins pins = cu ? pinsOf(*cu, fl) : site::Pins{};
            add(textRow("가구 손질 — 끌어 옮기면 10 cm 격자·벽 붙임·겹치면 비킴으로 맞춰 그 자리에 고정 · 우클릭 = 90° 돌리기·벽에 붙이기·복제·빼기·원래 자리로", "muted"));
            if (!pins.empty()) {
                int moved = 0, removed = 0, extra = 0;
                for (const auto& [k, p] : pins) (p.removed ? removed : p.extra ? extra : moved) += 1;
                std::string t = std::to_string(fl) + "층 고정 " + std::to_string(moved) + "개";
                if (extra) t += " · 복제 " + std::to_string(extra) + "개";
                if (removed) t += " · 뺀 것 " + std::to_string(removed) + "개";
                add(textRow(t + " — 값을 바꿔 다시 배치해도 남습니다"));
                add(tipped(buttonRow("ci:unpin", "고정 모두 풀기", !g_busy), "손으로 옮긴 가구를 풀어 가게 글 자리로 다시 배치"));
            }
        }
        add(buttonRow("ci:reset", "가게 글대로 되돌리기", cu != nullptr && !g_busy));
    }

    // 후보지 custom 고치기 — fn 이 비운(null·빈 객체) custom 은 지운다
    bool editCustom(const std::string& letter, const std::function<void(mj::Value&)>& fn) {
        std::vector<mj::Value> reg;
        std::size_t at = 0;
        if (!findCandidate(letter, reg, at)) { print("[인테리어] " + letter + " 가 목록에 없습니다"); return false; }
        mj::Value cu = reg[at].get("custom") ? *reg[at].get("custom") : mj::Value::object();
        if (cu.kind != mj::Value::Object) cu = mj::Value::object();
        fn(cu);
        if (cu.kind != mj::Value::Object || cu.o.empty()) reg[at].erase("custom");
        else reg[at].set("custom", std::move(cu));
        std::string e;
        if (!site::saveCandidates(reg, &e)) { print("[인테리어] " + e); return false; }
        return true;
    }

    // ── 가구 손질(고정) ────────────────────────────────────────────────────
    // 본 화면(기즈모·move·rotate)이나 미니뷰에서 가구를 옮기거나 돌리면: 엔진은 객체 변환(T·R)만 바꾼다(꼭짓점은 만든 자리 그대로).
    // 명령이 끝날 때·선택이 바뀔 때 변환을 딱지의 마지막 값("m", 없으면 단위)과 비교해 옮긴 가구를 찾고,
    // 지역 좌표로 되읽어 10 cm 격자·사용 영역 안·벽 붙이기(0.3 m)·겹치면 비키기로 맞춘 자리에 다시 놓은 뒤
    // 후보지 custom "pins" 에 남긴다 — 값(개수·띄움·분위기)을 바꿔 다시 배치해도 그 자리(site::applyPins).
    // 돌리기는 90° 단위(상자 배치라). 우클릭 메뉴: 90° 돌리기 · 벽에 붙이기 · 복제 · 빼기 · 원래 자리로.
    struct FurnItem {
        uint32_t id = 0;
        mj::Value tag;
        site::PlanBox box;    // 지금 자리(지역 m)
        CAD_GeVec3 c0{};      // 만들 때 가운데(장면 mm)
        CAD_GeMatrix m{}, last{};
        int quarter = 0;      // 만들 때보다 90° 몇 번 돌았나
        bool moved = false;
    };
    struct FurnGroup {
        std::string a1;
        int floor = 0;
        double f[6] = {0, 0, 1000, 0, 0, 1000};   // 장면 = (f0,f1) + u·(f2,f3) + v·(f4,f5)
        site::FloorPlan fp;                        // u0..v1 = 사용 영역, boxes = 벽 + 가구(지금 자리)
        std::vector<FurnItem> furn;                // fp.boxes 의 가구와 같은 차례(key 로 짝)
    };
    constexpr double kFurnGap = 0.1;
    constexpr double kPi = 3.14159265358979323846;   // 놓은 가구와 다른 가구 사이 최소(m) — 벽은 0

    CAD_GeMatrix identityM() { CAD_GeMatrix m{}; m.m[0] = m.m[5] = m.m[10] = m.m[15] = 1.0; return m; }
    CAD_GeVec3 apply(const CAD_GeMatrix& m, CAD_GeVec3 p) {
        return {m.m[0] * p.x + m.m[4] * p.y + m.m[8] * p.z + m.m[12], m.m[1] * p.x + m.m[5] * p.y + m.m[9] * p.z + m.m[13],
                m.m[2] * p.x + m.m[6] * p.y + m.m[10] * p.z + m.m[14]};
    }
    std::pair<double, double> toLocal(const FurnGroup& g, double x, double y) {
        const double a = g.f[2], b = g.f[4], c = g.f[3], d = g.f[5], det = a * d - b * c;
        const double dx = x - g.f[0], dy = y - g.f[1];
        if (std::fabs(det) < 1e-12) return {0, 0};
        return {(d * dx - b * dy) / det, (-c * dx + a * dy) / det};
    }
    CAD_GeVec3 toScene(const FurnGroup& g, double u, double v, double z) { return {g.f[0] + u * g.f[2] + v * g.f[4], g.f[1] + u * g.f[3] + v * g.f[5], z}; }

    // 이 탭에 놓인 그 건물·층 배치 → 가구 손질 모음. 바닥판(frame)이 없는 옛 배치면 false
    bool loadFurnGroup(const std::string& a1, int floor, const std::vector<uint32_t>& ids, FurnGroup& g) {
        g = FurnGroup{};
        g.a1 = a1;
        g.floor = floor;
        bool framed = false;
        std::string data;
        std::vector<std::pair<uint32_t, mj::Value>> mine;   // 바닥판(좌표 짝)을 먼저 읽어야 가구 자리를 지역 좌표로 바꾼다 — id 차례는 믿지 않는다
        for (uint32_t id : ids) {
            mj::Value t;
            if (!tagOf(id, "interior", data) || !mj::parse(data, t) || t.str("a1") != a1 || static_cast<int>(t.num("floor")) != floor) continue;
            if (t.get("program")) {
                const auto& fr = t.arr("frame");
                const auto& us = t.arr("usable");
                if (fr.size() < 6 || us.size() < 4) continue;
                for (int k = 0; k < 6; ++k) g.f[k] = fr[k].n;
                g.fp.u0 = us[0].n; g.fp.v0 = us[1].n; g.fp.u1 = us[2].n; g.fp.v1 = us[3].n;
                framed = true;
                continue;
            }
            mine.emplace_back(id, std::move(t));
        }
        if (!framed) return false;
        for (auto& [id, t] : mine) {
            const std::string cat = t.str("cat");
            const auto& bx = t.arr("box");
            if (bx.size() < 5 || (cat != "wall" && cat != "furn" && cat != "floor")) continue;
            site::PlanBox b;
            b.cat = cat;
            b.u = bx[0].n; b.v = bx[1].n; b.w = bx[2].n; b.d = bx[3].n; b.h = bx[4].n;
            b.key = t.str("key");
            if (b.key.empty()) {
                b.label = t.str("label");
                if (cat == "furn") b.label = "입구(가정)";   // 열쇠 없는 가구 = 입구 표시(장애물 아님)
                g.fp.boxes.push_back(b);
                continue;
            }
            const auto& c0 = t.arr("c0");
            if (c0.size() < 3) continue;
            FurnItem it;
            it.id = id;
            it.c0 = {c0[0].n, c0[1].n, c0[2].n};
            it.last = identityM();
            const auto& lm = t.arr("m");
            if (lm.size() == 16) for (int k = 0; k < 16; ++k) it.last.m[k] = lm[k].n;
            if (CAD_GetTransform(id, &it.m) != CAD_OK) it.m = it.last;
            for (int k = 0; k < 16; ++k) {
                const double tol = (k >= 12 && k <= 14) ? 0.5 : 1e-6;   // 이동 0.5 mm · 회전 성분
                if (std::fabs(it.m.m[k] - it.last.m[k]) > tol) { it.moved = true; break; }
            }
            const double th = std::atan2(it.m.m[1], it.m.m[0]);
            it.quarter = static_cast<int>(((std::lround(th / (kPi / 2)) % 4) + 4) % 4);
            const CAD_GeVec3 c = apply(it.m, it.c0);
            const auto uv = toLocal(g, c.x, c.y);
            b.label = b.key.substr(0, b.key.find_first_of("#+"));
            b.u = uv.first; b.v = uv.second;
            if (it.quarter % 2) std::swap(b.w, b.d);
            b.pinned = t.get("pinned") != nullptr;
            it.box = b;
            it.tag = std::move(t);
            g.furn.push_back(std::move(it));
        }
        for (const auto& it : g.furn) g.fp.boxes.push_back(it.box);
        return true;
    }
    site::PlanBox* boxOf(FurnGroup& g, const std::string& key) {
        for (auto& b : g.fp.boxes) if (b.key == key) return &b;
        return nullptr;
    }

    // 가구 하나를 지역 자리 b(돌림 quarter)에 놓는다 — 변환만 바꾸고 딱지의 마지막 변환·이름을 고친다
    void placeFurn(FurnGroup& g, FurnItem& it, const site::PlanBox& b, int quarter) {
        const double a = quarter * kPi / 2, c = std::cos(a), s = std::sin(a);
        CAD_GeMatrix m = identityM();
        m.m[0] = c; m.m[1] = s; m.m[4] = -s; m.m[5] = c;
        const CAD_GeVec3 to = toScene(g, b.u, b.v, it.c0.z);
        m.m[12] = to.x - (c * it.c0.x - s * it.c0.y);
        m.m[13] = to.y - (s * it.c0.x + c * it.c0.y);
        m.m[14] = 0;
        if (CAD_SetTransform(it.id, m) != CAD_OK) { print("[가구] 자리를 못 바꿨습니다: " + lastError()); return; }
        it.m = it.last = m;
        it.quarter = quarter;
        it.box = b;
        mj::Value lm = mj::Value::array();
        for (double x : m.m) lm.a.push_back(mj::Value::of(x));
        it.tag.set("m", std::move(lm));
        it.tag.set("pinned", mj::Value::flag(true));
        CAD_SetPluginTag(it.id, kOwner, "interior", mj::dump(it.tag).c_str());
        CAD_SetObjectName(it.id, (b.key + " · 고정").c_str());
        if (site::PlanBox* fb = boxOf(g, b.key)) { *fb = b; fb->pinned = true; }
    }

    std::string letterOfA1(const std::string& a1) {
        std::vector<mj::Value> reg;
        std::string e;
        if (site::loadCandidates(reg, &e))
            for (const auto& c : reg) if (c.str("a1") == a1) return c.str("letter");
        return {};
    }
    // 그 후보지·층 pins 를 고쳐 저장
    bool editPins(const std::string& a1, int floor, const std::function<void(site::Pins&)>& fn) {
        const std::string L = letterOfA1(a1);
        if (L.empty()) { print("[가구] 후보지 목록에 없는 건물이라 고정을 남길 수 없습니다"); return false; }
        const bool ok = editCustom(L, [&](mj::Value& cu) {
            site::Pins pins = pinsOf(cu, floor);
            fn(pins);
            mj::Value all = cu.get("pins") && cu.get("pins")->kind == mj::Value::Object ? *cu.get("pins") : mj::Value::object();
            if (pins.empty()) all.erase(std::to_string(floor));
            else all.set(std::to_string(floor), site::pinsToJson(pins));
            if (all.o.empty()) cu.erase("pins");
            else cu.set("pins", std::move(all));
        });
        // 이 탭 배치는 이미 그 자리 — 지문(cv)만 새로 해서 탭을 오갈 때 이 탭은 다시 배치하지 않게(다른 탭은 낡은 지문이라 다시 배치)
        uint32_t plate = 0;
        std::string data;
        mj::Value t;
        if (ok && (interiorIdsOf(a1, floor, allObjectIds(), &plate), plate) && tagOf(plate, "interior", data) && mj::parse(data, t) && !t.str("cv").empty()) {
            t.set("cv", mj::Value::of(layoutPrint(a1, {})));
            CAD_SetPluginTag(plate, kOwner, "interior", mj::dump(t).c_str());
        }
        return ok;
    }
    void pinOf(site::Pins& pins, const site::PlanBox& b) {
        site::Pin& p = pins[b.key];
        p.u = b.u; p.v = b.v; p.w = b.w; p.d = b.d;
        p.removed = false;
    }
    std::string meters(double m) { char t[32]; std::snprintf(t, sizeof t, "%.1f m", m); return t; }

    // 칸막이를 끌었으면 — 옮긴 거리(벽에 수직)만큼 방 크기를 바꿔 custom 에 남기고 다시 배치. 방을 못 찾으면 false(되돌림)
    void relayoutA1(const std::string& a1);
    bool roomWallMoved(const mj::Value& t, const CAD_GeMatrix& m, const std::vector<uint32_t>& ids) {
        const std::string a1 = t.str("a1");
        const int floor = static_cast<int>(t.num("floor"));
        const auto& bx = t.arr("box");
        FurnGroup g;
        if (bx.size() < 5 || !loadFurnGroup(a1, floor, ids, g)) return false;
        const double wu = bx[0].n, wv = bx[1].n, ww = bx[2].n, wd = bx[3].n;
        const auto p0 = toLocal(g, g.f[0], g.f[1]), p1 = toLocal(g, g.f[0] + m.m[12], g.f[1] + m.m[13]);
        const double du = p1.first - p0.first, dv = p1.second - p0.second;
        const bool normalV = ww >= wd;   // 긴 변이 u 면 수직은 v
        const double s = normalV ? dv : du;
        if (std::fabs(s) < 0.05) return false;
        const site::PlanBox* room = nullptr;
        for (const auto& b : g.fp.boxes)
            if (b.cat == "floor" && !b.label.empty() && b.label != "사용 가능 영역" && std::fabs(wu - b.u) < b.w / 2 && std::fabs(wv - b.v) < b.d / 2) { room = &b; break; }
        if (!room) return false;
        const double toRoom = normalV ? room->v - wv : room->u - wu;
        const double delta = -s * (toRoom > 0 ? 1.0 : -1.0);   // 방 가운데 쪽으로 밀면 작아진다
        // 방 폭은 기준 배치의 u — 입구가 긴 변(2·3)이면 실제 v
        const mj::Value cu0 = customOfA1(a1);
        const mj::Value* o = cu0.kind == mj::Value::Object ? cu0.get("orient") : nullptr;
        const bool quarter = o && o->num("entry", -1) >= 2;
        const bool widthAxisV = quarter;
        const bool isWidth = normalV == widthAxisV;
        const double now = normalV ? room->d : room->w;
        const double want = std::round((now + delta) * 10.0) / 10.0;
        const std::string L = letterOfA1(a1);
        if (L.empty()) return false;
        const std::string label = room->label;
        const bool ok = editCustom(L, [&](mj::Value& cu) {
            if (isWidth) {
                mj::Value ws = cu.get("roomW") && cu.get("roomW")->kind == mj::Value::Object ? *cu.get("roomW") : mj::Value::object();
                ws.set(label, mj::Value::of(std::clamp(want, 1.2, 10.0)));
                cu.set("roomW", std::move(ws));
            } else cu.set("roomD", mj::Value::of(std::clamp(want, 1.8, 8.0)));
        });
        if (!ok) return false;
        char msg[200];
        std::snprintf(msg, sizeof msg, "[인테리어] %s %.1f → %.1f m — 칸막이를 끈 만큼 방 크기를 바꿔 다시 배치합니다",
                      (isWidth ? label + " 폭" : std::string("방 깊이")).c_str(), now, std::clamp(want, isWidth ? 1.2 : 1.8, isWidth ? 10.0 : 8.0));
        print(msg);
        relayoutA1(a1);
        return true;
    }

    // 옮긴 가구 찾기 — 명령 끝·선택 바뀜·미니뷰 놓기 다음 틱에
    bool g_furnQueued = false;
    void checkFurnitureMoves() {
        g_furnQueued = false;
        if (g_busy) return;
        const auto ids = allObjectIds();
        std::set<std::pair<std::string, int>> groups;
        std::string data;
        int fixedBack = 0;
        bool resized = false;
        for (uint32_t id : ids) {
            mj::Value t;
            if (!tagOf(id, "interior", data) || !mj::parse(data, t)) continue;
            if (data.find("\"key\"") != std::string::npos) groups.insert({t.str("a1"), static_cast<int>(t.num("floor"))});
            else if (t.str("cat") == "wall" || t.str("cat") == "floor" || t.get("program") || t.get("frame")) {
                // 벽·바닥·바닥판은 제자리 — 본 화면에서 끌어 옮겼으면(변환이 단위가 아니면) 되돌린다(만든 꼭짓점이 곧 자리).
                // 방 칸막이는 옮긴 거리만큼 방 크기를 바꿔 다시 배치(앞벽 = 방 줄 깊이 · 옆벽 = 그 방 이름의 폭)
                CAD_GeMatrix m{};
                if (CAD_GetTransform(id, &m) != CAD_OK) continue;
                bool ident = true;
                for (int k = 0; k < 16 && ident; ++k) ident = std::fabs(m.m[k] - ((k % 5) == 0 ? 1.0 : 0.0)) < 1e-6;
                if (ident) continue;
                if (!resized && t.str("cat") == "wall" && t.str("label") == "칸막이" && roomWallMoved(t, m, ids)) { resized = true; continue; }
                if (CAD_SetTransform(id, identityM()) == CAD_OK) ++fixedBack;
            }
        }
        if (resized) return;   // 다시 배치하는 중 — 가구는 다시 놓인 뒤에
        if (fixedBack) print("[인테리어] 바닥·벽은 제자리에 둡니다 — 가구를 끌어 옮기세요(방 크기는 칸막이를 끌어서)");
        for (const auto& [a1, floor] : groups) {
            FurnGroup g;
            if (!loadFurnGroup(a1, floor, ids, g)) continue;
            std::vector<std::string> said;
            bool any = false;
            for (auto& it : g.furn) {
                if (!it.moved) continue;
                site::PlanBox b = it.box;
                const double u = b.u, v = b.v;
                const site::SnapResult r = site::snapPlace(g.fp, b, kFurnGap);
                if (std::getenv("LOTCAD_SITE_FURN_DEBUG")) {
                    char d[400];
                    std::snprintf(d, sizeof d, "[가구 디버그] %s 놓은 자리 u=%.3f v=%.3f → 맞춤 u=%.3f v=%.3f w=%.2f d=%.2f q=%d · 영역 %.2f..%.2f × %.2f..%.2f · frame %.1f %.1f %.1f %.1f %.1f %.1f · M t=%.0f,%.0f",
                                  b.key.c_str(), u, v, b.u, b.v, b.w, b.d, it.quarter, g.fp.u0, g.fp.u1, g.fp.v0, g.fp.v1, g.f[0], g.f[1], g.f[2], g.f[3], g.f[4], g.f[5], it.m.m[12], it.m.m[13]);
                    print(d);
                }
                placeFurn(g, it, b, it.quarter);
                std::string m = b.key + " 고정";
                if (r.wall) m += " · 벽에 붙임";
                if (r.shifted) m += " · 겹쳐서 " + meters(std::hypot(b.u - u, b.v - v)) + " 비킴";
                if (!r.ok) m += " · 둘레 4 m 안에 빈 곳이 없어 겹친 채 둠";
                said.push_back(m);
                any = true;
            }
            if (!any) continue;
            editPins(a1, floor, [&](site::Pins& pins) { for (const auto& it : g.furn) if (it.moved) pinOf(pins, it.box); });
            std::string s = "[가구] ";
            for (std::size_t i = 0; i < said.size() && i < 4; ++i) s += (i ? " / " : "") + said[i];
            if (said.size() > 4) s += " 외 " + std::to_string(said.size() - 4) + "개";
            print(s + " — 10 cm 격자에 맞춤 · 값을 바꿔 다시 배치해도 이 자리(우클릭 → 원래 자리로)");
        }
    }
    void queueFurnitureCheck() {
        if (g_furnQueued) return;
        g_furnQueued = true;
        CAD_Post([](void*) { checkFurnitureMoves(); }, nullptr);
    }

    // 우클릭 메뉴 대상 — 고른 가구 하나
    bool furnTarget(FurnGroup& g, std::size_t& at) {
        const int32_t n = CAD_GetSelection(nullptr, 0);
        std::vector<uint32_t> sel(static_cast<std::size_t>(std::max(0, n)));
        if (n > 0) CAD_GetSelection(sel.data(), static_cast<uint32_t>(n));
        std::string data;
        for (uint32_t id : sel) {
            mj::Value t;
            if (!tagOf(id, "interior", data) || !mj::parse(data, t)) continue;
            if (t.str("key").empty()) { print("[가구] 가구에서만 됩니다 — 바닥·벽·외곽선은 외곽선 고치기로"); return false; }
            if (!loadFurnGroup(t.str("a1"), static_cast<int>(t.num("floor")), allObjectIds(), g)) {
                print("[가구] 옛 배치라 손질할 수 없습니다 — 인테리어 값을 한 번 바꾸거나 다시 배치하세요");
                return false;
            }
            for (at = 0; at < g.furn.size(); ++at) if (g.furn[at].id == id) return true;
        }
        print("[가구] 가구를 하나 고르세요(우클릭 → 메뉴)");
        return false;
    }
    void furnTurnOrPush(bool turn) {
        if (g_busy) { print("[가구] " + busyText()); return; }
        FurnGroup g;
        std::size_t at = 0;
        if (!furnTarget(g, at)) return;
        FurnItem& it = g.furn[at];
        site::PlanBox b = it.box;
        int q = it.quarter;
        if (turn) { std::swap(b.w, b.d); q = (q + 1) % 4; }
        else if (!site::pushToWall(g.fp, b)) { print("[가구] 붙일 벽이 없습니다"); return; }
        const double u = b.u, v = b.v;
        const site::SnapResult r = site::snapPlace(g.fp, b, kFurnGap);
        placeFurn(g, it, b, q);
        editPins(g.a1, g.floor, [&](site::Pins& pins) { pinOf(pins, it.box); });
        print("[가구] " + b.key + (turn ? " 90° 돌림" : " 벽에 붙임") + (r.shifted ? " · 겹쳐서 " + meters(std::hypot(b.u - u, b.v - v)) + " 비킴" : std::string()) +
              (r.ok ? std::string() : " · 빈 곳이 없어 겹친 채 둠") + " — 고정");
    }
    void onFurnTurn(void*) { furnTurnOrPush(true); }
    void onFurnWall(void*) { furnTurnOrPush(false); }

    void relayoutA1(const std::string& a1) {
        const std::string L = letterOfA1(a1);
        if (!L.empty()) startAnalysis(true, L, true);
    }
    void onFurnCopy(void*) {
        if (g_busy) { print("[가구] " + busyText()); return; }
        FurnGroup g;
        std::size_t at = 0;
        if (!furnTarget(g, at)) return;
        const FurnItem& it = g.furn[at];
        site::PlanBox b = it.box;
        const std::string label = b.label;
        site::Pins now = pinsOf(customOfA1(g.a1), g.floor);
        int n = 1;
        while (now.count(label + "+" + std::to_string(n))) ++n;
        b.key = label + "+" + std::to_string(n);
        b.u += b.w + 0.3;   // 옆에 — 막히면 맞추기가 가까운 빈 곳으로
        const site::SnapResult r = site::snapPlace(g.fp, b, kFurnGap);
        if (!r.ok) { print("[가구] " + it.box.key + " 둘레 4 m 안에 복제할 빈 곳이 없습니다"); return; }
        const auto& rgb = it.tag.arr("rgb");
        editPins(g.a1, g.floor, [&](site::Pins& pins) {
            site::Pin& p = pins[b.key];
            p.u = b.u; p.v = b.v; p.w = b.w; p.d = b.d;
            p.extra = true;
            p.label = label;
            p.h = b.h;
            if (rgb.size() >= 3) p.color = {rgb[0].n, rgb[1].n, rgb[2].n};
        });
        print("[가구] " + it.box.key + " 를 복제했습니다 → " + b.key + " — 다시 배치합니다");
        relayoutA1(g.a1);
    }
    void onFurnRemove(void*) {
        if (g_busy) { print("[가구] " + busyText()); return; }
        FurnGroup g;
        std::size_t at = 0;
        if (!furnTarget(g, at)) return;
        const FurnItem it = g.furn[at];
        const bool extra = it.box.key.find('+') != std::string::npos;
        editPins(g.a1, g.floor, [&](site::Pins& pins) {
            if (extra) pins.erase(it.box.key);
            else { site::Pin& p = pins[it.box.key]; p = site::Pin{}; p.removed = true; }
        });
        CAD_DeleteObject(it.id);
        print("[가구] " + it.box.key + " 를 뺐습니다 — 다시 배치해도 빠진 채(우클릭할 게 없으니 되살리기는 패널 → 고정 모두 풀기)");
    }
    void onFurnReset(void*) {
        if (g_busy) { print("[가구] " + busyText()); return; }
        FurnGroup g;
        std::size_t at = 0;
        if (!furnTarget(g, at)) return;
        const std::string key = g.furn[at].box.key;
        editPins(g.a1, g.floor, [&](site::Pins& pins) { pins.erase(key); });
        print("[가구] " + key + (key.find('+') != std::string::npos ? " (복제) 를 지웁니다" : " 고정을 풀었습니다 — 가게 글대로 다시 배치합니다"));
        relayoutA1(g.a1);
    }

    // ── 인테리어 편집 탭 ──────────────────────────────────────────────────
    // 상권 화면(둘레 건물·위층)에서 떼어 그 층만 따로 — 새 탭 "A 1층 인테리어" 에 그 층 외벽(반투명, 층 높이 하나)을 세우고
    // 딱지 "editenv" 로 건물 대신 삼는다(sceneIdsByA1·floorsOf·placeInterior 가 알아본다). 그래서 배치·고정·맞추기·우클릭이 그대로 돌고,
    // 설정(custom)은 후보지 목록에 남아 상권 탭으로 돌아가면 배치 지문(cv)이 달라진 탭을 다시 배치한다.
    // 방향: 입구 벽 누르기(siteentry) · 입구 돌리기 · 방 줄 반대쪽 · 홀 기구 방향 — custom "orient"
    bool editEnvTag(uint32_t id, mj::Value& t) {
        std::string data;
        return tagOf(id, "editenv", data) && mj::parse(data, t);
    }
    // 배치 지문 — 후보지 custom(값·분위기·방향·고정) 그대로. 가게 글을 바꾸면 모든 후보지를 다시 배치하므로 넣지 않는다
    std::string layoutPrint(const std::string& a1, const std::string&) {
        mj::Value cu = customOfA1(a1);
        if (cu.kind == mj::Value::Object) cu.erase("variants");   // 배치안 목록은 배치를 바꾸지 않는다
        return std::to_string(std::hash<std::string>{}(mj::dump(cu)));
    }
    struct EditTab { uint32_t env = 0; std::string a1, letter, from; int floor = 1; };
    std::string g_editDoc;   // 마지막으로 본 문서 열쇠 — 바뀌면 다시 찾는다
    EditTab g_edit;
    bool activeEditTab(EditTab& out) {
        const std::string key = docKey();
        bool ex = false;
        if (key == g_editDoc && (!g_edit.env || (CAD_ObjectExists(g_edit.env, &ex) == CAD_OK && ex))) { out = g_edit; return g_edit.env != 0; }
        g_editDoc = key;
        g_edit = EditTab{};
        mj::Value t;
        for (uint32_t id : allObjectIds()) {
            if (!editEnvTag(id, t)) continue;
            g_edit.env = id;
            g_edit.a1 = t.str("a1");
            g_edit.letter = t.str("letter");
            g_edit.from = t.str("from");
            g_edit.floor = std::max(1, static_cast<int>(t.num("floor", 1)));
            break;
        }
        out = g_edit;
        return g_edit.env != 0;
    }
    int findDocByTitle(const std::string& title) {
        char t[512];
        for (int32_t i = 0; i < CAD_GetDocumentCount(); ++i)
            if (CAD_GetDocumentTitle(i, t, sizeof t) >= 0 && title == t) return i;
        return -1;
    }
    int firstSiteDoc() {   // 인테리어가 아닌 첫 탭
        char t[512];
        for (int32_t i = 0; i < CAD_GetDocumentCount(); ++i)
            if (CAD_GetDocumentTitle(i, t, sizeof t) >= 0 && std::string(t).find("인테리어") == std::string::npos) return i;
        return -1;
    }
    // 편집 탭에서 돌아갈 상권 탭 — 건물 파일 이름이 같은 탭이 여럿이면(A·B 가 같은 시도) 그 건물이 있는 탭.
    // 다른 탭의 객체는 그 탭을 켜야 보여 잠깐씩 켜 본다(g_docProbe 동안 탭 바꿈 알림은 건너뜀)
    bool g_docProbe = false;
    int backDocOf(const EditTab& et) {
        std::vector<int32_t> same;
        char t[512];
        for (int32_t i = 0; i < CAD_GetDocumentCount(); ++i)
            if (!et.from.empty() && CAD_GetDocumentTitle(i, t, sizeof t) >= 0 && et.from == t) same.push_back(i);
        if (same.empty()) return firstSiteDoc();   // 처음 탭이 닫혔으면
        if (same.size() == 1) return same.front();
        int found = same.front();
        const int32_t cur = CAD_GetActiveDocument();
        g_docProbe = true;
        for (int32_t i : same)
            if (CAD_ActivateDocument(i) == CAD_OK && !sceneIdsOfKey(et.a1).empty()) { found = i; break; }
        CAD_ActivateDocument(cur);
        g_docProbe = false;
        return found;
    }
    std::string editTitle(const std::string& L, int floor) { return L + " " + std::to_string(floor) + "층 인테리어"; }

    void makeEditTab(const std::string& L, const std::string& a1, const std::string& label, int floor, int floors, double fh,
                     const std::string& concept, const std::string& from, const site::BuildingShape& shape) {
        const std::string title = editTitle(L, floor);
        int32_t doc = -1;
        if (CAD_NewDocument(title.c_str(), &doc) != CAD_OK) { print("[인테리어] 새 탭을 못 열었습니다: " + lastError()); return; }
        CAD_SetVisualStyle(CAD_STYLE_SHADED_EDGE);   // 가구 윤곽이 또렷하게 — 스타일은 탭마다라 다른 탭은 그대로, 열 때 한 번이라 바꾸면 바꾼 대로
        // 외벽 — 그 층 하나 높이, 안팎 두 겹(어느 쪽에서 봐도 보이게). 원점 = 건물 상자 가운데(1 m 반올림), 장면 mm
        const double ox = std::round(0.5 * (shape.box[0] + shape.box[2])), oy = std::round(0.5 * (shape.box[1] + shape.box[3]));
        std::vector<CAD_GeVec3> pts;
        std::vector<uint32_t> idx;
        for (const auto& ring : shape.rings) {
            for (std::size_t k = 0; k + 1 < ring.size() || (k < ring.size() && ring.size() > 2 && ring.front() != ring.back()); ++k) {
                const auto& a = ring[k];
                const auto& b = ring[(k + 1) % ring.size()];
                if (std::hypot(b.first - a.first, b.second - a.second) < 0.01) continue;
                const uint32_t i0 = static_cast<uint32_t>(pts.size());
                pts.push_back({(a.first - ox) * 1000.0, (a.second - oy) * 1000.0, 0});
                pts.push_back({(b.first - ox) * 1000.0, (b.second - oy) * 1000.0, 0});
                pts.push_back({(b.first - ox) * 1000.0, (b.second - oy) * 1000.0, fh});
                pts.push_back({(a.first - ox) * 1000.0, (a.second - oy) * 1000.0, fh});
                // 안쪽 면은 반대 대각선으로 나눈다 — 같은 대각선이면 삼각형 넷이 한 선에 붙어 셰이딩+엣지에서 벽을 가로지르는 선이 그어진다
                idx.insert(idx.end(), {i0, i0 + 1, i0 + 2, i0, i0 + 2, i0 + 3, i0, i0 + 3, i0 + 1, i0 + 1, i0 + 3, i0 + 2});
            }
        }
        uint32_t env = 0;
        if (pts.size() < 8 || CAD_CreateMesh(pts.data(), static_cast<uint32_t>(pts.size()), idx.data(), static_cast<uint32_t>(idx.size()), nullptr, nullptr, &env) != CAD_OK) {
            print("[인테리어] 외벽을 못 세웠습니다: " + lastError());
            return;
        }
        CAD_SetColor(env, screenColor(0.72, 0.76, 0.82));
        CAD_SetObjectName(env, (title + " 외벽").c_str());
        mj::Value t = mj::Value::object();
        t.set("a1", mj::Value::of(a1));
        t.set("letter", mj::Value::of(L));
        t.set("floor", mj::Value::of(static_cast<double>(floor)));
        t.set("floors", mj::Value::of(static_cast<double>(floors)));
        t.set("floorH", mj::Value::of(fh));
        t.set("from", mj::Value::of(from));
        CAD_SetPluginTag(env, kOwner, "editenv", mj::dump(t).c_str());
        g_editDoc.clear();
        g_editFirstFit = true;
        g_ui.sel = L;
        g_ui.solo = false;
        print("[인테리어] " + title + " — 그 층만 따로 열었습니다. 배치하는 중…");
        startInterior(env, a1, label, floor, floors, concept);
    }

    void openInteriorTab(const std::string& L) {
        if (g_busy) { print("[인테리어] " + busyText()); return; }
        std::vector<mj::Value> reg;
        std::size_t at = 0;
        if (!findCandidate(L, reg, at)) { print("[인테리어] " + L + " 가 목록에 없습니다"); return; }
        const mj::Value& c = reg[at];
        const std::string a1 = c.str("a1"), label = c.str("address");
        const int floor = std::max(1, static_cast<int>(c.num("floor", 1)));
        int floors = static_cast<int>(c.num("floors"));
        std::string concept = g_ui.settings.concept;
        if (const mj::Value* st = c.get("store")) concept = st->str("concept", concept);
        const std::string title = editTitle(L, floor);
        if (const int d = findDocByTitle(title); d >= 0) {
            CAD_ActivateDocument(d);
            g_ui.sel = L;
            g_editDoc.clear();
            print("[인테리어] " + title + " 탭으로");
            refreshPanel();
            return;
        }
        // 층 높이 — 지금 탭에 그 건물이 있으면 그 높이로, 없으면 3.5 m
        double fh = kDefaultFloorMm;
        if (const auto ids = sceneIdsOfKey(a1); !ids.empty()) {
            CAD_GeVec3 mn{}, mx{};
            const int fl = floors > 0 ? floors : floorsOf(ids.front());
            if (CAD_EntityGetExtents(ids.front(), &mn, &mx) == CAD_OK && mx.z - mn.z > 1000.0 && fl > 0) fh = (mx.z - mn.z) / fl;
            if (floors <= 0) floors = fl;
        }
        floors = std::max(floors, floor);
        char ft[512] = {0};
        if (CAD_GetDocumentTitle(CAD_GetActiveDocument(), ft, sizeof ft) < 0) ft[0] = 0;
        const std::string from = ft;
        if (isVirtualKey(a1)) {
            site::BuildingShape vs;
            if (!virtualShapeOf(a1, vs)) { print("[인테리어] 가상 상자 " + L + " 의 자리를 못 찾았습니다"); return; }
            makeEditTab(L, a1, label, floor, floors, fh, concept, from, vs);
            return;
        }
        auto files = dataFiles("[인테리어]");
        if (files.empty()) return;
        print("[인테리어] " + title + " — 건물 윤곽을 읽는 중…");
        runInBackground([files = std::move(files), L, a1, label, floor, floors, fh, concept, from]() -> Finish {
            auto shape = std::make_shared<site::BuildingShape>();
            auto err = std::make_shared<std::string>();
            const bool ok = site::readBuildingShape(files, a1, *shape, &g_cancel, err.get());
            return [=] {
                if (!ok) { print("[인테리어] " + *err); return; }
                makeEditTab(L, a1, label, floor, floors, fh, concept, from, *shape);
            };
        });
    }

    // 방향 고치기 — custom "orient" 를 바꾸고 다시 배치
    void editOrient(const std::string& L, const std::function<void(mj::Value&)>& fn) {
        if (g_busy) { print("[인테리어] " + busyText()); return; }
        const bool ok = editCustom(L, [&](mj::Value& cu) {
            mj::Value o = cu.get("orient") && cu.get("orient")->kind == mj::Value::Object ? *cu.get("orient") : mj::Value::object();
            fn(o);
            if (o.o.empty()) cu.erase("orient");
            else cu.set("orient", std::move(o));
        });
        if (ok) startAnalysis(true, L, true);
    }
    const char* sideName(int s) {
        switch (s) {
            case 0: return "짧은 변 ①";
            case 1: return "짧은 변 ②";
            case 2: return "긴 변 ①";
            case 3: return "긴 변 ②";
            default: return "자동(짧은 변 ①)";
        }
    }
    // 입구 벽 누르기 — 누른 자리에서 가장 가까운 사용 영역 변이 입구 쪽
    std::string g_entryLetter;
    void gotEntryPoint(const CAD_EdInputResult* r, void*) {
        if (!r || r->status != CAD_ED_RESULT_NORMAL) return;
        std::vector<mj::Value> reg;
        std::size_t at = 0;
        if (!findCandidate(g_entryLetter, reg, at)) return;
        FurnGroup g;
        const int floor = std::max(1, static_cast<int>(reg[at].num("floor", 1)));
        if (!loadFurnGroup(reg[at].str("a1"), floor, allObjectIds(), g)) { print("[인테리어] 이 탭에 그 층 배치가 없습니다"); return; }
        const auto uv = toLocal(g, r->point.x, r->point.y);
        const double d[4] = {std::fabs(uv.first - g.fp.u0), std::fabs(g.fp.u1 - uv.first), std::fabs(uv.second - g.fp.v0), std::fabs(g.fp.v1 - uv.second)};
        const int side = static_cast<int>(std::min_element(d, d + 4) - d);
        print(std::string("[인테리어] 입구 = ") + sideName(side) + " — 다시 배치합니다");
        editOrient(g_entryLetter, [&](mj::Value& o) { o.set("entry", mj::Value::of(static_cast<double>(side))); });
    }
    void onEntryPick(void*) {
        EditTab et;
        g_entryLetter = activeEditTab(et) ? et.letter : g_ui.sel;
        if (g_entryLetter.empty()) { print("[인테리어] 후보지를 고르세요"); return; }
        CAD_EdInputOptions o = {};
        o.size = sizeof o;
        o.onDone = &gotEntryPoint;
        if (CAD_EdGetPoint("입구로 쓸 벽 가까이 클릭:", &o) != CAD_OK) print("[인테리어] 점을 물을 수 없습니다: " + lastError());
    }

    // ── 가구 넣기(목록) ── 패널 단추 → 장면에서 놓을 곳 클릭 → 맞춰서(격자·벽 붙임·겹치면 비킴) 고정 가구로 더함(열쇠 "이름+n")
    struct PalItem { std::string name; double w, d, h; site::Rgb3 c; };
    std::vector<PalItem> paletteFor(const site::InteriorProgram& p) {
        std::vector<PalItem> v;
        if (p.hasHall) v.push_back({p.hallUnit.name, p.hallUnit.w, p.hallUnit.d, p.hallUnit.h, p.hallUnit.color});
        const PalItem fixed[] = {{"소파", 2.0, 0.85, 0.8, {0.42, 0.55, 0.70}},   {"티 테이블", 1.0, 0.5, 0.45, {0.80, 0.70, 0.55}},
                                 {"테이블", 1.2, 0.8, 0.73, {0.80, 0.70, 0.55}}, {"의자", 0.45, 0.45, 0.85, {0.35, 0.35, 0.38}},
                                 {"베드", 0.7, 1.9, 0.75, {0.97, 0.95, 0.92}},   {"관리 기기", 0.5, 0.5, 1.2, {0.55, 0.60, 0.68}},
                                 {"락커", 1.2, 0.45, 1.8, {0.62, 0.68, 0.74}},   {"벤치", 1.2, 0.35, 0.45, {0.75, 0.62, 0.45}},
                                 {"수납장", 1.2, 0.45, 1.8, {0.85, 0.82, 0.76}}, {"화분", 0.5, 0.5, 1.2, {0.30, 0.55, 0.32}}};
        for (const auto& f : fixed)
            if (std::none_of(v.begin(), v.end(), [&](const PalItem& e) { return e.name == f.name; })) v.push_back(f);
        return v;
    }
    std::string g_palLetter;
    PalItem g_palItem{};
    void gotPalettePoint(const CAD_EdInputResult* r, void*) {
        if (!r || r->status != CAD_ED_RESULT_NORMAL) return;
        std::vector<mj::Value> reg;
        std::size_t at = 0;
        if (!findCandidate(g_palLetter, reg, at)) return;
        const std::string a1 = reg[at].str("a1");
        const int floor = std::max(1, static_cast<int>(reg[at].num("floor", 1)));
        FurnGroup g;
        if (!loadFurnGroup(a1, floor, allObjectIds(), g)) { print("[가구] 이 탭에 그 층 배치가 없습니다"); return; }
        const auto uv = toLocal(g, r->point.x, r->point.y);
        site::PlanBox b;
        b.cat = "furn";
        b.label = g_palItem.name;
        b.u = uv.first; b.v = uv.second; b.w = g_palItem.w; b.d = g_palItem.d; b.h = g_palItem.h;
        b.color = g_palItem.c;
        const site::Pins now = pinsOf(customOfA1(a1), floor);
        int n = 1;
        while (now.count(b.label + "+" + std::to_string(n))) ++n;
        b.key = b.label + "+" + std::to_string(n);
        if (b.u < g.fp.u0 - 1.0 || b.u > g.fp.u1 + 1.0 || b.v < g.fp.v0 - 1.0 || b.v > g.fp.v1 + 1.0) { print("[가구] 사용 영역 밖입니다 — 바닥판 안을 누르세요"); return; }
        const site::SnapResult sr = site::snapPlace(g.fp, b, kFurnGap);
        if (!sr.ok) { print("[가구] 그 둘레 4 m 안에 " + b.label + " 를 둘 빈 곳이 없습니다"); return; }
        editPins(a1, floor, [&](site::Pins& pins) {
            site::Pin& p = pins[b.key];
            p.u = b.u; p.v = b.v; p.w = b.w; p.d = b.d;
            p.extra = true;
            p.label = b.label;
            p.h = b.h;
            p.color = b.color;
        });
        print("[가구] " + b.key + " 를 넣었습니다" + (sr.wall ? " · 벽에 붙임" : "") + (sr.shifted ? " · 겹쳐서 가까운 빈 곳으로" : "") + " — 다시 배치합니다");
        relayoutA1(a1);
    }
    void startPalette(const std::string& L, const PalItem& it) {
        if (g_busy) { print("[가구] " + busyText()); return; }
        g_palLetter = L;
        g_palItem = it;
        CAD_EdInputOptions o = {};
        o.size = sizeof o;
        o.onDone = &gotPalettePoint;
        const std::string q = it.name + " 놓을 곳 클릭:";
        if (CAD_EdGetPoint(q.c_str(), &o) != CAD_OK) print("[가구] 점을 물을 수 없습니다: " + lastError());
    }

    // ── 통로 검사 ── 이 탭의 그 층 배치(지금 자리)로. 막힘·좁음 가구를 강조(이 탭에서만, 끌 수 있음)
    bool g_aisleHl = true;
    std::vector<uint32_t> g_aisleIds;   // 마지막 검사에서 걸린 가구(이 탭)
    std::map<std::string, std::vector<uint32_t>> g_aisleHlIds;   // 문서 열쇠 → 내가 강조한 가구
    void setAisleHighlight(const std::vector<uint32_t>& ids) {
        auto& old = g_aisleHlIds[docKey()];
        std::vector<uint32_t> alive;
        for (uint32_t id : old) { bool ex = false; if (CAD_ObjectExists(id, &ex) == CAD_OK && ex) alive.push_back(id); }
        if (alive == ids) return;
        if (!alive.empty()) CAD_SetHighlight(alive.data(), static_cast<uint32_t>(alive.size()), false);
        const CAD_Status st = ids.empty() ? CAD_OK : CAD_SetHighlight(ids.data(), static_cast<uint32_t>(ids.size()), true);
        if (std::getenv("LOTCAD_SITE_FURN_DEBUG"))
            std::printf("[SitePlugin] [통로 디버그] 강조 %zu개 → %d · 지금 강조 %d개\n", ids.size(), static_cast<int>(st), CAD_GetHighlight(nullptr, 0));
        old = ids;
    }
    void addAisleRows(mj::Value& rows, const std::string& a1, int floor) {
        auto add = [&](mj::Value v) { rows.a.push_back(std::move(v)); };
        FurnGroup g;
        add(textRow("통로 — 입구에서 걸어 닿기 (60 cm 길도 없음 = 막힘 · 80 cm 미만으로만 = 좁음) · 기구 사이 틈", "accent"));
        if (!loadFurnGroup(a1, floor, allObjectIds(), g)) { add(textRow("배치가 놓인 뒤에 봅니다", "muted")); setAisleHighlight({}); return; }
        const site::InteriorProgram prog = panelProgram();
        const site::AisleResult r = site::checkAisles(g.fp, prog.hasHall ? prog.hallUnit.name : std::string());
        std::vector<uint32_t> hl;
        auto idsOf = [&](const std::vector<std::string>& keys) {
            for (const auto& k : keys) for (const auto& it : g.furn) if (it.box.key == k) hl.push_back(it.id);
        };
        auto list = [](const std::vector<std::string>& v) {
            std::string t;
            for (std::size_t i = 0; i < v.size() && i < 6; ++i) t += (i ? ", " : "") + v[i];
            if (v.size() > 6) t += " 외 " + std::to_string(v.size() - 6) + "개";
            return t;
        };
        if (!r.checked) add(textRow(r.entryOk ? "구획이 너무 넓어 건너뜁니다" : "입구 둘레에 설 자리가 없습니다 — 입구 쪽 가구를 비우세요", r.entryOk ? "muted" : "warn"));
        else if (r.blocked.empty() && r.narrow.empty() && r.tight.empty()) add(textRow(site::hasChairs(g.fp) ? "모든 가구에 걸어서 닿고, 식탁 사이도 60 cm 이상입니다(의자는 빼고 잼)" : "모든 가구에 걸어서 닿고, 기구 사이도 60 cm 이상입니다", "ok"));
        else {
            if (!r.blocked.empty()) add(textRow("막힘 " + std::to_string(r.blocked.size()) + "개: " + list(r.blocked), "warn"));
            if (!r.narrow.empty()) add(textRow("좁음 " + std::to_string(r.narrow.size()) + "개: " + list(r.narrow), "muted"));
            if (!r.tight.empty()) {
                std::vector<std::string> pairs, keys;
                for (std::size_t i = 0; i < r.tight.size(); ++i) {
                    pairs.push_back(r.tight[i].first + "–" + r.tight[i].second + " " + std::to_string(static_cast<int>(std::lround(r.tightGap[i] * 100))) + " cm");
                    keys.push_back(r.tight[i].first);
                    keys.push_back(r.tight[i].second);
                }
                add(textRow("틈 60 cm 미만 " + std::to_string(r.tight.size()) + "곳: " + list(pairs), "warn"));
                idsOf(keys);
            }
            if (r.blocked.empty() && r.narrow.empty()) add(textRow("걸어서는 모든 가구에 닿습니다", "muted"));
            idsOf(r.blocked);
            idsOf(r.narrow);
            std::sort(hl.begin(), hl.end());
            hl.erase(std::unique(hl.begin(), hl.end()), hl.end());
        }
        mj::Value ck = tipped(row("check", "문제 가구 강조", "ie:aisleHl"), "막힘·좁음·좁은 틈 가구를 하늘색 테두리로");
        ck.set("v", mj::Value::flag(g_aisleHl));
        add(std::move(ck));
        g_aisleIds = hl;
        if (!hl.empty()) add(buttonRow("ie:aisleSel", "문제 가구 " + std::to_string(hl.size()) + "개 고르기(노랑으로 보기)", true));
        setAisleHighlight(g_aisleHl ? hl : std::vector<uint32_t>{});
    }

    // ── 배치안 ── 지금 설정(custom: 값·분위기·방향·방 크기·고정)과 그 배치 평면을 이름 붙여 남기고, 불러오면 그 설정으로 다시 배치.
    // 보고서는 안마다 평면도·요약·통로를 나란히(custom "variants": {이름: {custom, plan, summary, hallName, savedAt}})
    mj::Value customCore(const mj::Value* cu) {   // variants 를 뺀 custom
        mj::Value v = cu && cu->kind == mj::Value::Object ? *cu : mj::Value::object();
        v.erase("variants");
        return v;
    }
    void addVariantRows(mj::Value& rows, const mj::Value& c) {
        auto add = [&](mj::Value v) { rows.a.push_back(std::move(v)); };
        add(textRow("배치안 — 지금 배치를 안으로 남겨 두고 바꿔 가며 견주기 (보고서에 안마다 평면도)", "accent"));
        const mj::Value* cu = c.get("custom");
        const mj::Value* vs = cu && cu->kind == mj::Value::Object ? cu->get("variants") : nullptr;
        const std::string now = mj::dump(customCore(cu));
        int k = 0;
        if (vs && vs->kind == mj::Value::Object)
            for (const auto& [name, vv] : vs->o) {
                const mj::Value* vc = vv.get("custom");
                const bool cur = vc && mj::dump(*vc) == now;
                add(textRow(name + (cur ? " (지금)" : "") + " — " + site::customText(vc, std::max(1, static_cast<int>(c.num("floor", 1)))) + " → " + vv.str("summary"),
                            cur ? "ok" : "muted"));
                add(buttonRow(("ie:varLoad:" + std::to_string(k)).c_str(), "불러오기", !g_busy && !cur));
                add(buttonRow(("ie:varDel:" + std::to_string(k)).c_str(), "지우기", !g_busy, true));
                ++k;
            }
        if (k == 0) add(textRow("남긴 안이 없습니다", "muted"));
        if (k < 6) add(tipped(buttonRow("ie:varSave", "새 안으로 남기기", !g_busy && c.get("store") && c.get("store")->get("plan")),
                              "지금 배치를 안 " + std::to_string(k + 1) + " 로 남김 — 값을 바꿔 본 뒤 불러오기로 돌아옴"));
    }
    void variantAction(const std::string& L, const std::string& k) {
        std::vector<mj::Value> reg;
        std::size_t at = 0;
        if (!findCandidate(L, reg, at)) return;
        const mj::Value& c = reg[at];
        const mj::Value* cu = c.get("custom");
        const mj::Value* vs = cu && cu->kind == mj::Value::Object ? cu->get("variants") : nullptr;
        if (k == "varSave") {
            const mj::Value* store = c.get("store");
            const mj::Value* plan = store ? store->get("plan") : nullptr;
            if (!plan) { print("[배치안] 배치가 끝난 뒤에 남길 수 있습니다"); return; }
            int n = 1;
            while (vs && vs->get("안 " + std::to_string(n))) ++n;
            const std::string name = "안 " + std::to_string(n);
            mj::Value e = mj::Value::object();
            e.set("custom", customCore(cu));
            e.set("plan", *plan);
            e.set("summary", mj::Value::of(store->str("summary")));
            if (const mj::Value* h = store->get("hall")) e.set("hallName", mj::Value::of(h->str("name")));
            e.set("savedAt", mj::Value::of(site::nowText("%Y-%m-%d %H:%M")));
            if (editCustom(L, [&](mj::Value& c2) {
                    mj::Value all = c2.get("variants") && c2.get("variants")->kind == mj::Value::Object ? *c2.get("variants") : mj::Value::object();
                    all.set(name, std::move(e));
                    c2.set("variants", std::move(all));
                }))
                print("[배치안] " + L + " 지금 배치를 " + name + " 로 남겼습니다 — 값을 바꿔 보고 불러오기로 돌아오세요");
            return;
        }
        const bool load = k.rfind("varLoad:", 0) == 0;
        const std::size_t i = static_cast<std::size_t>(std::atoi(k.c_str() + (load ? 8 : 7)));
        if (!vs || vs->kind != mj::Value::Object || i >= vs->o.size()) return;
        const std::string name = vs->o[i].first;
        const mj::Value snap = vs->o[i].second.get("custom") ? *vs->o[i].second.get("custom") : mj::Value::object();
        if (load) {
            if (editCustom(L, [&](mj::Value& c2) {
                    mj::Value keep = c2.get("variants") ? *c2.get("variants") : mj::Value::object();
                    c2 = snap.kind == mj::Value::Object ? snap : mj::Value::object();
                    c2.set("variants", std::move(keep));
                })) {
                print("[배치안] " + L + " " + name + " 을 불러와 다시 배치합니다");
                startAnalysis(true, L, true);
            }
        } else if (editCustom(L, [&](mj::Value& c2) {
                       if (mj::Value* all = const_cast<mj::Value*>(c2.get("variants")); all && all->kind == mj::Value::Object) {
                           all->erase(name);
                           if (all->o.empty()) c2.erase("variants");
                       }
                   }))
            print("[배치안] " + L + " " + name + " 을 지웠습니다");
    }

    void onInteriorTab(void*) {
        if (g_ui.sel.empty()) { print("[인테리어] 패널 ⑤ 에서 후보지를 고르세요"); return; }
        openInteriorTab(g_ui.sel);
    }

    // 편집 탭 패널
    void addEditPanel(mj::Value& rows, const EditTab& et) {
        auto add = [&](mj::Value v) { rows.a.push_back(std::move(v)); };
        std::vector<mj::Value> reg;
        std::size_t at = 0;
        if (!findCandidate(et.letter, reg, at)) { add(textRow("이 탭의 후보지 " + et.letter + " 가 목록에 없습니다", "warn")); return; }
        const mj::Value& c = reg[at];
        g_ui.sel = et.letter;
        add(textRow("인테리어 편집 — " + et.letter + " " + std::to_string(et.floor) + "층 · " + c.str("address"), "accent"));
        add(tipped(buttonRow("ie:back", "← 상권 화면으로", true),
                   (et.from.empty() ? std::string() : et.from + " 탭으로 — ") + "고친 배치가 상권 화면 건물 안에도 그대로"));
        if (const mj::Value* store = c.get("store")) add(textRow(store->str("summary"), "muted"));
        add(row("sep"));
        const mj::Value* cu = c.get("custom");
        const mj::Value* o = cu ? cu->get("orient") : nullptr;
        const int entry = o ? static_cast<int>(o->num("entry", -1)) : -1;
        const bool flip = o && o->get("flip") && o->get("flip")->b;
        const int hall = o ? static_cast<int>(o->num("hall", 0)) : 0;
        add(textRow("배치 방향", "accent"));
        add(textRow(std::string("입구: ") + sideName(entry) + " · 방 줄: " + (flip ? "반대쪽" : "기본") + " · 홀 기구: " +
                    (hall == 1 ? "안쪽으로 길게" : hall == 2 ? "입구와 나란히" : "자동"), "muted"));
        add(tipped(buttonRow("ie:entry", "입구 벽 고르기", !g_busy), "누른 뒤 장면에서 입구가 될 벽을 클릭"));
        add(buttonRow("ie:rot", "입구 다음 변으로", !g_busy, true));
        {
            mj::Value ck = row("check", "방 줄을 반대쪽 벽으로", "ie:flip");
            ck.set("v", mj::Value::flag(flip));
            add(std::move(ck));
        }
        {
            mj::Value ch = row("choice", "홀 기구 방향", "ie:hall");
            mj::Value opts = mj::Value::array();
            const char* names[3] = {"자동", "안쪽으로 길게", "입구와 나란히"};
            for (int i = 0; i < 3; ++i) {
                mj::Value e = mj::Value::array();
                e.a = {mj::Value::of(std::to_string(i)), mj::Value::of(names[i])};
                opts.a.push_back(std::move(e));
            }
            ch.set("opts", std::move(opts));
            ch.set("sel", mj::Value::of(std::to_string(hall)));
            add(std::move(ch));
        }
        if (o) add(buttonRow("ie:orientReset", "방향 자동으로", !g_busy));
        add(row("sep"));
        addInteriorControls(rows, c, true);
        add(row("sep"));
        {   // 가구 넣기
            add(textRow("가구 넣기 — 누르고 장면에서 놓을 곳 클릭 (격자·벽 붙임·겹치면 비킴 · 우클릭으로 돌리기·빼기)", "accent"));
            const auto pal = paletteFor(withCustom(panelProgram(), c.get("custom")));
            for (std::size_t i = 0; i < pal.size(); ++i) add(buttonRow(("ie:add:" + std::to_string(i)).c_str(), "+ " + pal[i].name, !g_busy, i % 3 != 0));
        }
        add(row("sep"));
        addAisleRows(rows, c.str("a1"), et.floor);
        add(row("sep"));
        addVariantRows(rows, c);
        add(row("sep"));
        add(buttonRow("ie:top", "위에서 보기", true));
        add(buttonRow("ie:iso", "비스듬히 보기", true, true));
    }

    // 탭을 바꿨으면 — 이 탭에 놓인 고른 후보지 배치가 지금 설정과 다르면(다른 탭에서 고쳤거나 ④ 할 가게를 바꿨으면) 다시 배치.
    // 가게는 놓을 때의 ④ 글("shop")과 견준다 — interior 명령으로 이 건물만 다른 업종으로 놓아 본 것은 ④ 를 바꾸기 전엔 그대로 둔다
    std::string g_syncDoc;
    std::string g_placeOnReturn;   // 편집 탭에서 "← 상권 화면으로" — 돌아간 탭에 그 층 배치가 없으면 놓는다
    std::vector<std::string> g_relayQueue;   // 이 탭에서 다시 배치할 후보지 — 하나씩(finishAnalysis 가 끝날 때 다음 것)
    void relayNext(void*) {
        if (g_busy || g_relayQueue.empty()) return;
        if (docKey() != g_syncDoc) { g_relayQueue.clear(); return; }   // 그새 다른 탭으로 — 그 탭은 따로 본다
        const std::string L = g_relayQueue.front();
        g_relayQueue.erase(g_relayQueue.begin());
        startAnalysis(true, L, true);
    }
    void syncLayoutOnTabChange() {
        const std::string key = docKey();
        if (key == g_syncDoc || g_busy) return;   // 분석 중이면 끝난 뒤 다시(finishAnalysis)
        g_syncDoc = key;
        g_relayQueue.clear();
        EditTab et;
        const bool inEdit = activeEditTab(et);
        std::vector<mj::Value> reg;
        std::string err;
        if (!site::loadCandidates(reg, &err)) return;
        const std::string place = g_placeOnReturn;
        g_placeOnReturn.clear();
        const auto scene = allObjectIds();
        for (const auto& c : reg) {   // 고른 것만이 아니라 이 탭에 놓인 후보지 모두 — 탭을 직접 눌러 와도 맞게
            const std::string L = c.str("letter"), a1 = c.str("a1");
            if (L.empty() || a1.empty() || (inEdit && L != et.letter)) continue;
            const int floor = std::max(1, static_cast<int>(c.num("floor", 1)));
            uint32_t plate = 0;
            interiorIdsOf(a1, floor, scene, &plate);
            if (!plate) {
                if (place != L || sceneIdsOfKey(a1).empty()) continue;
                print("[인테리어] 편집한 " + L + " " + std::to_string(floor) + "층 배치를 이 탭에도 놓습니다");
                g_relayQueue.push_back(L);
                continue;
            }
            mj::Value t;
            std::string data;
            if (!tagOf(plate, "interior", data) || !mj::parse(data, t) || t.str("cv").empty()) continue;
            const bool shopChanged = t.get("shop") && t.str("shop") != g_ui.settings.concept;
            if (!shopChanged && t.str("cv") == layoutPrint(a1, {})) continue;
            print(shopChanged ? "[인테리어] 할 가게가 바뀌어 " + L + " 를 다시 배치합니다 — " + g_ui.settings.concept
                              : "[인테리어] 다른 탭에서 고친 " + L + " 배치를 이 탭에도 — 다시 배치합니다");
            g_relayQueue.push_back(L);
        }
        if (!g_relayQueue.empty()) CAD_Post(&relayNext, nullptr);
    }

    // ── 고른 후보지 강조 — 후보지 지도 탭에서 패널로 고른 후보지를 반투명으로(12/15 사용자 "후보 선택 상태에서 수치지도로
    // 돌아갈 때 선택된 후보지 뷰어에서 투명하게 강조" · "이 후보지 지도요"). 그 반경 원 안을 순위 색 반투명 면(땅 바로 위,
    // 잠긴 도면층 — 누름 대상 아님, 딱지 "selhl")으로 채운다. 핀은 그대로(진하게 하면 건물을 가린다).
    // 고른 후보지가 바뀌거나 탭·객체 수가 바뀌면 다시 본다. 건물 탭은 건드리지 않는다
    constexpr const char* kSelHlLayer = "후보지 강조";
    std::string g_selHlState;
    void applySelHighlight() {
        const std::string state = std::to_string(CAD_GetActiveDocument()) + ":" + g_ui.sel + ":" + std::to_string(CAD_GetObjectIds(nullptr, 0));
        if (state == g_selHlState) return;
        g_selHlState = state;
        if (!activeIsMap()) return;
        std::vector<uint32_t> old;
        std::string oldSel, data;
        uint32_t ring = 0;
        for (uint32_t id : allObjectIds()) {
            if (tagOf(id, "selhl", data)) {
                old.push_back(id);
                mj::Value v;
                if (mj::parse(data, v)) oldSel = v.str("letter");
                continue;
            }
            if (!tagOf(id, "map", data)) continue;
            mj::Value v;
            if (!mj::parse(data, v)) continue;
            const std::string kind = v.str("kind");
            if (kind == "ring" && v.str("letter") == g_ui.sel) ring = id;
        }
        if (!old.empty() && oldSel == g_ui.sel && ring) return;
        uint32_t layer = 0;
        if (CAD_FindLayer(kSelHlLayer, &layer) != CAD_OK && CAD_CreateLayer(kSelHlLayer, &layer) != CAD_OK) layer = 0;
        if (layer) CAD_SetLayerLocked(layer, false);
        if (!old.empty()) CAD_EntityErase(old.data(), static_cast<uint32_t>(old.size()));
        CAD_GeVec3 mn{}, mx{};
        if (ring && CAD_EntityGetExtents(ring, &mn, &mx) == CAD_OK) {
            const double cx = (mn.x + mx.x) / 2, cy = (mn.y + mx.y) / 2, r = (mx.x - mn.x) / 2, z = mn.z - 400.0;   // 원(1 m)보다 조금 아래
            constexpr int kSeg = 72;
            std::vector<CAD_GeVec3> pts{{cx, cy, z}};
            std::vector<uint32_t> idx;
            if (g_mapGround.doc == CAD_GetActiveDocument()) {
                // 땅 높이가 있으면 원(둘레 가장 높은 땅 위)에 맞춘 평판이 낮은 쪽 건물을 노란 막처럼 덮었다(12/15 사용자 "건물이 명확하게 안 그려짐")
                // → 땅 모양대로 땅 위 1.5 m 에 깐다(동심원 고리 × 72 조각)
                const MapGround& gm = g_mapGround;
                const int nr = std::clamp(static_cast<int>(r / 1000.0 / 25.0), 8, 60);   // 고리 간격 약 25 m
                auto zAt = [&](double sx, double sy) { return (gm.at(sx / 1000.0 + gm.ox, sy / 1000.0 + gm.oy) + 1.5) * 1000.0; };
                pts[0].z = zAt(cx, cy);
                for (int k = 1; k <= nr; ++k)
                    for (int i = 0; i < kSeg; ++i) {
                        const double t = 2 * 3.14159265358979 * i / kSeg, rr = r * k / nr;
                        const double px = cx + rr * std::cos(t), py = cy + rr * std::sin(t);
                        pts.push_back({px, py, zAt(px, py)});
                    }
                for (int i = 0; i < kSeg; ++i) { idx.push_back(0); idx.push_back(1 + i); idx.push_back(1 + (i + 1) % kSeg); }
                for (int k = 1; k < nr; ++k) {
                    const uint32_t a0 = 1 + static_cast<uint32_t>((k - 1) * kSeg), b0 = a0 + kSeg;
                    for (int i = 0; i < kSeg; ++i) {
                        const uint32_t i1 = static_cast<uint32_t>((i + 1) % kSeg);
                        for (uint32_t q : {a0 + i, b0 + i, b0 + i1, a0 + i, b0 + i1, a0 + i1}) idx.push_back(q);
                    }
                }
            } else {
                for (int i = 0; i < kSeg; ++i) {
                    const double t = 2 * 3.14159265358979 * i / kSeg;
                    pts.push_back({cx + r * std::cos(t), cy + r * std::sin(t), z});
                }
                for (int i = 0; i < kSeg; ++i) { idx.push_back(0); idx.push_back(1 + i); idx.push_back(1 + (i + 1) % kSeg); }
            }
            CAD_Color col{0.9, 0.7, 0.2};
            CAD_GetColor(ring, &col);
            uint32_t disc = 0;
            if (CAD_CreateMesh(pts.data(), static_cast<uint32_t>(pts.size()), idx.data(), static_cast<uint32_t>(idx.size()), nullptr, nullptr, &disc) == CAD_OK) {
                CAD_SetColor(disc, col);
                CAD_SetObjectOpacity(disc, 0.22);
                if (layer) CAD_SetObjectLayer(disc, layer);
                mj::Value t = mj::Value::object();
                t.set("letter", mj::Value::of(g_ui.sel));
                CAD_SetPluginTag(disc, kOwner, "selhl", mj::dump(t).c_str());
            }
        }
        if (layer) CAD_SetLayerLocked(layer, true);   // 누름 대상 아님 — 누르면 아래 건물·핀이 잡힌다
        g_selHlState = std::to_string(CAD_GetActiveDocument()) + ":" + g_ui.sel + ":" + std::to_string(CAD_GetObjectIds(nullptr, 0));
    }

    void refreshPanel() {
        if (!g_ui.item || g_ui.drawing) return;
        applySelHighlight();
        if (!g_ui.solo && !g_soloHidden.empty()) soloRestoreHere();   // 다른 탭에서 끈 그 공간만 보기 — 이 탭으로 오면 되살린다
        if (g_ui.cut || g_cut.on) applyCut(false);   // 단면은 탭마다가 아니라 엔진 하나 — 탭을 바꾸면 이 탭 배치 높이로(없으면 끔)
        g_ui.drawing = true;
        const bool busy = g_busy;
        mj::Value rows = mj::Value::array();
        auto add = [&](mj::Value v) { rows.a.push_back(std::move(v)); };
        add(textRow("주소 → 주변 고객 → 후보지 → 층 배치", "accent"));
        if (!g_status.empty()) add(textRow(g_status, busy ? "warn" : "muted"));
        if (site::packsRunning() && site::packProgress().total > 0) add(packsProgRow());   // 지도 자료 받는 중 — 어느 탭에서든
        if (g_tileWorking) add(tilesProgRow());   // 칸 자료 받는 중 — 어느 탭에서든
        EditTab editT;
        const bool editing = activeEditTab(editT);   // 인테리어 편집 탭 — 그 탭 줄만
        if (editing) addEditPanel(rows, editT);
        if (!editing) {
            std::vector<mj::Value> reg0;
            std::string e0;
            const std::size_t nCand = site::loadCandidates(reg0, &e0) ? reg0.size() : 0;
            if (g_ui.tab.empty()) g_ui.tab = nCand ? "sites" : "find";
            auto tabBtn = [&](const char* id, const std::string& s, const char* key, bool same) {
                mj::Value b = buttonRow(id, s, true, same);
                if (g_ui.tab == key) b.set("on", mj::Value::flag(true));
                add(std::move(b));
            };
            tabBtn("tab:find", "① 찾기·고객·배치", "find", false);
            tabBtn("tab:store", "④ 할 가게", "store", true);
            tabBtn("tab:sites", "⑤ 후보지 비교" + (nCand ? " (" + std::to_string(nCand) + ")" : std::string()), "sites", true);
            add(row("sep"));
        }

        if (!editing && g_ui.tab == "find") {
        add(textRow("① 주소 + 층 (예: 역삼동 737 3층, 해운대구 우동 1234 2/15층 카페)"));
        {
            const bool dl = site::packsRunning() && site::packProgress().total > 0;
            if (site::geo::enabled())
                add(tipped(textRow("자료: 칸 방식 · 엮은 시도 " + (g_dataSummary.empty() ? std::string("없음") : g_dataSummary), g_tileWorking ? "warn" : "muted"),
                           "필요한 시군구 칸을 그때그때 받습니다(" + site::geo::source() + "). 인터넷 없이 쓸 지역은 아래 칸에 적고 Enter"));
            else
                add(textRow("자료: " + (g_importing ? std::string("새 지역 푸는 중…") : g_dataSummary + (dl ? " (받는 중…)" : "")),
                            g_importing || dl ? "warn" : "muted"));
        }
        add(fieldRow("addr", "주소 (Enter = 찾기)", g_ui.addr));
        add(buttonRow("find", "찾기", !busy && !g_ui.addr.empty()));
        if (site::geo::enabled())
            add(tipped(fieldRow("tilesPre", "이 지역 미리 받기 (시군구, Enter)", g_tilesPre),
                       "인터넷 없이 쓸 시군구(예: 송파구 · 화성시)와 둘레 약 3 km 이웃 시군구의 건물·가게·도로·인구 칸을 모두 받아 둡니다. ? = 받아 둔 목록"));
        add(row("sep"));

        add(textRow("② 주변 고객 — 고른 건물 둘레"));
        {
            mj::Value s = row("slider", "반경 m", "radius");
            s.set("v", mj::Value::of(g_ui.radius));
            s.set("min", mj::Value::of(100.0));
            s.set("max", mj::Value::of(2000.0));
            s.set("dec", mj::Value::of(0.0));
            add(std::move(s));
        }
        add(buttonRow("around", "주변 고객 모으기", !busy));
        if (!g_around.list.empty()) {
            std::string corps;
            int nCorp = 0;
            for (const auto& g : g_around.bigCorps) {
                nCorp += g.second;
                corps += (corps.empty() ? "" : " · ") + g.first + (g.second > 1 ? " " + std::to_string(g.second) : std::string());
            }
            add(textRow(g_around.label + " · 반경 " + std::to_string(static_cast<int>(g_around.radius)) + " m · 고객 후보 " +
                        std::to_string(g_around.list.size()) + "곳"));
            add(textRow(nCorp ? "대기업 " + std::to_string(nCorp) + "곳: " + corps : std::string("대기업: 건물 이름으로는 없음"), nCorp ? "ok" : "muted"));
            std::string kinds;
            for (const auto& k : g_around.kinds) kinds += (kinds.empty() ? "" : " · ") + k.first + " " + std::to_string(k.second);
            if (!kinds.empty()) add(textRow("구분: " + kinds, "muted"));
            int picked = 0;
            double people = 0;
            for (std::size_t i = 0; i < g_around.list.size() && i < g_around.picked.size(); ++i)
                if (g_around.picked[i]) people += static_cast<double>(g_around.list[i].people);
            for (std::size_t i = 0; i < g_around.list.size(); ++i) {
                const std::string id = "c" + std::to_string(i);
                mj::Value c = row("check", customerLine(g_around.list[i]), id.c_str());
                const bool on = i < g_around.picked.size() && g_around.picked[i];
                picked += on;
                c.set("v", mj::Value::flag(on));
                add(std::move(c));
            }
            const site::Settings& st = g_ui.settings;
            double target = 0;
            for (std::size_t i = 0; i < g_around.list.size() && i < g_around.picked.size(); ++i)
                if (g_around.picked[i]) {
                    const double share = site::audienceShare(g_around.label, st.audience);
                    target += static_cast<double>(g_around.list[i].people) * (share >= 0 ? share : st.rateFor(g_around.list[i].kind));
                }
            add(textRow("고른 " + std::to_string(picked) + "곳 · 근무 약 " + withCommas(people) + "명 → 표적 " + withCommas(target) +
                        "명 · 예상 회원 " + withCommas(target * st.joinRate) + "명 (가정)", "accent"));
            add(buttonRow("save", "고른 " + std::to_string(picked) + "곳 → 후보지로 저장", picked > 0));
            add(buttonRow("all", "전부", true, true));
            add(buttonRow("none", "없음", true, true));
        }
        add(row("sep"));

        add(textRow("③ 층 배치 (가상 — 실제 도면 아님)"));
        {
            uint32_t b = 0;
            std::string a1, label;
            int floors = 1;
            const bool has = interiorTarget(b, a1, label, floors);
            add(has ? textRow("대상: " + label + " · 지상 " + std::to_string(floors) + "층")
                    : textRow("건물을 고르세요 (배치 객체를 골라도 됩니다)", "muted"));
            add(fieldRow("floor", "층 (Enter)", g_ui.floorText, 60));
            add(fieldRow("concept", "컨셉 (Enter = 배치)", g_int.concept));
            add(buttonRow("place", "배치", has && !busy));
            add(buttonRow("clear", "지우기", has, true));
            add(textRow("아는 업종: " + site::knownConceptWords(), "muted"));
            if (!g_int.summary.empty()) add(textRow(g_int.summary, "ok"));
        }
        }   // find

        if (!editing && g_ui.tab == "store") {
        add(textRow("④ 할 가게 — 모든 후보지에 같이 배치 · 경쟁 가게"));
        add(fieldRow("store", "가게 (Enter = 분석)", g_ui.settings.concept));
        {
            const std::string& ind = g_ui.settings.industry;
            std::string line;
            if (!ind.empty()) {
                const std::string big = site::shopClassBig(ind);
                line = "업종: " + ind + (big.empty() ? "" : " (" + big + ")") + " — 고름";
            } else if (!g_compLabels.empty()) {
                line = "업종: " + g_compLabels + " — 컨셉 글에서(자동)";
            } else {
                const std::string g = site::guessIndustry(g_ui.settings.concept);
                line = g.empty() ? "업종: 컨셉 글로는 모름 — 아래 칸에 적으세요" : "업종: " + g + " — 컨셉 글에서(자동, 분석하면 확정)";
            }
            add(tipped(textRow(line, ind.empty() ? "muted" : "accent"), "경쟁 가게를 이 업종(상가정보 소분류 247가지)으로 셉니다"));
            add(tipped(fieldRow("industry", "업종 (Enter)", ind), "예: 치킨 · 국밥 · 편의점 · 입시학원 — 비우고 Enter 면 컨셉 글에서 자동"));
            if (!g_ui.indChoices.empty()) {
                add(textRow("'" + g_ui.indWord + "' — 어느 것인가요?", "muted"));
                for (std::size_t i = 0; i < g_ui.indChoices.size(); ++i) {
                    const auto& m = g_ui.indChoices[i];
                    add(tipped(buttonRow(("ind:" + m.cls).c_str(), m.cls, !busy, i % 2 == 1),
                               m.big + " · 서울·경기 " + withCommas(m.n) + "곳"));
                }
            }
            if (!ind.empty()) add(buttonRow("indAuto", "업종 자동(컨셉에서)", !busy));
        }
        add(buttonRow("analyze", "모든 후보지에 배치·분석", !busy));
        add(textRow("설정표: " + (g_aiLast.empty() ? aiStatus() : g_aiLast + " · " + aiStatus()), site::aiCredentialSource().empty() ? "muted" : "accent"));
        add(tipped(buttonRow("aiKey", "Claude 키 넣기", true), "클립보드에 복사한 API 키를 넣음 — 끝 4자리만 보임"));
        add(buttonRow("aiToggle", g_ui.settings.useClaude ? "Claude 끄기" : "Claude 켜기", true, true));
        {
            const site::Audience& au = g_ui.settings.audience;
            std::string region;
            const double share = g_around.label.empty() ? -1 : site::audienceShare(g_around.label, au, &region);
            add(textRow("고객: " + au.text() + (share >= 0 ? " — " + region + " 20~64세 중 " + withCommas(share * 100) + " %" : std::string()),
                        "accent"));
            add(buttonRow("sexF", std::string(au.sex == 2 ? "● " : "") + "여성", true));
            add(buttonRow("sexM", std::string(au.sex == 1 ? "● " : "") + "남성", true, true));
            add(buttonRow("sexA", std::string(au.sex == 0 ? "● " : "") + "남녀", true, true));
            auto sl = [&](const char* id, const char* label, double v) {
                mj::Value r = row("slider", label, id);
                r.set("v", mj::Value::of(v));
                r.set("min", mj::Value::of(15.0));
                r.set("max", mj::Value::of(80.0));
                r.set("dec", mj::Value::of(0.0));
                add(std::move(r));
            };
            sl("ageMin", "나이 부터", au.ageMin);
            sl("ageMax", "나이 까지", au.ageMax);
            add(textRow(site::populationReady() ? "주민등록 인구 " + site::populationMonth() + " — 근무자 구성이 그 시·군·구 주민(20~64세)과 같다고 가정"
                                                : "주민등록 인구 자료가 없어 아래 가정 비율을 씁니다 — 공공데이터포털 15099158 csv 를 자료 폴더나 다운로드 폴더에",
                        "muted"));
        }
        }   // store
        if (!editing && g_ui.tab == "sites") {
        add(textRow("⑤ 후보지 (점수 차례) — 줄을 누르면 그 후보지 · 장면에서 건물을 눌러도 됨"));
        {
            std::vector<mj::Value> cands;
            std::string err;
            if (!site::loadCandidates(cands, &err)) add(textRow(err, "danger"));
            else if (cands.empty()) add(textRow("아직 없습니다 — ②에서 고객을 골라 저장하면 생깁니다", "muted"));
            else {
                const auto ranked = site::rankCandidates(cands, g_ui.settings);
                bool selOk = false;
                for (const auto& r : ranked) selOk |= cands[r.index].str("letter") == g_ui.sel;
                if (!selOk) g_ui.sel = cands[ranked.front().index].str("letter");   // 처음엔 1위
                syncCompare(cands, ranked);
                if (!g_noCanvas) if (mj::Value cv = candMapRow(cands, ranked); cv.kind == mj::Value::Object) add(std::move(cv));
                {
                    mj::Value mv = tipped(row("check", "누르면 이동", "moveOnPick"), "리스트에서 후보지를 누르면 시점도 그 건물로 — 끄면 패널만 바뀜");
                    mv.set("v", mj::Value::flag(g_ui.settings.moveOnPick));
                    add(std::move(mv));
                }
                // 순위 — 리스트(줄을 누르면 그 후보지) + 아래 한 줄에 비교 체크(12/14 사용자 "후보지는 리스트 컨트롤로")
                int k = 0;
                {
                    mj::Value ls = row("list", {}, "cands");
                    mj::Value lr = mj::Value::array();
                    // 열 — 머리줄(열 제목) + 줄마다 칸. 엔진이 cols·cells 를 그리기 전엔 rows(한 줄 글)를 그대로 쓴다
                    mj::Value cols = mj::Value::array(), cells = mj::Value::array();
                    for (const auto& [name, w, al] : std::vector<std::tuple<const char*, double, const char*>>{
                             {"순위", 0.11, "left"}, {"후보지", 0.17, "left"}, {"점수", 0.11, "left"}, {"주소", 0.43, "left"}, {"층", 0.18, "left"}}) {   // 12/14 사용자 "정렬 왼쪽으로" · 후보지 열은 제목이 "후…"로 잘려 넓힘
                        mj::Value col = mj::Value::object();
                        col.set("s", mj::Value::of(name));
                        col.set("w", mj::Value::of(w));
                        col.set("align", mj::Value::of(al));
                        cols.a.push_back(std::move(col));
                    }
                    g_ui.candOrder.clear();
                    int selAt = -1;
                    for (const auto& r : ranked) {
                        const auto& c = cands[r.index];
                        const std::string L = c.str("letter");
                        if (L == g_ui.sel) selAt = k;
                        ++k;
                        g_ui.candOrder.push_back(L);
                        const std::string sa = shortAddress(c);
                        lr.a.push_back(mj::Value::of(std::to_string(k) + "위  " + L + "  " + withCommas(r.score) + "점 · " + sa));
                        const std::size_t dot = sa.find(" · ");
                        mj::Value cell = mj::Value::array();
                        for (const std::string& t : {std::to_string(k) + "위", L, withCommas(r.score), sa.substr(0, dot),
                                                     dot == std::string::npos ? std::string() : sa.substr(dot + std::strlen(" · "))})
                            cell.a.push_back(mj::Value::of(t));
                        cells.a.push_back(std::move(cell));
                    }
                    ls.set("rows", std::move(lr));
                    ls.set("cols", std::move(cols));
                    ls.set("cells", std::move(cells));
                    ls.set("sel", mj::Value::of(static_cast<double>(selAt)));
                    ls.set("align", mj::Value::of("left"));   // 줄 글 왼쪽 정렬(엔진이 모르는 동안은 가운데 그대로)
                    ls.set("head", mj::Value::flag(true));     // 머리줄(열 제목) 보이기
                    add(std::move(ls));
                    bool first = true;
                    for (const auto& L : g_ui.candOrder) {
                        mj::Value ck = tipped(row("check", L + " 비교", ("cmp:" + L).c_str()), "보고서·분석 결과에서 " + L + " 를 비교에 넣기");
                        ck.set("v", mj::Value::flag(g_ui.cmp.count(L) > 0));
                        if (!first) ck.set("same", mj::Value::flag(true));
                        first = false;
                        add(std::move(ck));
                    }
                }
                add(tipped(buttonRow("map", g_mapProg.on ? "후보지 지도 만드는 중…" : "후보지 지도", !busy), "모든 후보지·도로를 한 탭에 — 핀을 누르면 패널이 그 후보지, 더블클릭하면 그 건물로. 바뀐 후보지가 없으면 다시 안 만들고 지도 탭으로"));
                if (g_mapProg.on) add(mapProgRow());
                {   // 지도 투명도 — 100% = 지도 그대로, 낮추면(20~30%) 현황판처럼 후보지·고객 건물이 도드라짐
                    mj::Value sl = tipped(row("slider", "지도 투명도", "mapAlpha"), "후보지 지도 탭의 둘레 건물·도로 — 1 = 그대로, 낮추면 비쳐서 후보지·고객 건물만 도드라짐 (놓으면 바뀜)");
                    sl.set("v", mj::Value::of(g_mapAlpha));
                    sl.set("min", mj::Value::of(0.0));
                    sl.set("max", mj::Value::of(1.0));
                    sl.set("dec", mj::Value::of(2.0));
                    add(std::move(sl));
                }
                {   // 원 굵기 — 후보지 지도 반경 원의 경계 띠(12/15 사용자 "선도 조절할 수 있게")
                    mj::Value sl = tipped(row("slider", "원 굵기", "ringWidth"), "후보지 지도 반경 원의 경계 띠 — 1 = 기본, 0 = 가는 선만, 3 = 세 배 (놓으면 바뀜)");
                    sl.set("v", mj::Value::of(g_ui.settings.ringWidth));
                    sl.set("min", mj::Value::of(0.0));
                    sl.set("max", mj::Value::of(3.0));
                    sl.set("dec", mj::Value::of(1.0));
                    add(std::move(sl));
                }
                if (site::geo::enabled()) {   // 땅 높이 보기 — 칸 방식(ground 층)일 때만(12/15 "높이별 색이랑 등고선" · "다른 뷰에서 볼 수 있게")
                    mj::Value ch = tipped(row("choice", "지형 색", "groundView"), "후보지 지도의 땅 — 한 가지 색(도면층 '땅 높이' 색) · 높이별 색 · 경사(5 % 노랑 · 10 % 주황 · 15 % 넘음 빨강 — 걸어오기 힘든 비탈)");
                    mj::Value opts = mj::Value::array();
                    const char* names[3] = {"한 가지 색", "높이별 색", "경사(걷기 힘든 곳)"};
                    for (int i = 0; i < 3; ++i) {
                        mj::Value e = mj::Value::array();
                        e.a = {mj::Value::of(std::to_string(i)), mj::Value::of(names[i])};
                        opts.a.push_back(std::move(e));
                    }
                    ch.set("opts", std::move(opts));
                    ch.set("sel", mj::Value::of(std::to_string(g_ui.settings.groundView)));
                    add(std::move(ch));
                    mj::Value ck = tipped(row("check", "등고선", "contours"), "후보지 지도에 등고선 — 굵은 선(다섯 번째마다)에 높이 숫자");
                    ck.set("v", mj::Value::flag(g_ui.settings.contours));
                    add(std::move(ck));
                    mj::Value sl = tipped(row("slider", "높이 과장", "groundScale"), "땅 높이를 몇 배로 — 완만한 동네의 언덕을 보기 쉽게(건물 높이는 그대로). 바꾸면 지도를 다시 그림 (놓으면 바뀜)");
                    sl.set("v", mj::Value::of(g_ui.settings.groundScale));
                    sl.set("min", mj::Value::of(1.0));
                    sl.set("max", mj::Value::of(5.0));
                    sl.set("dec", mj::Value::of(0.0));
                    add(std::move(sl));
                }
                add(buttonRow("cmpAll", "전부 비교", cands.size() > 1));
                add(buttonRow("cmpNone", "비교 비우기", !g_ui.cmp.empty(), true));
                addCompare(rows, cands, ranked);
                {
                    const std::size_t nCmp = g_ui.cmp.size();   // 위에서 syncCompare 로 맞춤
                    const bool part = nCmp >= 2 && nCmp < cands.size();
                    add(tipped(buttonRow("report", "보고서 PDF (" + std::to_string(part ? nCmp : cands.size()) + "곳)"),
                               std::string(part ? "비교에 체크한 " + std::to_string(nCmp) : "전부 " + std::to_string(cands.size())) + "곳 — PDF 로 저장하고 엶"));
                }
                add(row("sep"));
                k = 0;
                for (const auto& r : ranked) {
                    const auto& c = cands[r.index];
                    const std::string L = c.str("letter");
                    ++k;
                    if (L != g_ui.sel) continue;
                    // 고른 후보지 — 보고서 한 장처럼
                    const site::Settings& st = g_ui.settings;
                    add(textRow("후보지 " + L + " — " + std::to_string(k) + "위 · " + withCommas(r.score) + "점", "accent"));
                    {   // 미니뷰 — 이 탭에 놓인 그 층 배치만 따로 카메라로(장면에서 숨겨도 보임). 보기만 — 고치기는 바로 아래 [인테리어 편집] 탭에서(12/14 사용자)
                        const int fl = std::max(1, static_cast<int>(c.num("floor", 1)));
                        const auto vids = interiorIdsOf(c.str("a1"), fl, allObjectIds(), nullptr, true);
                        if (!vids.empty()) {
                            mj::Value vw = row("view", {}, "mini");
                            mj::Value arr = mj::Value::array();
                            for (uint32_t id : vids) arr.a.push_back(mj::Value::of(static_cast<double>(id)));
                            vw.set("ids", std::move(arr));
                            vw.set("h", mj::Value::of(240.0));
                            vw.set("dir", mj::Value::of("iso"));
                            vw.set("fixed", mj::Value::flag(true));   // 작은 그림은 iso·줌 고정(⤢ 크게 = 자세히) — 엔진이 지원하면
                            add(std::move(vw));
                            add(textRow("미리보기 — ⤢ 크게 보면 자세히 · 배치를 고치려면 아래 [인테리어 편집]", "muted"));
                        } else
                            add(textRow("미니뷰 — 이 탭에 " + L + " " + std::to_string(fl) + "층 배치가 없습니다(이름을 누르면 놓고 여기에 보임)", "muted"));
                        add(tipped(buttonRow("ie:open", "인테리어 편집", !g_busy), "그 층만 새 탭에서 — 배치 방향·개수·분위기·가구 손질"));
                    }
                    if (const mj::Value* vj = c.get("virtual"))
                        add(textRow("건물 자료에 없는 건물 — 상가정보 자리에 세운 가상 상자(" + withCommas(vj->num("w") * vj->num("d")) + " m²)", "warn"));
                    add(textRow(r.reason, "muted"));
                    if (const mj::Value* store = c.get("store"))
                        add(textRow("가게(가상, " + std::to_string(static_cast<int>(store->num("floor"))) + "층" +
                                    (store->str("reader") == "claude" ? " · Claude 설정표" : "") + "): " + store->str("summary")));
                    else add(textRow("가게 배치 없음 — ④ 모든 후보지에 배치·분석", "muted"));
                    addInteriorControls(rows, c);
                    add(textRow("근무 " + withCommas(site::peopleOf(c)) + "명 → 표적 " + withCommas(r.targetPeople) + "명" +
                                    (r.residentPeople > 0 ? "(직장 " + withCommas(r.workerPeople) + " · 주민 " + withCommas(r.residentPeople) + ")" : std::string()) +
                                    " · 예상 회원 " +
                                withCommas(r.targetPeople * st.joinRate) + "명(가정)" +
                                (r.walk > 0 ? " · 고객까지 걸어서 평균 " + std::to_string(static_cast<int>(r.walk + 0.5)) + "분" : std::string())));
                    if (const mj::Value* comp = c.get("competition")) {
                        std::string ct;
                        const mj::Value* counts = comp->get("counts");
                        const mj::Value* labels = comp->get("labels");
                        if (counts)
                            for (const auto& kv : counts->o)
                                ct += (ct.empty() ? "" : ", ") + (labels && labels->get(kv.first) ? labels->str(kv.first) : kv.first) + " " + withCommas(kv.second.n) + "곳";
                        char per[32];
                        std::snprintf(per, sizeof per, "%.1f", r.compPer);
                        add(textRow("경쟁: 반경 " + withCommas(comp->num("radius", c.num("radius"))) + " m 안 " + ct + " (표적 1천 명당 " + per + "곳)"));
                        int m = 0;
                        for (const auto& n : comp->arr("nearest")) {
                            if (++m > 3) break;
                            const std::string fl = n.str("floor");
                            add(textRow("   " + n.str("cls") + " · " + n.str("name") + " · " + withCommas(n.num("dist")) + " m" +
                                            (fl.empty() ? std::string() : " · " + fl + (fl.back() == '\xb5' ? "" : "층")),
                                        "muted"));
                        }
                    }
                    {
                        std::string corps;
                        for (const auto& g : c.arr("bigCorps"))
                            corps += (corps.empty() ? "" : " · ") + g.str("group") + (g.num("count") > 1 ? " " + withCommas(g.num("count")) : std::string());
                        add(textRow("반경 " + withCommas(c.num("radius")) + " m · 건물 " + withCommas(c.num("buildings")) + "동 · 업무시설 " +
                                        withCommas(c.num("officeArea")) + " m²" + (corps.empty() ? std::string() : " · 대기업 " + corps),
                                    "muted"));
                        {   // 주민 표적(반경 안 법정동 주민 × 주거 연면적 몫)
                            const double rt = site::residentTargetOf(c, g_ui.settings);
                            if (rt > 0)
                                add(tipped(textRow("주민 표적 " + withCommas(rt * g_ui.settings.residentRate) + "명 · " + site::residentDongsText(c, g_ui.settings, 3), "muted"),
                                           g_ui.settings.audience.text() + " 주민(주민등록 " + site::populationMonth() +
                                               ") × 반경 안 주거 건물 연면적 몫 × 주민 반영 % — 동 안에 고르게 산다고 가정"));
                            else if (!c.get("residents"))
                                add(textRow("주민 표적: 아직 안 셈 — [모든 후보지에 배치·분석]을 누르면 셉니다", "muted"));
                        }
                        const std::string near = nearBigSitesText(c, 3);
                        if (!near.empty())
                            add(tipped(textRow("가까운 대기업 사업장: " + near, "muted"),
                                       "삼성·SK하이닉스·현대차·LG 의 큰 사업장(건설 중 포함) — 가운데까지 직선 거리. 반경 안이면 고객(대기업)으로도 셈"));
                    }
                    // 층 — 단추(6개씩 한 줄), 층이 많으면 칸
                    const int floors = static_cast<int>(c.num("floors"));
                    const int floor = static_cast<int>(c.num("floor"));
                    add(textRow("층" + (floors > 0 ? " (지상 " + std::to_string(floors) + "층)" : std::string(" (건물로 가면 층수를 압니다)")) +
                                    " — 누르면 그 층에 다시 배치·분석"));
                    if (floors > 0 && floors <= 30) {
                        for (int f = 1; f <= floors; ++f)
                            add(buttonRow(("fl" + std::to_string(f)).c_str(), std::string(f == floor ? "●" : "") + std::to_string(f) + "층", !busy, (f - 1) % 6 != 0));
                    } else {
                        add(fieldRow("selFloor", "층 (Enter)", floor > 0 ? std::to_string(floor) : std::string(), 60));
                    }
                    add(buttonRow("go", "건물로 가기", !busy));
                    add(buttonRow("rm", g_ui.confirmRm == L ? "정말 빼기?" : "목록에서 빼기", true, true));
                    const auto& cs = c.arr("customers");
                    add(textRow("고객 " + std::to_string(site::activeCustomers(c).size()) + "/" + std::to_string(cs.size()) + "곳 — 체크를 끄면 셈에서 뺍니다"));
                    for (std::size_t i = 0; i < cs.size(); ++i) {
                        const auto& cu = cs[i];
                        mj::Value ck = row("check", "[" + cu.str("kind") + (cu.str("group").empty() ? "" : " " + cu.str("group")) + "] " + cu.str("name") + " · " +
                                                        withCommas(cu.num("people")) + "명 · 걸어서 " + std::to_string(static_cast<int>(cu.num("dist") / 80.0 + 0.5)) + "분",
                                           ("k" + std::to_string(i)).c_str());
                        ck.set("v", mj::Value::flag(site::customerOn(cu)));
                        add(std::move(ck));
                    }
                    add(row("sep"));
                }
            }
            add(textRow("무엇을 중요하게 볼까 (가중치 0~50)"));
            const site::Settings& st = g_ui.settings;
            auto slider = [&](const char* id, const char* label, double v, double lo, double hi, double dec) {
                mj::Value sl = row("slider", label, id);
                sl.set("v", mj::Value::of(v));
                sl.set("min", mj::Value::of(lo));
                sl.set("max", mj::Value::of(hi));
                sl.set("dec", mj::Value::of(dec));
                add(std::move(sl));
            };
            slider("wTarget", "표적 고객", st.wTarget, 0, 50, 0);
            slider("wComp", "경쟁 적음", st.wComp, 0, 50, 0);
            slider("wNear", "가까움", st.wNear, 0, 50, 0);
            slider("wScale", "규모", st.wScale, 0, 50, 0);
            slider("wAccess", "교통", st.wAccess, 0, 50, 0);
            add(textRow("가정 — 가입률" + std::string(site::populationReady() ? "" : " · 표적 비율") + ". 실제 값이 생기면 바꾸세요", "muted"));
            if (!site::populationReady()) {
                slider("ratePublic", "표적 비율 공공 %", st.ratePublic * 100, 5, 60, 0);
                slider("rateCorp", "표적 비율 대기업 %", st.rateCorp * 100, 5, 60, 0);
                slider("targetRate", "표적 비율 그 밖 %", st.targetRate * 100, 5, 60, 0);
            }
            slider("joinRate", "가입률 %", st.joinRate * 100, 0.5, 5, 1);
            slider("residentRate", "주민 반영 %", st.residentRate * 100, 0, 100, 0);
        }
        }   // sites
        if (const char* dump = std::getenv("LOTCAD_SITE_PANEL_DUMP"); dump && *dump) {   // 시험 — 넘기는 줄 목록을 파일로
            std::ofstream(std::filesystem::u8path(dump), std::ios::trunc) << mj::dump(rows, 1);
            for (const auto& r : rows.a)
                if (r.str("t") == "canvas") std::ofstream(std::filesystem::u8path(std::string(dump) + ".canvas.json"), std::ios::trunc) << mj::dump(r, 1);
        }
        CAD_Status ps = CAD_SetPluginPanelForm(g_ui.item, mj::dump(rows).c_str());
        if (ps == CAD_E_INVALID_ARG && !g_noCanvas) {   // canvas(엔진 ⑩)를 모르는 엔진 — 그 줄 빼고 다시, 다음부터는 안 넣음
            const auto before = rows.a.size();
            rows.a.erase(std::remove_if(rows.a.begin(), rows.a.end(), [](const mj::Value& r) { return r.str("t") == "canvas"; }), rows.a.end());
            if (rows.a.size() != before) {
                g_noCanvas = true;
                std::printf("[SitePlugin] 이 엔진은 패널 지도(canvas)를 아직 못 그려 빼고 그립니다\n");
                ps = CAD_SetPluginPanelForm(g_ui.item, mj::dump(rows).c_str());
            }
        }
        if (ps != CAD_OK) std::printf("[SitePlugin] 패널을 못 그렸습니다: %s\n", lastError().c_str());
        g_ui.drawing = false;
    }

    void panelPlace() {
        uint32_t b = 0;
        std::string a1, label;
        int floors = 1;
        if (!interiorTarget(b, a1, label, floors)) {
            if (g_int.a1.empty()) { print("[층 배치] 건물을 먼저 고르세요"); return; }
            b = g_int.building; a1 = g_int.a1; label = g_int.label; floors = g_int.floors;   // 배치 뒤 선택이 바뀌었으면 마지막 건물
        }
        const int f = std::atoi(g_ui.floorText.c_str());
        if (f < 1 || f > floors) { print("[층 배치] 층은 1~" + std::to_string(floors) + " (지상 층수 A26)"); return; }
        startInterior(b, a1, label, f, floors, g_int.concept);
    }

    // 장면에서 후보지 건물·가상 상자·층 배치를 누르면 패널 ⑤ 가 그 후보지를 고른다(시점은 그대로 — 패널에서 이름을 누르면 간다)
    void selectCandidateFromScene() {
        const int32_t n = CAD_GetSelection(nullptr, 0);
        if (n <= 0 || n > 64) return;   // 많이 고른 건 후보지 하나를 누른 게 아니다
        std::vector<uint32_t> sel(static_cast<std::size_t>(n));
        CAD_GetSelection(sel.data(), static_cast<uint32_t>(n));
        std::vector<mj::Value> reg;
        std::string e;
        if (!site::loadCandidates(reg, &e) || reg.empty()) return;
        auto letterOfKey = [&](const std::string& a1) -> std::string {
            for (const auto& c : reg) if (!a1.empty() && c.str("a1") == a1) return c.str("letter");
            return {};
        };
        std::string L, data;
        if (sel.size() <= 2) {   // 후보지 지도의 핀·이름·건물
            for (uint32_t id : sel) {
                mj::Value t;
                if (!tagOf(id, "map", data) || !mj::parse(data, t) || t.str("letter").empty()) continue;
                L = t.str("letter");
                if (L != g_ui.sel) g_ui.ciLive.clear();
                g_ui.sel = L;
                g_ui.tab = "sites";
                g_ui.confirmRm.clear();
                // 한 번 누름은 패널만 — 그 건물로 가는 것은 더블클릭(onObjectDoubleClick · 12/14 사용자 "너무 바로 이동해버림")
                return;
            }
        }
        for (uint32_t id : sel) {   // 배치(바닥판·외곽선·가구)
            mj::Value t;
            if (tagOf(id, "interior", data) && mj::parse(data, t) && !(L = letterOfKey(t.str("a1"))).empty()) break;
        }
        if (L.empty()) {   // 건물 · 가상 상자
            std::set<uint32_t> want(sel.begin(), sel.end());
            const auto byA1 = sceneIdsByA1();   // 장면을 한 번만 훑는다
            for (const auto& c : reg) {
                const std::string a1 = c.str("a1");
                std::vector<uint32_t> ids;
                if (isVirtualKey(a1)) { if (const uint32_t m = vsiteMarker(a1)) ids.push_back(m); }
                else if (auto it = byA1.find(a1); it != byA1.end()) ids = it->second;
                for (uint32_t id : ids) if (want.count(id)) { L = c.str("letter"); break; }
                if (!L.empty()) break;
            }
        }
        if (L.empty() || L == g_ui.sel) return;
        g_ui.sel = L;
        g_ui.confirmRm.clear();
        g_ui.ciLive.clear();
        if (g_ui.solo) applySolo(false);
        if (g_ui.cut) applyCut(false);
    }

    void onPanelEvent(int kind, uint32_t id, void*) {
        if (g_docProbe) return;   // 돌아갈 탭을 찾느라 잠깐 켜 보는 중
        if (kind == CAD_EVENT_DOCUMENT_ACTIVATED || kind == CAD_EVENT_DOCUMENT_CLOSED) {   // 탭 바꿈 — 편집 탭인지 다시 보고, 다른 탭에서 고친 배치면 다시 배치
            g_editDoc.clear();
            syncLayoutOnTabChange();
            if (kind == CAD_EVENT_DOCUMENT_ACTIVATED) { applyMapTone(); applyRingWidth(false); }   // 지도 탭으로 오면 고른 지도 색
            refreshPanel();
            return;
        }
        if (kind == CAD_EVENT_OBJECTS_TRANSFORMED) {   // 이동 도구·기즈모·미니뷰 끌기·화살표 미세 이동·Ctrl+R 이 끝남 — 가구면 맞춰서 고정, 바닥·벽은 제자리
            queueFurnitureCheck();
            return;
        }
        if (kind == CAD_EVENT_SELECTION_CHANGED || kind == CAD_EVENT_COMMAND_ENDED) {
            checkOutlineEdits();   // 외곽선을 그립·pinsert·pdelete 로 고쳤으면 저장하고 다시 배치
            queueFurnitureCheck();  // 가구를 옮기거나 돌렸으면 맞춰서 고정(다음 틱 — 엔진 명령 마무리 뒤)
            if (kind == CAD_EVENT_SELECTION_CHANGED) { selectCandidateFromScene(); refreshPanel(); }   // 대상 건물 줄 · 장면에서 누른 후보지
            return;
        }
        if (kind != CAD_EVENT_PLUGIN_PANEL_INPUT || id != g_ui.item) return;
        char buf[2048];
        if (CAD_GetPluginPanelInput(buf, sizeof buf) < 0) return;
        mj::Value in;
        if (!mj::parse(buf, in)) return;
        std::string what = in.str("id");
        const mj::Value* v = in.get("v");
        const std::string text = v && v->kind == mj::Value::String ? v->s : std::string();
        if (what == "cands" && v && v->kind == mj::Value::Number) {   // 후보지 리스트 줄 번호 → 그 후보지 고르기
            const auto i = static_cast<std::size_t>(std::max(0.0, v->n));
            if (i < g_ui.candOrder.size()) what = "pick:" + g_ui.candOrder[i];
        }
        if (what == "mmap" && !text.empty()) {   // 패널 지도 핀·원 — 리스트 줄처럼: '누르면 이동' 켜짐 = 한 번에 그 건물로, 꺼짐 = 패널만(두 번 = 건물로)
            // (12/14 사용자 "미니뷰는 한번 클릭")
            if (text != g_ui.sel) g_ui.ciLive.clear();
            g_ui.sel = text;
            g_ui.tab = "sites";
            g_ui.confirmRm.clear();
            // 두 번 누름: 엔진의 dbl 또는 같은 핀을 0.45초 안에 다시 누름. 다른 핀을 처음 누르면 고르기 → 패널을 다시 그리면서
            // 엔진이 두 번째 누름에 dbl 을 붙이지 못하므로(맥 실제 마우스로 확인) 여기서도 센다
            static std::string lastPin;
            static std::chrono::steady_clock::time_point lastAt;
            const auto now = std::chrono::steady_clock::now();
            const bool quick = text == lastPin && now - lastAt < std::chrono::milliseconds(450);
            lastPin = text;
            lastAt = now;
            const mj::Value* d = in.get("dbl");
            const bool second = (d && d->b) || quick;
            if (g_ui.settings.moveOnPick) {
                // 첫 누름에 이미 갔으므로 두 번 누름의 두 번째는 넘긴다(같은 건물을 다시 배치하지 않게)
                if (!second) {
                    focusCandidate(text);
                    if (g_ui.solo) applySolo(false);
                    if (g_ui.cut) applyCut(false);
                }
            } else if (second) { focusCandidate(text); lastPin.clear(); }
        }
        else if (what == "addr") { g_ui.addr = text; startAddress(text); }
        else if (what == "tilesPre") { g_tilesPre = text; startPrefetch(text); }
        else if (what == "find") startAddress(g_ui.addr);
        else if (what == "radius" && v) g_ui.radius = std::round(v->n / 50.0) * 50.0;
        else if (what == "around") startAround(g_ui.radius, true);
        else if (what.size() > 1 && what[0] == 'c' && std::isdigit(static_cast<unsigned char>(what[1]))) {
            const std::size_t i = static_cast<std::size_t>(std::atoi(what.c_str() + 1));
            if (i < g_around.picked.size() && v) g_around.picked[i] = v->b;
            std::vector<Customer> on;
            for (std::size_t k = 0; k < g_around.list.size(); ++k) if (g_around.picked[k]) on.push_back(g_around.list[k]);
            highlightCustomers(on);
        }
        else if (what == "all" || what == "none") g_around.picked.assign(g_around.list.size(), what == "all");
        else if (what == "save") {
            std::vector<std::size_t> pick;
            for (std::size_t k = 0; k < g_around.picked.size(); ++k) if (g_around.picked[k]) pick.push_back(k);
            saveCustomers(pick);
        }
        else if (what == "floor") g_ui.floorText = text;
        else if (what == "concept") { if (!text.empty()) g_int.concept = text; panelPlace(); }
        else if (what == "place") panelPlace();
        else if (what == "clear") {
            uint32_t b = 0;
            std::string a1, label;
            int floors = 1;
            if (interiorTarget(b, a1, label, floors)) clearInteriorOf(b, a1, label);
            else if (!g_int.a1.empty()) clearInteriorOf(g_int.building, g_int.a1, g_int.label);
        }
        else if (what == "report") writeReportTo(defaultReportPath());
        else if (what.rfind("tab:", 0) == 0) g_ui.tab = what.substr(4);
        else if (what == "moveOnPick" && v) { g_ui.settings.moveOnPick = v->b; saveSettingsOrSay("[후보지]"); }
        else if (what.rfind("cmp:", 0) == 0) {
            const std::string L = what.substr(4);
            const bool on = v && v->b;
            setCompareFlags([&](const std::string& x, bool cur, bool) { return x == L ? on : cur; });
            startCmpAnim();
        }
        else if (what == "cmpAll" || what == "cmpNone") {
            const bool on = what == "cmpAll";
            setCompareFlags([&](const std::string&, bool, bool) { return on; });
            if (on) startCmpAnim();
        }
        else if (what.rfind("pick:", 0) == 0) {
            g_ui.sel = what.substr(5);
            g_ui.tab = "sites";
            g_ui.confirmRm.clear();
            g_ui.ciLive.clear();
            if (g_ui.settings.moveOnPick) focusCandidate(g_ui.sel);   // 끄면 패널만 — 시점은 "건물로 가기"로
            if (g_ui.solo) applySolo(!g_ui.settings.moveOnPick);      // 옮겼으면 시점은 이미 그 건물
            if (g_ui.cut) applyCut(false);
        }
        else if (what == "ringWidth" && v && v->kind == mj::Value::Number) {
            if (in.get("live")) return;   // 끄는 중엔 건너뛰고 놓을 때 한 번
            g_ui.settings.ringWidth = std::clamp(std::round(v->n * 10) / 10, 0.0, 3.0);
            saveSettingsOrSay("[지도]");
            if (activeIsMap()) applyRingWidth(true);
            else print("[지도] 원 굵기 — 후보지 지도 탭에서 바뀝니다");
        }
        else if (what == "groundView" && v) {
            int g = v->kind == mj::Value::Number ? static_cast<int>(v->n) : v->kind == mj::Value::String ? std::atoi(v->s.c_str()) : 0;
            g_ui.settings.groundView = std::clamp(g, 0, 2);
            saveSettingsOrSay("[지도]");
            if (activeIsMap()) applyGroundLayers();
            else print("[지도] 지형 색 — 후보지 지도 탭에서 바뀝니다");
        }
        else if (what == "contours" && v) {
            g_ui.settings.contours = v->b;
            saveSettingsOrSay("[지도]");
            if (activeIsMap()) applyGroundLayers();
        }
        else if (what == "groundScale" && v && v->kind == mj::Value::Number) {
            if (in.get("live")) return;   // 놓을 때 한 번
            const double g = std::clamp(std::round(v->n), 1.0, 5.0);
            if (g == g_ui.settings.groundScale) return;
            g_ui.settings.groundScale = g;
            saveSettingsOrSay("[지도]");
            if (findMapDoc() >= 0) { print("[지도] 높이 " + std::to_string(static_cast<int>(g)) + "배로 다시 그립니다"); startMap(); }
        }
        else if (what == "mapAlpha" && v && v->kind == mj::Value::Number) {
            if (in.get("live")) return;   // 끄는 중엔 건너뛰고 놓을 때 한 번(배경 객체가 수천 개)
            g_mapAlpha = std::clamp(v->n, 0.0, 1.0);
            if (activeIsMap()) applyMapTone();
            else print("[지도] 지도 투명도 " + std::to_string(static_cast<int>(std::lround(g_mapAlpha * 100))) + "% — 후보지 지도 탭에서 바뀝니다");
        }
        else if (what == "cut" && v) { g_ui.cut = v->b; applyCut(g_ui.cut); if (!g_ui.cut) print("[위층 잘라 보기] 껐습니다 — 단면을 풀었습니다"); }
        else if (what == "solo" && v) { g_ui.solo = v->b; applySolo(g_ui.solo); if (!g_ui.solo) print("[그 공간만] 껐습니다 — 숨긴 것을 되살렸습니다"); }
        else if (what == "mini" && text == "moved") {   // 미니뷰 안에서 끌어 옮김 — 가구만, 바닥·벽·외곽선은 되돌린다
            const uint32_t obj = static_cast<uint32_t>(in.num("obj"));
            std::string data;
            mj::Value t;
            const bool ours = tagOf(obj, "interior", data) && mj::parse(data, t);
            const std::string cat = ours ? t.str("cat") : std::string();
            // 바닥·벽·바닥판·칸막이는 가구 검사가 제자리로 돌리거나(칸막이 = 방 크기) — 옮김 알림과 겹쳐 두 번 되돌리지 않게 Undo 는 쓰지 않는다
            if (ours && (cat == "wall" || cat == "floor" || t.get("program"))) queueFurnitureCheck();
            else if (ours && (t.get("outline") || t.get("marker"))) {
                CAD_Post([](void*) { CAD_Undo(); }, nullptr);
                print("[미니뷰] 바닥·벽·외곽선은 제자리에 둡니다 — 가구를 끌어 옮기세요(외곽선은 장면에서 그립으로)");
            } else if (ours)
                queueFurnitureCheck();   // 맞춰서 고정 — 값을 바꿔 다시 배치해도 그 자리
        }
        else if (what.rfind("ci:", 0) == 0 && !g_ui.sel.empty()) {
            const std::string k = what.substr(3), L = g_ui.sel;
            bool changed = false;
            if (k == "reset") changed = editCustom(L, [](mj::Value& cu) { cu = mj::Value(); });
            else if (k == "unpin") {
                std::vector<mj::Value> reg;
                std::size_t at = 0;
                if (findCandidate(L, reg, at)) {
                    const std::string fl = std::to_string(std::max(1, static_cast<int>(reg[at].num("floor", 1))));
                    changed = editCustom(L, [&](mj::Value& cu) {
                        if (mj::Value* all = const_cast<mj::Value*>(cu.get("pins")); all && all->kind == mj::Value::Object) {
                            all->erase(fl);
                            if (all->o.empty()) cu.erase("pins");
                        }
                    });
                    if (changed) print("[가구] " + L + " " + fl + "층 고정을 모두 풀었습니다 — 가게 글대로 다시 배치합니다");
                }
            }
            else if (v && v->kind == mj::Value::Number && k != "theme") {
                if (in.get("live")) g_ui.ciLive[what] = v->n;   // 끄는 중 — 놓을 때 저장·배치
                else {
                    g_ui.ciLive.erase(what);
                    const double x = v->n;
                    changed = editCustom(L, [&](mj::Value& cu) {
                        if (k.rfind("room:", 0) == 0) {
                            mj::Value rooms = cu.get("rooms") && cu.get("rooms")->kind == mj::Value::Object ? *cu.get("rooms") : mj::Value::object();
                            rooms.set(k.substr(5), mj::Value::of(std::round(x)));
                            cu.set("rooms", std::move(rooms));
                        } else if (k.rfind("roomW:", 0) == 0) {
                            mj::Value ws = cu.get("roomW") && cu.get("roomW")->kind == mj::Value::Object ? *cu.get("roomW") : mj::Value::object();
                            ws.set(k.substr(6), mj::Value::of(std::round(x * 10) / 10));
                            cu.set("roomW", std::move(ws));
                        } else if (k == "roomD") cu.set("roomD", mj::Value::of(std::round(x * 10) / 10));
                        else if (k == "hallWant") cu.set("hallWant", mj::Value::of(std::round(x)));
                        else if (k == "hallClear") cu.set("hallClear", mj::Value::of(std::round(x * 10) / 10));
                    });
                }
            }
            else if (k == "lounge" && v && v->kind == mj::Value::Bool) changed = editCustom(L, [&](mj::Value& cu) { cu.set("lounge", mj::Value::flag(v->b)); });
            else if (k == "theme" && v) {
                std::string t = text;
                const auto opts = site::themeOptions();
                if (v->kind == mj::Value::Number && v->n >= 0 && v->n < opts.size()) t = opts[static_cast<std::size_t>(v->n)].first;
                changed = editCustom(L, [&](mj::Value& cu) { if (t.empty()) cu.erase("theme"); else cu.set("theme", mj::Value::of(t)); });
            }
            if (changed) startAnalysis(true, L, true);
        }
        else if (what == "ie:open" && !g_ui.sel.empty()) openInteriorTab(g_ui.sel);
        else if (what.rfind("ie:", 0) == 0) {   // 인테리어 편집 탭
            EditTab et;
            const bool inEdit = activeEditTab(et);
            const std::string L = inEdit ? et.letter : g_ui.sel;
            const std::string k = what.substr(3);
            if (k == "back") {
                if (inEdit) g_placeOnReturn = et.letter;
                const int d = inEdit ? backDocOf(et) : firstSiteDoc();
                if (d >= 0) {
                    CAD_ActivateDocument(d);
                    onPanelEvent(CAD_EVENT_DOCUMENT_ACTIVATED, 0, nullptr);   // 찾는 동안 막아 둔 탭 바꿈 일을 한 번
                }
                else print("[인테리어] 돌아갈 상권 탭이 없습니다");
            }
            else if (L.empty()) print("[인테리어] 후보지를 고르세요");
            else if (k == "entry") onEntryPick(nullptr);
            else if (k == "rot") {
                std::vector<mj::Value> reg;
                std::size_t at = 0;
                int cur = 0;
                if (findCandidate(L, reg, at))
                    if (const mj::Value* cu = reg[at].get("custom"))
                        if (const mj::Value* o = cu->get("orient")) cur = std::max(0, static_cast<int>(o->num("entry", 0)));
                static const int next[4] = {3, 2, 0, 1};   // 짧은①→긴②→짧은②→긴①→짧은① (시계 방향으로 한 변씩)
                const int nx = next[cur & 3];
                print(std::string("[인테리어] 입구 = ") + sideName(nx));
                editOrient(L, [&](mj::Value& o) { if (nx == 0) o.erase("entry"); else o.set("entry", mj::Value::of(static_cast<double>(nx))); });
            }
            else if (k == "flip" && v && v->kind == mj::Value::Bool)
                editOrient(L, [&](mj::Value& o) { if (v->b) o.set("flip", mj::Value::flag(true)); else o.erase("flip"); });
            else if (k == "hall" && v) {
                int h = std::atoi(text.c_str());
                if (v->kind == mj::Value::Number) h = static_cast<int>(v->n);
                else if (v->kind == mj::Value::String) h = std::atoi(v->s.c_str());
                h = std::clamp(h, 0, 2);
                editOrient(L, [&](mj::Value& o) { if (h == 0) o.erase("hall"); else o.set("hall", mj::Value::of(static_cast<double>(h))); });
            }
            else if (k == "orientReset") editOrient(L, [](mj::Value& o) { o = mj::Value::object(); });
            else if (k.rfind("add:", 0) == 0) {
                std::vector<mj::Value> reg;
                std::size_t at = 0;
                if (findCandidate(L, reg, at)) {
                    const auto pal = paletteFor(withCustom(panelProgram(), reg[at].get("custom")));
                    const std::size_t i = static_cast<std::size_t>(std::atoi(k.c_str() + 4));
                    if (i < pal.size()) startPalette(L, pal[i]);
                }
            }
            else if (k == "aisleHl" && v && v->kind == mj::Value::Bool) g_aisleHl = v->b;
            else if (k == "varSave" || k.rfind("varLoad:", 0) == 0 || k.rfind("varDel:", 0) == 0) variantAction(L, k);
            else if (k == "aisleSel" && !g_aisleIds.empty()) {
                std::vector<uint32_t> alive;
                for (uint32_t id : g_aisleIds) { bool ex = false; if (CAD_ObjectExists(id, &ex) == CAD_OK && ex) alive.push_back(id); }
                if (!alive.empty()) CAD_SetSelection(alive.data(), static_cast<uint32_t>(alive.size()), CAD_SELECT_REPLACE);
            }
            else if (k == "top" || k == "iso") {
                std::vector<mj::Value> reg;
                std::size_t at = 0;
                uint32_t plate = 0;
                if (findCandidate(L, reg, at))
                    interiorIdsOf(reg[at].str("a1"), std::max(1, static_cast<int>(reg[at].num("floor", 1))), allObjectIds(), &plate);
                CAD_GeVec3 a{}, b{};
                CAD_SetView(k == "top" ? CAD_VIEW_TOP : CAD_VIEW_ISOMETRIC);
                if (plate && CAD_GetBoundsWorld(plate, &a, &b) == CAD_OK) {
                    if (k == "iso") b.z += 2700.0;
                    zoomToBounds(a, b, 0.08);
                }
            }
        }
        else if (what == "go") focusCandidate(g_ui.sel);
        else if (what == "map") startMap();
        else if (what == "rm") {
            if (g_ui.confirmRm != g_ui.sel) g_ui.confirmRm = g_ui.sel;
            else { removeCandidate(g_ui.sel); g_ui.confirmRm.clear(); g_ui.sel.clear(); }
        }
        else if (what.size() > 2 && what.rfind("fl", 0) == 0 && std::isdigit(static_cast<unsigned char>(what[2]))) setCandidateFloor(g_ui.sel, std::atoi(what.c_str() + 2));
        else if (what == "selFloor") { if (std::atoi(text.c_str()) > 0) setCandidateFloor(g_ui.sel, std::atoi(text.c_str())); }
        else if (what.size() > 1 && what[0] == 'k' && std::isdigit(static_cast<unsigned char>(what[1])) && v) {
            toggleCustomer(g_ui.sel, static_cast<std::size_t>(std::atoi(what.c_str() + 1)), v->b);
        }
        else if (what == "store") {
            if (!text.empty() && text != g_ui.settings.concept) {
                g_ui.settings.concept = text;
                std::string err;
                if (!site::saveSettings(g_ui.settings, &err)) print("[가게] 설정을 못 썼습니다: " + err);
            }
            startAnalysis(false);
        }
        else if (what == "industry" || what == "indAuto" || what.rfind("ind:", 0) == 0) {
            std::string pick;          // 정한 소분류("" = 컨셉에서 자동)
            bool decided = true;
            if (what == "indAuto") {}
            else if (what != "industry") pick = what.substr(4);
            else {
                std::string w = text;
                while (!w.empty() && std::isspace(static_cast<unsigned char>(w.back()))) w.pop_back();
                while (!w.empty() && std::isspace(static_cast<unsigned char>(w.front()))) w.erase(w.begin());
                if (!w.empty()) {
                    const auto ms = site::matchIndustry(w);
                    if (ms.empty()) {
                        decided = false;
                        g_ui.indChoices.clear();
                        print("[가게] '" + w + "' 에 맞는 업종이 없습니다 — 예: 치킨 · 국밥 · 편의점 · 입시학원 · 미용실");
                        CAD_ShowMessage("맞는 업종이 없습니다", 3.0);
                    } else if (ms.front().sure || ms.size() == 1) pick = ms.front().cls;
                    else {
                        decided = false;
                        g_ui.indWord = w;
                        g_ui.indChoices.assign(ms.begin(), ms.begin() + std::min<std::size_t>(ms.size(), 6));
                        std::string list;
                        for (const auto& m : g_ui.indChoices) list += (list.empty() ? "" : " · ") + m.cls;
                        print("[가게] '" + w + "' — 여럿이 맞습니다, ④ 에서 고르세요: " + list);
                    }
                }
            }
            if (decided && (pick.empty() || site::isShopClass(pick))) {
                g_ui.indChoices.clear();
                g_ui.indWord.clear();
                if (pick != g_ui.settings.industry) {
                    g_ui.settings.industry = pick;
                    saveSettingsOrSay("[가게]");
                }
                print(pick.empty() ? std::string("[가게] 업종은 컨셉 글에서 자동으로 — 분석 줄의 '경쟁 …' 이 센 업종입니다")
                                   : "[가게] 업종: " + pick + " (" + site::shopClassBig(pick) + ") — 이걸로 경쟁 가게를 셉니다");
                startAnalysis(false);
            }
        }
        else if (what == "analyze") startAnalysis(false);
        else if (what == "aiKey") aiKeyFromClipboard();
        else if (what == "aiToggle") { g_ui.settings.useClaude = !g_ui.settings.useClaude; saveSettingsOrSay("[Claude]"); print("[Claude] " + aiStatus()); }
        else if (what == "sexF" || what == "sexM" || what == "sexA") {
            g_ui.settings.audience.sex = what == "sexF" ? 2 : what == "sexM" ? 1 : 0;
            std::string err;
            if (!site::saveSettings(g_ui.settings, &err)) print("[고객] 설정을 못 썼습니다: " + err);
        }
        else if ((what == "ageMin" || what == "ageMax") && v && v->kind == mj::Value::Number) {
            site::Audience& au = g_ui.settings.audience;
            const int a = static_cast<int>(std::lround(v->n));
            if (what == "ageMin") { au.ageMin = a; au.ageMax = std::max(au.ageMax, a); }
            else { au.ageMax = a; au.ageMin = std::min(au.ageMin, a); }
            std::string err;
            if (!in.get("live") && !site::saveSettings(g_ui.settings, &err)) print("[고객] 설정을 못 썼습니다: " + err);
        }
        else if (v && v->kind == mj::Value::Number &&
                 (what == "wTarget" || what == "wComp" || what == "wNear" || what == "wScale" || what == "wAccess" || what == "ratePublic" || what == "rateCorp" ||
                  what == "targetRate" || what == "joinRate" || what == "residentRate")) {
            site::Settings& st = g_ui.settings;
            if (what == "wTarget") st.wTarget = std::round(v->n);
            else if (what == "wComp") st.wComp = std::round(v->n);
            else if (what == "ratePublic") st.ratePublic = std::round(v->n) / 100.0;
            else if (what == "rateCorp") st.rateCorp = std::round(v->n) / 100.0;
            else if (what == "wNear") st.wNear = std::round(v->n);
            else if (what == "wScale") st.wScale = std::round(v->n);
            else if (what == "wAccess") st.wAccess = std::round(v->n);
            else if (what == "targetRate") st.targetRate = std::round(v->n) / 100.0;
            else if (what == "residentRate") st.residentRate = std::round(v->n) / 100.0;
            else st.joinRate = std::round(v->n * 10.0) / 1000.0;
            std::string err;
            if (!in.get("live") && !site::saveSettings(st, &err)) print("[후보지] 설정을 못 썼습니다: " + err);   // 놓을 때 한 번 저장
        }
        refreshPanel();
    }

    void onPanelOpen(void*) {
        if (g_ui.item) CAD_SetEnginePanelState(("plugin:" + std::to_string(g_ui.item)).c_str(), "{\"open\":true}");
        refreshPanel();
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
    CAD_RegisterCommand("sitetiles", "이 지역 미리 받기", &onSiteTiles, nullptr, g_id);

    CAD_AddUiItem(0, "상권", "주소 찾기",      "addr",     "", g_id, nullptr);
    CAD_AddUiItem(0, "상권", "주소 자료 폴더", "addrdata", "", g_id, nullptr);
    if (CAD_RegisterCommand("around",   "주변 고객",      &onAround,   nullptr, g_id) != CAD_OK) return false;
    if (CAD_RegisterCommand("sites",      "후보지 목록",   &onSites,      nullptr, g_id) != CAD_OK) return false;
    if (CAD_RegisterCommand("siterm",     "후보지 빼기",   &onSiteRemove, nullptr, g_id) != CAD_OK) return false;
    if (CAD_RegisterCommand("sitereport", "비교 보고서",   &onSiteReport, nullptr, g_id) != CAD_OK) return false;
    CAD_AddUiItem(0, "상권", "후보지 목록", "sites",      "", g_id, nullptr);
    CAD_AddUiItem(0, "상권", "후보지 빼기", "siterm",     "", g_id, nullptr);
    CAD_AddUiItem(0, "상권", "비교 보고서", "sitereport", "", g_id, nullptr);
    CAD_AddUiItem(3, "상권/후보지", "목록",   "sites",      "", g_id, nullptr);
    CAD_AddUiItem(3, "상권/후보지", "보고서", "sitereport", "", g_id, nullptr);
    CAD_AddUiItem(0, "상권", "주변 고객",      "around",   "", g_id, nullptr);
    CAD_AddUiItem(3, "상권/찾기", "주소", "addr", "", g_id, nullptr);
    CAD_AddUiItem(3, "상권/분석", "주변 고객", "around", "", g_id, nullptr);
    if (CAD_RegisterCommand("interior",      "층 배치",      &onInterior,      nullptr, g_id) != CAD_OK) return false;
    if (CAD_RegisterCommand("interiorclear", "층 배치 지우기", &onInteriorClear, nullptr, g_id) != CAD_OK) return false;
    if (CAD_RegisterCommand("sitepanel",     "상권 패널",    &onPanelOpen,     nullptr, g_id) != CAD_OK) return false;
    if (CAD_RegisterCommand("siteanalyze",   "가게 분석",    &onSiteAnalyze,   nullptr, g_id) != CAD_OK) return false;
    if (CAD_RegisterCommand("siteaudience",  "고객 성별·연령", &onSiteAudience, nullptr, g_id) != CAD_OK) return false;
    if (CAD_RegisterCommand("siteai",        "Claude 연동",   &onSiteAi,       nullptr, g_id) != CAD_OK) return false;
    if (CAD_RegisterCommand("sitego",        "후보지로 가기",  &onSiteGo,       nullptr, g_id) != CAD_OK) return false;
    CAD_AddUiItem(0, "상권", "후보지로 가기(층)", "sitego", "", g_id, nullptr);
    if (CAD_RegisterCommand("siteoutline",   "외곽선 보정",  &onOutline,      nullptr, g_id) != CAD_OK) return false;
    CAD_AddUiItem(0, "상권", "외곽선 보정(그립)", "siteoutline", "", g_id, nullptr);
    CAD_RegisterCommand("siteoutlineedit",  "외곽선 고치기",   &onOutlineEdit,  nullptr, g_id);
    CAD_RegisterCommand("siteoutlinereset", "외곽선 원래대로", &onOutlineReset, nullptr, g_id);
    CAD_RegisterCommand("siteptadd",        "외곽 점 넣기",    &onPointAdd,     nullptr, g_id);
    CAD_RegisterCommand("siteptdel",        "외곽 점 빼기",    &onPointDel,     nullptr, g_id);
    CAD_RegisterCommand("sitefurnturn",  "가구 90° 돌리기",     &onFurnTurn,   nullptr, g_id);
    CAD_RegisterCommand("sitefurnwall",  "가구 벽에 붙이기",    &onFurnWall,   nullptr, g_id);
    CAD_RegisterCommand("sitefurncopy",  "가구 복제",           &onFurnCopy,   nullptr, g_id);
    CAD_RegisterCommand("sitefurndel",   "가구 빼기",           &onFurnRemove, nullptr, g_id);
    CAD_RegisterCommand("sitefurnreset", "가구 원래 자리로",    &onFurnReset,  nullptr, g_id);
    CAD_RegisterCommand("siteentry",     "입구 벽 고르기",      &onEntryPick,  nullptr, g_id);
    CAD_RegisterCommand("siteinterior",  "인테리어 편집 탭",    &onInteriorTab, nullptr, g_id);
    // 배치 객체 우클릭 메뉴(엔진 kind 7) · 더블클릭 알림 — 아직 없는 엔진이면 조용히 건너뛴다(명령·그립은 그대로 쓴다)
    {
        bool menu = true;
        const std::string on = std::string(kOwner) + "/interior";
        const char* items[][2] = {{"90° 돌리기(가구)", "sitefurnturn"}, {"벽에 붙이기(가구)", "sitefurnwall"}, {"복제(가구)", "sitefurncopy"},
                                  {"빼기(가구)", "sitefurndel"}, {"원래 자리로(가구 고정 풀기)", "sitefurnreset"}, {"외곽선 고치기", "siteoutlineedit"}, {"점 넣기(클릭한 자리)", "siteptadd"},
                                  {"점 빼기(클릭한 점)", "siteptdel"}, {"원래 윤곽으로", "siteoutlinereset"}};
        for (const auto& it : items) if (CAD_AddUiItem(7, on.c_str(), it[0], it[1], nullptr, g_id, nullptr) != CAD_OK) menu = false;
        uint32_t h = 0;
        const bool dbl = CAD_AddEventListener(kEventDoubleClick, &onObjectDoubleClick, nullptr, g_id, &h) == CAD_OK;
        if (!menu || !dbl)
            std::printf("[SitePlugin] 이 엔진에서는 아직 못 씁니다: %s%s%s — 외곽선은 siteoutline·그립으로 고치세요\n", menu ? "" : "객체 우클릭 메뉴",
                        !menu && !dbl ? " · " : "", dbl ? "" : "더블클릭");
    }
    CAD_AddUiItem(0, "상권", "Claude 연동(키·끄기)", "siteai", "", g_id, nullptr);
    CAD_AddUiItem(0, "상권", "고객 성별·연령대", "siteaudience", "", g_id, nullptr);
    CAD_AddUiItem(0, "상권", "가게 분석(모든 후보지)", "siteanalyze", "", g_id, nullptr);
    CAD_AddUiItem(3, "상권/후보지", "가게 분석", "siteanalyze", "", g_id, nullptr);
    CAD_AddUiItem(0, "상권", "층 배치",        "interior",      "", g_id, nullptr);
    CAD_AddUiItem(0, "상권", "층 배치 지우기", "interiorclear", "", g_id, nullptr);
    CAD_AddUiItem(0, "상권", "상권 패널",      "sitepanel",     "", g_id, nullptr);
    CAD_AddUiItem(3, "상권/분석", "층 배치", "interior", "", g_id, nullptr);
    CAD_AddUiItem(3, "상권/찾기", "패널", "sitepanel", "", g_id, nullptr);
    // 패널 — 엔진이 그 줄 목록을 그린다. 입력·선택 바뀜을 듣는다(언로드 때 엔진이 같이 지운다)
    if (CAD_AddUiItem(4, "right", "상권", nullptr, nullptr, g_id, &g_ui.item) != CAD_OK) {
        g_ui.item = 0;
        std::printf("[SitePlugin] 패널을 못 만들었습니다: %s\n", lastError().c_str());
    } else if (CAD_AddEventListener(CAD_EVENT_PLUGIN_PANEL_INPUT | CAD_EVENT_SELECTION_CHANGED | CAD_EVENT_COMMAND_ENDED | CAD_EVENT_DOCUMENT_ACTIVATED |
                                        CAD_EVENT_DOCUMENT_CLOSED | CAD_EVENT_OBJECTS_TRANSFORMED, &onPanelEvent, nullptr, g_id,
                                    &g_ui.listener) != CAD_OK) {
        std::printf("[SitePlugin] 패널 입력을 못 듣습니다: %s\n", lastError().c_str());
    }
    g_ui.settings = site::loadSettings();
    configureTiles();   // 칸 방식(숨김 설정) — 켜져 있으면 자료 폴더 대신 엮은 파일
    site::setPopulationFolders(loadDirs());   // 주민등록 인구(고객 성별·연령대)
    if (site::geo::enabled()) {
        g_tilesGen = site::geo::generation();
        dataIndex();
        std::printf("[SitePlugin] 칸 방식 — 칸 자료 %s · 엮은 파일 %s\n", site::geo::source().c_str(), site::geo::builtFolder().c_str());
    } else {   // 다운로드 폴더에 새 지역 zip 이 있으면 바로 푼다
        const auto idx = dataIndex();
        auto zips = site::findNewZips(idx, loadDirs());
        // 없는 지도 자료는 GitHub 에서(진행바는 패널) — 다운로드 폴더 zip 을 다 푼 뒤에(푼 것은 직접 넣은 자료라 그 시도 묶음은 안 받는다.
        // 같이 돌면 같은 날짜 폴더에 원본과 시·군 묶음이 겹쳐 건물을 두 번 센다)
        if (!zips.empty()) startImport(std::move(zips), [] { startDataPacks(); refreshPanel(); });
        else startDataPacks();
    }
    refreshPanel();

    std::printf("[SitePlugin] 로드됨 (id=%u) · 자료 폴더 %zu곳 · 시도 %s\n", g_id, loadDirs().size(), g_dataSummary.c_str());
    return true;
}

LOT_PLUGIN_ABI_EXPORT void CAD_PluginUnload(void) {
    g_ui.solo = false;
    soloRestoreHere();   // 그 공간만 보기로 숨긴 것을 되살리고 나간다
    g_ui.cut = false;
    cutOff();            // 위층 잘라 보기로 건 단면도 풀고 나간다
    g_cancel = true;
    g_baseCancel = true;
    site::stopPacks();   // 받는 중이면 curl 을 끊고 기다린다
    if (g_worker.joinable()) g_worker.join();
    if (g_baseThread.joinable()) g_baseThread.join();
    g_choices.clear();
    std::printf("[SitePlugin] 언로드됨\n");
}

}  // extern "C"

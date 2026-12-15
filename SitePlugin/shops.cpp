#include "shops.h"

#include "regions.h"
#include "shop_classes.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <set>

#ifndef _WIN32
#include <spawn.h>
#include <sys/wait.h>
extern char** environ;
#endif

namespace fs = std::filesystem;

namespace { constexpr double kPi = 3.14159265358979323846; }

namespace site {

namespace {
    const char* kPrefix = "소상공인시장진흥공단_상가(상권)정보_";

    // 파일 이름의 시도 이름 → 코드들
    std::vector<std::string> sidosOfName(const std::string& n) {
        if (n == "전남광주") return {"29", "46"};
        const std::string c = sidoOfWord(n);
        if (!c.empty()) return {c};
        return {};
    }

    // 따옴표 CSV 한 줄 → 칸들(줄 안의 줄바꿈은 상가정보에 없다)
    void splitCsv(const std::string& line, std::vector<std::string>& out) {
        out.clear();
        std::string cur;
        bool q = false;
        for (std::size_t i = 0; i < line.size(); ++i) {
            const char c = line[i];
            if (q) {
                if (c == '"') {
                    if (i + 1 < line.size() && line[i + 1] == '"') { cur += '"'; ++i; }
                    else q = false;
                } else cur += c;
            } else if (c == '"') q = true;
            else if (c == ',') { out.push_back(std::move(cur)); cur.clear(); }
            else if (c != '\r') cur += c;
        }
        out.push_back(std::move(cur));
    }

    // 소분류 칸(8번째)만 빨리 — 따옴표 안 쉼표를 건너뛰며
    bool fieldAt(const std::string& line, int index, std::string& out) {
        int k = 0;
        bool q = false;
        std::size_t start = 0;
        for (std::size_t i = 0; i <= line.size(); ++i) {
            const char c = i < line.size() ? line[i] : ',';
            if (c == '"') { q = !q; continue; }
            if (c == ',' && !q) {
                if (k == index) {
                    std::size_t a = start, b = i;
                    if (a < b && line[a] == '"') ++a;
                    if (b > a && line[b - 1] == '"') --b;
                    out.assign(line, a, b - a);
                    return true;
                }
                ++k;
                start = i + 1;
            }
        }
        return false;
    }
}  // namespace

std::vector<ShopFile> findShopFiles(const std::vector<std::string>& folders) {
    std::map<std::string, ShopFile> best;   // 시도 이름 → 가장 새 달
    for (const auto& folder : folders) {
        std::error_code ec;
        const fs::path root = fs::u8path(folder);
        if (!fs::is_directory(root, ec)) continue;
        for (fs::recursive_directory_iterator it(root, fs::directory_options::skip_permission_denied, ec), end; it != end; it.increment(ec)) {
            if (ec) break;
            if (it.depth() > 2) { it.disable_recursion_pending(); continue; }
            if (it->is_directory(ec)) {
                const std::string n = it->path().filename().u8string();
                if (n.size() > 5 && n.compare(n.size() - 5, 5, ".part") == 0) it.disable_recursion_pending();
                continue;
            }
            const std::string name = it->path().filename().u8string();
            if (name.rfind(kPrefix, 0) != 0) continue;
            std::string ext = it->path().extension().u8string();
            for (char& c : ext) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            if (ext != ".csv") continue;
            // <시도>_<YYYYMM>.csv
            const std::string rest = it->path().stem().u8string().substr(std::strlen(kPrefix));
            const auto us = rest.rfind('_');
            if (us == std::string::npos) continue;
            const std::string sido = rest.substr(0, us), month = rest.substr(us + 1);
            ShopFile f{it->path().u8string(), month, sidosOfName(sido)};
            if (f.sidos.empty()) continue;
            auto& b = best[sido];
            if (b.path.empty() || f.month > b.month) b = f;
        }
    }
    std::vector<ShopFile> out;
    for (auto& [k, f] : best) out.push_back(f);
    return out;
}

std::vector<ShopFile> shopFilesFor(const std::vector<ShopFile>& all, const std::string& sidoCode) {
    // 반경(최대 몇 km)이 시도 경계를 넘을 만한 이웃 — 수도권 · 부울경 · 대구경북 · 광주전남 · 충청권 · 전북
    static const std::vector<std::set<std::string>> groups = {
        {"11", "41", "28"}, {"26", "31", "48"}, {"27", "47"}, {"29", "46"}, {"30", "36", "43", "44"}, {"52", "46", "44"}, {"51", "41", "43"},
    };
    std::set<std::string> want{sidoCode};
    for (const auto& g : groups) if (g.count(sidoCode)) want.insert(g.begin(), g.end());
    std::vector<ShopFile> out;
    for (const auto& f : all)
        for (const auto& s : f.sidos) if (want.count(s)) { out.push_back(f); break; }
    return out;
}

std::vector<CompetitorClass> competitorClasses(const InteriorProgram& prog) {
    static const std::vector<std::pair<std::vector<const char*>, CompetitorClass>> map = {
        {{"필라테스", "요가"}, {"필라테스·요가", "요가/필라테스 학원"}},
        {{"헬스", "피트니스", "트레이닝", "PT샵", "GYM"}, {"헬스장", "헬스장"}},
        {{"카페", "커피", "베이커리", "디저트"}, {"카페", "카페"}},
        {{"네일"}, {"네일숍", "네일숍"}},
        {{"미용실", "헤어", "살롱"}, {"미용실", "미용실"}},
        {{"피부관리", "피부", "에스테틱", "관리실", "기기실"}, {"피부 관리실", "피부 관리실"}},
        {{"마사지", "스파"}, {"마사지", "마사지/안마"}},
    };
    std::vector<CompetitorClass> out;
    for (const auto& w : prog.recognized)
        for (const auto& entry : map)
            for (const char* x : entry.first) {
                const CompetitorClass& cc = entry.second;
                if (w == x && std::none_of(out.begin(), out.end(), [&](const CompetitorClass& o) { return o.cls == cc.cls; })) out.push_back(cc);
            }
    return out;
}

// ── 업종 ───────────────────────────────────────────────────────────────────
namespace {
    // 흔한 말 → 소분류(이름에 그 말이 없는 것만 — 이름에 있으면 아래 부분 맞춤으로 잡힌다)
    const std::vector<std::pair<std::vector<const char*>, const char*>>& industryWords() {
        static const std::vector<std::pair<std::vector<const char*>, const char*>> t = {
            {{"국밥", "순대국", "해장국", "감자탕", "찌개", "설렁탕", "곰탕", "삼계탕"}, "국/탕/찌개류"},
            {{"고깃집", "삼겹살", "갈비", "목살", "돼지갈비"}, "돼지고기 구이/찜"},
            {{"한우", "소고기", "소갈비", "등심"}, "소고기 구이/찜"},
            {{"술집", "이자카야", "포차", "포장마차", "주점", "와인바", "바"}, "요리 주점"},
            {{"호프", "맥주", "펍"}, "생맥주 전문"},
            {{"분식", "김밥", "떡볶이", "만두"}, "김밥/만두/분식"},
            {{"빵집", "베이커리", "제과", "도넛"}, "빵/도넛"},
            {{"초밥", "스시", "오마카세", "회"}, "일식 회/초밥"},
            {{"짜장", "짬뽕", "중식", "중화요리"}, "중국집"},
            {{"돈가스", "돈까스", "카레", "덮밥"}, "일식 카레/돈가스/덮밥"},
            {{"라멘", "우동", "소바"}, "일식 면 요리"},
            {{"쌀국수", "베트남"}, "베트남식 전문"},
            {{"햄버거", "수제버거"}, "버거"},
            {{"샐러드", "샌드위치", "토스트", "포케"}, "토스트/샌드위치/샐러드"},
            {{"마라탕", "훠궈", "마라"}, "마라탕/훠궈"},
            {{"족발", "보쌈"}, "족발/보쌈"},
            {{"곱창", "막창", "대창"}, "곱창 전골/구이"},
            {{"닭갈비", "오리", "찜닭"}, "닭/오리고기 구이/찜"},
            {{"칼국수", "국수", "잔치국수"}, "국수/칼국수"},
            {{"냉면", "밀면"}, "냉면/밀면"},
            {{"파스타", "스테이크", "이탈리안"}, "파스타/스테이크"},
            {{"한식", "한정식", "백반", "식당", "밥집"}, "백반/한정식"},
            {{"커피", "디저트", "카페"}, "카페"},
            {{"빙수", "아이스크림", "젤라또"}, "아이스크림/빙수"},
            {{"떡집", "떡"}, "떡/한과"},
            {{"헬스", "피트니스", "GYM", "PT샵", "트레이닝"}, "헬스장"},
            {{"필라테스", "요가"}, "요가/필라테스 학원"},
            {{"네일"}, "네일숍"},
            {{"미용", "헤어", "살롱"}, "미용실"},
            {{"피부관리", "에스테틱", "피부"}, "피부 관리실"},
            {{"마사지", "스파", "안마"}, "마사지/안마"},
            {{"다이어트", "체형"}, "체형/비만 관리"},
            {{"스터디카페", "독서실", "스터디"}, "독서실/스터디 카페"},
            {{"피시방", "PC방"}, "PC방"},
            {{"코인노래방", "노래방", "노래연습장"}, "노래방"},
            {{"부동산", "공인중개사"}, "부동산 중개/대리업"},
            {{"빨래방", "코인빨래방", "무인빨래방"}, "셀프 빨래방"},
            {{"반찬", "반찬가게"}, "반찬/식료품 소매업"},
            {{"과일", "청과", "채소"}, "채소/과일 소매업"},
            {{"안경", "안경원"}, "안경렌즈 소매업"},
            {{"펫샵", "애견", "반려동물"}, "애완동물/애완용품 소매업"},
            {{"휴대폰", "핸드폰", "폰가게"}, "핸드폰 소매업"},
            {{"치과"}, "치과의원"},
            {{"소아과", "내과"}, "내과/소아과 의원"},
            {{"피부과"}, "피부/비뇨기과 의원"},
            {{"정신과", "정신건강의학과"}, "신경/정신과 의원"},
            {{"성형"}, "성형외과 의원"},
            {{"영어학원", "외국어", "어학원"}, "외국어학원"},
            {{"수학학원", "보습학원", "입시학원", "교과학원"}, "입시·교과학원"},
            {{"피아노", "음악"}, "음악학원"},
            {{"태권도", "무술", "주짓수", "복싱"}, "태권도/무술학원"},
            {{"코딩"}, "컴퓨터 학원"},
            {{"사진관", "스튜디오"}, "사진촬영업"},
            {{"세차"}, "자동차 세차장"},
            {{"카센터", "정비"}, "자동차 정비소"},
            {{"골프"}, "골프 연습장"},
            {{"무인아이스크림"}, "아이스크림 할인점"},
            {{"동물병원"}, "동물병원"},
        };
        return t;
    }
    // 끝의 "집"·"가게"·"점"·"전문점" 떼기(치킨집 → 치킨, 꽃가게 → 꽃)
    std::string stem(std::string w) {
        for (const char* suf : {"\xEC\xA0\x84\xEB\xAC\xB8\xEC\xA0\x90", "\xEA\xB0\x80\xEA\xB2\x8C", "\xEC\xA7\x91", "\xEC\xA0\x90"})   // 전문점 · 가게 · 집 · 점
            if (w.size() > std::strlen(suf) + 3 && w.compare(w.size() - std::strlen(suf), std::strlen(suf), suf) == 0) {
                w.resize(w.size() - std::strlen(suf));
                break;
            }
        return w;
    }
    const ShopClass* classOf(const std::string& cls) {
        for (const auto& c : kShopClasses) if (cls == c.cls) return &c;
        return nullptr;
    }
    std::string trimWord(const std::string& s) {
        std::size_t a = 0, b = s.size();
        while (a < b && std::isspace(static_cast<unsigned char>(s[a]))) ++a;
        while (b > a && std::isspace(static_cast<unsigned char>(s[b - 1]))) --b;
        return s.substr(a, b - a);
    }
}  // namespace

bool isShopClass(const std::string& cls) { return classOf(cls) != nullptr; }
std::string shopClassBig(const std::string& cls) {
    const ShopClass* c = classOf(cls);
    return c ? c->big : "";
}

std::vector<IndustryMatch> matchIndustry(const std::string& raw) {
    std::vector<IndustryMatch> out;
    const std::string w0 = trimWord(raw);
    if (w0.empty()) return out;
    auto add = [&](const ShopClass& c, bool sure) {
        for (auto& o : out) if (o.cls == c.cls) { o.sure = o.sure || sure; return; }
        out.push_back({c.cls, c.big, c.n, sure});
    };
    for (const std::string& w : {w0, stem(w0)}) {
        if (const ShopClass* c = classOf(w)) add(*c, true);   // 이름 그대로(편의점 · 약국 · 치킨 …)
        for (const auto& [words, cls] : industryWords())
            for (const char* x : words)
                if (w == x) if (const ShopClass* c = classOf(cls)) add(*c, true);
    }
    const std::string w = stem(w0);
    if (w.size() >= 3)   // 한 글자(3바이트) 이상 — 이름의 한 토막이 그 말이거나 그 말로 시작하거나, 그 말이 이름을 담음
        for (const auto& c : kShopClasses) {
            const std::string name = c.cls;
            if (name.find(w) != std::string::npos) { add(c, false); continue; }
            std::string piece;
            for (std::size_t i = 0; i <= name.size(); ++i) {
                const char ch = i < name.size() ? name[i] : ' ';
                if (ch == ' ' || ch == '/') {
                    if (piece.size() >= 6 && w.find(piece) != std::string::npos) { add(c, false); break; }   // 수제버거 ⊃ 버거
                    piece.clear();
                } else piece += ch;
            }
        }
    std::stable_sort(out.begin(), out.end(), [](const IndustryMatch& a, const IndustryMatch& b) {
        if (a.sure != b.sure) return a.sure;
        return a.n > b.n;
    });
    return out;
}

std::string guessIndustry(const std::string& text) {
    // 낱말마다(빈칸·쉼표·+ 로 나눔) 확실히 맞는 첫 소분류. "필라테스인데" 처럼 조사가 붙으면 앞부분으로도
    std::string tok;
    std::vector<std::string> toks;
    for (std::size_t i = 0; i <= text.size(); ++i) {
        const char ch = i < text.size() ? text[i] : ' ';
        if (ch == ' ' || ch == ',' || ch == '+' || ch == '/' || ch == '\n' || ch == '.') { if (!tok.empty()) toks.push_back(tok); tok.clear(); }
        else tok += ch;
    }
    for (const auto& t : toks) {
        for (std::size_t len = t.size(); len >= 3; ) {   // 뒤에서 한 글자씩 떼며(UTF-8 한글 3바이트)
            const auto m = matchIndustry(t.substr(0, len));
            if (!m.empty() && m.front().sure) return m.front().cls;
            std::size_t k = len - 1;
            while (k > 0 && (static_cast<unsigned char>(t[k]) & 0xC0) == 0x80) --k;
            if (k == 0) break;
            len = k;
        }
    }
    return {};
}

std::vector<ShopPlace> findShopPlaces(const std::vector<ShopFile>& files, const std::vector<std::string>& names, const std::string& jibun,
                                      bool san, const std::atomic<bool>* cancel, bool sameMain) {
    struct Acc { ShopPlace p; double sx = 0, sy = 0; std::map<std::string, int> names; };
    std::map<std::string, Acc> by;
    if (jibun.empty()) return {};
    // sameMain: 본번이 같은 이웃 지번 모두(" 406" · " 406-5" …) — 그 지번 자체가 자료에 없을 때 가까운 자리로 쓴다
    const std::string tail = std::string(" ") + (san ? "\xEC\x82\xB0" : "") + (sameMain ? jibun.substr(0, jibun.find('-')) : jibun);
    std::string line, addr;
    std::vector<std::string> f;
    for (const auto& file : files) {
        std::ifstream in(fs::u8path(file.path), std::ios::binary);
        if (!in) continue;
        std::getline(in, line);
        long n = 0;
        while (std::getline(in, line)) {
            if ((++n & 0xFFFF) == 0 && cancel && cancel->load(std::memory_order_relaxed)) return {};
            if (!fieldAt(line, 24, addr)) continue;
            bool hit = addr.size() >= tail.size() && addr.compare(addr.size() - tail.size(), tail.size(), tail) == 0;
            if (!hit && sameMain) {
                const auto at = addr.rfind(tail + "-");
                hit = at != std::string::npos && addr.find(' ', at + 1) == std::string::npos;
            }
            if (!hit) continue;
            bool all = true;
            for (const auto& w : names) if (addr.find(w) == std::string::npos) { all = false; break; }
            if (!all) continue;
            splitCsv(line, f);
            if (f.size() < 39) continue;
            double x = 0, y = 0;
            lonLatTo5186(std::atof(f[37].c_str()), std::atof(f[38].c_str()), x, y);
            Acc& a = by[addr];
            a.p.address = addr;
            a.p.month = std::max(a.p.month, file.month);
            a.sx += x;
            a.sy += y;
            ++a.p.shops;
            if (!f[30].empty()) ++a.names[f[30]];
            const int fl = std::atoi(f[35].c_str());   // "B1" → 0
            a.p.maxFloor = std::max(a.p.maxFloor, fl);
            if (a.p.samples.size() < 4) a.p.samples.push_back(f[8] + (f[35].empty() ? std::string() : " " + f[35] + (fl > 0 ? "\xEC\xB8\xB5" : "")) + " " + f[1]);
        }
    }
    std::vector<ShopPlace> out;
    for (auto& [k, a] : by) {
        a.p.x = a.sx / a.p.shops;
        a.p.y = a.sy / a.p.shops;
        int best = 0;
        for (const auto& [nm, c] : a.names) if (c > best) { best = c; a.p.building = nm; }
        out.push_back(std::move(a.p));
    }
    std::sort(out.begin(), out.end(), [](const ShopPlace& a, const ShopPlace& b) { return a.shops > b.shops; });
    return out;
}

void lonLatTo5186(double lon, double lat, double& x, double& y) {
    // 횡메르카토르(Snyder 8-9 ~ 8-10) — GRS80
    const double a = 6378137.0, f = 1.0 / 298.257222101, e2 = f * (2 - f), ep2 = e2 / (1 - e2);
    const double k0 = 1.0, lat0 = 38.0 * kPi / 180.0, lon0 = 127.0 * kPi / 180.0, FE = 200000.0, FN = 600000.0;
    auto M = [&](double p) {
        return a * ((1 - e2 / 4 - 3 * e2 * e2 / 64 - 5 * e2 * e2 * e2 / 256) * p - (3 * e2 / 8 + 3 * e2 * e2 / 32 + 45 * e2 * e2 * e2 / 1024) * std::sin(2 * p) +
                    (15 * e2 * e2 / 256 + 45 * e2 * e2 * e2 / 1024) * std::sin(4 * p) - (35 * e2 * e2 * e2 / 3072) * std::sin(6 * p));
    };
    const double p = lat * kPi / 180.0, l = lon * kPi / 180.0;
    const double N = a / std::sqrt(1 - e2 * std::sin(p) * std::sin(p));
    const double T = std::tan(p) * std::tan(p), C = ep2 * std::cos(p) * std::cos(p), A = (l - lon0) * std::cos(p);
    x = FE + k0 * N * (A + (1 - T + C) * A * A * A / 6 + (5 - 18 * T + T * T + 72 * C - 58 * ep2) * std::pow(A, 5) / 120);
    y = FN + k0 * (M(p) - M(lat0) + N * std::tan(p) * (A * A / 2 + (5 - T + 9 * C + 4 * C * C) * std::pow(A, 4) / 24 +
                                                       (61 - 58 * T + T * T + 600 * C - 330 * ep2) * std::pow(A, 6) / 720));
}

Competition countCompetitors(const std::vector<ShopFile>& files, const std::vector<CompetitorClass>& classes, double cx, double cy,
                             double radius, std::size_t maxList, const std::atomic<bool>* cancel) {
    Competition res;
    if (classes.empty()) { res.error = "컨셉에 경쟁으로 셀 업종이 없습니다"; return res; }
    if (files.empty()) { res.error = "상가정보 파일이 없습니다"; return res; }
    for (const auto& c : classes) res.counts[c.cls] = 0;
    const double r2 = radius * radius;
    std::string line, cls;
    std::vector<std::string> f;
    for (const auto& file : files) {
        std::ifstream in(fs::u8path(file.path), std::ios::binary);
        if (!in) { res.error = "못 엶: " + file.path; continue; }
        res.month = std::max(res.month, file.month);
        std::getline(in, line);   // 머리
        long n = 0;
        while (std::getline(in, line)) {
            if ((++n & 0xFFFF) == 0 && cancel && cancel->load(std::memory_order_relaxed)) { res.error = "취소됨"; return res; }
            if (!fieldAt(line, 8, cls) || !res.counts.count(cls)) continue;
            splitCsv(line, f);
            if (f.size() < 39) continue;
            double x = 0, y = 0;
            lonLatTo5186(std::atof(f[37].c_str()), std::atof(f[38].c_str()), x, y);
            const double d2 = (x - cx) * (x - cx) + (y - cy) * (y - cy);
            if (d2 > r2) continue;
            ++res.counts[cls];
            Competitor c;
            c.cls = cls;
            c.name = f[1] + (f[2].empty() ? std::string() : " " + f[2]);
            c.floor = f[35];
            c.where = f[30].empty() ? f[24] : f[30];
            c.dist = std::sqrt(d2);
            res.nearest.push_back(std::move(c));
        }
    }
    // 보이는 거리(1 m)가 같으면 이름 · 자리 차례 — 좌표가 cm 만 달라도(칸 자료는 경위도 1e-7°) 같은 목록이 나오게
    std::sort(res.nearest.begin(), res.nearest.end(), [](const Competitor& a, const Competitor& b) {
        const long long da = std::llround(a.dist), db = std::llround(b.dist);
        if (da != db) return da < db;
        if (a.name != b.name) return a.name < b.name;
        return a.where < b.where;
    });
    if (res.nearest.size() > maxList) res.nearest.resize(maxList);
    res.ok = true;
    return res;
}

std::string findNewShopZip(const std::vector<ShopFile>& have, const std::vector<std::string>& extraFolders) {
    std::string haveMonth;
    for (const auto& f : have) haveMonth = std::max(haveMonth, f.month);
    auto folders = downloadFolders();
    folders.insert(folders.end(), extraFolders.begin(), extraFolders.end());
    std::string best, bestMonth;
    for (const auto& folder : folders) {
        std::error_code ec;
        for (fs::directory_iterator it(fs::u8path(folder), fs::directory_options::skip_permission_denied, ec), end; it != end; it.increment(ec)) {
            if (ec) break;
            const std::string name = it->path().filename().u8string();
            if (name.rfind(kPrefix, 0) != 0 || it->path().extension().u8string() != ".zip") continue;
            // ..._YYYYMMDD.zip
            const std::string stem = it->path().stem().u8string();
            const std::string digits = stem.substr(std::strlen(kPrefix));
            if (digits.size() < 6 || !std::all_of(digits.begin(), digits.begin() + 6, [](char c) { return std::isdigit(static_cast<unsigned char>(c)); }))
                continue;
            const std::string month = digits.substr(0, 6);
            if (month <= haveMonth || month <= bestMonth) continue;
            best = it->path().u8string();
            bestMonth = month;
        }
    }
    return best;
}

bool extractShopZip(const std::string& zip, const std::string& destRoot, std::string* outDir, std::string* err) {
    std::error_code ec;
    const std::string stem = fs::u8path(zip).stem().u8string();
    const std::string month = stem.substr(std::strlen(kPrefix), 6);
    const fs::path target = fs::u8path(destRoot) / "shops" / month, part = fs::u8path(destRoot) / "shops" / (month + ".part");
    fs::remove_all(part, ec);
    fs::create_directories(part, ec);
    if (ec) { if (err) *err = "폴더를 못 만듦: " + part.u8string(); return false; }
#ifdef _WIN32
    const std::wstring cmd = L"tar -xf \"" + fs::u8path(zip).wstring() + L"\" -C \"" + part.wstring() + L"\"";
    if (_wsystem(cmd.c_str()) != 0) { if (err) *err = "tar 실패"; fs::remove_all(part, ec); return false; }
#else
    // 맥 ditto 는 zip 의 UTF-8 한글 이름을 그대로 푼다(unzip 은 깨뜨리기도)
    std::string z = zip, d = part.u8string();
#ifdef __APPLE__
    char a0[] = "ditto", a1[] = "-x", a2[] = "-k";
    char* argv[] = {a0, a1, a2, z.data(), d.data(), nullptr};
    const char* prog = "ditto";
#else
    char a0[] = "unzip", a1[] = "-o", a2[] = "-q", a4[] = "-d";
    char* argv[] = {a0, a1, a2, z.data(), a4, d.data(), nullptr};
    const char* prog = "unzip";
#endif
    pid_t pid = 0;
    int status = 0;
    if (posix_spawnp(&pid, prog, nullptr, nullptr, argv, environ) != 0 || waitpid(pid, &status, 0) < 0 || !WIFEXITED(status) ||
        WEXITSTATUS(status) != 0) {
        if (err) *err = std::string(prog) + " 실패";
        fs::remove_all(part, ec);
        return false;
    }
#endif
    fs::path dest = target;
    for (int n = 2; fs::exists(dest, ec); ++n) dest = fs::u8path(destRoot) / "shops" / (month + "_" + std::to_string(n));   // 지우지 않고 옆에
    fs::rename(part, dest, ec);
    if (ec) { if (err) *err = "이름을 못 바꿈: " + ec.message(); return false; }
    if (outDir) *outDir = dest.u8string();
    return true;
}

}  // namespace site

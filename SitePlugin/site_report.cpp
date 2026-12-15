#include "site_report.h"

#include "pdf_doc.h"
#include "access.h"
#include "interior_layout.h"
#include "bigsites.h"

#include <algorithm>
#include <cmath>
#include <ctime>
#include <set>
#include <tuple>
#include <filesystem>
#include <fstream>
#include <iterator>

namespace site {

namespace fs = std::filesystem;

// ── 목록 파일 ────────────────────────────────────────────────────────────────
std::string candidatesPath() {
#ifdef _WIN32
    const char* home = std::getenv("USERPROFILE");
#else
    const char* home = std::getenv("HOME");
#endif
    return (fs::u8path(home ? home : ".") / ".lotcad" / "site_candidates.json").u8string();
}

bool loadCandidates(std::vector<mj::Value>& out, std::string* err) {
    out.clear();
    std::ifstream in(fs::u8path(candidatesPath()), std::ios::binary);
    if (!in) return true;   // 아직 없음
    const std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    mj::Value root;
    if (!mj::parse(text, root) || root.kind != mj::Value::Object) {
        if (err) *err = "후보지 목록을 못 읽음(형식): " + candidatesPath();
        return false;
    }
    out = root.arr("candidates");
    std::sort(out.begin(), out.end(), [](const mj::Value& a, const mj::Value& b) { return a.str("letter") < b.str("letter"); });
    return true;
}

bool saveCandidates(const std::vector<mj::Value>& cands, std::string* err) {
    mj::Value root = mj::Value::object();
    root.set("version", mj::Value::of(1.0));
    mj::Value arr = mj::Value::array();
    arr.a = cands;
    root.set("candidates", arr);
    std::error_code ec;
    fs::create_directories(fs::u8path(candidatesPath()).parent_path(), ec);
    const std::string tmp = candidatesPath() + ".tmp";
    {
        std::ofstream f(fs::u8path(tmp), std::ios::binary | std::ios::trunc);
        const std::string text = mj::dump(root, 1);
        if (!f.write(text.data(), static_cast<std::streamsize>(text.size()))) { if (err) *err = "못 씀: " + tmp; return false; }
    }
    fs::rename(fs::u8path(tmp), fs::u8path(candidatesPath()), ec);   // 쓰다 끊겨도 앞 목록이 남게
    if (ec) { if (err) *err = "못 바꿈: " + candidatesPath(); return false; }
    return true;
}

// ── 설정(가중치 · 가정) ─────────────────────────────────────────────────────
namespace {
std::string settingsPath() { return (fs::u8path(candidatesPath()).parent_path() / "site_settings.json").u8string(); }
}

Settings loadSettings() {
    Settings s;
    std::ifstream in(fs::u8path(settingsPath()), std::ios::binary);
    if (!in) return s;
    const std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    mj::Value v;
    if (!mj::parse(text, v) || v.kind != mj::Value::Object) return s;
    s.wTarget = std::clamp(v.num("wTarget", s.wTarget), 0.0, 50.0);
    s.wComp = std::clamp(v.num("wComp", s.wComp), 0.0, 50.0);
    s.wNear = std::clamp(v.num("wNear", s.wNear), 0.0, 50.0);
    s.wScale = std::clamp(v.num("wScale", s.wScale), 0.0, 50.0);
    s.wAccess = std::clamp(v.num("wAccess", s.wAccess), 0.0, 50.0);
    s.ratePublic = std::clamp(v.num("ratePublic", s.ratePublic), 0.0, 1.0);
    s.rateCorp = std::clamp(v.num("rateCorp", s.rateCorp), 0.0, 1.0);
    s.targetRate = std::clamp(v.num("targetRate", s.targetRate), 0.0, 1.0);
    s.joinRate = std::clamp(v.num("joinRate", s.joinRate), 0.0, 1.0);
    s.residentRate = std::clamp(v.num("residentRate", s.residentRate), 0.0, 1.0);
    if (v.get("concept") && !v.str("concept").empty()) s.concept = v.str("concept");
    s.industry = v.str("industry");
    if (const mj::Value* u = v.get("useClaude"); u && u->kind == mj::Value::Bool) s.useClaude = u->b;
    if (const mj::Value* u = v.get("moveOnPick"); u && u->kind == mj::Value::Bool) s.moveOnPick = u->b;
    s.ringWidth = std::clamp(v.num("ringWidth", s.ringWidth), 0.0, 3.0);
    s.groundView = std::clamp(static_cast<int>(v.num("groundView", s.groundView)), 0, 2);
    if (const mj::Value* u = v.get("contours"); u && u->kind == mj::Value::Bool) s.contours = u->b;
    s.groundScale = std::clamp(v.num("groundScale", s.groundScale), 1.0, 5.0);
    s.audience.sex = std::clamp(static_cast<int>(v.num("audienceSex", s.audience.sex)), 0, 2);
    s.audience.ageMin = std::clamp(static_cast<int>(v.num("audienceAgeMin", s.audience.ageMin)), 0, 100);
    s.audience.ageMax = std::clamp(static_cast<int>(v.num("audienceAgeMax", s.audience.ageMax)), s.audience.ageMin, 110);
    return s;
}

bool saveSettings(const Settings& s, std::string* err) {
    mj::Value v = mj::Value::object();
    v.set("wTarget", mj::Value::of(s.wTarget));
    v.set("wComp", mj::Value::of(s.wComp));
    v.set("wNear", mj::Value::of(s.wNear));
    v.set("wScale", mj::Value::of(s.wScale));
    v.set("wAccess", mj::Value::of(s.wAccess));
    v.set("ratePublic", mj::Value::of(s.ratePublic));
    v.set("rateCorp", mj::Value::of(s.rateCorp));
    v.set("targetRate", mj::Value::of(s.targetRate));
    v.set("joinRate", mj::Value::of(s.joinRate));
    v.set("residentRate", mj::Value::of(s.residentRate));
    v.set("concept", mj::Value::of(s.concept));
    v.set("industry", mj::Value::of(s.industry));
    v.set("useClaude", mj::Value::flag(s.useClaude));
    v.set("moveOnPick", mj::Value::flag(s.moveOnPick));
    v.set("ringWidth", mj::Value::of(s.ringWidth));
    v.set("groundView", mj::Value::of(static_cast<double>(s.groundView)));
    v.set("contours", mj::Value::flag(s.contours));
    v.set("groundScale", mj::Value::of(s.groundScale));
    v.set("audienceSex", mj::Value::of(static_cast<double>(s.audience.sex)));
    v.set("audienceAgeMin", mj::Value::of(static_cast<double>(s.audience.ageMin)));
    v.set("audienceAgeMax", mj::Value::of(static_cast<double>(s.audience.ageMax)));
    std::error_code ec;
    fs::create_directories(fs::u8path(settingsPath()).parent_path(), ec);
    std::ofstream f(fs::u8path(settingsPath()), std::ios::binary | std::ios::trunc);
    const std::string text = mj::dump(v, 1);
    if (!f.write(text.data(), static_cast<std::streamsize>(text.size()))) { if (err) *err = "못 씀: " + settingsPath(); return false; }
    return true;
}

// ── 글 ───────────────────────────────────────────────────────────────────────
std::string withCommas(double v) {
    std::string s = std::to_string(static_cast<long long>(std::llround(v)));
    for (int i = static_cast<int>(s.size()) - 3; i > 0 && s[static_cast<std::size_t>(i - 1)] != '-'; i -= 3) s.insert(static_cast<std::size_t>(i), ",");
    return s;
}

std::string nowText(const char* fmt) {
    const std::time_t t = std::time(nullptr);
    std::tm tm{};
#ifdef _WIN32
    localtime_s(&tm, &t);
#else
    localtime_r(&t, &tm);
#endif
    char b[64];
    std::strftime(b, sizeof b, fmt, &tm);
    return b;
}

// ── 점수 ─────────────────────────────────────────────────────────────────────
double Settings::rateFor(const std::string& kind) const {
    if (kind == "공공") return ratePublic;
    if (kind == "대기업") return rateCorp;
    return targetRate;
}

bool customerOn(const mj::Value& cu) {
    const mj::Value* off = cu.get("off");
    return !(off && off->kind == mj::Value::Bool && off->b);
}

std::vector<mj::Value> activeCustomers(const mj::Value& c) {
    std::vector<mj::Value> out;
    for (const auto& cu : c.arr("customers")) if (customerOn(cu)) out.push_back(cu);
    return out;
}

double peopleOf(const mj::Value& c) {
    double n = 0;
    for (const auto& cu : c.arr("customers")) if (customerOn(cu)) n += cu.num("people");
    return n;
}

double audienceShareOf(const mj::Value& c, const Settings& s, std::string* region) {
    return audienceShare(c.str("address"), s.audience, region);
}

namespace {
    // 고객 하나의 표적 비율 — 인구 자료 몫(후보지마다 한 번) 또는 구분별 가정값
    struct RateOf {
        double share;
        const Settings& s;
        double operator()(const mj::Value& cu) const { return share >= 0 ? share : s.rateFor(cu.str("kind")); }
    };
}

double workerTargetOf(const mj::Value& c, const Settings& s) {
    const RateOf rate{audienceShareOf(c, s), s};
    double t = 0;
    for (const auto& cu : c.arr("customers")) if (customerOn(cu)) t += cu.num("people") * rate(cu);
    return t;
}

double residentTargetOf(const mj::Value& c, const Settings& s) {
    const mj::Value* rj = c.get("residents");
    if (!rj) return -1;
    double t = 0;
    bool any = false;
    for (const auto& d : rj->arr("dongs")) {
        const double all = d.num("all"), in = d.num("in");
        if (all <= 0 || in <= 0) continue;
        const double n = residentsOf(d.str("code"), s.audience);
        if (n < 0) continue;
        t += n * std::min(1.0, in / all);
        any = true;
    }
    return any || rj->arr("dongs").empty() ? t : -1;
}

std::string residentDongsText(const mj::Value& c, const Settings& s, std::size_t n) {
    const mj::Value* rj = c.get("residents");
    if (!rj) return {};
    std::vector<std::tuple<double, std::string, double>> ds;   // 주민 표적 · 동 이름 · 몫
    for (const auto& d : rj->arr("dongs")) {
        const double all = d.num("all"), in = d.num("in");
        if (all <= 0 || in <= 0) continue;
        std::string name;
        const double p = residentsOf(d.str("code"), s.audience, &name);
        if (p <= 0) continue;
        const double share = std::min(1.0, in / all);
        ds.push_back({p * share, name.substr(name.rfind(' ') + 1), share});
    }
    std::sort(ds.begin(), ds.end(), [](const auto& a, const auto& b) { return std::get<0>(a) > std::get<0>(b); });
    std::string out;
    for (std::size_t k = 0; k < ds.size() && k < n; ++k)
        out += (out.empty() ? "" : " · ") + std::get<1>(ds[k]) + " " + withCommas(std::get<0>(ds[k])) + "명(동 주거의 " +
               withCommas(std::get<2>(ds[k]) * 100) + "%)";
    if (ds.size() > n) out += " 외 " + std::to_string(ds.size() - n) + "곳";
    return out;
}

double targetOf(const mj::Value& c, const Settings& s) {
    const double r = residentTargetOf(c, s);
    return workerTargetOf(c, s) + (r > 0 ? r * s.residentRate : 0.0);
}

RankInfo rankInfo(const std::vector<mj::Value>& cands) {
    RankInfo ri;
    if (cands.empty()) return ri;
    ri.comp = std::all_of(cands.begin(), cands.end(), [](const mj::Value& c) { return c.get("competition") && c.get("competition")->get("counts"); });
    ri.capacity = std::all_of(cands.begin(), cands.end(), [](const mj::Value& c) { return c.get("store") && c.get("store")->get("hall"); });
    ri.access = std::all_of(cands.begin(), cands.end(), [](const mj::Value& c) { return c.get("access") && access::score(*c.get("access")) >= 0; });
    return ri;
}

namespace {
    int compTotal(const mj::Value& c) {
        const mj::Value* comp = c.get("competition");
        const mj::Value* counts = comp ? comp->get("counts") : nullptr;
        if (!counts) return -1;
        int n = 0;
        for (const auto& kv : counts->o) n += static_cast<int>(kv.second.n);
        return n;
    }
    std::string compText(const mj::Value& c) {   // "필라테스·요가 37곳, 피부 관리실 31곳"
        const mj::Value* comp = c.get("competition");
        const mj::Value* counts = comp ? comp->get("counts") : nullptr;
        const mj::Value* labels = comp ? comp->get("labels") : nullptr;
        std::string s;
        if (!counts) return s;
        for (const auto& kv : counts->o) {
            const std::string label = labels && labels->get(kv.first) ? labels->str(kv.first) : kv.first;
            s += (s.empty() ? "" : ", ") + label + " " + withCommas(kv.second.n) + "곳";
        }
        return s;
    }
}  // namespace

// 예시 HTML 의 요인: 표적 = 최대 대비 · 경쟁 = 가장 적은 '표적 1천 명당 가게' 대비 · 가까움 = 100 − (걸어서 분 − 3) × 7
// · 규모 = 그 층에 들어가는 홀 가구 ÷ 최대(배치가 없으면 업무시설 밀도 ÷ 최대). 자료가 없는 요인은 빼고 가중치를 다시 나눈다.
std::vector<Ranked> rankCandidates(const std::vector<mj::Value>& cands, const Settings& st) {
    const RankInfo ri = rankInfo(cands);
    const double wComp = ri.comp ? st.wComp : 0.0;
    const double wAcc = ri.access ? st.wAccess : 0.0;   // 후보지 하나라도 안 쟀으면 빼고 다시 나눈다(경쟁처럼)
    const double used = st.wTarget + wComp + st.wNear + st.wScale + wAcc;
    std::vector<Ranked> rs;
    double maxT = 0, maxDensity = 0, maxHall = 0;
    for (std::size_t i = 0; i < cands.size(); ++i) {
        const auto& c = cands[i];
        Ranked r;
        r.index = i;
        r.workerPeople = workerTargetOf(c, st);
        r.residentPeople = std::max(0.0, residentTargetOf(c, st)) * st.residentRate;
        r.targetPeople = r.workerPeople + r.residentPeople;
        const RateOf rate{audienceShareOf(c, st), st};
        double w = 0, wd = 0;
        for (const auto& cu : c.arr("customers")) {
            if (!customerOn(cu)) continue;
            const double t = cu.num("people") * rate(cu);
            w += t;
            wd += t * cu.num("dist");
        }
        if (r.residentPeople > 0) if (const mj::Value* rj = c.get("residents")) {   // 주민은 반경 안 주거 건물까지 연면적 가중 평균 거리
            w += r.residentPeople;
            wd += r.residentPeople * rj->num("dist");
        }
        r.avgDist = w > 0 ? wd / w : 0;
        r.walk = r.avgDist / 80.0;
        r.near = w > 0 ? std::clamp(1.0 - (r.walk - 3.0) * 0.07, 0.0, 1.0) : 0.0;
        const double radius = std::max(1.0, c.num("radius", 500));
        r.density = c.num("officeArea") / (3.14159265358979 * radius * radius / 1e6);
        r.compCount = compTotal(c);
        if (r.compCount >= 0) r.compPer = r.targetPeople > 0 ? r.compCount / (r.targetPeople / 1000.0) : 1e9;
        if (const mj::Value* store = c.get("store")) if (store->get("hall")) r.hall = static_cast<int>(store->get("hall")->num("count"));
        if (const mj::Value* a = c.get("access")) r.access = access::score(*a);
        maxT = std::max(maxT, r.targetPeople);
        maxDensity = std::max(maxDensity, r.density);
        maxHall = std::max(maxHall, static_cast<double>(r.hall));
        rs.push_back(r);
    }
    // 경쟁 적음 = 후보 중 가장 적은 '표적 1천 명당 경쟁 가게' ÷ 이 후보의 값 (예시 HTML 의 100 − ×12 는 실제 자료에선 모두 0 이 되어 견줄 수 없었다)
    double minPer = 1e18;
    for (const auto& r : rs) if (r.compCount >= 0 && r.targetPeople > 0) minPer = std::min(minPer, std::max(r.compPer, 0.01));
    for (auto& r : rs) {
        if (r.compCount >= 0 && r.targetPeople > 0) r.comp = std::clamp(minPer / std::max(r.compPer, 0.01), 0.0, 1.0);
        r.target = maxT > 0 ? r.targetPeople / maxT : 0;
        r.scale = ri.capacity ? (maxHall > 0 ? r.hall / maxHall : 0) : (maxDensity > 0 ? r.density / maxDensity : 0);
        r.score = used > 0 ? (st.wTarget * r.target + wComp * r.comp + st.wNear * r.near + st.wScale * r.scale + wAcc * std::max(0.0, r.access)) / used * 100.0 : 0.0;
    }
    std::sort(rs.begin(), rs.end(), [](const Ranked& a, const Ranked& b) { return a.score > b.score; });

    // 이유 — 강점(점수 높은 요인 둘, 55점 이상) · 약점(가장 낮은 요인, 45점 아래)
    for (auto& r : rs) {
        const auto& c = cands[r.index];
        if (r.targetPeople <= 0) { r.reason = "고른 고객 사업장이 없습니다 — 반경을 넓히거나 고객을 고르세요."; continue; }
        struct F { const char* key; double w, v; };
        std::vector<F> fs = {{"tgt", st.wTarget, r.target}, {"cmp", wComp, r.comp}, {"near", st.wNear, r.near}, {"cap", st.wScale, r.scale}, {"acc", wAcc, std::max(0.0, r.access)}};
        fs.erase(std::remove_if(fs.begin(), fs.end(), [](const F& f) { return f.w <= 0; }), fs.end());
        if (fs.empty()) { r.reason = "가중치가 모두 0 입니다."; continue; }
        std::stable_sort(fs.begin(), fs.end(), [](const F& a, const F& b) { return a.v > b.v; });
        // 표적 고객 이름 둘
        std::vector<std::pair<double, std::string>> top;
        const RateOf rate{audienceShareOf(c, st), st};
        for (const auto& cu : activeCustomers(c)) top.push_back({cu.num("people") * rate(cu), cu.str("name")});
        std::sort(top.begin(), top.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
        std::string names;
        for (std::size_t k = 0; k < top.size() && k < 2; ++k) names += (k ? ", " : "") + top[k].second;
        if (top.size() > 2) names += " 등";
        const mj::Value* store = c.get("store");
        auto phrase = [&](const std::string& key, bool good) -> std::string {
            if (key == "tgt") {
                const std::string split = r.residentPeople > 0 ? " — 직장 " + withCommas(r.workerPeople) + " · 주민 " + withCommas(r.residentPeople) : std::string();
                return good ? "반경 " + withCommas(c.num("radius")) + " m " + st.audience.text() + " 표적 " + withCommas(r.targetPeople) + "명(" +
                                  (names.empty() ? std::string("주민") : names) + split + ")"
                            : st.audience.text() + " 표적 " + withCommas(r.targetPeople) + "명" + (split.empty() ? "" : "(" + split.substr(5) + ")") + "으로 적음";
            }
            if (key == "cmp") {
                char per[32];
                std::snprintf(per, sizeof per, "%.1f", r.compPer);
                return compText(c) + "(표적 1천 명당 " + per + "곳)" + (good ? "으로 경쟁이 덜함" : "으로 경쟁이 심함");
            }
            if (key == "near") return "고객 사업장까지 평균 걸어서 " + std::to_string(static_cast<int>(r.walk + 0.5)) + "분" + (good ? "" : "으로 멂");
            if (key == "acc") return std::string(good ? "교통이 좋음(" : "교통이 불리함(") + access::summary(*c.get("access")) + ")";
            // cap
            if (ri.capacity && store) {
                const mj::Value* hall = store->get("hall");
                std::string t = hall->str("name") + " " + std::to_string(r.hall) + "대";
                int rooms = 0;
                std::string roomName;
                for (const auto& rm : store->arr("rooms")) if (rm.str("label") != "탈의실") { rooms += static_cast<int>(rm.num("count")); if (roomName.empty()) roomName = rm.str("label"); }
                if (rooms) t += "와 " + roomName + " " + std::to_string(rooms) + "개";
                return t + (good ? "가 들어감" : "로 좁음");
            }
            const std::string dens = r.density >= 1e5 ? withCommas(r.density / 10000.0) + "만" : withCommas(r.density);
            return "업무시설 " + dens + " m²/km²" + (good ? "로 밀집" : "로 적음");
        };
        std::string s;
        std::vector<std::string> goods;
        for (std::size_t k = 0; k < fs.size() && k < 2; ++k) if (fs[k].v >= 0.55) goods.push_back(phrase(fs[k].key, true));
        if (goods.empty()) s = "뚜렷한 강점 없음.";
        else { s = "강점: "; for (std::size_t k = 0; k < goods.size(); ++k) s += (k ? ", " : "") + goods[k]; s += "."; }
        if (fs.back().v < 0.45) s += " 약점: " + phrase(fs.back().key, false) + ".";
        r.reason = s;
    }
    return rs;
}

// ── 보고서 ───────────────────────────────────────────────────────────────────
namespace {
    const pdf::Rgb kInk{0.11, 0.12, 0.14}, kSub{0.42, 0.44, 0.48}, kRule{0.80, 0.82, 0.85}, kAccent{0.16, 0.38, 0.75},
                   kBand{0.94, 0.95, 0.97}, kBar{0.80, 0.86, 0.95};
    constexpr double kL = 48, kR = pdf::Doc::kW - 48, kBottom = pdf::Doc::kH - 56;

    struct Writer {
        pdf::Doc& d;
        double y = 0;
        int page = 0;
        std::string footer;

        void pageBreak() {
            if (page > 0) foot();
            d.newPage();
            ++page;
            y = 56;
        }
        void foot() {
            d.line(kL, pdf::Doc::kH - 40, kR, pdf::Doc::kH - 40, 0.4, kRule);
            d.text(kL, pdf::Doc::kH - 28, 7.5, footer, kSub);
            const std::string p = std::to_string(page);
            d.text(kR - d.textWidth(p, 7.5), pdf::Doc::kH - 28, 7.5, p, kSub);
        }
        void need(double h) { if (y + h > kBottom) pageBreak(); }
        // 폭을 넘으면 … 로 줄임
        std::string fit(const std::string& s, double size, double width) {
            if (d.textWidth(s, size) <= width) return s;
            const auto cps = pdf::utf8Codepoints(s);
            std::string out;
            for (uint32_t cp : cps) {
                std::string ch;
                if (cp < 0x80) ch += static_cast<char>(cp);
                else if (cp < 0x800) { ch += static_cast<char>(0xC0 | (cp >> 6)); ch += static_cast<char>(0x80 | (cp & 0x3F)); }
                else if (cp < 0x10000) { ch += static_cast<char>(0xE0 | (cp >> 12)); ch += static_cast<char>(0x80 | ((cp >> 6) & 0x3F)); ch += static_cast<char>(0x80 | (cp & 0x3F)); }
                else { ch += static_cast<char>(0xF0 | (cp >> 18)); ch += static_cast<char>(0x80 | ((cp >> 12) & 0x3F)); ch += static_cast<char>(0x80 | ((cp >> 6) & 0x3F)); ch += static_cast<char>(0x80 | (cp & 0x3F)); }
                if (d.textWidth(out + ch + "…", size) > width) break;
                out += ch;
            }
            return out + "…";
        }
        // 낱말 단위로 줄 바꿈 — 줄 수만큼 y 를 내린다
        void para(const std::string& s, double size, pdf::Rgb c, double width = kR - kL, double x = kL, double lead = 1.45) {
            std::string lineText, word;
            auto flushLine = [&] { need(size * lead); y += size * lead; d.text(x, y, size, lineText, c); lineText.clear(); };
            auto addWord = [&] {
                if (word.empty()) return;
                const std::string tryLine = lineText.empty() ? word : lineText + " " + word;
                if (!lineText.empty() && d.textWidth(tryLine, size) > width) { flushLine(); lineText = word; }
                else lineText = tryLine;
                word.clear();
            };
            for (char ch : s) { if (ch == ' ') addWord(); else word += ch; }
            addWord();
            if (!lineText.empty()) flushLine();
        }
        void heading(const std::string& s) {
            need(40);
            y += 26;
            d.text(kL, y, 13, s, kInk);
            y += 7;
            d.line(kL, y, kR, y, 0.6, kRule);
        }
        void right(double x, double yy, double size, const std::string& s, pdf::Rgb c) { d.text(x - d.textWidth(s, size), yy, size, s, c); }
    };

    // ── 평면도(가상 배치) ── store.plan(고정 반영 전) + 지금 고정 가구 → 통로 검사까지
    struct PlanView { FloorPlan fp; AisleResult aisle; std::string hallName; bool ok = false; };
    PlanView planOf(const mj::Value& plan, const mj::Value* custom, int floor, const std::string& hallName) {
        PlanView pv;
        pv.fp = planFromJson(plan);
        if (!pv.fp.ok) return pv;
        pv.hallName = hallName;
        if (custom && custom->kind == mj::Value::Object)
            if (const mj::Value* all = custom->get("pins"); all && all->kind == mj::Value::Object)
                if (const mj::Value* f = all->get(std::to_string(floor))) applyPins(pv.fp, pinsFromJson(*f), hallName);
        pv.aisle = checkAisles(pv.fp, hallName);
        pv.ok = true;
        return pv;
    }
    std::string aisleText(const PlanView& pv) {
        const AisleResult& a = pv.aisle;
        const std::string chairs = hasChairs(pv.fp) ? "(의자는 빼고 잼)" : "";
        if (!a.checked) return a.entryOk ? "통로: 구획이 넓어 검사 안 함" : "통로: 입구 둘레에 설 자리 없음";
        if (a.blocked.empty() && a.narrow.empty() && a.tight.empty()) return "통로: 모든 가구에 걸어서 닿고 " + std::string(chairs.empty() ? "기구" : "식탁") + " 사이 60 cm 이상" + chairs;
        std::string t = "통로:";
        if (!a.blocked.empty()) t += " 막힘 " + std::to_string(a.blocked.size()) + "개";
        if (!a.narrow.empty()) t += " 좁음(80 cm 미만) " + std::to_string(a.narrow.size()) + "개";
        if (!a.tight.empty()) t += " 틈 60 cm 미만 " + std::to_string(a.tight.size()) + "곳";
        return t + " (빨간 테두리)" + (chairs.empty() ? "" : " " + chairs);
    }
    // (x, y) 왼쪽 위에서 w × h 칸에 맞춰 — u 오른쪽, v 위로. 걸린 가구는 빨간 테두리, 5 m 축척 막대
    void drawPlan(pdf::Doc& d, const PlanView& pv, double x, double y, double w, double h, bool labels) {
        const FloorPlan& fp = pv.fp;
        double mnU = fp.u0, mxU = fp.u1, mnV = fp.v0, mxV = fp.v1;
        for (const auto& r : fp.ringsLocal)
            for (const auto& p : r) { mnU = std::min(mnU, p.first); mxU = std::max(mxU, p.first); mnV = std::min(mnV, p.second); mxV = std::max(mxV, p.second); }
        if (mxU - mnU < 0.5 || mxV - mnV < 0.5) return;
        const double barH = 14;
        const double s = std::min(w / (mxU - mnU), (h - barH) / (mxV - mnV));
        const double ox = x + (w - (mxU - mnU) * s) / 2, oy = y + (h - barH - (mxV - mnV) * s) / 2;
        auto X = [&](double u) { return ox + (u - mnU) * s; };
        auto Y = [&](double v) { return oy + (mxV - v) * s; };
        std::set<std::string> bad;
        for (const auto& k : pv.aisle.blocked) bad.insert(k);
        for (const auto& k : pv.aisle.narrow) bad.insert(k);
        for (const auto& t : pv.aisle.tight) { bad.insert(t.first); bad.insert(t.second); }
        auto rgb = [](const Rgb3& c) { return pdf::Rgb{c.r, c.g, c.b}; };
        // 바닥(사용 영역 → 방 바닥) · 벽 · 가구 차례로
        for (int pass = 0; pass < 4; ++pass)
            for (const auto& b : fp.boxes) {
                const bool plate = b.cat == "floor" && b.label == "사용 가능 영역";
                const int want = plate ? 0 : b.cat == "floor" ? 1 : b.cat == "wall" ? 2 : b.cat == "furn" ? 3 : -1;
                if (want != pass) continue;
                const double bx = X(b.u - b.w / 2), by = Y(b.v + b.d / 2), bw = b.w * s, bh = b.d * s;
                if (b.cat == "wall") { d.rect(bx, by, std::max(bw, 0.6), std::max(bh, 0.6), pdf::Rgb{0.30, 0.31, 0.34}); continue; }
                for (const auto& c : chairsOf(fp, b)) {   // 식탁 의자 — 장면과 같은 자리(식탁이 위에 덮는다)
                    if (c.z0 > 0) continue;   // 등받이는 앉는 판 안
                    d.rect(X(c.u - c.w / 2), Y(c.v + c.d / 2), c.w * s, c.d * s, pdf::Rgb{0.90, 0.88, 0.85});
                    d.strokeRect(X(c.u - c.w / 2), Y(c.v + c.d / 2), c.w * s, c.d * s, 0.25, pdf::Rgb{0.45, 0.42, 0.38});
                }
                d.rect(bx, by, bw, bh, rgb(b.color));
                if (b.cat == "furn") {
                    const bool isBad = bad.count(b.key.empty() ? b.label : b.key) > 0;
                    d.strokeRect(bx, by, bw, bh, isBad ? 1.1 : 0.3, isBad ? pdf::Rgb{0.85, 0.12, 0.12} : pdf::Rgb{0.35, 0.33, 0.30});
                }
            }
        for (const auto& r : fp.ringsLocal)   // 건물 윤곽
            for (std::size_t k = 0; k < r.size(); ++k) {
                const auto& a = r[k];
                const auto& b = r[(k + 1) % r.size()];
                d.line(X(a.first), Y(a.second), X(b.first), Y(b.second), 0.9, pdf::Rgb{0.15, 0.17, 0.22});
            }
        if (labels)
            for (const auto& t : fp.texts) {
                if (t.size > 0.5) continue;   // 큰 머리글(층·가게 글)은 빼고 방·홀 이름만
                const double sz = std::clamp(t.size * s * 0.85, 5.0, 8.0);
                const double tx = X(t.u), ty = Y(t.v);
                if (tx < x || tx + d.textWidth(t.text, sz) > x + w + 20) continue;
                d.text(tx, ty, sz, t.text, pdf::Rgb{0.20, 0.25, 0.45});
            }
        // 축척 막대 5 m(좁으면 2 m)
        const double m = (mxU - mnU) * s > 140 ? 5.0 : 2.0;
        const double bx = x, by = y + h - 4;
        d.line(bx, by, bx + m * s, by, 1.2, kInk);
        d.line(bx, by - 3, bx, by + 1, 0.8, kInk);
        d.line(bx + m * s, by - 3, bx + m * s, by + 1, 0.8, kInk);
        d.text(bx + m * s + 4, by + 2, 7, std::to_string(static_cast<int>(m)) + " m", kSub);
    }
}  // namespace

// 후보지 custom 을 한 줄로 — 배치안을 견줄 때 무엇을 바꿨나
std::string customText(const mj::Value* cu, int floor) {
    if (!cu || cu->kind != mj::Value::Object) return "가게 글대로";
    std::vector<std::string> t;
    auto f1 = [](double x) { char b[32]; std::snprintf(b, sizeof b, "%.1f", x); return std::string(b); };
    if (const mj::Value* o = cu->get("orient"); o && o->kind == mj::Value::Object) {
        static const char* sides[] = {"짧은 변 ①", "짧은 변 ②", "긴 변 ①", "긴 변 ②"};
        const int e = static_cast<int>(o->num("entry", -1));
        if (e >= 0 && e <= 3) t.push_back(std::string("입구 ") + sides[e]);
        if (o->get("flip") && o->get("flip")->b) t.push_back("방 줄 반대쪽");
        const int h = static_cast<int>(o->num("hall", 0));
        if (h == 1) t.push_back("기구 안쪽으로 길게");
        else if (h == 2) t.push_back("기구 입구와 나란히");
    }
    if (cu->get("hallWant")) t.push_back("홀 기구 " + std::to_string(static_cast<int>(cu->num("hallWant"))) + "대");
    if (cu->get("hallClear")) t.push_back("띄움 " + f1(cu->num("hallClear")) + " m");
    if (cu->get("roomD")) t.push_back("방 깊이 " + f1(cu->num("roomD")) + " m");
    if (const mj::Value* ws = cu->get("roomW"); ws && ws->kind == mj::Value::Object)
        for (const auto& [k, v] : ws->o) t.push_back(k + " 폭 " + f1(v.n) + " m");
    if (const mj::Value* rs = cu->get("rooms"); rs && rs->kind == mj::Value::Object)
        for (const auto& [k, v] : rs->o) t.push_back(k + " " + std::to_string(static_cast<int>(v.n)) + "개");
    if (const mj::Value* l = cu->get("lounge"); l && l->kind == mj::Value::Bool) t.push_back(l->b ? "라운지" : "라운지 없음");
    if (!cu->str("theme").empty()) t.push_back("분위기 " + cu->str("theme"));
    if (const mj::Value* all = cu->get("pins"); all && all->kind == mj::Value::Object)
        if (const mj::Value* f = all->get(std::to_string(floor)); f && f->kind == mj::Value::Object && !f->o.empty())
            t.push_back("손질 " + std::to_string(f->o.size()) + "개");
    if (t.empty()) return "가게 글대로";
    std::string out;
    for (std::size_t i = 0; i < t.size(); ++i) out += (i ? " · " : "") + t[i];
    return out;
}

std::string floorTextOf(const mj::Value& c) {
    const int f = static_cast<int>(c.num("floor"));
    if (f <= 0) return {};
    const int n = static_cast<int>(c.num("floors"));
    return std::to_string(f) + (n > 0 ? "/" + std::to_string(n) : std::string()) + "\xEC\xB8\xB5";   // 층
}

std::string addressWithFloor(const mj::Value& c) {
    const std::string f = floorTextOf(c);
    return f.empty() ? c.str("address") : c.str("address") + " \xC2\xB7 " + f;   // ·
}

bool writeReport(const std::vector<mj::Value>& cands, const std::string& fontPath, const std::string& pdfPath,
                 const std::string& title, std::string* err) {
    if (cands.empty()) { if (err) *err = "후보지가 없습니다 — around 로 먼저 고객을 고르세요"; return false; }
    pdf::Doc d;
    if (!d.loadFont(fontPath, err)) return false;
    const Settings st = loadSettings();
    const auto rs = rankCandidates(cands, st);
    const RankInfo ri = rankInfo(cands);
    Writer w{d, 0, 0, {}};
    w.footer = title + " · " + nowText("%Y-%m-%d %H:%M") + " · LotCAD SitePlugin";
    w.pageBreak();

    // 머리
    w.y += 8;
    d.text(kL, w.y + 14, 22, title, kInk);
    w.y += 36;
    d.text(kL, w.y, 9.5, nowText("%Y년 %m월 %d일") + " · 후보지 " + std::to_string(cands.size()) + "곳 · 건물 자료: 국토교통부 건물통합정보(AL_D010)", kSub);
    w.y += 6;
    {   // 할 가게
        std::string month;
        for (const auto& c : cands) if (const mj::Value* comp = c.get("competition")) month = std::max(month, comp->str("month"));
        w.y += 6;
        w.para("할 가게: " + st.concept, 11, kInk);
        {   // 경쟁으로 센 업종(분석 때 남긴 것 — 후보지 competition 의 labels 열쇠 = 소분류)
            std::string ind;
            for (const auto& c : cands)
                if (const mj::Value* comp = c.get("competition"))
                    if (const mj::Value* lb = comp->get("labels"))
                        for (const auto& kv : lb->o) if (ind.find(kv.first) == std::string::npos) ind += (ind.empty() ? "" : " · ") + kv.first;
            if (!ind.empty()) w.para("경쟁으로 센 업종: " + ind + " (상가정보 소분류)", 9.5, kInk);
        }
        w.para("고객: " + st.audience.text() + (populationReady() ? " (주민등록 인구 " + populationMonth() + " — 후보지 시·군·구의 20~64세 중 이 몫)" : " (인구 자료 없음 — 구분별 가정값)"), 9.5, kInk);
        if (!month.empty()) w.para("경쟁 가게 자료: 소상공인시장진흥공단 상가(상권)정보 " + month.substr(0, 4) + "년 " + month.substr(4) + "월", 8.5, kSub);
    }

    // 순위
    w.heading("순위");
    w.y += 6;
    const double scoreX = kR - 120;
    for (std::size_t k = 0; k < rs.size(); ++k) {
        const auto& r = rs[k];
        const auto& c = cands[r.index];
        w.need(58);
        const double top = w.y;
        if (k == 0) d.rect(kL - 6, top, kR - kL + 12, 52, kBand);
        d.text(kL, top + 20, 15, std::to_string(k + 1) + "위", k == 0 ? kAccent : kInk);
        d.text(kL + 40, top + 20, 15, c.str("letter"), k == 0 ? kAccent : kInk);
        d.text(kL + 62, top + 19, 10.5, w.fit(addressWithFloor(c), 10.5, scoreX - kL - 72), kInk);
        d.rect(scoreX, top + 10, 80, 10, kRule);
        d.rect(scoreX, top + 10, 80 * r.score / 100.0, 10, k == 0 ? kAccent : kBar);
        w.right(kR, top + 19, 12, withCommas(r.score) + "점", kInk);
        // 이유 — 두 줄까지
        w.y = top + 22;
        const double before = w.y;
        w.para(r.reason, 8.5, kSub, kR - kL - 62, kL + 62, 1.5);
        w.y = std::max(w.y, before + 12) + 18;
    }

    // 요인 표
    w.heading("요인별 값");
    const double cols[] = {kL, kL + 34, kL + 100, kL + 160, kL + 215, kL + 275, kL + 360, kL + 420, kR};
    const char* heads[] = {"후보지", "근무 인원(명)", "표적(명)", "경쟁(곳)", "걸어서(분)", ri.capacity ? "홀 가구(대)" : "업무시설 m²/km²", "교통(점)", "점수"};
    w.y += 18;
    for (int i = 0; i < 8; ++i) {
        if (i == 0) d.text(cols[0], w.y, 8.5, heads[i], kSub);
        else w.right(cols[i + 1] - 4, w.y, 8.5, heads[i], kSub);
    }
    w.y += 6;
    d.line(kL, w.y, kR, w.y, 0.4, kRule);
    for (const auto& r : rs) {
        const auto& c = cands[r.index];
        w.need(18);
        w.y += 15;
        d.text(cols[0], w.y, 9.5, c.str("letter"), kInk);
        const std::string vals[] = {withCommas(peopleOf(c)), withCommas(r.targetPeople),
                                    r.compCount < 0 ? "-" : withCommas(r.compCount),
                                    activeCustomers(c).empty() ? "-" : std::to_string(static_cast<int>(r.walk + 0.5)),
                                    ri.capacity ? withCommas(r.hall) : withCommas(r.density),
                                    r.access < 0 ? "-" : withCommas(r.access * 100), withCommas(r.score)};
        for (int i = 0; i < 7; ++i) w.right(cols[i + 2] - 4, w.y, 9.5, vals[i], kInk);
    }

    // 계산 방법
    w.heading("점수 계산과 가정");
    w.y += 4;
    const auto pct = [](double x) { return withCommas(x * 100.0) + " %"; };
    std::vector<std::string> notes = {
        "점수 = (표적 고객 " + withCommas(st.wTarget) + (ri.comp ? " + 경쟁 적음 " + withCommas(st.wComp) : std::string()) + " + 가까움 " +
            withCommas(st.wNear) + " + 규모 " + withCommas(st.wScale) + (ri.access ? " + 교통 " + withCommas(st.wAccess) : std::string()) +
            ") 가중 평균 × 100." +
            (ri.comp ? std::string() : " 경쟁 적음은 상가(상권)정보가 없는 후보지가 있어 뺐습니다.") +
            (ri.access ? std::string() : " 교통은 교통 자료(오픈스트리트맵 정류장·주차장 · 땅 높이)를 못 잰 후보지가 있어 뺐습니다.") +
            " 지금 영업(가동 예정 사업장)은 건물 자료에 지을 건물이 없어 뺐습니다. 가중치는 상권 패널에서 바꿉니다.",
        "근무 인원 = 고른 고객 사업장 연면적 ÷ 1인 면적(가정: 업무 15 · 연구 20 · 병원 25 · 공장 40 · 창고 100 m²) — 실제 인원이 아닙니다.",
        populationReady()
            ? "표적 = 근무 인원 × 표적 비율. 표적 비율 = 후보지 시·군·구 주민 20~64세 중 " + st.audience.text() + "의 몫(행정안전부 주민등록 인구 " + populationMonth() +
                  ") — 근무자의 성·연령 구성이 그 시·군·구 주민과 같다고 가정(사업장별 근무자 성·연령은 공개 자료가 없음). 예상 회원 = 표적 × " + pct(st.joinRate) +
                  "(가정). 표적 고객 점수 = 표적 ÷ 후보 중 최대." +
                  " 주민 표적 = 반경 안에 든 법정동마다 그 동 " + st.audience.text() + " 주민 × (반경 안 주거 건물 연면적 ÷ 그 동 주거 연면적) × " +
                  pct(st.residentRate) + " — 동 안에서 주거 연면적에 고르게 산다고 가정. 동네에 살면서 근처에서 일하는 사람은 두 번 셀 수 있습니다."
            : "표적 = 근무 인원 × 표적 비율(가정: 공공 " + pct(st.ratePublic) + " · 대기업 " + pct(st.rateCorp) + " · 그 밖 " + pct(st.targetRate) +
                  " — 주민등록 인구 자료(공공데이터포털 15099158)를 두면 고른 성별·연령대로 바뀝니다), 예상 회원 = 표적 × " + pct(st.joinRate) + "(가정).",
        "경쟁 적음 = 후보 중 가장 적은 '표적 1천 명당 경쟁 가게' ÷ 이 후보의 값. 경쟁 가게 = 반경 안 상가정보의 같은 업종 소분류(필라테스 → 요가/필라테스 학원, 피부관리 → 피부 관리실 …) — "
        "상가정보 업종 분류가 틀린 가게도 섞여 있어 1천 명당 값은 후보끼리 견주는 데만 씁니다(표적 = 직장 + 주민).",
        "가까움 = 100 − (고객 사업장·반경 안 주거 건물까지 표적 가중 평균 걸어서 분 − 3) × 7. 거리는 건물 가운데끼리 직선, 걸어서 = 직선 ÷ 분당 80 m(실제 길은 더 멂).",
        "교통 = 대중교통 40 %(" + withCommas(access::kBusR) + " m 안 버스 정류장 " + withCommas(access::kBusFull) + "곳 = 만점 · 역 " +
            withCommas(access::kRailFull) + " m 안 = 만점 → " + withCommas(access::kRailZero) + " m = 0) + 주차 30 %(" + withCommas(access::kParkR) + " m 안 " +
            withCommas(access::kParkFull) + "면 = 만점 — 주차장 표준데이터 주차구획수 + 오픈스트리트맵 주차장 넓이 ÷ " + withCommas(access::kM2PerSpace) +
            " m² + 주차 건물, 후보지 건물 부설 주차장은 빠짐) + 언덕 30 %(오르막 1 m = 평지 " + withCommas(access::kClimbWalk) + " m · 둘레 경사 가운데 값이 " +
            withCommas(access::kSlopeFree) + " % 넘는 1 %p = " + withCommas(access::kSlopeWalk) + " m 더 걷는 셈, " + withCommas(access::kHillZero) +
            " m = 0 · 칸 방식만). 못 잰 부분은 빼고 다시 나눔.",
        ri.capacity ? "규모 = 그 층에 들어가는 홀 가구(리포머 …) 대수 ÷ 후보 중 최대 — 가상 배치(윤곽 안 가장 큰 직사각형, 넓은 층은 임대 구획을 가정)로 센 것입니다."
                    : "규모 = 반경 안 업무시설 연면적 밀도(m²/km²) ÷ 후보 중 최대 — 모든 후보지에 가게를 배치하면 들어가는 가구 대수로 바뀝니다.",
        "고객 구분은 건물 이름·용도로 나눈 것이라 틀릴 수 있습니다: 공공(청사·우체국·경찰·소방 …) · 대기업 · 연구소 · 병원(5천 m² 이상) · "
        "대형 사업장(이름이 없어도 한 필지의 공장·창고·연구 연면적 2만 m² 이상) · 기업·오피스텔(그 밖의 이름 있는 업무시설).",
        "대기업은 건물 이름에 그룹 이름(삼성·SK·LG·현대자동차 …)이 든 사옥·연구소만 잡힙니다. 남의 건물에 세 든 대기업 사무실은 건물 자료에 없어 빠집니다.",
        "직장인 고객이 많은 자리라면 점심(12~13시)과 퇴근 뒤(18~20시) 수업 위주로 시간표를 짜는 것을 권합니다.",
    };
    for (const auto& n : notes) { w.para("· " + n, 8.5, kSub); w.y += 3; }

    // 후보지마다
    for (const auto& r : rs) {
        const auto& c = cands[r.index];
        w.pageBreak();
        d.text(kL, w.y + 14, 17, "후보지 " + c.str("letter"), kAccent);
        w.right(kR, w.y + 14, 13, withCommas(r.score) + "점", kInk);
        w.y += 22;
        w.para(addressWithFloor(c), 11, kInk);
        w.y += 2;
        if (const mj::Value* store = c.get("store")) {
            w.para("가게 배치(가상, " + std::to_string(static_cast<int>(store->num("floor"))) + "층" +
                       (store->str("reader") == "claude" ? ", 설정표: Claude 가 읽음" : "") + "): " + store->str("summary"), 9, kInk);
            w.y += 2;
            const mj::Value* hall = store->get("hall");
            const std::string hallName = hall ? hall->str("name") : std::string();
            const int fl = static_cast<int>(store->num("floor", 1));
            if (const mj::Value* plan = store->get("plan")) {
                const PlanView pv = planOf(*plan, c.get("custom"), fl, hallName);
                if (pv.ok) {
                    w.need(250);
                    drawPlan(d, pv, kL, w.y + 6, kR - kL, 222, true);
                    w.y += 232;
                    w.para(aisleText(pv) + " · 가상 배치(실제 도면·기둥·입구 위치 모름) · 건물 긴 변을 가로로", 8, kSub);
                    w.y += 2;
                }
            }
            // 배치안 비교 — 인테리어 편집 탭에서 저장한 안(custom variants)
            const mj::Value* cu = c.get("custom");
            const mj::Value* vs = cu && cu->kind == mj::Value::Object ? cu->get("variants") : nullptr;
            if (vs && vs->kind == mj::Value::Object && !vs->o.empty()) {
                w.heading("배치안 비교 (" + std::to_string(vs->o.size()) + "안)");
                const double cw = (kR - kL - 16) / 2, ch = 150;
                std::size_t k = 0;
                for (const auto& [name, vv] : vs->o) {
                    const mj::Value* vp = vv.get("plan");
                    if (!vp) continue;
                    const PlanView pv = planOf(*vp, vv.get("custom"), fl, vv.str("hallName", hallName));
                    if (!pv.ok) continue;
                    if (k % 2 == 0) { w.need(ch + 64); w.y += 8; }
                    const double cx = kL + (k % 2) * (cw + 16), top = w.y;
                    d.text(cx, top + 10, 10, name, kAccent);
                    drawPlan(d, pv, cx, top + 16, cw, ch, false);
                    d.text(cx, top + ch + 28, 7.5, w.fit(customText(vv.get("custom"), fl), 7.5, cw), kAccent);
                    d.text(cx, top + ch + 40, 7.5, w.fit(pv.fp.summary, 7.5, cw), kInk);
                    d.text(cx, top + ch + 52, 7.5, w.fit(aisleText(pv), 7.5, cw), kSub);
                    if (k % 2 == 1) w.y += ch + 56;
                    ++k;
                }
                if (k % 2 == 1) w.y += ch + 56;
            }
        } else if (!c.str("concept").empty() || !c.str("interior").empty()) {
            w.para("층 배치(가상): " + c.str("concept") + (c.str("interior").empty() ? std::string() : " → " + c.str("interior")), 9, kSub);
            w.y += 2;
        }
        if (const mj::Value* a = c.get("access"); a && r.access >= 0) {
            std::string parts;
            auto part = [&](const char* nm, double v) { if (v >= 0) parts += (parts.empty() ? "" : " · ") + std::string(nm) + " " + withCommas(v * 100); };
            part("대중교통", access::transitScore(*a));
            part("주차", access::parkingScore(*a));
            part("언덕", access::hillScore(*a));
            w.para("교통 " + withCommas(r.access * 100) + "점(" + parts + "): " + access::summary(*a), 9, kInk);
            if (!a->str("sources").empty())
                w.para("교통 자료: " + a->str("sources") + (a->str("sources").find("오픈스트리트맵") != std::string::npos ? " — © OpenStreetMap contributors" : "") +
                           (a->get("hill") ? " · 땅 높이 Copernicus DEM GLO-30" : ""), 8, kSub);
            w.y += 2;
        }
        if (r.compCount >= 0) {
            char per[32];
            std::snprintf(per, sizeof per, "%.1f", r.compPer);
            w.para("경쟁: 반경 " + withCommas(c.num("radius")) + " m 안 " + compText(c) + " (표적 1천 명당 " + per + "곳)", 9, kInk);
            w.y += 2;
        }
        w.para("반경 " + withCommas(c.num("radius")) + " m · 건물 " + withCommas(c.num("buildings")) + "동 · 업무시설 연면적 " +
                   withCommas(c.num("officeArea")) + " m² · 고객 " + std::to_string(activeCustomers(c).size()) + "곳 · 추정 " +
                   withCommas(peopleOf(c)) + "명 → 표적 " + withCommas(r.targetPeople) + "명 · 예상 회원 " +
                   withCommas(r.targetPeople * st.joinRate) + "명(가정)" +
                   (c.str("savedAt").empty() ? std::string() : " · " + c.str("savedAt")),
               9, kSub);
        if (r.residentPeople > 0) {
            w.y += 2;
            w.para("표적 " + withCommas(r.targetPeople) + "명 = 직장 " + withCommas(r.workerPeople) + " + 주민 " + withCommas(r.residentPeople) +
                       "명(" + residentDongsText(c, st, 3) + ")",
                   9, kSub);
        }
        if (c.get("bigCorps")) {   // 대기업 인식 전에 저장한 후보지에는 없다
            std::string corps;
            int n = 0;
            for (const auto& g : c.arr("bigCorps")) {
                n += static_cast<int>(g.num("count"));
                corps += (corps.empty() ? "" : " · ") + g.str("group") + (g.num("count") > 1 ? " " + withCommas(g.num("count")) : std::string());
            }
            w.y += 2;
            w.para(n ? "주변 대기업 " + std::to_string(n) + "곳 (건물 이름 기준): " + corps : std::string("주변 대기업: 건물 이름으로는 없음"), 9,
                   n ? kAccent : kSub);
        }
        if (const auto& ce = c.arr("centre"); ce.size() >= 2) {   // 큰 대기업 사업장(bigsites.h) — 반경 밖이어도 거리로
            std::string near;
            std::size_t k = 0;
            for (const auto& [bs, d] : bigSitesNear(ce[0].n, ce[1].n, 30000.0)) {
                if (k++ >= 3) break;
                char km[32];
                std::snprintf(km, sizeof km, "%.1f km", d / 1000.0);
                near += (near.empty() ? "" : " · ") + std::string(bs->name) +
                        (std::string(bs->status) == "운영" ? std::string() : std::string("(") + bs->status + ")") + " " + km;
            }
            if (!near.empty()) {
                w.y += 2;
                w.para("가까운 대기업 사업장(가운데까지 직선): " + near, 9, kSub);
            }
        }

        if (!c.arr("uses").empty()) {
            w.heading("반경 안 용도(연면적 순)");
            double maxA = 1;
            for (const auto& u : c.arr("uses")) maxA = std::max(maxA, u.num("area"));
            for (const auto& u : c.arr("uses")) {
                w.need(16);
                w.y += 15;
                d.text(kL, w.y, 9, w.fit(u.str("name"), 9, 110), kInk);
                d.rect(kL + 120, w.y - 8, 250 * u.num("area") / maxA, 9, kBar);
                w.right(kR, w.y, 9, std::to_string(static_cast<int>(u.num("count"))) + "동 · " + withCommas(u.num("area")) + " m²", kSub);
            }
        }

        w.heading("고른 고객");
        const auto cs = activeCustomers(c);
        if (cs.empty()) { w.y += 16; d.text(kL, w.y, 9, "고른 고객이 없습니다.", kSub); continue; }
        // 열: 번호 · 구분 · 이름(왼쪽 맞춤) | 연면적 · 층 · 거리 · 추정(오른쪽 끝 맞춤)
        const double xNo = kL, xKind = kL + 20, xName = kL + 80, nameEnd = kL + 275;   // 구분 칸은 "대형 사업장"까지
        const double rightEdge[] = {kL + 345, kL + 378, kL + 430, kR};
        const char* rightHead[] = {"연면적(m²)", "거리(m)", "걸어서", "추정(명)"};
        w.y += 18;
        d.text(xKind, w.y, 8.5, "구분", kSub);
        d.text(xName, w.y, 8.5, "이름", kSub);
        for (int i = 0; i < 4; ++i) w.right(rightEdge[i], w.y, 8.5, rightHead[i], kSub);
        w.y += 6;
        d.line(kL, w.y, kR, w.y, 0.4, kRule);
        int k = 0;
        for (const auto& cu : cs) {
            w.need(16);
            w.y += 15;
            d.text(xNo, w.y, 9, std::to_string(++k), kSub);
            d.text(xKind, w.y, 9, cu.str("kind"), kInk);
            d.text(xName, w.y, 9, w.fit(cu.str("name"), 9, nameEnd - xName), kInk);
            const std::string v[] = {withCommas(cu.num("area")), withCommas(cu.num("dist")),
                                     std::to_string(static_cast<int>(cu.num("dist") / 80.0 + 0.5)) + "분", withCommas(cu.num("people"))};
            for (int i = 0; i < 4; ++i) w.right(rightEdge[i], w.y, 9, v[i], kInk);
        }
        // 가까운 경쟁 가게
        const mj::Value* comp = c.get("competition");
        if (comp && !comp->arr("nearest").empty()) {
            w.heading("가까운 경쟁 가게 (상가정보)");
            w.y += 18;
            d.text(xKind, w.y, 8.5, "업종", kSub);
            d.text(kL + 150, w.y, 8.5, "상호", kSub);
            d.text(kL + 330, w.y, 8.5, "건물·주소", kSub);
            w.right(kR, w.y, 8.5, "거리(m) · 층", kSub);
            w.y += 6;
            d.line(kL, w.y, kR, w.y, 0.4, kRule);
            // 가까운 순 표본이라 쪽 끝에서 몇 줄만 넘치면 새 쪽(거의 빈 쪽)을 만들지 않고 이 쪽에 들어가는 만큼만 — 줄인 곳 수는 적는다
            const auto& nearest = comp->arr("nearest");
            int fits = 0;
            for (double yy = w.y; yy + 16 <= kBottom; yy += 15) ++fits;
            size_t show = nearest.size();
            if (static_cast<int>(show) > fits && fits >= 4) show = static_cast<size_t>(fits - 1);   // 한 줄은 '… 더' 자리
            int m = 0;
            for (const auto& cp : nearest) {
                if (static_cast<size_t>(m) >= show) {
                    w.y += 15;
                    d.text(xKind, w.y, 8.5, "… 가까운 순 " + std::to_string(nearest.size() - show) + "곳 더 (지면이 모자라 줄임)", kSub);
                    break;
                }
                w.need(16);
                w.y += 15;
                d.text(xNo, w.y, 9, std::to_string(++m), kSub);
                d.text(xKind, w.y, 9, w.fit(cp.str("cls"), 9, 125), kInk);
                d.text(kL + 150, w.y, 9, w.fit(cp.str("name"), 9, 172), kInk);
                d.text(kL + 330, w.y, 9, w.fit(cp.str("where"), 9, 110), kSub);
                const std::string fl = cp.str("floor");
                w.right(kR, w.y, 9, withCommas(cp.num("dist")) + (fl.empty() ? std::string() : " · " + fl + (fl.back() == '\xb5' ? "" : "층")), kInk);
            }
        }
    }
    w.foot();
    return d.save(pdfPath, err);
}

}  // namespace site

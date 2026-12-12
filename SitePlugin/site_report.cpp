#include "site_report.h"

#include "pdf_doc.h"

#include <algorithm>
#include <cmath>
#include <ctime>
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
    s.wNear = std::clamp(v.num("wNear", s.wNear), 0.0, 50.0);
    s.wScale = std::clamp(v.num("wScale", s.wScale), 0.0, 50.0);
    s.targetRate = std::clamp(v.num("targetRate", s.targetRate), 0.0, 1.0);
    s.joinRate = std::clamp(v.num("joinRate", s.joinRate), 0.0, 1.0);
    return s;
}

bool saveSettings(const Settings& s, std::string* err) {
    mj::Value v = mj::Value::object();
    v.set("wTarget", mj::Value::of(s.wTarget));
    v.set("wNear", mj::Value::of(s.wNear));
    v.set("wScale", mj::Value::of(s.wScale));
    v.set("targetRate", mj::Value::of(s.targetRate));
    v.set("joinRate", mj::Value::of(s.joinRate));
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
namespace {
}

std::vector<Ranked> rankCandidates(const std::vector<mj::Value>& cands, const Settings& st) {
    const double used = st.wTarget + st.wNear + st.wScale;
    std::vector<Ranked> rs;
    double maxPeople = 0, maxDensity = 0;
    for (std::size_t i = 0; i < cands.size(); ++i) {
        const auto& c = cands[i];
        Ranked r;
        r.index = i;
        double w = 0, wd = 0;
        for (const auto& cu : c.arr("customers")) { w += cu.num("people"); wd += cu.num("people") * cu.num("dist"); }
        r.avgDist = w > 0 ? wd / w : 0;
        const double radius = std::max(1.0, c.num("radius", 500));
        r.density = c.num("officeArea") / (3.14159265358979 * radius * radius / 1e6);
        r.near = w > 0 ? std::clamp(1.0 - r.avgDist / radius, 0.0, 1.0) : 0.0;
        maxPeople = std::max(maxPeople, c.num("people"));
        maxDensity = std::max(maxDensity, r.density);
        rs.push_back(r);
    }
    for (auto& r : rs) {
        r.target = maxPeople > 0 ? cands[r.index].num("people") / maxPeople : 0;
        r.scale = maxDensity > 0 ? r.density / maxDensity : 0;
        r.score = used > 0 ? (st.wTarget * r.target + st.wNear * r.near + st.wScale * r.scale) / used * 100.0 : 0.0;
    }
    std::sort(rs.begin(), rs.end(), [](const Ranked& a, const Ranked& b) { return a.score > b.score; });

    // 이유 — 요인마다 후보 중 몇 위인지
    auto place = [&](double Ranked::*f, const Ranked& me) {
        int k = 1;
        for (const auto& o : rs) if (o.*f > me.*f + 1e-9) ++k;
        return k;
    };
    const bool many = rs.size() > 1;
    for (auto& r : rs) {
        const auto& c = cands[r.index];
        const int pt = place(&Ranked::target, r), pn = place(&Ranked::near, r), ps = place(&Ranked::scale, r);
        auto rank = [&](int k, const char* best) { return !many ? std::string() : k == 1 ? std::string(" — ") + best : " — " + std::to_string(k) + "위"; };
        std::string s = "표적 고객 약 " + withCommas(c.num("people")) + "명" + rank(pt, "가장 많음");
        if (c.arr("customers").empty()) s += " (고객을 고르지 않음)";
        else s += " · 고객까지 평균 " + withCommas(r.avgDist) + " m" + rank(pn, "가장 가까움");
        const std::string dens = r.density >= 1e5 ? withCommas(r.density / 10000.0) + "만" : withCommas(r.density);   // 10만 아래는 그대로
        s += " · 업무시설 " + dens + " m²/km²" + rank(ps, "가장 밀집");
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
}  // namespace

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
    Writer w{d, 0, 0, {}};
    w.footer = title + " · " + nowText("%Y-%m-%d %H:%M") + " · LotCAD SitePlugin";
    w.pageBreak();

    // 머리
    w.y += 8;
    d.text(kL, w.y + 14, 22, title, kInk);
    w.y += 36;
    d.text(kL, w.y, 9.5, nowText("%Y년 %m월 %d일") + " · 후보지 " + std::to_string(cands.size()) + "곳 · 건물 자료: 국토교통부 건물통합정보(AL_D010)", kSub);
    w.y += 6;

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
    const double cols[] = {kL, kL + 34, kL + 130, kL + 215, kL + 310, kL + 400, kR};
    const char* heads[] = {"후보지", "근무 인원(명)", "표적(명)", "평균 거리(m)", "업무시설 연면적(m²)", "점수"};
    w.y += 18;
    for (int i = 0; i < 6; ++i) {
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
        const std::string vals[] = {withCommas(c.num("people")), withCommas(c.num("people") * st.targetRate),
                                    c.arr("customers").empty() ? "-" : withCommas(r.avgDist), withCommas(c.num("officeArea")), withCommas(r.score)};
        for (int i = 0; i < 5; ++i) w.right(cols[i + 2] - 4, w.y, 9.5, vals[i], kInk);
    }

    // 계산 방법
    w.heading("점수 계산과 가정");
    w.y += 4;
    const auto pct = [](double x) { return withCommas(x * 100.0) + " %"; };
    const std::vector<std::string> notes = {
        "점수 = (표적 고객 " + withCommas(st.wTarget) + " + 가까움 " + withCommas(st.wNear) + " + 규모 " + withCommas(st.wScale) +
            ") 가중 평균 × 100. 경쟁 적음·지금 영업은 상가(상권)정보 자료가 아직 없어 뺐습니다. 가중치는 상권 패널에서 바꿉니다.",
        "근무 인원 = 고른 고객 사업장 연면적 ÷ 1인 면적(가정: 업무 15 · 연구 20 · 병원 25 · 공장 40 · 창고 100 m²) — 실제 인원이 아닙니다.",
        "표적 = 근무 인원 × " + pct(st.targetRate) + ", 예상 회원 = 표적 × " + pct(st.joinRate) +
            " (둘 다 가정 — 통계청 성·연령 인구 자료로 바꿔야 합니다). 표적 고객 점수 = 근무 인원 ÷ 후보 중 최대.",
        "가까움 = 1 − (고객까지 인원 가중 평균 거리 ÷ 반경). 거리는 건물 가운데끼리의 직선 거리, 걸어서 = 직선 거리 ÷ 분당 80 m(실제 길은 더 멂).",
        "규모 = 반경 안 업무시설 연면적 밀도(m²/km²) ÷ 후보 중 최대. 반경이 다른 후보끼리도 견줄 수 있게 넓이로 나눴습니다.",
        "고객 구분은 건물 이름·용도로 나눈 것이라 틀릴 수 있습니다: 공공(청사·우체국·경찰·소방 …) · 대기업 · 연구소 · 병원(5천 m² 이상) · "
        "대형 사업장(이름이 없어도 한 필지의 공장·창고·연구 연면적 2만 m² 이상) · 기업·오피스텔(그 밖의 이름 있는 업무시설).",
        "대기업은 건물 이름에 그룹 이름(삼성·SK·LG·현대자동차 …)이 든 사옥·연구소만 잡힙니다. 남의 건물에 세 든 대기업 사무실은 건물 자료에 없어 빠집니다.",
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
        if (!c.str("concept").empty() || !c.str("interior").empty()) {
            w.para("층 배치(가상): " + c.str("concept") + (c.str("interior").empty() ? std::string() : " → " + c.str("interior")), 9, kSub);
            w.y += 2;
        }
        w.para("반경 " + withCommas(c.num("radius")) + " m · 건물 " + withCommas(c.num("buildings")) + "동 · 업무시설 연면적 " +
                   withCommas(c.num("officeArea")) + " m² · 고객 " + std::to_string(c.arr("customers").size()) + "곳 · 추정 " +
                   withCommas(c.num("people")) + "명 → 표적 " + withCommas(c.num("people") * st.targetRate) + "명 · 예상 회원 " +
                   withCommas(c.num("people") * st.targetRate * st.joinRate) + "명(가정)" +
                   (c.str("savedAt").empty() ? std::string() : " · " + c.str("savedAt")),
               9, kSub);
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
        const auto& cs = c.arr("customers");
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
    }
    w.foot();
    return d.save(pdfPath, err);
}

}  // namespace site

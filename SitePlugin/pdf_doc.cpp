#include "pdf_doc.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>

namespace pdf {

namespace {
    uint16_t be16(const std::string& d, std::size_t o) {
        return o + 2 <= d.size() ? static_cast<uint16_t>((static_cast<unsigned char>(d[o]) << 8) | static_cast<unsigned char>(d[o + 1])) : 0;
    }
    int16_t bes16(const std::string& d, std::size_t o) { return static_cast<int16_t>(be16(d, o)); }
    uint32_t be32(const std::string& d, std::size_t o) { return (static_cast<uint32_t>(be16(d, o)) << 16) | be16(d, o + 2); }
    void put16(std::string& d, uint16_t v) { d += static_cast<char>(v >> 8); d += static_cast<char>(v & 0xFF); }
    void put32(std::string& d, uint32_t v) { put16(d, static_cast<uint16_t>(v >> 16)); put16(d, static_cast<uint16_t>(v & 0xFFFF)); }
    void set16(std::string& d, std::size_t o, uint16_t v) { d[o] = static_cast<char>(v >> 8); d[o + 1] = static_cast<char>(v & 0xFF); }
    void set32(std::string& d, std::size_t o, uint32_t v) { set16(d, o, static_cast<uint16_t>(v >> 16)); set16(d, o + 2, static_cast<uint16_t>(v & 0xFFFF)); }

    uint32_t checksum(const std::string& d) {
        uint32_t s = 0;
        for (std::size_t i = 0; i < d.size(); i += 4) {
            uint32_t w = 0;
            for (int k = 0; k < 4; ++k) w = (w << 8) | (i + k < d.size() ? static_cast<unsigned char>(d[i + k]) : 0);
            s += w;
        }
        return s;
    }

    std::string num(double v) {
        char b[32];
        std::snprintf(b, sizeof b, "%.2f", v);
        return b;
    }
    std::string color(Rgb c, const char* op) {
        char b[64];
        std::snprintf(b, sizeof b, "%.3f %.3f %.3f %s", c.r, c.g, c.b, op);
        return b;
    }
}  // namespace

std::vector<uint32_t> utf8Codepoints(const std::string& s) {
    std::vector<uint32_t> out;
    for (std::size_t i = 0; i < s.size();) {
        const unsigned char c = static_cast<unsigned char>(s[i]);
        uint32_t cp = c;
        int n = 0;
        if (c >= 0xF0) { cp = c & 0x07; n = 3; }
        else if (c >= 0xE0) { cp = c & 0x0F; n = 2; }
        else if (c >= 0xC0) { cp = c & 0x1F; n = 1; }
        ++i;
        for (int k = 0; k < n && i < s.size(); ++k, ++i) cp = (cp << 6) | (static_cast<unsigned char>(s[i]) & 0x3F);
        out.push_back(cp);
    }
    return out;
}

bool Doc::loadFont(const std::string& ttfPath, std::string* err) {
    std::ifstream in(std::filesystem::u8path(ttfPath), std::ios::binary);
    if (!in) { if (err) *err = "글꼴을 못 엶: " + ttfPath; return false; }
    font_.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    const std::string& d = font_;
    if (d.size() < 12 || (be32(d, 0) != 0x00010000 && be32(d, 0) != 0x74727565)) { if (err) *err = "TrueType 글꼴이 아님: " + ttfPath; return false; }
    const uint16_t n = be16(d, 4);
    for (uint16_t i = 0; i < n; ++i) {
        const std::size_t r = 12 + 16u * i;
        tables_[d.substr(r, 4)] = Table{be32(d, r + 8), be32(d, r + 12)};
    }
    for (const char* need : {"head", "hhea", "hmtx", "maxp", "cmap", "loca", "glyf"})
        if (!tables_.count(need)) { if (err) *err = std::string("글꼴에 ") + need + " 표가 없음(윤곽이 glyf 인 TrueType 만)"; return false; }
    const uint32_t head = tables_["head"].off, hhea = tables_["hhea"].off, hmtx = tables_["hmtx"].off;
    unitsPerEm_ = be16(d, head + 18);
    for (int k = 0; k < 4; ++k) bbox_[k] = bes16(d, head + 36 + 2u * static_cast<unsigned>(k));
    locFormat_ = bes16(d, head + 50);
    numGlyphs_ = be16(d, tables_["maxp"].off + 4);
    ascent_ = bes16(d, hhea + 4);
    descent_ = bes16(d, hhea + 6);
    const uint16_t nh = be16(d, hhea + 34);
    advance_.resize(numGlyphs_);
    for (uint16_t g = 0; g < numGlyphs_; ++g) advance_[g] = be16(d, hmtx + 4u * std::min<uint16_t>(g, static_cast<uint16_t>(nh - 1)));

    // cmap — (3,10) 형식 12 가 있으면 그것, 아니면 (3,1)/(0,*) 형식 4
    const uint32_t cm = tables_["cmap"].off;
    uint32_t sub4 = 0, sub12 = 0;
    for (uint16_t i = 0, nt = be16(d, cm + 2); i < nt; ++i) {
        const uint16_t pid = be16(d, cm + 4 + 8u * i), eid = be16(d, cm + 6 + 8u * i);
        const uint32_t off = cm + be32(d, cm + 8 + 8u * i);
        const uint16_t fmt = be16(d, off);
        if (fmt == 12 && (pid == 3 || pid == 0)) sub12 = off;
        if (fmt == 4 && ((pid == 3 && eid == 1) || pid == 0) && !sub4) sub4 = off;
    }
    if (sub12) {
        const uint32_t groups = be32(d, sub12 + 12);
        for (uint32_t g = 0; g < groups; ++g) {
            const std::size_t r = sub12 + 16 + 12u * g;
            const uint32_t s = be32(d, r), e = be32(d, r + 4), gid = be32(d, r + 8);
            for (uint32_t c = s; c <= e && c < 0x110000; ++c) cmap_[c] = static_cast<uint16_t>(gid + (c - s));
        }
    } else if (sub4) {
        const uint16_t segX2 = be16(d, sub4 + 6);
        const std::size_t ends = sub4 + 14, starts = ends + segX2 + 2, deltas = starts + segX2, ranges = deltas + segX2;
        for (uint16_t i = 0; i < segX2 / 2; ++i) {
            const uint16_t e = be16(d, ends + 2u * i), s = be16(d, starts + 2u * i), ro = be16(d, ranges + 2u * i);
            const int16_t delta = bes16(d, deltas + 2u * i);
            for (uint32_t c = s; c <= e && c != 0xFFFF; ++c) {
                uint16_t g;
                if (ro == 0) g = static_cast<uint16_t>(c + static_cast<uint16_t>(delta));
                else {
                    g = be16(d, ranges + 2u * i + ro + 2u * (c - s));
                    if (g) g = static_cast<uint16_t>(g + static_cast<uint16_t>(delta));
                }
                if (g) cmap_[c] = g;
            }
        }
    } else { if (err) *err = "글꼴 cmap 에 유니코드 표가 없음"; return false; }
    return true;
}

uint16_t Doc::glyphOf(uint32_t cp) const {
    auto it = cmap_.find(cp);
    return it == cmap_.end() ? 0 : it->second;
}

uint32_t Doc::glyphOffset(uint16_t gid) const {
    const uint32_t loca = tables_.at("loca").off;
    return locFormat_ ? be32(font_, loca + 4u * gid) : 2u * be16(font_, loca + 2u * gid);
}

double Doc::textWidth(const std::string& utf8, double size) const {
    double w = 0;
    for (uint32_t cp : utf8Codepoints(utf8)) {
        const uint16_t g = glyphOf(cp);
        w += g < advance_.size() ? advance_[g] : unitsPerEm_ / 2;
    }
    return w * size / unitsPerEm_;
}

void Doc::newPage() { pages_.emplace_back(); }

void Doc::text(double x, double y, double size, const std::string& utf8, Rgb c) {
    if (pages_.empty()) newPage();
    std::string hex;
    for (uint32_t cp : utf8Codepoints(utf8)) {
        const uint16_t g = glyphOf(cp);
        used_.insert(g);
        if (g && !toUnicode_.count(g)) toUnicode_[g] = cp;
        char b[8];
        std::snprintf(b, sizeof b, "%04X", g);
        hex += b;
    }
    pages_.back() += "BT /F1 " + num(size) + " Tf " + color(c, "rg") + " " + num(x) + " " + num(kH - y) + " Td <" + hex + "> Tj ET\n";
}

void Doc::line(double x1, double y1, double x2, double y2, double width, Rgb c) {
    if (pages_.empty()) newPage();
    pages_.back() += color(c, "RG") + " " + num(width) + " w " + num(x1) + " " + num(kH - y1) + " m " + num(x2) + " " + num(kH - y2) + " l S\n";
}

void Doc::rect(double x, double y, double w, double h, Rgb fill) {
    if (pages_.empty()) newPage();
    pages_.back() += color(fill, "rg") + " " + num(x) + " " + num(kH - y - h) + " " + num(w) + " " + num(h) + " re f\n";
}

void Doc::strokeRect(double x, double y, double w, double h, double width, Rgb c) {
    if (pages_.empty()) newPage();
    pages_.back() += color(c, "RG") + " " + num(width) + " w " + num(x) + " " + num(kH - y - h) + " " + num(w) + " " + num(h) + " re S\n";
}

// 쓴 글리프만 남긴 글꼴 — 글리프 번호는 그대로 두고(cmap·hmtx 를 안 고쳐도 된다) 안 쓴 글리프의 윤곽만 비운다
std::string Doc::subsetFont() const {
    std::set<uint16_t> keep = used_;
    const uint32_t glyf = tables_.at("glyf").off;
    std::vector<uint16_t> todo(keep.begin(), keep.end());
    while (!todo.empty()) {   // 합성 글리프의 부품
        const uint16_t g = todo.back();
        todo.pop_back();
        if (g >= numGlyphs_) continue;
        const uint32_t a = glyphOffset(g), b = glyphOffset(static_cast<uint16_t>(g + 1));
        if (b <= a || bes16(font_, glyf + a) >= 0) continue;
        std::size_t p = glyf + a + 10;
        for (uint16_t flags = 0x20; flags & 0x20;) {
            flags = be16(font_, p);
            const uint16_t comp = be16(font_, p + 2);
            p += 4 + ((flags & 1) ? 4 : 2);
            if (flags & 8) p += 2;
            else if (flags & 0x40) p += 4;
            else if (flags & 0x80) p += 8;
            if (keep.insert(comp).second) todo.push_back(comp);
        }
    }
    std::string newGlyf, newLoca;
    for (uint32_t g = 0; g < numGlyphs_; ++g) {
        put32(newLoca, static_cast<uint32_t>(newGlyf.size()));
        if (!keep.count(static_cast<uint16_t>(g))) continue;
        const uint32_t a = glyphOffset(static_cast<uint16_t>(g)), b = glyphOffset(static_cast<uint16_t>(g + 1));
        if (b > a) newGlyf.append(font_, glyf + a, b - a);
        while (newGlyf.size() % 4) newGlyf += '\0';
    }
    put32(newLoca, static_cast<uint32_t>(newGlyf.size()));

    std::map<std::string, std::string> out;
    for (const char* t : {"cmap", "head", "hhea", "hmtx", "maxp", "name", "OS/2", "post", "prep", "cvt ", "fpgm", "gasp"}) {
        auto it = tables_.find(t);
        if (it != tables_.end()) out[t] = font_.substr(it->second.off, it->second.len);
    }
    out["glyf"] = newGlyf;
    out["loca"] = newLoca;
    std::string& head = out["head"];
    set32(head, 8, 0);   // checkSumAdjustment — 아래에서 다시
    set16(head, 50, 1);  // loca 는 4바이트

    const uint16_t n = static_cast<uint16_t>(out.size());
    uint16_t pow2 = 1, log2 = 0;
    while (pow2 * 2 <= n) { pow2 = static_cast<uint16_t>(pow2 * 2); ++log2; }
    std::string f;
    put32(f, 0x00010000);
    put16(f, n);
    put16(f, static_cast<uint16_t>(pow2 * 16));
    put16(f, log2);
    put16(f, static_cast<uint16_t>(n * 16 - pow2 * 16));
    uint32_t off = 12 + 16u * n;
    std::string body;
    std::size_t headAt = 0;
    for (auto& [tag, data] : out) {   // map 은 태그 차례
        f += tag;
        put32(f, checksum(data));
        put32(f, off + static_cast<uint32_t>(body.size()));
        put32(f, static_cast<uint32_t>(data.size()));
        if (tag == "head") headAt = off + body.size();
        body += data;
        while (body.size() % 4) body += '\0';
    }
    f += body;
    set32(f, headAt + 8, 0xB1B0AFBAu - checksum(f));
    return f;
}

bool Doc::save(const std::string& path, std::string* err) {
    if (pages_.empty()) newPage();
    std::string out = "%PDF-1.4\n%\xE2\xE3\xCF\xD3\n";
    std::vector<std::size_t> offs;
    auto obj = [&](const std::string& body) {
        offs.push_back(out.size());
        out += std::to_string(offs.size()) + " 0 obj\n" + body + "\nendobj\n";
        return offs.size();
    };
    auto stream = [&](const std::string& dict, const std::string& data) {
        return obj("<< " + dict + " /Length " + std::to_string(data.size()) + " >>\nstream\n" + data + "\nendstream");
    };
    const std::string fontName = "/LOTSUB+NotoSansKR";
    const auto scale = [&](double v) { return std::to_string(static_cast<long>(v * 1000.0 / unitsPerEm_)); };

    // 1 카탈로그 · 2 쪽들(나중에 채움) — 차례를 고정하려고 자리부터
    obj("<< /Type /Catalog /Pages 2 0 R >>");
    const std::size_t pagesAt = out.size();
    obj("PAGES");   // 바꿔 끼움

    const std::string sub = subsetFont();
    const std::size_t fontFile = stream("/Length1 " + std::to_string(sub.size()), sub);
    const std::size_t desc = obj("<< /Type /FontDescriptor /FontName " + fontName + " /Flags 4 /FontBBox [" + scale(bbox_[0]) + " " + scale(bbox_[1]) +
                                 " " + scale(bbox_[2]) + " " + scale(bbox_[3]) + "] /ItalicAngle 0 /Ascent " + scale(ascent_) + " /Descent " +
                                 scale(descent_) + " /CapHeight " + scale(ascent_) + " /StemV 80 /FontFile2 " + std::to_string(fontFile) + " 0 R >>");
    std::string w = "[";
    for (uint16_t g : used_) w += std::to_string(g) + " [" + scale(g < advance_.size() ? advance_[g] : unitsPerEm_) + "] ";
    w += "]";
    const std::size_t cid = obj("<< /Type /Font /Subtype /CIDFontType2 /BaseFont " + fontName +
                                " /CIDSystemInfo << /Registry (Adobe) /Ordering (Identity) /Supplement 0 >> /FontDescriptor " +
                                std::to_string(desc) + " 0 R /DW 1000 /W " + w + " /CIDToGIDMap /Identity >>");
    std::string cmap = "/CIDInit /ProcSet findresource begin\n12 dict begin\nbegincmap\n/CIDSystemInfo << /Registry (Adobe) /Ordering (UCS) /Supplement 0 >> def\n"
                       "/CMapName /Adobe-Identity-UCS def\n/CMapType 2 def\n1 begincodespacerange\n<0000> <FFFF>\nendcodespacerange\n";
    std::vector<std::pair<uint16_t, uint32_t>> tu(toUnicode_.begin(), toUnicode_.end());
    for (std::size_t i = 0; i < tu.size(); i += 100) {
        const std::size_t n = std::min<std::size_t>(100, tu.size() - i);
        cmap += std::to_string(n) + " beginbfchar\n";
        for (std::size_t k = i; k < i + n; ++k) {
            char b[40];
            const uint32_t cp = tu[k].second;
            if (cp < 0x10000) std::snprintf(b, sizeof b, "<%04X> <%04X>\n", tu[k].first, cp);
            else std::snprintf(b, sizeof b, "<%04X> <%04X%04X>\n", tu[k].first, 0xD800 + ((cp - 0x10000) >> 10), 0xDC00 + ((cp - 0x10000) & 0x3FF));
            cmap += b;
        }
        cmap += "endbfchar\n";
    }
    cmap += "endcmap\nCMapName currentdict /CMap defineresource pop\nend\nend";
    const std::size_t toUni = stream("", cmap);
    const std::size_t font = obj("<< /Type /Font /Subtype /Type0 /BaseFont " + fontName + " /Encoding /Identity-H /DescendantFonts [" +
                                 std::to_string(cid) + " 0 R] /ToUnicode " + std::to_string(toUni) + " 0 R >>");
    std::string kids;
    for (const auto& content : pages_) {
        const std::size_t c = stream("", content);
        const std::size_t p = obj("<< /Type /Page /Parent 2 0 R /MediaBox [0 0 " + num(kW) + " " + num(kH) + "] /Resources << /Font << /F1 " +
                                  std::to_string(font) + " 0 R >> >> /Contents " + std::to_string(c) + " 0 R >>");
        kids += std::to_string(p) + " 0 R ";
    }
    // 쪽들 객체를 제자리에 다시 — 길이가 바뀌므로 뒤 오프셋을 모두 민다
    const std::string pagesBody = "2 0 obj\n<< /Type /Pages /Kids [" + kids + "] /Count " + std::to_string(pages_.size()) + " >>\nendobj\n";
    const std::string placeholder = "2 0 obj\nPAGES\nendobj\n";
    out.replace(pagesAt, placeholder.size(), pagesBody);
    const std::ptrdiff_t shift = static_cast<std::ptrdiff_t>(pagesBody.size()) - static_cast<std::ptrdiff_t>(placeholder.size());
    for (std::size_t i = 2; i < offs.size(); ++i) offs[i] = static_cast<std::size_t>(static_cast<std::ptrdiff_t>(offs[i]) + shift);

    const std::size_t xref = out.size();
    out += "xref\n0 " + std::to_string(offs.size() + 1) + "\n0000000000 65535 f \n";
    for (std::size_t o : offs) { char b[24]; std::snprintf(b, sizeof b, "%010zu 00000 n \n", o); out += b; }
    out += "trailer\n<< /Size " + std::to_string(offs.size() + 1) + " /Root 1 0 R >>\nstartxref\n" + std::to_string(xref) + "\n%%EOF\n";

    std::error_code ec;
    std::filesystem::create_directories(std::filesystem::u8path(path).parent_path(), ec);
    std::ofstream f(std::filesystem::u8path(path), std::ios::binary | std::ios::trunc);
    if (!f.write(out.data(), static_cast<std::streamsize>(out.size()))) { if (err) *err = "못 씀: " + path; return false; }
    return true;
}

}  // namespace pdf

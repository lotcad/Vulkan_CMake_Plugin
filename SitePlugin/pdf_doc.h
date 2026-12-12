// 작은 PDF 쓰기 — 보고서(글·선·칸)만. 한글은 TrueType 글꼴(엔진의 fonts/NotoSansKR-Regular.ttf)을
// 쓴 글자만 골라(서브셋) 넣는다(Type0 · CIDFontType2 · Identity-H · ToUnicode — 복사·찾기가 된다).
// 쪽 = A4 세로(595×842 pt), 좌표는 왼쪽 위가 (0,0) 이고 아래로 +y(pt).
#pragma once

#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace pdf {

struct Rgb { double r = 0, g = 0, b = 0; };

class Doc {
public:
    static constexpr double kW = 595.28, kH = 841.89;   // A4

    bool loadFont(const std::string& ttfPath, std::string* err);
    void newPage();
    int pageCount() const { return static_cast<int>(pages_.size()); }

    double textWidth(const std::string& utf8, double size) const;
    // (x, y) = 글 왼쪽 기준선
    void text(double x, double y, double size, const std::string& utf8, Rgb c = {});
    void line(double x1, double y1, double x2, double y2, double width = 0.5, Rgb c = {});
    void rect(double x, double y, double w, double h, Rgb fill);
    void strokeRect(double x, double y, double w, double h, double width = 0.5, Rgb c = {});

    bool save(const std::string& path, std::string* err);

private:
    struct Table { uint32_t off = 0, len = 0; };
    std::string font_;                       // 글꼴 파일 바이트
    std::map<std::string, Table> tables_;
    std::map<uint32_t, uint16_t> cmap_;      // 유니코드 → 글리프
    std::vector<uint16_t> advance_;          // 글리프 → 앞으로 가는 폭(글꼴 단위)
    uint16_t unitsPerEm_ = 1000;
    int16_t locFormat_ = 0;
    uint16_t numGlyphs_ = 0;
    int16_t ascent_ = 880, descent_ = -120, bbox_[4] = {0, -120, 1000, 880};
    std::set<uint16_t> used_{0};
    std::map<uint16_t, uint32_t> toUnicode_;
    std::vector<std::string> pages_;         // 쪽마다 내용 흐름

    uint16_t glyphOf(uint32_t cp) const;
    std::string subsetFont() const;
    uint32_t glyphOffset(uint16_t gid) const;
};

std::vector<uint32_t> utf8Codepoints(const std::string& s);

}  // namespace pdf

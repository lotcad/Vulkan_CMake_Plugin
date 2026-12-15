// 3dEngine_web src/lot_geo_tile.h 를 옮겨 온 것(WebGPU_CMake 286c527 — 종류 4 격자 포함) — toLocal/fromLocal(lot_shp 필요)만 뺌. 고치지 말고 원본을 다시 옮길 것
#pragma once
// 지도 자료 타일 (LGT1) - 순수 코드 (std 만). 네이티브 · 웹 · 변환 도구가 같이 쓴다.
// 형식 설명: docs/geo_tiles.md
//
//   위경도 격자 한 칸 (cellsPerDeg = 100 이면 0.01°, 10 이면 0.1°) 에 든 객체들.
//   객체는 기준점 (폴리곤 = 첫 고리 평균) 이 든 칸 하나에만 들고, 자르지 않는다 - 칸 밖으로 나간 거리는 spill 로 알린다.
//   좌표는 1e-7° 정수 (위도 1.1 cm), 앞 점과의 차를 zigzag varint 로 - 타일 첫 점만 칸 남서 모서리에서, 그 뒤는 레코드를 넘어 이어간다.
//   속성은 칸 이름 그대로 (건물 A1 A2 …) - 글은 UTF-8, 타일 안 글 표로 모은다. 수는 소수 자리만큼 키운 정수.
//   파일은 gzip 으로 싸서 둔다 (풀기는 부르는 쪽 - 웹 DecompressionStream, 네이티브 zlib). decode 는 푼 바이트를 받는다.
//   종류 4 (격자) 는 레코드 대신 칸을 덮는 점 격자 하나 - 땅 높이 (ground). 행 0 = 북쪽 가장자리, 열 0 = 서쪽,
//   가장자리 점은 옆 칸과 같다. 값 = int16 x 10^-decimals (없음 = kGridNoData).
#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace lot_geo {

enum GeomKind : uint8_t { Point = 1, Line = 2, Polygon = 3, Grid = 4 };
enum FieldType : uint8_t { Text = 0, Number = 1 };

struct FieldDef {
    std::string name;
    uint8_t type = Text;
    uint8_t decimals = 0;   // Number: 저장 = round(값 x 10^decimals)
};

struct Value {
    std::string text;
    double number = 0.0;
    bool empty = true;      // 값 없음 (글 "" · 수 빈칸)
};

using LonLat = std::array<double, 2>;   // 경도 위도 (도)

struct Record {
    std::vector<std::vector<LonLat>> parts;   // 점: 부분 1개 점 1개 · 선: 부분마다 선 · 면: 고리들 (Shapefile 차례 그대로)
    std::vector<Value> values;                // fields 차례
};

constexpr int16_t kGridNoData = -32768;

// 격자 (종류 4): rows x cols 점이 칸 하나를 덮는다 - 점 (r, c) = 위도 북쪽 - r x 칸/(rows-1), 경도 서쪽 + c x 칸/(cols-1)
struct GridData {
    int rows = 0, cols = 0;
    uint8_t decimals = 1;              // 값 = 저장 / 10^decimals (1 = 데시미터)
    std::vector<int16_t> values;       // 행 차례 (북쪽 행부터), kGridNoData = 없음
};

struct Tile {
    uint8_t kind = Polygon;
    int cellsPerDeg = 100;
    int latIndex = 0, lonIndex = 0;          // 칸 = [latIndex, latIndex+1) / cellsPerDeg 도
    std::vector<FieldDef> fields;
    std::vector<Record> records;
    GridData grid;                           // 종류 4 만
};

// 도면 원점의 위경도 (지도 자료를 처음 받을 때 정한다 - 다음 받는 곳도 같은 원점이라 이어 붙는다). .lot root "geo" {lat, lon}
struct Origin {
    bool set = false;
    double lat = 0.0, lon = 0.0;
    bool operator==(const Origin& o) const { return set == o.set && lat == o.lat && lon == o.lon; }
    bool operator!=(const Origin& o) const { return !(*this == o); }
};

// 칸 번호 (floor(도 x cellsPerDeg)) · 칸 이름 "3749_12702"
int cellIndex(double deg, int cellsPerDeg);
std::string cellKey(int latIndex, int lonIndex);
bool parseCellKey(const std::string& key, int& latIndex, int& lonIndex);

// 칸 하나를 레코드씩 쌓아 바이트로 (변환 도구)
class TileWriter {
public:
    TileWriter(uint8_t kind, int cellsPerDeg, int latIndex, int lonIndex, const std::vector<FieldDef>& fields);
    void add(const Record& r);                 // values 는 fields 수만큼 (모자라면 빈 값)
    size_t count() const { return count_; }
    double spillMeters() const { return spill_; }   // 칸 밖으로 가장 멀리 나간 점까지 (m, 대략)
    std::vector<uint8_t> finish() const;       // 머리 + 글 표 + 레코드 (gzip 전)
private:
    uint8_t kind_;
    int cellsPerDeg_, lat_, lon_;
    std::vector<FieldDef> fields_;
    std::map<std::string, uint32_t> strings_;
    std::vector<std::string> stringList_;
    std::vector<uint8_t> body_;
    size_t count_ = 0;
    double spill_ = 0.0;
    int64_t lastX_ = 0, lastY_ = 0;   // 앞 점 (1e-7°)
};

// 격자 칸 하나를 바이트로 (gzip 전) - 변환 도구 (tools/geotiles/make_ground_tiles.py 와 같은 바이트)
std::vector<uint8_t> encodeGrid(int cellsPerDeg, int latIndex, int lonIndex, const GridData& grid);

// 푼 바이트 -> 타일. 틀리면 false (why)
bool decode(const uint8_t* data, size_t size, Tile& out, std::string* why = nullptr);

// 격자 칸에서 (경도, 위도) 의 값 - 쌍선형. 네 점 가운데 없음이 섞이면 있는 점의 평균, 다 없거나 칸 밖이면 false
bool gridValue(const Tile& t, double lon, double lat, double& value);


}  // namespace lot_geo

// 땅 높이(맨땅, m) — 후보지 지도에 지형 면을 깔고 건물·도로·원·핀을 그 높이에 앉힌다.
// 자료: 격자 칸 자료의 ground 층(LGT1 종류 4 — 3dEngine_web tools/geotiles/make_ground_tiles.py).
//   Copernicus DEM GLO-30(1″ 격자 · 겉면 모델)에서 건물 자리의 솟은 곳(둘레 메운 값보다 3 m 넘게)만 깎은 맨땅.
//   자세히 = 0.01° 칸마다 37×37 점(1″) · 멀리 = 0.05° 칸마다 37×37 점(5″). 출처 표기 조건 — layer.json "license".
// 칸 방식(숨김 설정)일 때만 — 지금 자료 묶음 방식에는 땅 높이가 없다(땅 높이 0, 지금 지도 그대로). LOTCAD_SITE_GROUND=0 이면 칸 방식에서도 끔.
#pragma once
#include <map>
#include <string>
#include <utility>

#include "lot_geo_tile.h"

namespace site::ground {

struct Grid {
    std::map<std::pair<int, int>, lot_geo::Tile> near, far;   // (위도칸, 경도칸) → 칸
    bool empty() const { return near.empty() && far.empty(); }
    // 경위도 → 높이(m). 자세히 칸 먼저, 없으면 멀리 칸 — 다 없으면 false
    bool atLonLat(double lon, double lat, double& z) const;
};

// 상자(EPSG:5186 m) 안 땅 높이 — 칸 방식이 아니거나 ground 층이 없으면 false(err 는 빈 채 = 그냥 꺼짐).
// 넓으면(한 변 20 km 넘게) 멀리 칸만
bool load(double x0, double y0, double x1, double y1, Grid& out, std::string* err);

void to4326(double x, double y, double& lon, double& lat);   // EPSG:5186 → 경위도(뉴턴)

}  // namespace site::ground

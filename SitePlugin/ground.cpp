#include "ground.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <vector>

#include "geo_tiles.h"
#include "shops.h"   // lonLatTo5186

namespace site::ground {

void to4326(double x, double y, double& lon, double& lat) {
    lon = 127.0 + (x - 200000.0) / 88000.0;
    lat = 38.0 + (y - 600000.0) / 111000.0;
    for (int it = 0; it < 8; ++it) {
        double px, py, x2, y2, x3, y3;
        lonLatTo5186(lon, lat, px, py);
        lonLatTo5186(lon + 1e-4, lat, x2, y2);
        lonLatTo5186(lon, lat + 1e-4, x3, y3);
        const double a = (x2 - px) / 1e-4, b = (x3 - px) / 1e-4, c = (y2 - py) / 1e-4, d = (y3 - py) / 1e-4, det = a * d - b * c;
        if (std::fabs(det) < 1e-9) break;
        const double dx = x - px, dy = y - py;
        lon += (d * dx - b * dy) / det;
        lat += (a * dy - c * dx) / det;
        if (std::fabs(dx) + std::fabs(dy) < 1e-4) break;
    }
}

namespace {
bool sample(const std::map<std::pair<int, int>, lot_geo::Tile>& cells, double lon, double lat, double& z) {
    if (cells.empty()) return false;
    const int cpd = cells.begin()->second.cellsPerDeg;
    const auto it = cells.find({lot_geo::cellIndex(lat, cpd), lot_geo::cellIndex(lon, cpd)});
    return it != cells.end() && lot_geo::gridValue(it->second, lon, lat, z);
}
}  // namespace

bool Grid::atLonLat(double lon, double lat, double& z) const { return sample(near, lon, lat, z) || sample(far, lon, lat, z); }

bool load(double x0, double y0, double x1, double y1, Grid& out, std::string* err) {
    out = Grid{};
    if (!site::geo::enabled()) return false;
    if (const char* e = std::getenv("LOTCAD_SITE_GROUND"); e && std::string(e) == "0") return false;
    const bool wide = std::max(x1 - x0, y1 - y0) > 20000.0;
    for (bool far : {false, true}) {
        if (!far && wide) continue;
        std::vector<lot_geo::Tile> tiles;
        std::string e;
        int missing = 0;
        if (!site::geo::groundTiles(x0, y0, x1, y1, far, tiles, &e, &missing)) {
            if (err && e.find("층이 없습니다") == std::string::npos) *err = e;   // 층이 없는 칸 자료면 그냥 꺼짐
            return false;
        }
        if (missing && err) *err = "땅 높이 칸 " + std::to_string(missing) + "개를 못 받아 그 자리는 평평하게 — " + e;
        auto& dst = far ? out.far : out.near;
        for (auto& t : tiles) dst[{t.latIndex, t.lonIndex}] = std::move(t);
    }
    return !out.empty();
}

}  // namespace site::ground

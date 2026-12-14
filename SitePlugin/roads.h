// 후보지 지도에 깔 도로 — 오픈스트리트맵 한국 자료(Geofabrik south-korea-latest-free.shp.zip 의 gis_osm_roads_free_1.shp)를
// 반경 안만 읽는다. 엔진과 무관한 부분(작업 스레드에서 불러도 된다).
//
// 건물 자료(AL_D010)에는 도로가 없다 — 강남처럼 건물이 빽빽하면 빈 줄이 길로 보이지만 용인처럼 듬성하면 안 보인다.
// 자료: 경위도(EPSG:4326, .prj GEOGCS) → 건물 자료와 같은 EPSG:5186 m 로 바꾼다(lonLatTo5186). .prj 가 EPSG:5186(중부원점)이면 그대로.
// .dbf 칸: fclass(도로 종류) · name(이름) · tunnel(T = 굴) · bridge. 글은 UTF-8(.cpg) — CP949 이면 바꾼다.
#pragma once

#include <atomic>
#include <string>
#include <utility>
#include <vector>

namespace site {

// 0 고속·자동차 전용 · 1 큰길(primary) · 2 중간 길(secondary) · 3 작은 큰길(tertiary) · 4 골목·주거 · 5 진입로(service) · 6 보행·자전거
struct Road {
    int cls = 4;
    std::string name;                               // UTF-8, 없으면 빈 말
    std::vector<std::pair<double, double>> pts;     // EPSG:5186 m
};

// 폴더들 아래(두 단계까지)에서 도로 SHP 를 찾는다(gis_osm_roads_free_1.shp — .dbf·.shx 함께). 없으면 빈 말
std::string findRoadFile(const std::vector<std::string>& folders);
// 같은 곳에서 다른 오픈스트리트맵 층(gis_osm_water_a_free_1.shp · gis_osm_railways_free_1.shp …)
std::string findOsmFile(const std::vector<std::string>& folders, const std::string& fileName);

// 면 자료(물 gis_osm_water_a_free_1.shp)에서 상자 안에 닿는 바깥 고리들(EPSG:5186 m) — 넓이 minArea(m²) 미만은 뺀다.
// 구멍(섬)은 그리지 않는다. 경위도면 바꾼다
std::vector<std::vector<std::pair<double, double>>> ringsWithin(const std::string& shp, double x0, double y0, double x1, double y1,
                                                               double minArea, const std::atomic<bool>* cancel, std::string* err);

// 선을 tol(m) 안으로 줄인다(더글러스-포이커)
std::vector<std::pair<double, double>> simplifyLine(const std::vector<std::pair<double, double>>& pts, double tol);

// 자세히 그릴 원(후보지 반경) — 이 안에서는 종류를 가리지 않는다
struct RoadDetail { double cx = 0, cy = 0, r = 0; };

// (cx,cy) 반경 r(m, EPSG:5186) 안의 도로 중 종류가 maxClass 이하(detail 원 안은 모든 종류) — 굴은 뺀다.
// 선 하나가 원을 드나들면 원 안 조각만
std::vector<Road> roadsWithin(const std::string& shp, double cx, double cy, double r, int maxClass,
                              const std::vector<RoadDetail>& detail, const std::atomic<bool>* cancel, std::string* err);

}  // namespace site

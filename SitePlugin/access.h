// 교통 — 가기 쉬운지(버스·전철) · 차를 댈 수 있는지(주차장) · 언덕(걸어 올라가야 하는지). 엔진과 무관한 부분(작업 스레드에서 불러도 된다).
// 12/15 사용자 "상권분석요소에 교통(가기 쉬운지, 주차가 되는지 등)에 반영되어야 함 · 상권요소에 중요함" · "그 항목과 주차 관련도 해서 넣어주세요"
//
// 자료
//   버스 정류장·전철역: 오픈스트리트맵 gis_osm_transport_free_1.shp (fclass bus_stop · bus_station · railway_station · railway_halt · tram_stop)
//   주차장: 전국주차장정보표준데이터(공공데이터포털 15012896 — 지자체 공영·민영 주차장의 위치·주차구획수,
//           tools/fetch_parking.py 가 <자료 폴더>/parking/전국주차장정보표준데이터_<기준일>.csv 로 받는다)
//           + 오픈스트리트맵 gis_osm_traffic_a_free_1.shp(면 — 넓이로 면수 어림) · gis_osm_traffic_free_1.shp(점 — 넓이 모름)
//           + 건물 자료(용도 자동차관련시설이거나 이름에 "주차"가 든 건물 — 연면적으로 면수 어림, 정비·세차·주유는 뺌)
//   언덕: 땅 높이(칸 방식 ground 층, ground.h) — 없으면 뺀다
// 후보지 글에 "access" 로 남기고, 점수(site_report.cpp)는 그 글만 본다.
#pragma once

#include "mini_json.h"
#include "shp_search.h"

#include <atomic>
#include <string>
#include <vector>

namespace site::ground { struct Grid; }

namespace site::access {

struct Feature {
    std::string fclass, name;   // UTF-8
    double x = 0, y = 0;        // EPSG:5186 m (면은 꼭짓점 가운데)
    double area = 0;            // 면 넓이 m²(점은 0)
    double dist = 0;            // 후보지에서 m
};

// 점·면 SHP(경위도 또는 EPSG:5186)에서 (cx,cy) 반경 r 안 — fclass 가 keep 에 든 것만(빈 목록 = 모두)
std::vector<Feature> featuresWithin(const std::string& shp, double cx, double cy, double r, const std::vector<std::string>& keep,
                                    const std::atomic<bool>* cancel, std::string* err);

// 기준(가정 값 — 보고서에 그대로 적는다)
constexpr double kBusR = 300;          // 버스 정류장을 세는 반경 m
constexpr double kBusFull = 6;         // 그 안 정류장 수 만점
constexpr double kRailFull = 500;      // 전철역까지 이 거리 안이면 만점
constexpr double kRailZero = 1500;     // 이 거리 넘으면 0
constexpr double kParkR = 500;         // 주차 면수를 세는 반경 m(걸어서 6분쯤 — 300 m 안에는 공영 주차장이 드물다)
constexpr double kParkFull = 300;      // 그 안 면수 만점
constexpr double kSameLot = 40;        // 자료끼리 이 거리 안 주차장은 같은 곳(큰 면수 하나만)
constexpr double kM2PerSpace = 30;     // 주차장 넓이·연면적 m² 당 1면(통로 포함)
constexpr double kPointSpaces = 20;    // 넓이 모르는 주차장 점 하나 = 20면으로
constexpr double kClimbWalk = 10;      // 오르막 1 m = 평지 10 m 걷기
constexpr double kHillZero = 400;      // 더 걷는 셈이 이만큼(m)이면 언덕 점수 0
constexpr double kSlopeFree = 3;       // 평균 경사 3 % 까지는 평지
constexpr double kSlopeWalk = 20;      // 그 위 1 %p 마다 평지 20 m 더 걷는 셈

struct Scan {
    bool transit = false, parking = false, hill = false;   // 자료가 있어 잰 것
    // 대중교통
    int bus = 0;                 // kBusR 안 버스 정류장(·터미널) 수
    double busNearest = -1;      // 가장 가까운 정류장 m (없으면 -1)
    std::string busName;
    double rail = -1;            // 가장 가까운 전철·기차역 m (kRailZero×2 안에 없으면 -1)
    std::string railName;
    // 주차
    double spaces = 0;           // kParkR 안 어림 면수
    int lots = 0, garages = 0;   // 오픈스트리트맵 주차장 수 · 주차 건물 수
    int publicLots = 0;          // 공공 자료(표준데이터) 주차장 수
    double nearestLot = -1;      // 가장 가까운 주차장(건물 포함) m
    std::string nearestLotName;
    // 언덕
    double zSite = 0, zMean = 0, climb = 0;   // 후보지 땅 · 반경 안 평균 땅 · 그 차(후보지가 높으면 +)
    double slope = 0;                          // kBusR 안 경사 가운데 값 %(±100 m 로 잼 — 둘레 산 비탈에 안 끌리게)
    std::string sources;                       // "오픈스트리트맵 · 건물 자료 · 땅 높이"
};
mj::Value toJson(const Scan& s);

struct Sources {
    std::string transport;              // gis_osm_transport_free_1.shp (없으면 "" — 대중교통 뺌)
    std::string parkPoints, parkAreas;  // gis_osm_traffic_free_1.shp · gis_osm_traffic_a_free_1.shp
    std::string parkCsv;                // 전국주차장정보표준데이터_<기준일>.csv (findParkingCsv)
    std::vector<ShpFile> buildings;     // 주차 건물(없으면 오픈스트리트맵 주차장만)
    const ground::Grid* ground = nullptr;   // 땅 높이(없으면 언덕 뺌)
};
// (cx,cy) 후보지 — radius = 후보지 반경(언덕의 "둘레 평균 땅"을 잴 범위, 최대 1 km)
Scan measure(const Sources& src, double cx, double cy, double radius, const std::atomic<bool>* cancel, std::string* err);

// 부분 점수 0~1 (자료가 없으면 -1) — 후보지 글("access")에서
double transitScore(const mj::Value& a);
double parkingScore(const mj::Value& a);
double hillScore(const mj::Value& a);
double hillExtraWalk(const mj::Value& a);   // 언덕 때문에 더 걷는 셈(m)
// 세 부분 가중 평균(0.4 · 0.3 · 0.3, 없는 부분은 빼고 다시 나눔). 하나도 없으면 -1
double score(const mj::Value& a);
// "버스 정류장 7곳(300 m) · 동탄역 1.2 km · 주차 약 240면 · 오르막 12 m" 한 줄
std::string summary(const mj::Value& a);

// 자료 폴더들 아래(두 단계까지) parking/전국주차장정보표준데이터_*.csv 중 기준일이 가장 늦은 것(없으면 "")
std::string findParkingCsv(const std::vector<std::string>& folders);

// 주차 건물인가(용도·이름) — 정비·세차·주유는 아님
bool isParkingBuilding(const std::string& usage, const std::string& name);

}  // namespace site::access

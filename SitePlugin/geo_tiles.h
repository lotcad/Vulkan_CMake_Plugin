// 격자 칸 자료(LGT1 — 3dEngine_web docs/geo_tiles.md)를 그때그때 받아 쓰기 — 엔진과 무관한 부분(작업 스레드에서 불러도 된다).
//
// 12/15 사용자 "격자로 해서 그때그때 보는게 가능?" · "부분적으로 된다 이럼 안됨" · "데스크 탑은 오프라인용도 대비해야 함".
// 칸에서 받은 것을 지금 자료 묶음(make_data_packs.py)과 같은 모양의 파일로 엮는다 — 그래서 주소 찾기·고객·경쟁·주민·지도·
// 인테리어·보고서 코드는 그대로 쓴다(엮은 폴더가 자료 폴더 자리에 들어간다).
//   건물: 시군구(5자리)마다 AL_D010_<시도>_<날짜>/AL_D010_<시도>_<날짜>(<시군구>).shp — A3 앞 5자리가 그 시군구인 건물만(겹치지 않게)
//   가게: shops/<YYYYMM>/소상공인시장진흥공단_상가(상권)정보_<시도>_<YYYYMM>.csv — 엮은 시군구 가게를 시도마다 모아
//   인구: population/지역별(법정동) 성별 연령별 주민등록 인구수_<YYYYMMDD>.csv — 전국 한 번
//   도로·철길·물: 상자마다 경위도 SHP(gis_osm_*) — 지도·패널 바탕을 그릴 때
// 받은 칸은 <폴더>/cache 에 그대로 남는다(인터넷이 없을 때도 쓴다). "이 지역 미리 받기"는 시군구 하나의 칸·표를 모두 받아 둔다.
#pragma once

#include <array>
#include <atomic>
#include <functional>
#include <string>
#include <vector>

#include "lot_geo_tile.h"

namespace site::geo {

// source = 칸 자료 주소(https://… 또는 이 PC 의 폴더 — manifest.json 이 있는 곳), folder = 받은 칸·엮은 파일을 둘 곳. source 가 비면 끔
void configure(const std::string& source, const std::string& folder);
bool enabled();
std::string source();
std::string builtFolder();     // 엮은 파일 — 칸 방식일 때 자료 폴더 대신
int generation();              // 엮은 파일이 바뀔 때마다 하나씩(색인·인구를 다시 읽을 때)

using Progress = std::function<void(const std::string&)>;

// 시군구들을 엮는다(이미 같은 판으로 엮었으면 바로 true). 인구도 없으면 같이
bool ensureSigungu(const std::vector<std::string>& codes, const std::atomic<bool>* cancel, std::string* err, const Progress& prog = {});
// (x,y)(EPSG:5186 m) 반경 r 에 닿는 시군구들 · 아직 안 엮은 것만
std::vector<std::string> sigunguNear(double x, double y, double r, std::string* err);
std::vector<std::string> missingNear(double x, double y, double r);
bool ensureNear(double x, double y, double r, const std::atomic<bool>* cancel, std::string* err, const Progress& prog = {});
// 점들({x, y, 반경})의 둘레가 모두 엮여 있나 — 받지 않고 바로 답한다(엔진 스레드용 · 다른 받기가 도는 중이거나 목록을 아직 안 읽었으면 false)
bool readyNear(const std::vector<std::array<double, 3>>& pts);

// 주소(시도 이름을 뺀 낱말 · 지번)가 든 시군구들 — 주소 색인으로(없으면 빈 목록 · err)
std::vector<std::string> sigunguOfAddress(const std::vector<std::string>& names, const std::string& jibun, bool san,
                                          const std::atomic<bool>* cancel, std::string* err, const Progress& prog = {});

// 오픈스트리트맵 층(roads · railways · water)의 상자(EPSG:5186) 안 칸을 경위도 SHP 하나로 — 경로(못 하면 "" · err).
// far = 멀리 단계(큰길·큰 물만). 받을 수 없는 칸은 빼고 만든다(missing 에 수).
// minArea(m²) — 물은 칸 경계에서 잘려 있어 조각 넓이로 거르면 큰 호수 가장자리가 빠진다: 같은 osm_id 조각을 모두 더한 넓이로 거른다
// (이걸 쓰면 ringsWithin 에는 0 을 준다)
// grow(m) — 물은 상자 밖 grow 까지 칸을 받아, 상자에 걸친 osm_id 의 조각을 모두 넣는다(가장자리 호수가 통째로 — 지금 묶음처럼)
std::string osmFile(const std::string& layer, double x0, double y0, double x1, double y1, bool far, std::string* err, int* missing = nullptr,
                    double minArea = 0, double grow = 0);

// 교통 칸(transport · parking 층 — m5 12/15) 상자(EPSG:5186) 안을 교통 계산(access.h)이 읽는 모양으로 엮는다:
//   transport = 점 SHP(fclass · name — gis_osm_transport_free_1 과 같은 칸)
//   parkPoints = OSM 주차장 점 · parkAreas = OSM 주차장 면의 자리 점 + area_m2 · parkCsv = 표준데이터 모양 CSV(주차구획수 · 위도 · 경도 …)
// 층이 없거나 칸을 못 받으면 그 부분만 빈 경로(err 에 이유). 하나라도 엮었으면 true
struct AccessFiles { std::string transport, parkPoints, parkAreas, parkCsv, parkDay; int missing = 0; };
bool accessFiles(double x0, double y0, double x1, double y1, AccessFiles& out, std::string* err);

// 땅 높이(ground 층 — LGT1 종류 4 격자) 상자(EPSG:5186) 안 칸들 — far = 멀리 단계(5″), 아니면 자세히(1″).
// 칸 자료에 ground 층이 없으면 false(err). 받을 수 없는 칸은 빼고(missing 에 수) — 그 자리는 높이 없음
bool groundTiles(double x0, double y0, double x1, double y1, bool far, std::vector<lot_geo::Tile>& out, std::string* err, int* missing = nullptr);

// 지금 받기·엮기가 어디까지 왔나(0~1, 모르면 −1) — 패널 진행바(엔진 스레드에서 불러도 된다)
double progress();

struct Region { std::string code, name; bool built = false; };
std::vector<Region> regions(std::string* err);   // 칸 자료에 있는 시군구 전부
// 이 지역 미리 받기 — 그 시군구의 건물·가게·도로·철길·물·교통 칸(자세히·멀리)과 표를 모두 받고 엮는다
bool prefetch(const std::string& code, const std::atomic<bool>* cancel, std::string* err, const Progress& prog = {});

}  // namespace site::geo

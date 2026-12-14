// 고객 성별·연령대 — 행정안전부 지역별(법정동) 성별 연령별 주민등록 인구수(공공데이터포털 15099158, 월, 이용허락 제한 없음).
//
// 파일: "지역별(법정동) 성별 연령별 주민등록 인구수_YYYYMMDD.csv" (CP949)
//   칸: 0 법정동코드 · 1 기준연월 · 2 시도명 · 3 시군구명 · 4 읍면동명 · 5 리명 · 6 계 · 7 남 · 8 여 · 9~119 0~110세 남 · 120~230 0~110세 여
// 쓰는 법: 후보지 주소의 시·군·구 주민 중 "일하는 나이(20~64세)" 가운데 고른 성별·연령대가 차지하는 몫 = 표적 비율.
//   근무자의 성·연령 구성이 그 시·군·구 주민과 같다고 가정한다(사업장별 근무자 성·연령 자료는 공개되지 않음).
#pragma once

#include <string>
#include <vector>

namespace site {

struct Audience {
    int sex = 2;          // 0 모두 · 1 남 · 2 여
    int ageMin = 25, ageMax = 49;
    std::string text() const;   // "여성 25~49세"
};

// 자료 폴더·다운로드 폴더에서 가장 새 파일을 찾아 읽는다(한 번 읽으면 기억 — 폴더를 바꾸면 다시)
void setPopulationFolders(const std::vector<std::string>& folders);
bool populationReady();
std::string populationMonth();   // "2026-11"

// 주소(건물 자료 A4 꼴 "경기도 용인시 수지구 풍덕천동 …") 의 시·군·구에서 표적 몫(0~1). 못 찾으면 -1
double audienceShare(const std::string& address, const Audience& a, std::string* region = nullptr);

// 법정동(코드 10자리 — 건물 PNU 앞 10자리) 주민 중 고른 성별·연령대 수(나이 범위 그대로). 못 찾으면 -1. name = "경기도 화성시 동탄구 장지동"
double residentsOf(const std::string& dongCode, const Audience& a, std::string* name = nullptr);

}  // namespace site

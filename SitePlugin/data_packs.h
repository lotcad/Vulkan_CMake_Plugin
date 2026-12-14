// 자료 묶음 받기 — 플러그인이 올라올 때 GitHub Releases 에서 지도 자료(건물·가게·도로·인구)를 받아 자료 폴더에 둔다(12/14 사용자
// "로드시 깃에서 다운받아서 저장 후 그 경로 읽게" · "깃 릴리즈" · "다운로드 시 진행바").
//
//  · <주소>/manifest.json(tools/make_data_packs.py 가 만든다)의 묶음마다 zip 을 받아 sha256 을 맞춰 보고,
//    자료 폴더의 .packs.part/ 에 푼 뒤 제자리(zip 안 경로 그대로 — 지금 찾기 규칙대로 읽힌다)로 옮긴다.
//  · 받은 것은 <자료 폴더>/packs.json 에 남는다 — 같은 sha 면 다시 안 받고, 바뀌면 옛 파일을 지우고 새로.
//  · 그 종류·시도의 자료를 사용자가 직접 넣어 두었으면(packs.json 에 없는 파일) 그 묶음은 받지 않는다.
//  · 주소: 환경 변수 LOTCAD_SITE_DATA_URL(끝 / 없어도 됨, "off" = 받지 않음), 없으면 kDefaultPacksUrl.
//  · curl 을 따로 띄워 받는다(맥·리눅스·Windows 10+ 에 있다) — 플러그인이 내려가면 끊는다.
#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace site {

extern const char* kDefaultPacksUrl;
std::string packsBaseUrl();   // "" = 받지 않음

struct PackProgress {
    bool on = false;
    int index = 0, total = 0;            // 몇 번째 / 받을 묶음 수(1부터)
    std::string name, stage;             // "경기 화성시 건물" · "받는 중" | "확인 중" | "푸는 중" | "목록 받는 중"
    int64_t got = 0, size = 0;           // 이 묶음 받은 바이트 / 크기
    int64_t doneBytes = 0, allBytes = 0; // 앞 묶음들 합 / 모두
    double seconds = 0;
};

struct PacksResult {
    bool changed = false;                // 새로 놓은 파일이 있다 — 색인을 다시
    int got = 0, failed = 0, skippedOwn = 0, upToDate = 0;
    int64_t bytes = 0;
    std::vector<std::string> lines;      // 명령줄에 보일 것
    std::string error;                   // 목록을 못 받음 등
};

// 작업 스레드에서 돈다. done 은 그 스레드에서 불린다(엔진 스레드로 넘기는 것은 부르는 쪽)
void startPacks(const std::string& root, const std::vector<std::string>& folders, const std::string& baseUrl,
                std::function<void(const PacksResult&)> done);
bool packsRunning();
PackProgress packProgress();
void stopPacks();   // 끊고 기다린다(언로드)

std::string sha256File(const std::string& path);   // 소문자 16진, 못 읽으면 ""

}  // namespace site

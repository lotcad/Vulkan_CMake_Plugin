// Claude API(Anthropic) 직접 부르기 — 할 가게 글("필라테스인데 방 2개를 만들어 …")을 업종 설정표(InteriorProgram)로.
//
// 보내는 것: 가게 글 한 줄과 설정표 양식뿐(주소·후보지·인구는 보내지 않는다). 받은 설정표는
// ~/.lotcad/site_ai_programs.json 에 남겨 같은 글은 다시 보내지 않는다.
//
// 자격(앞에 있는 것부터): 환경변수 ANTHROPIC_API_KEY → ~/.lotcad/claude_key.txt(0600) → ant 로그인(`ant auth login`).
// 키는 명령줄 인자(ps 에 보임)에 싣지 않는다 — 0700 임시 폴더의 0600 헤더 파일을 curl -H @파일 로 넘기고 바로 지운다.
// 키를 화면·로그에 찍지 않는다(끝 4자만).
//
// 플러그인이 엔진 헤더 둘만 쓰기로 해서 SDK·libcurl 을 들이지 않고 시스템 curl 을 띄운다(macOS·Windows 10+ 기본).
#pragma once

#include "interior_layout.h"

#include <atomic>
#include <string>

namespace site {

// 지금 쓸 자격의 이름("환경변수 ANTHROPIC_API_KEY" · "키 파일" · "ant 로그인"), 없으면 ""
std::string aiCredentialSource();
// 키 파일 자리(~/.lotcad/claude_key.txt)
std::string aiKeyPath();
// 키를 0600 파일로(앞뒤 빈칸 뺌). 모양이 키가 아니면 false
bool saveAiKey(const std::string& key, std::string* err);
bool clearAiKey(std::string* err);
// 저장된 키의 끝 4자("…AbCd"), 없으면 ""
std::string aiKeyHint();
// 클립보드 글(macOS pbpaste · Windows PowerShell Get-Clipboard)
bool readClipboard(std::string& out, std::string* err);

// 가게 글 → 설정표(Claude). 작업 스레드에서 부른다(수 초 ~ 수십 초). 실패하면 false + err
bool aiReadConcept(const std::string& concept, InteriorProgram& out, std::string* err, const std::atomic<bool>* cancel);

// 받은 설정표 보관(~/.lotcad/site_ai_programs.json) — 글 그대로를 열쇠로
bool loadAiPrograms(std::vector<std::pair<std::string, InteriorProgram>>& out);
bool saveAiProgram(const std::string& concept, const InteriorProgram& p, std::string* err);
bool clearAiPrograms(std::string* err);

}  // namespace site

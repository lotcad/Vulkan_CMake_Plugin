// 건물 이름으로 대기업(그룹) 알아보기 — 건물통합정보에는 입주사가 없어 **건물 이름**만 본다.
// "GS타워" → GS, "포스코타워 역삼" → 포스코. 사옥·연구소 이름에 그룹 이름이 든 경우만 잡히고,
// 남의 건물에 세 든 대기업은 못 잡는다(보고서에 그렇게 적는다).
//
// 낱말 목록은 공정거래위원회 대기업집단(자산 상위) 이름과 흔한 계열사 이름에서 골랐다.
// "현대"·"대림"처럼 아파트·빌딩 이름에 흔한 낱말은 계열사 이름 전체("현대자동차")일 때만.
// 로마자(SK·LG·GS·KT·CJ …)는 앞뒤가 로마자·숫자가 아닐 때만(“ASK”, “KTX” 를 안 잡게).
#pragma once

#include <cctype>
#include <string>

namespace site {

struct CorpRule { const char* word; const char* group; };

inline const CorpRule* corpRules(std::size_t& n) {
    static const CorpRule rules[] = {
        {"삼성", "삼성"}, {"SAMSUNG", "삼성"}, {"Samsung", "삼성"},
        {"SK", "SK"}, {"에스케이", "SK"},
        {"현대자동차", "현대자동차"}, {"현대차", "현대자동차"}, {"기아", "현대자동차"}, {"현대모비스", "현대자동차"}, {"현대제철", "현대자동차"},
        {"현대건설", "현대자동차"}, {"현대캐피탈", "현대자동차"}, {"현대카드", "현대자동차"}, {"현대오토에버", "현대자동차"},
        {"LG", "LG"}, {"엘지", "LG"},
        {"롯데", "롯데"}, {"LOTTE", "롯데"},
        {"포스코", "포스코"}, {"POSCO", "포스코"},
        {"한화", "한화"}, {"HANWHA", "한화"},
        {"HD현대", "HD현대"}, {"현대중공업", "HD현대"}, {"현대오일뱅크", "HD현대"},
        {"GS", "GS"}, {"지에스", "GS"},
        {"농협", "농협"}, {"NH", "농협"},
        {"신세계", "신세계"}, {"이마트", "신세계"},
        {"KT", "KT"}, {"케이티", "KT"},
        {"CJ", "CJ"}, {"씨제이", "CJ"},
        {"한진", "한진"}, {"대한항공", "한진"},
        {"카카오", "카카오"}, {"KAKAO", "카카오"}, {"Kakao", "카카오"},
        {"네이버", "네이버"}, {"NAVER", "네이버"}, {"Naver", "네이버"},
        {"쿠팡", "쿠팡"}, {"셀트리온", "셀트리온"}, {"두산", "두산"}, {"DOOSAN", "두산"},
        {"LS", "LS"}, {"엘에스", "LS"},
        {"에쓰오일", "S-OIL"}, {"S-OIL", "S-OIL"},
        {"미래에셋", "미래에셋"}, {"하나금융", "하나금융"}, {"하나은행", "하나금융"},
        {"KB", "KB금융"}, {"국민은행", "KB금융"}, {"신한", "신한금융"}, {"우리은행", "우리금융"}, {"우리금융", "우리금융"},
        {"현대백화점", "현대백화점"}, {"효성", "효성"}, {"HDC", "HDC"}, {"현대산업개발", "HDC"},
        {"코오롱", "코오롱"}, {"KOLON", "코오롱"}, {"DL이앤씨", "DL"}, {"아모레", "아모레퍼시픽"},
        {"넥슨", "넥슨"}, {"NEXON", "넥슨"}, {"엔씨소프트", "엔씨소프트"}, {"크래프톤", "크래프톤"},
        {"삼천리", "삼천리"}, {"영풍", "영풍"}, {"한국전력", "한국전력(공기업)"}, {"한전", "한국전력(공기업)"},
    };
    n = sizeof(rules) / sizeof(rules[0]);
    return rules;
}

// 이름에서 그룹 이름 — 없으면 ""
inline std::string bigCorpOf(const std::string& name) {
    std::size_t n = 0;
    const CorpRule* rules = corpRules(n);
    auto latin = [](unsigned char c) { return c < 0x80 && std::isalnum(c); };
    for (std::size_t i = 0; i < n; ++i) {
        const std::string w = rules[i].word;
        const bool ascii = static_cast<unsigned char>(w[0]) < 0x80;
        for (std::size_t p = name.find(w); p != std::string::npos; p = name.find(w, p + 1)) {
            if (ascii) {   // 로마자 낱말은 앞뒤가 로마자·숫자가 아니어야
                const bool before = p > 0 && latin(static_cast<unsigned char>(name[p - 1]));
                const bool after = p + w.size() < name.size() && latin(static_cast<unsigned char>(name[p + w.size()]));
                if (before || after) continue;
            }
            return rules[i].group;
        }
    }
    return {};
}

}  // namespace site

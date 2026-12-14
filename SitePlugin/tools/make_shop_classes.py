#!/usr/bin/env python3
# 업종 표 — 상가(상권)정보의 상권업종 대분류·중분류·소분류 이름과 가게 수(고른 시도 합)
#   python3 -I make_shop_classes.py <자료 폴더(~/LotCAD_GIS)> <내보낼 .h> [시도 이름 …(기본 서울 경기)]
# 플러그인의 ④ 업종 칸이 이 표에서 고른다(자료가 없어도 목록이 있게).
import collections, csv, glob, os, sys

def main():
    root, out = os.path.expanduser(sys.argv[1]), sys.argv[2]
    names = sys.argv[3:] or ['서울', '경기']
    cnt = collections.Counter()
    for nm in names:
        fs = sorted(glob.glob(os.path.join(root, 'shops', '*', f'소상공인시장진흥공단_상가(상권)정보_{nm}_*.csv')))
        if not fs: print('없음', nm); continue
        with open(fs[-1], encoding='utf-8', newline='') as f:
            r = csv.reader(f); next(r)
            for row in r:
                if len(row) > 8 and row[8]: cnt[(row[4], row[6], row[8])] += 1
        print(nm, os.path.basename(fs[-1]), sum(cnt.values()), flush=True)
    rows = sorted(cnt.items(), key=lambda kv: (kv[0][0], -kv[1]))
    with open(out, 'w', encoding='utf-8') as o:
        o.write('// 업종 표 — tools/make_shop_classes.py 가 상가(상권)정보(%s)에서 뽑음. 손으로 고치지 않는다.\n' % '·'.join(names))
        o.write('// big = 대분류 · mid = 중분류 · cls = 소분류(경쟁 가게를 셀 때 이 이름과 같은 가게) · n = 가게 수\n#pragma once\n\n')
        o.write('namespace site {\nstruct ShopClass { const char* big; const char* mid; const char* cls; int n; };\n')
        o.write('inline constexpr ShopClass kShopClasses[] = {\n')
        for (big, mid, cls), n in rows:
            q = lambda s: s.replace('\\', '').replace('"', '').strip()
            o.write('    {"%s", "%s", "%s", %d},\n' % (q(big), q(mid), q(cls), n))
        o.write('};\n}  // namespace site\n')
    print('업종', len(rows), '→', out)

if __name__ == '__main__':
    main()

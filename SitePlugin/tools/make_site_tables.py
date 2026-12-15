#!/usr/bin/env python3
# 위치 없는 표 두 개를 격자 칸 자료(LGT1, 3dEngine_web docs/geo_tiles.md "위치 없는 표 (12/15 확정)") 꼴로 만든다.
#
#   residential_area — 법정동(코드 10자리)마다 주거 건물 연면적 합 m². 주민 표적(반경 안 주거 연면적 ÷ 동 전체 × 동 주민)의 분모.
#                      규칙은 플러그인 shp_search.cpp residentialAreaByDong 와 같다: 지운 레코드('*') 빼고,
#                      A9(용도) = 공동주택 · 단독주택, A2(PNU) 앞 10자리로 묶어 A14(연면적) 합. 칸 값은 앞뒤 공백·NUL 을 자른다.
#                      다른 점 하나: 같은 A1(건물 번호)은 한 번만(칸 자료도 A1 중복을 뺀다 — 분자와 같은 기준).
#   population       — 행정안전부 지역별(법정동) 성별 연령별 주민등록 인구수 CSV 의 모든 행(동·리) 그대로, 0~110세 남·녀.
#
# 쓰는 법: python3 -I make_site_tables.py <자료 폴더> <내보낼 곳>
#   자료 폴더 = AL_D010_*.dbf 와 "지역별(법정동) 성별 연령별 주민등록 인구수_YYYYMMDD.csv" 가 든 곳(한 단계 아래까지 찾음)
#   내보낼 곳 = manifest.json 이 놓일 곳 — <내보낼 곳>/tables/<표>/<판>/{table.json, <시도>.json.gz}
import gzip, io, json, os, re, struct, sys

LICENSE = "공공데이터포털 이용허락범위 제한 없음 — 출처 표시"


def find(root, pred):
    out = []
    for d, subs, files in os.walk(root):
        if d[len(root):].count(os.sep) >= 2:
            subs[:] = []
            continue
        out += [os.path.join(d, f) for f in files if pred(f)]
    return sorted(out)


def dbf_fields(path, want):
    with open(path, "rb") as f:
        h = f.read(32)
        count, hlen, rlen = struct.unpack("<IHH", h[4:12])
        fields, off = {}, 1
        while True:
            d = f.read(32)
            if not d or d[0] == 0x0D:
                break
            name = d[:11].split(b"\0")[0].decode("ascii", "replace")
            ln = d[16]
            fields[name] = (off, ln)
            off += ln
    missing = [w for w in want if w not in fields]
    if missing:
        raise SystemExit(f"{path}: 칸 없음 {missing}")
    return count, hlen, rlen, [fields[w] for w in want]


def residential(dbfs):
    apt, house = "공동주택".encode("cp949"), "단독주택".encode("cp949")
    area, seen, dup, recs = {}, set(), 0, 0
    for path in dbfs:
        count, hlen, rlen, ((o1, l1), (o2, l2), (o9, l9), (o14, l14)) = dbf_fields(path, ["A1", "A2", "A9", "A14"])
        with open(path, "rb") as f:
            f.seek(hlen)
            left = count
            while left:
                n = min(left, (16 << 20) // rlen)
                buf = f.read(n * rlen)
                if len(buf) < n * rlen:
                    raise SystemExit(f"{path}: 레코드가 모자람")
                for k in range(n):
                    r = buf[k * rlen:(k + 1) * rlen]
                    if r[0:1] == b"*":
                        continue
                    recs += 1
                    use = r[o9:o9 + l9].strip(b" \0")
                    if use != apt and use != house:
                        continue
                    a1 = r[o1:o1 + l1].strip(b" \0")
                    if a1:
                        if a1 in seen:
                            dup += 1
                            continue
                        seen.add(a1)
                    pnu = r[o2:o2 + l2].strip(b" \0")
                    if len(pnu) < 10:
                        continue
                    code = pnu[:10].decode("ascii", "replace")
                    try:
                        v = float(r[o14:o14 + l14].strip(b" \0") or 0)
                    except ValueError:
                        v = 0.0   # C atof 처럼 못 읽으면 0
                    area[code] = area.get(code, 0.0) + v
                left -= n
        print(f"  {os.path.basename(path)}: 누적 레코드 {recs:,} · 주거 동 {len(area):,}", flush=True)
    return area, dup, recs


def write_table(out, tid, name, version, source, rule, parts):
    d = os.path.join(out, "tables", tid, version)
    os.makedirs(d, exist_ok=True)
    meta = {}
    for sido, (obj, rows) in sorted(parts.items()):
        raw = json.dumps(obj, ensure_ascii=False, separators=(",", ":")).encode("utf-8")
        bio = io.BytesIO()
        with gzip.GzipFile(fileobj=bio, mode="wb", mtime=0) as g:
            g.write(raw)
        data = bio.getvalue()
        with open(os.path.join(d, f"{sido}.json.gz"), "wb") as f:
            f.write(data)
        meta[sido] = [len(data), rows]
    table = {"id": tid, "name": name, "version": version, "source": source, "license": LICENSE,
             "rule": rule, "key": "법정동 코드 10자리", "split": 2, "parts": meta}
    with open(os.path.join(d, "table.json"), "w", encoding="utf-8") as f:
        json.dump(table, f, ensure_ascii=False, indent=1)
    total = sum(m[0] for m in meta.values())
    print(f"{tid}/{version}: 시도 {len(meta)}개 · {sum(m[1] for m in meta.values()):,}행 · {total / 1024:.0f} KB → {d}")


def main():
    if len(sys.argv) != 3:
        raise SystemExit("쓰는 법: make_site_tables.py <자료 폴더> <내보낼 곳>")
    src, out = sys.argv[1], sys.argv[2]

    dbfs = find(src, lambda f: re.match(r"AL_D010_\d+_\d{8}.*\.dbf$", f, re.I) is not None)
    if not dbfs:
        raise SystemExit("AL_D010 .dbf 가 없음")
    dates = sorted({re.search(r"AL_D010_(\d+)_(\d{8})", os.path.basename(p)).groups() for p in dbfs})
    print("건물 자료:", ", ".join(f"{c}={d}" for c, d in dates))
    area, dup, recs = residential(dbfs)
    parts = {}
    for code, v in area.items():
        parts.setdefault(code[:2], ({"dong": {}}, 0))
        obj, n = parts[code[:2]]
        obj["dong"][code] = round(v, 2)
        parts[code[:2]] = (obj, n + 1)
    version = max(d for _, d in dates)[:6]
    write_table(out, "residential_area", "법정동별 주거 건물 연면적(m²)", version,
                "국토교통부 GIS건물통합정보 AL_D010(국가공간정보포털) — " + ", ".join(f"{c} {d}" for c, d in dates),
                "지운 레코드 빼고 A9(용도) ∈ {공동주택, 단독주택} 인 건물의 A14(연면적) 합, A2(PNU) 앞 10자리로 묶음, 같은 A1 은 한 번"
                " (플러그인 isResidentialUsage · residentialAreaByDong)", parts)
    print(f"  전체 레코드 {recs:,} · 주거 A1 중복으로 뺀 것 {dup:,}")

    csvs = find(src, lambda f: "성별 연령별 주민등록 인구수" in f and f.endswith(".csv"))
    if not csvs:
        raise SystemExit("주민등록 인구 CSV 가 없음")
    path = csvs[-1]   # 끝의 _YYYYMMDD 로 가장 새것
    parts, month, date = {}, "", ""
    with open(path, encoding="cp949", newline="") as f:
        next(f)
        for line in f:
            c = line.rstrip("\r\n").split(",")
            if len(c) < 231:
                continue
            month = month or c[1][:7]
            date = date or c[1]
            name = " ".join(x for x in c[2:6] if x)
            m = [int(float(x or 0)) for x in c[9:120]]
            w = [int(float(x or 0)) for x in c[120:231]]
            obj, n = parts.setdefault(c[0][:2], ({"month": "", "ages": 111, "dong": {}}, 0))
            obj["dong"][c[0]] = {"name": name, "p": c[2:6], "m": m, "f": w}
            parts[c[0][:2]] = (obj, n + 1)
    for obj, _ in parts.values():
        obj["month"] = month
        obj["date"] = date
    write_table(out, "population", "법정동 성별 연령별 주민등록 인구(0~110세)", month.replace("-", ""),
                "행정안전부 지역별(법정동) 성별 연령별 주민등록 인구수(공공데이터포털 15099158) — " + os.path.basename(path),
                "원본 CSV 의 모든 행(동·리) 그대로 · p = [시도명, 시군구명, 읍면동명, 리명] 원본 칸 · m/f = 0~110세 남·녀(110 = 110세 이상) · date = 기준연월 원본 · 합계 행은 원본에 없음",
                parts)


if __name__ == "__main__":
    main()

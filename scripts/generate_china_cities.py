#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2024 UnionTech Software Technology Co., Ltd.
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Generate src/chinacitydb.cpp from the AreaCity administrative division data.
#
# Data source: https://github.com/xiangyuecn/AreaCity-JsSpider-StatsGov
# Release 2025.251231.260403 (updated 2026-04-03, MIT License), collected from
# the 2025 National Place Name Information Database, the Ministry of Civil
# Affairs, and Amap/Tencent administrative divisions.
#
# Usage:
#   python3 scripts/generate_china_cities.py
#
# The script downloads ok_data_level3-4.csv.7z and ok_geo.csv.7z from the
# GitHub release into scripts/ when the extracted CSV files are not present.
# bsdtar (libarchive) or 7z is required to extract the archives.

import csv
import math
import pathlib
import shutil
import subprocess
import sys
import urllib.request

SCRIPT_DIR = pathlib.Path(__file__).parent
PROJECT_DIR = SCRIPT_DIR.parent
OUTPUT_FILE = PROJECT_DIR / "src" / "chinacitydb.cpp"

DATA_RELEASE = "2025.251231.260403"
DATA_BASE_URL = (
    "https://github.com/xiangyuecn/AreaCity-JsSpider-StatsGov/"
    f"releases/download/{DATA_RELEASE}"
)
DATA_FILES = {
    "ok_data_level3.csv": "ok_data_level3-4.csv.7z",
    "ok_geo.csv": "ok_geo.csv.7z",
}

csv.field_size_limit(sys.maxsize)

# Common administrative suffixes that are not part of the dataset's pinyin
# column when the short `name` omits the suffix.
SUFFIX_PINYIN = [
    ("特别行政区", "te bie xing zheng qu"),
    ("维吾尔自治区", "wei wu er zi zhi qu"),
    ("壮族自治区", "zhuang zu zi zhi qu"),
    ("回族自治区", "hui zu zi zhi qu"),
    ("自治区", "zi zhi qu"),
    ("自治州", "zi zhi zhou"),
    ("自治县", "zi zhi xian"),
    ("自治旗", "zi zhi qi"),
    ("地区", "di qu"),
    ("林区", "lin qu"),
    ("矿区", "kuang qu"),
    ("新区", "xin qu"),
    ("省", "sheng"),
    ("市", "shi"),
    ("区", "qu"),
    ("县", "xian"),
    ("旗", "qi"),
    ("盟", "meng"),
]

# The Amap-derived ok_geo.csv has no coordinates for Taiwan.  Use approximate
# WGS-84 county/city seat coordinates for the 20 county-level divisions; their
# districts fall back to the parent city seat.
TAIWAN_CITY_COORDS = {
    "台北市": (121.5654, 25.0330),
    "高雄市": (120.3014, 22.6273),
    "台南市": (120.2270, 22.9999),
    "台中市": (120.6736, 24.1477),
    "南投县": (120.6839, 23.9157),
    "基隆市": (121.7392, 25.1276),
    "新竹市": (120.9675, 24.8138),
    "嘉义市": (120.4491, 23.4801),
    "新北市": (121.4657, 25.0120),
    "宜兰县": (121.7530, 24.7570),
    "新竹县": (121.0177, 24.8387),
    "桃园市": (121.3010, 24.9937),
    "苗栗县": (120.8214, 24.5602),
    "彰化县": (120.5440, 24.0756),
    "嘉义县": (120.5740, 23.4589),
    "云林县": (120.4313, 23.7092),
    "屏东县": (120.4942, 22.6761),
    "台东县": (121.1500, 22.7554),
    "花莲县": (121.6015, 23.9769),
    "澎湖县": (119.5793, 23.5711),
}

IGNORED_PROVINCES = {"国外"}
TRANSPARENT_CITIES = {"重庆城区", "重庆郊县"}

_A = 6378245.0
_EE = 0.00669342162296594323


def _transform_lat(x: float, y: float) -> float:
    ret = (
        -100.0
        + 2.0 * x
        + 3.0 * y
        + 0.2 * y * y
        + 0.1 * x * y
        + 0.2 * math.sqrt(abs(x))
    )
    ret += (20.0 * math.sin(6.0 * x * math.pi) + 20.0 * math.sin(2.0 * x * math.pi)) * 2.0 / 3.0
    ret += (20.0 * math.sin(y * math.pi) + 40.0 * math.sin(y / 3.0 * math.pi)) * 2.0 / 3.0
    ret += (160.0 * math.sin(y / 12.0 * math.pi) + 320.0 * math.sin(y * math.pi / 30.0)) * 2.0 / 3.0
    return ret


def _transform_lng(x: float, y: float) -> float:
    ret = (
        300.0
        + x
        + 2.0 * y
        + 0.1 * x * x
        + 0.1 * x * y
        + 0.1 * math.sqrt(abs(x))
    )
    ret += (20.0 * math.sin(6.0 * x * math.pi) + 20.0 * math.sin(2.0 * x * math.pi)) * 2.0 / 3.0
    ret += (20.0 * math.sin(x * math.pi) + 40.0 * math.sin(x / 3.0 * math.pi)) * 2.0 / 3.0
    ret += (150.0 * math.sin(x / 12.0 * math.pi) + 300.0 * math.sin(x / 30.0 * math.pi)) * 2.0 / 3.0
    return ret


def gcj02_to_wgs84(lng: float, lat: float) -> tuple[float, float]:
    """Convert Amap GCJ-02 coordinates back to WGS-84."""
    if not -180.0 <= lng <= 180.0 or not -90.0 <= lat <= 90.0:
        raise ValueError(f"invalid coordinates: {lng}, {lat}")
    x = lng - 105.0
    y = lat - 35.0
    d_lat = _transform_lat(x, y)
    d_lng = _transform_lng(x, y)
    rad_lat = lat / 180.0 * math.pi
    magic = math.sin(rad_lat)
    magic = 1.0 - _EE * magic * magic
    sqrt_magic = math.sqrt(magic)
    d_lat = (d_lat * 180.0) / ((_A * (1.0 - _EE)) / (magic * sqrt_magic) * math.pi)
    d_lng = (d_lng * 180.0) / (_A / sqrt_magic * math.cos(rad_lat) * math.pi)
    return lng * 2.0 - (lng + d_lng), lat * 2.0 - (lat + d_lat)


def ensure_csv(name: str) -> pathlib.Path:
    csv_path = SCRIPT_DIR / name
    if csv_path.exists():
        return csv_path

    archive = SCRIPT_DIR / DATA_FILES[name]
    if not archive.exists():
        url = f"{DATA_BASE_URL}/{archive.name}"
        print(f"Downloading {url} ...")
        urllib.request.urlretrieve(url, archive)

    extractor = None
    if shutil.which("bsdtar"):
        extractor = ["bsdtar", "-xf", str(archive), "-C", str(SCRIPT_DIR), name]
    elif shutil.which("7z"):
        extractor = ["7z", "x", "-y", f"-o{SCRIPT_DIR}", str(archive), name]
    elif shutil.which("7zz"):
        extractor = ["7zz", "x", "-y", f"-o{SCRIPT_DIR}", str(archive), name]
    if extractor is None:
        sys.exit("Missing bsdtar or 7z to extract AreaCity CSV archives")
    subprocess.run(extractor, check=True)
    if not csv_path.exists():
        sys.exit(f"Failed to extract {name} from {archive}")
    return csv_path


def load_rows() -> list[dict[str, str]]:
    path = ensure_csv("ok_data_level3.csv")
    with open(path, encoding="utf-8-sig", newline="") as f:
        return list(csv.DictReader(f))


def load_geo_coordinates(ids: set[str]) -> dict[str, tuple[float, float]]:
    """Read id/geo pairs from ok_geo.csv without materializing polygons."""
    path = ensure_csv("ok_geo.csv")
    coords: dict[str, tuple[float, float]] = {}
    with open(path, encoding="utf-8-sig", newline="") as f:
        reader = csv.DictReader(f)
        for row in reader:
            row_id = row["id"]
            if row_id not in ids:
                continue
            geo = (row.get("geo") or "").strip()
            if not geo or geo == "EMPTY":
                continue
            parts = geo.split()
            if len(parts) != 2:
                continue
            try:
                lng, lat = float(parts[0]), float(parts[1])
                coords[row_id] = gcj02_to_wgs84(lng, lat)
            except ValueError:
                continue
    return coords


def make_pinyin(row: dict[str, str]) -> tuple[str, str]:
    """Build full pinyin and initials from the dataset pinyin + ext suffix."""
    syllables = row["pinyin"].split()
    name = row["name"]
    ext_name = row["ext_name"]
    if ext_name != name and ext_name.startswith(name):
        suffix = ext_name[len(name):]
        for suffix_text, suffix_pinyin in SUFFIX_PINYIN:
            if suffix.endswith(suffix_text):
                syllables += suffix_pinyin.split()
                break
    pinyin = "".join(syllables).lower()
    initials = "".join(syllable[0] for syllable in syllables if syllable).lower()
    return pinyin, initials


def cpp_str(s: str) -> str:
    return s.replace("\\", "\\\\").replace('"', '\\"')


def build_cities() -> tuple[list[dict], int]:
    rows = load_rows()
    by_id = {row["id"]: row for row in rows}
    ids = set(by_id)

    # Drop the synthetic foreign placeholder subtree.
    ignored_ids: set[str] = set()
    for row in rows:
        if row["deep"] == "0" and row["ext_name"] in IGNORED_PROVINCES:
            ignored_ids.add(row["id"])
    changed = True
    while changed:
        changed = False
        for row in rows:
            if row["id"] not in ignored_ids and row["pid"] in ignored_ids:
                ignored_ids.add(row["id"])
                changed = True

    geo = load_geo_coordinates(ids - ignored_ids)
    province_fallback: dict[str, tuple[float, float]] = {}
    for row in rows:
        if row["deep"] == "0" and row["id"] in geo:
            province_fallback[row["id"]] = geo[row["id"]]

    cities: list[dict] = []
    seen: set[tuple[str, str, str]] = set()

    def add_entry(
        row: dict[str, str],
        prefecture: str,
        province: str,
        fallback: tuple[float, float] | None,
    ) -> None:
        name = row["ext_name"].strip()
        if not name or not row["pinyin"].strip():
            return
        key = (name, prefecture, province)
        if key in seen:
            return
        coord = geo.get(row["id"])
        if coord is None:
            coord = TAIWAN_CITY_COORDS.get(name)
        if coord is None:
            coord = fallback
        if coord is None:
            return
        lng, lat = coord
        pinyin, initials = make_pinyin(row)
        if not pinyin or not initials:
            return
        seen.add(key)
        cities.append(
            {
                "name": name,
                "prefecture": prefecture,
                "province": province,
                "latitude": lat,
                "longitude": lng,
                "pinyin": pinyin,
                "initials": initials,
            }
        )

    for province in rows:
        if province["deep"] != "0" or province["id"] in ignored_ids:
            continue
        prov_id = province["id"]
        prov_name = province["ext_name"].strip()
        prov_fallback = province_fallback.get(prov_id)
        add_entry(province, "", "", prov_fallback)

        for city in rows:
            if city["pid"] != prov_id or city["deep"] != "1":
                continue
            city_name = city["ext_name"].strip()
            city_coord = (
                geo.get(city["id"])
                or TAIWAN_CITY_COORDS.get(city_name)
                or prov_fallback
            )
            same_as_province = city_name == prov_name
            transparent_city = city_name in TRANSPARENT_CITIES

            if not same_as_province and not transparent_city:
                add_entry(city, "", prov_name, prov_fallback)

            for district in rows:
                if district["pid"] != city["id"] or district["deep"] != "2":
                    continue
                if district["ext_name"].strip() == city_name:
                    # County-level city repeated under the city-level node.
                    continue
                if same_as_province or transparent_city:
                    prefecture = prov_name
                    province_name = prov_name
                else:
                    prefecture = city_name
                    province_name = prov_name
                add_entry(district, prefecture, province_name, city_coord)

    return cities, len(ignored_ids)


def generate_cpp(cities: list[dict]) -> str:
    lines = [
        "// SPDX-FileCopyrightText: 2024 UnionTech Software Technology Co., Ltd.",
        "// SPDX-License-Identifier: GPL-3.0-or-later",
        "",
        "// clang-format off",
        "// This file is auto-generated by scripts/generate_china_cities.py.",
        "// Do not edit manually.",
        "// Source: AreaCity-JsSpider-StatsGov release "
        f"{DATA_RELEASE} (MIT).",
        "",
        '#include "chinacitydb.h"',
        "",
        "#include <QString>",
        "#include <QVariantList>",
        "#include <QVariantMap>",
        "",
        "namespace {",
        "",
        "struct CityEntry",
        "{",
        "  const char *name;       // Chinese city name (UTF-8, Simplified)",
        "  const char *prefecture; // Prefecture-level city (地级市), may be empty",
        "  const char *province;   // Province (省/自治区), may be empty",
        "  const char *pinyin;     // Full pinyin without tones, lower-case",
        "  const char *initials;   // Pinyin initials, lower-case",
        "  float latitude;",
        "  float longitude;",
        "};",
        "",
        "// NOLINTBEGIN(modernize-avoid-c-arrays)",
        "constexpr CityEntry kCities[] = {",
    ]
    for c in cities:
        lines.append(
            f'  {{ u8"{cpp_str(c["name"])}", u8"{cpp_str(c["prefecture"])}", '
            f'u8"{cpp_str(c["province"])}", '
            f'"{cpp_str(c["pinyin"])}", "{cpp_str(c["initials"])}", '
            f'{c["latitude"]:.4f}f, {c["longitude"]:.4f}f }},'
        )
    lines += [
        "};",
        "// NOLINTEND(modernize-avoid-c-arrays)",
        "",
        f"constexpr int kCityCount = {len(cities)};",
        "",
        "// Strip common administrative suffixes so \"北京\" matches \"北京市\".",
        "QString",
        "stripAdminSuffix (const QString &name)",
        "{",
        "  static const QLatin1String kSuffixes[] = {",
        "    QLatin1String (\"特别行政区\"), QLatin1String (\"自治区\"),",
        "    QLatin1String (\"自治州\"), QLatin1String (\"自治县\"),",
        "    QLatin1String (\"自治旗\"), QLatin1String (\"地区\"),",
        "    QLatin1String (\"林区\"), QLatin1String (\"新区\"),",
        "    QLatin1String (\"矿区\"), QLatin1String (\"省\"),",
        "    QLatin1String (\"市\"), QLatin1String (\"区\"),",
        "    QLatin1String (\"县\"), QLatin1String (\"旗\"),",
        "    QLatin1String (\"盟\"),",
        "  };",
        "  for (const auto &suffix : kSuffixes)",
        "    {",
        "      if (name.endsWith (suffix))",
        "        return name.chopped (suffix.size ());",
        "    }",
        "  return name;",
        "}",
        "",
        "} // namespace",
        "",
        "QVariantList",
        "ChinaCityDb::search (const QString &query, int limit)",
        "{",
        "  if (query.isEmpty () || limit <= 0)",
        "    return {};",
        "",
        "  const QString q = query.trimmed ();",
        "  const QString qLower = q.toLower ();",
        "  const QString qStripped = stripAdminSuffix (q);",
        "",
        "  QVariantList results;",
        "  results.reserve (limit);",
        "",
        "  for (int i = 0; i < kCityCount && results.size () < limit; ++i)",
        "    {",
        "      const CityEntry &e = kCities[i];",
        "      const QString name = QString::fromUtf8 (e.name);",
        "      const QString pinyin = QLatin1String (e.pinyin);",
        "      const QString initials = QLatin1String (e.initials);",
        "",
        "      const bool chineseMatch =",
        "          name.startsWith (q, Qt::CaseInsensitive)",
        "          || name.startsWith (qStripped, Qt::CaseInsensitive)",
        "          || stripAdminSuffix (name).startsWith (q, Qt::CaseInsensitive)",
        "          || stripAdminSuffix (name).startsWith (qStripped, Qt::CaseInsensitive);",
        "",
        "      const bool pinyinMatch =",
        "          pinyin.startsWith (qLower)",
        "          || initials.startsWith (qLower);",
        "",
        "      if (!chineseMatch && !pinyinMatch)",
        "        continue;",
        "",
        "      const QString prefecture = QString::fromUtf8 (e.prefecture);",
        "      const QString province   = QString::fromUtf8 (e.province);",
        "      const QString shortName  = name;",
        "",
        "      // Build 1-, 2-, or 3-level display name:",
        "      //   county:     垦利区, 东营市, 山东省",
        "      //   prefecture: 东营市, 山东省",
        "      //   provincial: 北京市",
        "      QString displayName = name;",
        "      if (!prefecture.isEmpty () && prefecture != name)",
        "        displayName += QStringLiteral (\", \") + prefecture;",
        "      if (!province.isEmpty () && province != name && province != prefecture)",
        "        displayName += QStringLiteral (\", \") + province;",
        "",
        "      results.append (QVariantMap {",
        "          { QStringLiteral (\"name\"),        name },",
        "          { QStringLiteral (\"shortName\"),   shortName },",
        "          { QStringLiteral (\"displayName\"), displayName },",
        "          { QStringLiteral (\"latitude\"),    static_cast<double> (e.latitude) },",
        "          { QStringLiteral (\"longitude\"),   static_cast<double> (e.longitude) },",
        "          { QStringLiteral (\"country\"),     QStringLiteral (\"中国\") },",
        "          { QStringLiteral (\"admin1\"),      province },",
        "      });",
        "    }",
        "",
        "  return results;",
        "}",
        "",
        "bool",
        "ChinaCityDb::isChineseLocale (const QString &langCode)",
        "{",
        "  return langCode.startsWith (QLatin1String (\"zh\"),",
        "                              Qt::CaseInsensitive);",
        "}",
        "",
        "// clang-format on",
    ]
    return "\n".join(lines) + "\n"


def main():
    print("Loading AreaCity administrative divisions ...")
    cities, ignored = build_cities()
    print(f"Found {len(cities)} divisions (ignored {ignored} foreign placeholder rows)")
    cpp = generate_cpp(cities)
    OUTPUT_FILE.write_text(cpp, encoding="utf-8")
    print(f"Written to {OUTPUT_FILE}")


if __name__ == "__main__":
    main()

#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2024 UnionTech Software Technology Co., Ltd.
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Generate src/worldcities.bin.z (Qt qCompress format) from GeoNames data.
#
# Data sources (CC BY 4.0, https://www.geonames.org/):
#   - cities500.zip: populated places with population > 500 or seats of
#     administrative divisions down to PPLA4
#   - alternateNamesV2.zip: multilingual alternative names
#   - admin1CodesASCII.txt / countryInfo.txt: first-level divisions/countries
#
# Included locations:
#   - all national capitals and first-level administrative seats (PPLC/PPLA)
#   - all cities with population >= 100000
#   - any other populated place from cities500 that has a localized name in
#     one of the languages shipped by the plugin (excluding English-only names)
#
# China, Hong Kong, Macao and Taiwan are excluded because ChinaCityDb covers
# them completely from AreaCity data.
#
# Usage:
#   python3 -m pip install opencc-python-reimplemented
#   GEONAMES_CACHE_DIR=/path/to/cache python3 scripts/generate_world_cities.py
#
# The script downloads the required GeoNames files into the cache directory
# when they are missing.

import os
import pathlib
import struct
import sys
import unicodedata
import urllib.request
import zipfile
import zlib

try:
    from opencc import OpenCC
except ImportError as exc:
    raise SystemExit(
        "Missing opencc-python-reimplemented; run: "
        "python3 -m pip install opencc-python-reimplemented"
    ) from exc

SCRIPT_DIR = pathlib.Path(__file__).parent
PROJECT_DIR = SCRIPT_DIR.parent
OUTPUT_FILE = PROJECT_DIR / "src" / "worldcities.bin.z"
CACHE_DIR = pathlib.Path(
    os.environ.get("GEONAMES_CACHE_DIR", SCRIPT_DIR / "geonames-cache")
)
GEONAMES_BASE = "https://download.geonames.org/export/dump/"
REQUIRED_FILES = [
    "cities500.zip",
    "alternateNamesV2.zip",
    "admin1CodesASCII.txt",
    "countryInfo.txt",
]

OUTPUT_LANGUAGES = [
    "en",
    "zh-Hans",
    "zh-Hant",
    "ja",
    "ko",
    "ru",
    "de",
    "fr",
    "es",
    "it",
    "pt",
    "pl",
    "uk",
    "hu",
    "fi",
    "ca",
    "ar",
    "az",
    "sq",
    "nb",
    "bo",
    "lo",
]

# Map source isolanguage values to output language tags. Specific Chinese
# variants are mapped separately; generic "zh" is used as a fallback source.
LANGUAGE_MAP = {}
for tag, codes in {
    "en": ["en", "en-us", "en-gb", "en-ca", "en-au", "eng"],
    "zh-Hans": ["zh-hans", "zh-cn", "zh-sg", "zho", "chi"],
    "zh-Hant": ["zh-hant", "zh-tw", "zh-hk", "zh-mo"],
    "ja": ["ja", "jpn"],
    "ko": ["ko", "kor"],
    "ru": ["ru", "rus"],
    "de": ["de", "deu", "ger"],
    "fr": ["fr", "fra", "fre"],
    "es": ["es", "spa"],
    "it": ["it", "ita"],
    "pt": ["pt", "pt-br", "pt-pt", "por"],
    "pl": ["pl", "pol"],
    "uk": ["uk", "ukr"],
    "hu": ["hu", "hun"],
    "fi": ["fi", "fin"],
    "ca": ["ca", "cat"],
    "ar": ["ar", "ara"],
    "az": ["az", "aze"],
    "sq": ["sq", "sqi", "alb"],
    "nb": ["nb", "no", "nn", "nob", "nor"],
    "bo": ["bo", "bod", "tib"],
    "lo": ["lo", "lao"],
}.items():
    for code in codes:
        LANGUAGE_MAP[code] = tag

EXCLUDED_COUNTRIES = {"CN", "HK", "MO", "TW"}
IMPORTANT_FEATURE_CODES = {"PPLC", "PPLA"}
IMPORTANT_POPULATION = 100000
MAX_SUGGESTIONS_BYTES = None  # no hard limit; logged for review

_s2t = OpenCC("s2t")
_t2s = OpenCC("t2s")
_convert_cache: dict[tuple[str, str], str] = {}


def convert(text: str, config: str) -> str:
    if not text:
        return text
    key = (config, text)
    cached = _convert_cache.get(key)
    if cached is not None:
        return cached
    converter = _s2t if config == "s2t" else _t2s
    result = converter.convert(text)
    _convert_cache[key] = result
    return result


def ensure_file(filename: str) -> pathlib.Path:
    CACHE_DIR.mkdir(parents=True, exist_ok=True)
    path = CACHE_DIR / filename
    if path.exists() and path.stat().st_size > 0:
        return path
    print(f"Downloading {GEONAMES_BASE}{filename} ...")
    tmp = path.with_suffix(path.suffix + ".part")
    with urllib.request.urlopen(GEONAMES_BASE + filename, timeout=120) as resp:
        with open(tmp, "wb") as f:
            while True:
                chunk = resp.read(1024 * 1024)
                if not chunk:
                    break
                f.write(chunk)
    tmp.replace(path)
    return path


def load_cities(path: pathlib.Path) -> dict[int, dict]:
    cities: dict[int, dict] = {}
    with zipfile.ZipFile(path) as zf:
        members = [name for name in zf.namelist() if name.endswith(".txt")]
        if not members:
            raise SystemExit(f"No .txt member in {path}")
        member = next((name for name in members if "cities" in name), members[0])
        with zf.open(member) as f:
            for raw in f:
                fields = raw.decode("utf-8").rstrip("\n").split("\t")
                if len(fields) < 15:
                    continue
                try:
                    geoname_id = int(fields[0])
                    latitude = float(fields[4])
                    longitude = float(fields[5])
                    population = int(fields[14] or 0)
                except ValueError:
                    continue
                country = fields[8].strip().upper()
                if country in EXCLUDED_COUNTRIES or not country:
                    continue
                name = fields[1].strip()
                if not name:
                    continue
                cities[geoname_id] = {
                    "id": geoname_id,
                    "name": name,
                    "ascii": fields[2].strip(),
                    "lat": round(latitude, 5),
                    "lon": round(longitude, 5),
                    "fcode": fields[7].strip(),
                    "cc": country,
                    "adm": fields[10].strip(),
                    "pop": population,
                }
    return cities


def load_countries(path: pathlib.Path) -> dict[str, dict]:
    countries: dict[str, dict] = {}
    with open(path, encoding="utf-8") as f:
        for raw in f:
            if raw.startswith("#") or not raw.strip():
                continue
            fields = raw.rstrip("\n").split("\t")
            if len(fields) < 17:
                continue
            iso = fields[0].strip().upper()
            name = fields[4].strip()
            try:
                geoname_id = int(fields[16])
            except ValueError:
                geoname_id = 0
            if not iso or not name:
                continue
            countries[iso] = {
                "name": name,
                "geonameid": geoname_id,
            }
    return countries


def load_admin1(path: pathlib.Path) -> dict[str, dict]:
    admin1: dict[str, dict] = {}
    with open(path, encoding="utf-8") as f:
        for raw in f:
            fields = raw.rstrip("\n").split("\t")
            if len(fields) < 4:
                continue
            code = fields[0].strip()
            name = fields[1].strip()
            try:
                geoname_id = int(fields[3])
            except ValueError:
                geoname_id = 0
            if not code or not name:
                continue
            admin1[code] = {
                "name": name,
                "geonameid": geoname_id,
            }
    return admin1


class NameCollector:
    def __init__(self) -> None:
        # id -> tag -> (score, name)
        self.best: dict[int, dict[str, tuple[int, str]]] = {}
        # id -> (score, name) for generic "zh"
        self.generic_zh: dict[int, tuple[int, str]] = {}

    def add(
        self,
        geoname_id: int,
        language: str,
        name: str,
        preferred: bool,
        short: bool,
        colloquial: bool,
        historic: bool,
    ) -> None:
        if not name or historic:
            return
        normalized = language.strip().lower().replace("_", "-")
        if not normalized:
            return

        score = 0
        if preferred:
            score += 100
        if short:
            score += 5
        if colloquial:
            score -= 20
        # Prefer names that do not look like Wikipedia/link/postal metadata.
        if any(
            normalized.startswith(prefix)
            for prefix in ("link", "post", "iata", "icao", "faac", "abbr", "wkdt", "unlc")
        ):
            return

        if normalized == "zh":
            current = self.generic_zh.get(geoname_id)
            if current is None or (score, -len(name)) > (current[0], -len(current[1])):
                self.generic_zh[geoname_id] = (score, name)
            return

        tag = LANGUAGE_MAP.get(normalized)
        if not tag:
            return
        by_tag = self.best.setdefault(geoname_id, {})
        current = by_tag.get(tag)
        if current is None or (score, -len(name)) > (current[0], -len(current[1])):
            by_tag[tag] = (score, name)

    def finalize_names(
        self, simplified: bool = False
    ) -> dict[int, dict[str, str]]:
        result: dict[int, dict[str, str]] = {}
        all_ids = set(self.best) | set(self.generic_zh)
        for geoname_id in all_ids:
            raw = self.best.get(geoname_id, {})
            names: dict[str, str] = {}
            for tag, (_, name) in raw.items():
                names[tag] = name

            generic = self.generic_zh.get(geoname_id)
            generic_name = generic[1] if generic else ""
            hans_source = names.get("zh-Hans") or generic_name or names.get("zh-Hant", "")
            hant_source = names.get("zh-Hant") or generic_name or names.get("zh-Hans", "")
            if hans_source:
                names["zh-Hans"] = convert(hans_source, "t2s")
            elif "zh-Hans" in names:
                names.pop("zh-Hans", None)
            if hant_source:
                names["zh-Hant"] = convert(hant_source, "s2t")
            elif "zh-Hant" in names:
                names.pop("zh-Hant", None)
            if names:
                result[geoname_id] = names
        return result


def scan_alternate_names(
    path: pathlib.Path,
    city_ids: set[int],
    admin1_ids: set[int],
    country_ids: set[int],
) -> tuple[dict[int, dict[str, str]], dict[int, dict[str, str]], dict[int, dict[str, str]]]:
    city_names = NameCollector()
    admin_names = NameCollector()
    country_names = NameCollector()
    all_ids = city_ids | admin1_ids | country_ids

    with zipfile.ZipFile(path) as zf:
        members = [name for name in zf.namelist() if name.endswith(".txt")]
        if not members:
            raise SystemExit(f"No .txt member in {path}")
        member = next(
            (name for name in members if "alternateNames" in name), members[-1]
        )
        with zf.open(member) as f:
            for line_number, raw in enumerate(f, 1):
                fields = raw.decode("utf-8").rstrip("\n").split("\t")
                if len(fields) < 4:
                    continue
                try:
                    geoname_id = int(fields[1])
                except ValueError:
                    continue
                if geoname_id not in all_ids:
                    continue
                language = fields[2]
                name = fields[3].strip()
                if not language or not name:
                    continue
                preferred = len(fields) > 4 and fields[4] == "1"
                short = len(fields) > 5 and fields[5] == "1"
                colloquial = len(fields) > 6 and fields[6] == "1"
                historic = len(fields) > 7 and fields[7] == "1"
                if geoname_id in city_ids:
                    city_names.add(
                        geoname_id,
                        language,
                        name,
                        preferred,
                        short,
                        colloquial,
                        historic,
                    )
                if geoname_id in admin1_ids:
                    admin_names.add(
                        geoname_id,
                        language,
                        name,
                        preferred,
                        short,
                        colloquial,
                        historic,
                    )
                if geoname_id in country_ids:
                    country_names.add(
                        geoname_id,
                        language,
                        name,
                        preferred,
                        short,
                        colloquial,
                        historic,
                    )

    return (
        city_names.finalize_names(),
        admin_names.finalize_names(),
        country_names.finalize_names(),
    )


def select_cities(
    cities: dict[int, dict], city_localized: dict[int, dict[str, str]]
) -> tuple[list[dict], dict]:
    included: list[dict] = []
    stats = {
        "cities_considered": len(cities),
        "important": 0,
        "translated_only": 0,
        "important_with_translation": 0,
        "total": 0,
    }
    for geoname_id, city in cities.items():
        names = dict(city_localized.get(geoname_id, {}))
        # Always carry English if we have it; original/ascii names are indexed
        # by the search implementation separately.
        important = (
            city["fcode"] in IMPORTANT_FEATURE_CODES
            or city["pop"] >= IMPORTANT_POPULATION
        )
        has_non_english_translation = any(
            tag in names and tag != "en" and tag in OUTPUT_LANGUAGES
            for tag in names
        )
        if not important and not has_non_english_translation:
            continue
        # Require at least one usable display name (localized or original).
        if not names and not city["name"]:
            continue
        entry = dict(city)
        entry["names"] = {
            tag: names[tag]
            for tag in OUTPUT_LANGUAGES
            if tag in names and names[tag]
        }
        included.append(entry)
        if important:
            stats["important"] += 1
            if names:
                stats["important_with_translation"] += 1
        else:
            stats["translated_only"] += 1

    included.sort(key=lambda c: (-c["pop"], c["id"]))
    stats["total"] = len(included)
    return included, stats


def build_localized_map(
    source: dict[str, dict], localized: dict[int, dict[str, str]], id_field: str
) -> dict[str, dict]:
    result: dict[str, dict] = {}
    for code, info in source.items():
        gid = info.get(id_field, 0)
        names = localized.get(gid, {})
        names = {
            tag: names[tag]
            for tag in OUTPUT_LANGUAGES
            if tag in names and names[tag]
        }
        result[code] = {
            "name": info["name"],
            "names": names,
        }
    return result


def normalize_search_text(text: str) -> str:
    decomposed = unicodedata.normalize("NFKD", text.strip()).lower()
    filtered = "".join(
        ch for ch in decomposed if not unicodedata.category(ch).startswith("M")
    )
    return " ".join(filtered.split())


def write_binary(selected: list[dict], countries: dict, admin1: dict) -> bytes:
    # Pools and their deduplication maps.
    str_pool = bytearray()
    str_cache: dict[str, tuple[int, int]] = {}
    norm_pool = bytearray()
    norm_cache: dict[str, tuple[int, int]] = {}

    def add_str(value: str) -> tuple[int, int]:
        if not value:
            return 0, 0
        cached = str_cache.get(value)
        if cached is not None:
            return cached
        encoded = value.encode("utf-8")
        result = (len(str_pool), len(encoded))
        str_pool.extend(encoded)
        str_cache[value] = result
        return result

    def add_norm(value: str) -> tuple[int, int]:
        if not value:
            return 0, 0
        cached = norm_cache.get(value)
        if cached is not None:
            return cached
        encoded = value.encode("utf-8")
        result = (len(norm_pool), len(encoded))
        norm_pool.extend(encoded)
        norm_cache[value] = result
        return result

    language_indices = {tag: index for index, tag in enumerate(OUTPUT_LANGUAGES)}

    country_codes = sorted(countries)
    country_index = {code: index for index, code in enumerate(country_codes)}
    country_blob = bytearray()
    for code in country_codes:
        info = countries[code]
        default_off, default_len = add_str(info["name"])
        names = [
            (language_indices[tag], info["names"][tag])
            for tag in OUTPUT_LANGUAGES
            if tag in info["names"] and info["names"][tag]
        ]
        country_blob += code.encode("ascii")[:2].ljust(2, b" ")
        country_blob += struct.pack("<IHH", default_off, default_len, len(names))
        for lang_index, value in names:
            off, length = add_str(value)
            country_blob += struct.pack("<BIH", lang_index, off, length)

    admin_keys = sorted(admin1)
    admin_index = {key: index for index, key in enumerate(admin_keys)}
    admin_blob = bytearray()
    for key in admin_keys:
        info = admin1[key]
        default_off, default_len = add_str(info["name"])
        names = [
            (language_indices[tag], info["names"][tag])
            for tag in OUTPUT_LANGUAGES
            if tag in info["names"] and info["names"][tag]
        ]
        key_bytes = key.encode("utf-8")
        admin_blob += struct.pack("<H", len(key_bytes)) + key_bytes
        admin_blob += struct.pack("<IHH", default_off, default_len, len(names))
        for lang_index, value in names:
            off, length = add_str(value)
            admin_blob += struct.pack("<BIH", lang_index, off, length)

    sorted_cities = sorted(selected, key=lambda c: c["id"])
    city_blob = bytearray()
    for city in sorted_cities:
        cc_index = country_index.get(city["cc"], 0)
        cc_key = f"{city['cc']}.{city['adm']}" if city["adm"] else ""
        adm_index = admin_index.get(cc_key, -1)
        name_off, name_len = add_str(city["name"])
        ascii_off, ascii_len = add_str(city.get("ascii", ""))
        name_entries = [
            (language_indices[tag], city["names"][tag])
            for tag in OUTPUT_LANGUAGES
            if tag in city["names"] and city["names"][tag]
        ]
        search_values = {
            normalize_search_text(city["name"]),
            normalize_search_text(city.get("ascii", "")),
        }
        search_values.update(
            normalize_search_text(name) for _, name in name_entries
        )
        search_values.discard("")
        search_keys = sorted(search_values)

        city_blob += struct.pack(
            "<IiiIHhIHIHHH",
            city["id"] & 0xFFFFFFFF,
            int(round(city["lat"] * 100000)),
            int(round(city["lon"] * 100000)),
            min(max(int(city["pop"]), 0), 0xFFFFFFFF),
            cc_index,
            adm_index,
            name_off,
            name_len,
            ascii_off,
            ascii_len,
            len(name_entries),
            len(search_keys),
        )
        for lang_index, value in name_entries:
            off, length = add_str(value)
            city_blob += struct.pack("<BIH", lang_index, off, length)
        for value in search_keys:
            off, length = add_norm(value)
            city_blob += struct.pack("<IH", off, length)

    language_blob = bytearray()
    for tag in OUTPUT_LANGUAGES:
        encoded = tag.encode("ascii")
        language_blob += struct.pack("<B", len(encoded)) + encoded

    header = struct.pack(
        "<8sIIIIIII",
        b"WCDB1\0\0\0",
        1,
        len(OUTPUT_LANGUAGES),
        len(country_codes),
        len(admin_keys),
        len(sorted_cities),
        len(str_pool),
        len(norm_pool),
    )
    return (
        bytes(header)
        + bytes(language_blob)
        + bytes(str_pool)
        + bytes(norm_pool)
        + bytes(country_blob)
        + bytes(admin_blob)
        + bytes(city_blob)
    )


def main() -> None:
    for filename in REQUIRED_FILES:
        ensure_file(filename)
        print(f"Using {CACHE_DIR / filename} ({os.path.getsize(CACHE_DIR / filename)} bytes)")

    cities = load_cities(CACHE_DIR / "cities500.zip")
    countries = load_countries(CACHE_DIR / "countryInfo.txt")
    admin1 = load_admin1(CACHE_DIR / "admin1CodesASCII.txt")
    print(
        f"Loaded {len(cities)} candidate cities outside Greater China, "
        f"{len(admin1)} admin1 divisions, {len(countries)} countries"
    )

    admin1_ids = {
        info["geonameid"] for info in admin1.values() if info["geonameid"]
    }
    country_ids = {
        info["geonameid"] for info in countries.values() if info["geonameid"]
    }
    city_localized, admin1_localized, country_localized = scan_alternate_names(
        CACHE_DIR / "alternateNamesV2.zip",
        set(cities),
        admin1_ids,
        country_ids,
    )
    print(
        f"Collected localized names: cities={len(city_localized)} "
        f"admin1={len(admin1_localized)} countries={len(country_localized)}"
    )

    selected, stats = select_cities(cities, city_localized)
    print("Selection stats:", stats)

    country_map = build_localized_map(countries, country_localized, "geonameid")
    admin1_map = build_localized_map(admin1, admin1_localized, "geonameid")
    blob = write_binary(selected, country_map, admin1_map)
    compressed = struct.pack(">I", len(blob)) + zlib.compress(blob, 9)
    OUTPUT_FILE.write_bytes(compressed)
    print(
        f"Written {OUTPUT_FILE} ({len(compressed)} bytes, raw {len(blob)} bytes)"
    )

    # Print a few sanity samples.
    by_id = {c["id"]: c for c in selected}
    for gid in (1850147, 2643743, 5128581, 2147714, 524901, 1835848):
        c = by_id.get(gid)
        if c:
            print(
                f"  {gid}: {c['name']} [{c['cc']}/{c['adm']}] "
                f"pop={c['pop']} names={ {k: v for k, v in list(c['names'].items())[:8]} }"
            )


if __name__ == "__main__":
    main()

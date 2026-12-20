# 开发与技术说明

本文档承接 README 中不适合首页展开的构建、运行时和打包细节。

## 技术栈

- C++17
- Qt6 Core / DBus / Network / Quick / QuickControls2 / Svg / Widgets
- QML
- DTK6
- DDE Shell Plugin API

## 构建要求

基础依赖：

- CMake >= 3.16
- Qt6
- DTK6
- DDE Shell 开发包
- 支持 C++17 的编译器

常规构建：

```bash
mkdir -p build && cd build
cmake .. -DCMAKE_INSTALL_PREFIX=/usr
cmake --build . -j$(nproc)
```

安装：

```bash
sudo cmake --install build
```

## Debian/Deepin 打包

示例依赖：

```bash
sudo apt install -y \
  build-essential \
  debhelper \
  dpkg-dev \
  cmake \
  pkg-config \
  qt6-base-dev \
  qt6-base-dev-tools \
  qt6-declarative-dev \
  qt6-positioning-dev \
  qt6-tools-dev \
  qt6-tools-dev-tools \
  libdtk6core-dev \
  libdtk6gui-dev \
  libdtk6widget-dev \
  libdde-shell-dev
```

打包命令：

```bash
dpkg-buildpackage -us -uc -b
```

构建产物会出现在项目上一级目录。

## 运行时定位策略

插件默认优先使用基于 IP 的粗定位，避免首次运行时强依赖系统定位服务。
如果 IP 定位失败，插件会回退到默认城市。

如果需要显式启用 Qt Positioning / GeoClue，可在启动前设置：

```bash
export DS_WEATHER_LOCATION_BACKEND=qt
```

Qt Positioning 或 GeoClue 不可用时，插件仍会自动回退到基于 IP 的定位流程。

## 天气数据源

- 主数据源：`MET Norway`
- 兜底数据源：`Open-Meteo`

设计背景与候选方案见 [weather-provider-candidates.md](weather-provider-candidates.md)。

## 中国地区地点搜索

对于中文地区手动搜索，项目优先使用本地 `ChinaCityDb`，避免通用地理编码服务在中文地名上的误判。
`ChinaCityDb` 覆盖省/市/区县，并在生成阶段同时产出简体、繁体中文名称。
如果你需要更新这部分数据，不要手改生成结果，按项目约定更新生成脚本并重新生成数据库：

```bash
python3 -m pip install pypinyin==0.55.0 opencc-python-reimplemented
python3 scripts/generate_china_cities.py
```

## 世界城市库与离线地图

- `WorldCityDb` 从 GeoNames 数据生成 `src/worldcities.bin.z`（Qt qCompress 格式，运行时解压加载），生成脚本为 `scripts/generate_world_cities.py`。
- 纳入规则：各国首都和一级行政中心（`PPLC` / `PPLA`）、人口 ≥ 10 万的城市，以及 `cities500` 中带有插件支持语言译名的城市；中国大陆、香港、澳门、台湾由 `ChinaCityDb` 覆盖，不重复收录。
- 生成脚本需要以下 GeoNames 文件（默认下载到 `scripts/geonames-cache/`，也可用 `GEONAMES_CACHE_DIR` 指定缓存目录）：
  - `cities500.zip`
  - `alternateNamesV2.zip`
  - `admin1CodesASCII.txt`
  - `countryInfo.txt`
- 生成命令：

```bash
python3 -m pip install opencc-python-reimplemented
GEONAMES_CACHE_DIR=/path/to/cache python3 scripts/generate_world_cities.py
```

- 简繁中文名称和其他多语言名称都在生成阶段写入数据库，运行时不依赖 OpenCC、translate-shell 或翻译 API；插件打包也不新增运行时依赖。
- 地图选点界面采用 Web Mercator 投影，支持缩放（1–19 级）、拖动平移、点击选择坐标，右下角提供“完成并退出/取消”按钮。
- 地图选点界面底部提供地图源下拉框，选择会保存到插件 QSettings（`mapTileProvider`、`mapCustomTileUrl`、`mapCustomTileAttribution`）：
  - **Esri 街道地图**：World Street Map CDN，失败时回退 OpenStreetMap
  - **Esri 地形地图**：World Topo Map CDN，失败时回退 OpenStreetMap
  - **OpenStreetMap**：官方瓦片 `https://tile.openstreetmap.org/{z}/{x}/{y}.png`
  - **自定义瓦片**：输入 URL 模板（必须包含 `{z}`、`{x}`、`{y}`，可选 `{s}` 子域占位符）和署名，用于自建/国内瓦片服务；失败时回退 OpenStreetMap
- 如果尚未保存过地图源选择，且设置了 `DS_WEATHER_TILE_URL`，则默认使用该自定义源；其署名可用 `DS_WEATHER_TILE_ATTRIBUTION` 覆盖。
- 地图右下角会根据实际使用的瓦片源显示署名；插件按需缓存最近使用的瓦片到内存。
- 内置轻量离线世界底图 `worldmap_offline_{en,zh_hans,zh_hant}.png`（Natural Earth 1:110m 国家边界与国名，public domain），仅在当前视图所有在线瓦片请求都失败、且没有瓦片仍在加载时作为底图显示；加载中显示“正在加载地图…”，不会用离线底图遮盖或闪烁替代在线瓦片。
- 地图瓦片需要网络连接；如果放大后仍缺少细节或离线，界面提示用户取消地图后直接手动填写经纬度。
- 如果城市名称缺失当前语言译名，界面会回退到英文/原文名称并提示用户可手动编辑显示名称；修改显示名称不会改变天气查询使用的坐标和 `tag`。

## 相关入口

- 项目首页：[`README.md`](../README.md)
- DeepWiki：<https://deepwiki.com/hualet/dde-shell-weather-plugin>

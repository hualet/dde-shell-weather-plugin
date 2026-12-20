# DDE Shell Weather Plugin

[![Build](https://github.com/hualet/dde-shell-weather-plugin/actions/workflows/build.yml/badge.svg)](https://github.com/hualet/dde-shell-weather-plugin/actions/workflows/build.yml)
[![Build Debian Package](https://github.com/hualet/dde-shell-weather-plugin/actions/workflows/deb.yml/badge.svg)](https://github.com/hualet/dde-shell-weather-plugin/actions/workflows/deb.yml) [![DeepWiki](https://img.shields.io/badge/DeepWiki-hualet%2Fdde--shell--weather--plugin-blue.svg?logo=data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAACwAAAAyCAYAAAAnWDnqAAAAAXNSR0IArs4c6QAAA05JREFUaEPtmUtyEzEQhtWTQyQLHNak2AB7ZnyXZMEjXMGeK/AIi+QuHrMnbChYY7MIh8g01fJoopFb0uhhEqqcbWTp06/uv1saEDv4O3n3dV60RfP947Mm9/SQc0ICFQgzfc4CYZoTPAswgSJCCUJUnAAoRHOAUOcATwbmVLWdGoH//PB8mnKqScAhsD0kYP3j/Yt5LPQe2KvcXmGvRHcDnpxfL2zOYJ1mFwrryWTz0advv1Ut4CJgf5uhDuDj5eUcAUoahrdY/56ebRWeraTjMt/00Sh3UDtjgHtQNHwcRGOC98BJEAEymycmYcWwOprTgcB6VZ5JK5TAJ+fXGLBm3FDAmn6oPPjR4rKCAoJCal2eAiQp2x0vxTPB3ALO2CRkwmDy5WohzBDwSEFKRwPbknEggCPB/imwrycgxX2NzoMCHhPkDwqYMr9tRcP5qNrMZHkVnOjRMWwLCcr8ohBVb1OMjxLwGCvjTikrsBOiA6fNyCrm8V1rP93iVPpwaE+gO0SsWmPiXB+jikdf6SizrT5qKasx5j8ABbHpFTx+vFXp9EnYQmLx02h1QTTrl6eDqxLnGjporxl3NL3agEvXdT0WmEost648sQOYAeJS9Q7bfUVoMGnjo4AZdUMQku50McDcMWcBPvr0SzbTAFDfvJqwLzgxwATnCgnp4wDl6Aa+Ax283gghmj+vj7feE2KBBRMW3FzOpLOADl0Isb5587h/U4gGvkt5v60Z1VLG8BhYjbzRwyQZemwAd6cCR5/XFWLYZRIMpX39AR0tjaGGiGzLVyhse5C9RKC6ai42ppWPKiBagOvaYk8lO7DajerabOZP46Lby5wKjw1HCRx7p9sVMOWGzb/vA1hwiWc6jm3MvQDTogQkiqIhJV0nBQBTU+3okKCFDy9WwferkHjtxib7t3xIUQtHxnIwtx4mpg26/HfwVNVDb4oI9RHmx5WGelRVlrtiw43zboCLaxv46AZeB3IlTkwouebTr1y2NjSpHz68WNFjHvupy3q8TFn3Hos2IAk4Ju5dCo8B3wP7VPr/FGaKiG+T+v+TQqIrOqMTL1VdWV1DdmcbO8KXBz6esmYWYKPwDL5b5FA1a0hwapHiom0r/cKaoqr+27/XcrS5UwSMbQAAAABJRU5ErkJggg==)](https://deepwiki.com/hualet/dde-shell-weather-plugin)

A taskbar weather plugin for Deepin DDE Shell, built with Qt 6 / C++ / QML. It provides current conditions, animated icons, hourly forecasts and automatic refresh.

![plugin showcase](./docs/res/showcase.png)

<p align="center">
  <img src="./package/icons/clear-day.svg" width="64" alt="Clear" />
  &nbsp;&nbsp;&nbsp;&nbsp;
  <img src="./package/icons/cloudy-2-day.svg" width="64" alt="Cloudy" />
  &nbsp;&nbsp;&nbsp;&nbsp;
  <img src="./package/icons/rainy-1.svg" width="64" alt="Light rain" />
  &nbsp;&nbsp;&nbsp;&nbsp;
  <img src="./package/icons/rainy-3.svg" width="64" alt="Heavy rain" />
  <br />
  <img src="./package/icons/thunderstorms.svg" width="64" alt="Thunderstorm" />
  &nbsp;&nbsp;&nbsp;&nbsp;
  <img src="./package/icons/snow-and-sleet-mix.svg" width="64" alt="Sleet" />
  &nbsp;&nbsp;&nbsp;&nbsp;
  <img src="./package/icons/snowy-2.svg" width="64" alt="Snow" />
  &nbsp;&nbsp;&nbsp;&nbsp;
  <img src="./package/icons/fog.svg" width="64" alt="Fog" />
</p>

## Features

- Always-visible current weather, temperature and conditions in the taskbar
- Animated weather icons that replay after each refresh
- Hourly forecast popup with short-term temperature trends
- Automatic location and manual city search
- Chinese locations use a built-in local database covering provinces, cities and districts, with Simplified and Traditional Chinese names
- Built-in world city database covering national capitals, first-level administrative seats, cities with a population of 100,000 or more, and cities with localized names, displayed in the current UI language
- Editable display name, manual city name and coordinates, and a fullscreen zoomable OpenStreetMap picker
- `MET Norway` as the primary weather source and `Open-Meteo` as the runtime fallback

## Quick Start

### Build

```bash
mkdir -p build && cd build
cmake .. -DCMAKE_INSTALL_PREFIX=/usr
cmake --build . -j$(nproc)
```

### Install

```bash
sudo cmake --install build
```

### Debian / Deepin Packaging

```bash
dpkg-buildpackage -us -uc -b
```

## Location Name Notes

- **City names are for reference only.** Names for places outside the People's Republic of China or smaller cities may have no translation in the current language; names may be inaccurate or fall back to the original or English name.
- After selecting a city in Location Settings, you can edit its **Display name** at any time. Editing only changes the displayed text and does not affect coordinates or weather lookup.
- For a custom location, enter a display name and latitude/longitude manually, or click the map to choose coordinates. The map opens fullscreen inside the settings dialog with zoom, pan, and Finish/Cancel actions in the bottom-right corner (network access is required for map tiles).
- World city data comes from [GeoNames](https://www.geonames.org/) ([CC BY 4.0](https://creativecommons.org/licenses/by/4.0/)).
- The map picker uses Esri ArcGIS Online CDN street tiles by default and automatically falls back to OpenStreetMap official tiles. Map data and attribution belong to their respective providers.
- A lightweight offline world basemap (Natural Earth 1:110m country borders with localized country names, public domain) is shown automatically when online tiles are unavailable or lack detail, together with a hint to cancel and enter latitude/longitude manually.
- The fullscreen map offers a **Map source** selector at the bottom: Esri Street Map, Esri Topo Map, OpenStreetMap, and **Custom tiles** (URL template and attribution). The choice is saved and restored next time.
- You can also set a self-hosted/domestic tile server as the default through `DS_WEATHER_TILE_URL` (`{z}/{x}/{y}` placeholders, optional `{s}`).
- Chinese administrative division data comes from AreaCity-JsSpider-StatsGov (MIT).

## Documentation

- [Development and technical notes](docs/development.md)
- [Weather provider candidates](docs/weather-provider-candidates.md)

## Technical Overview

- Backend: C++17, Qt 6 Network, Qt 6 DBus
- Frontend: QML, Qt Quick Controls 2, DTK 6
- Runtime: DDE Shell plugin
- Data sources: MET Norway, Open-Meteo; location data: AreaCity, GeoNames, OpenStreetMap

Project layout:

```text
.
├── src/       C++ backend and plugin entry point
├── package/   QML UI, icons and plugin metadata
├── debian/    Debian/Deepin packaging
└── docs/      Design, development and supplementary docs
```

## Requirements

- CMake >= 3.16
- Qt 6
- DTK 6
- DDE Shell development packages
- A C++17-capable compiler

See [Development and technical notes](docs/development.md) for full build dependencies, optional location backends, packaging dependencies and runtime notes.

## Contributing

Issues and pull requests are welcome.

## License

GPL-3.0-or-later

## Acknowledgements

- [MET Norway](https://api.met.no/)
- [Open-Meteo](https://open-meteo.com/)
- [DDE Shell](https://github.com/linuxdeepin/dde-shell)

---

# DDE Shell 天气插件（中文）

[![Build](https://github.com/hualet/dde-shell-weather-plugin/actions/workflows/build.yml/badge.svg)](https://github.com/hualet/dde-shell-weather-plugin/actions/workflows/build.yml)
[![Build Debian Package](https://github.com/hualet/dde-shell-weather-plugin/actions/workflows/deb.yml/badge.svg)](https://github.com/hualet/dde-shell-weather-plugin/actions/workflows/deb.yml) [![DeepWiki](https://img.shields.io/badge/DeepWiki-hualet%2Fdde--shell--weather--plugin-blue.svg?logo=data:image/png;base64,iVBORw0KGgoAAAANSUhEUgAAACwAAAAyCAYAAAAnWDnqAAAAAXNSR0IArs4c6QAAA05JREFUaEPtmUtyEzEQhtWTQyQLHNak2AB7ZnyXZMEjXMGeK/AIi+QuHrMnbChYY7MIh8g01fJoopFb0uhhEqqcbWTp06/uv1saEDv4O3n3dV60RfP947Mm9/SQc0ICFQgzfc4CYZoTPAswgSJCCUJUnAAoRHOAUOcATwbmVLWdGoH//PB8mnKqScAhsD0kYP3j/Yt5LPQe2KvcXmGvRHcDnpxfL2zOYJ1mFwrryWTz0advv1Ut4CJgf5uhDuDj5eUcAUoahrdY/56ebRWeraTjMt/00Sh3UDtjgHtQNHwcRGOC98BJEAEymycmYcWwOprTgcB6VZ5JK5TAJ+fXGLBm3FDAmn6oPPjR4rKCAoJCal2eAiQp2x0vxTPB3ALO2CRkwmDy5WohzBDwSEFKRwPbknEggCPB/imwrycgxX2NzoMCHhPkDwqYMr9tRcP5qNrMZHkVnOjRMWwLCcr8ohBVb1OMjxLwGCvjTikrsBOiA6fNyCrm8V1rP93iVPpwaE+gO0SsWmPiXB+jikdf6SizrT5qKasx5j8ABbHpFTx+vFXp9EnYQmLx02h1QTTrl6eDqxLnGjporxl3NL3agEvXdT0WmEost648sQOYAeJS9Q7bfUVoMGnjo4AZdUMQku50McDcMWcBPvr0SzbTAFDfvJqwLzgxwATnCgnp4wDl6Aa+Ax283gghmj+vj7feE2KBBRMW3FzOpLOADl0Isb5587h/U4gGvkt5v60Z1VLG8BhYjbzRwyQZemwAd6cCR5/XFWLYZRIMpX39AR0tjaGGiGzLVyhse5C9RKC6ai42ppWPKiBagOvaYk8lO7DajerabOZP46Lby5wKjw1HCRx7p9sVMOWGzb/vA1hwiWc6jm3MvQDTogQkiqIhJV0nBQBTU+3okKCFDy9WwferkHjtxib7t3xIUQtHxnIwtx4mpg26/HfwVNVDb4oI9RHmx5WGelRVlrtiw43zboCLaxv46AZeB3IlTkwouebTr1y2NjSpHz68WNFjHvupy3q8TFn3Hos2IAk4Ju5dCo8B3wP7VPr/FGaKiG+T+v+TQqIrOqMTL1VdWV1DdmcbO8KXBz6esmYWYKPwDL5b5FA1a0hwapHiom0r/cKaoqr+27/XcrS5UwSMbQAAAABJRU5ErkJggg==)](https://deepwiki.com/hualet/dde-shell-weather-plugin)

Deepin DDE Shell 的任务栏天气插件，使用 Qt 6 / C++ / QML 构建，提供当前天气、动态图标、小时级预报和自动刷新能力。

![plugin showcase](./docs/res/showcase.png)

<p align="center">
  <img src="./package/icons/clear-day.svg" width="64" alt="晴天" />
  &nbsp;&nbsp;&nbsp;&nbsp;
  <img src="./package/icons/cloudy-2-day.svg" width="64" alt="多云" />
  &nbsp;&nbsp;&nbsp;&nbsp;
  <img src="./package/icons/rainy-1.svg" width="64" alt="小雨" />
  &nbsp;&nbsp;&nbsp;&nbsp;
  <img src="./package/icons/rainy-3.svg" width="64" alt="大雨" />
  <br />
  <img src="./package/icons/thunderstorms.svg" width="64" alt="雷暴" />
  &nbsp;&nbsp;&nbsp;&nbsp;
  <img src="./package/icons/snow-and-sleet-mix.svg" width="64" alt="雨雪" />
  &nbsp;&nbsp;&nbsp;&nbsp;
  <img src="./package/icons/snowy-2.svg" width="64" alt="降雪" />
  &nbsp;&nbsp;&nbsp;&nbsp;
  <img src="./package/icons/fog.svg" width="64" alt="雾" />
</p>

## 功能

- 任务栏常驻显示当前天气、温度和天气描述
- 支持动态图标，刷新后重播天气图标动画
- 支持小时级天气弹窗，查看短时温度趋势与预报
- 支持自动定位与手动地点搜索
- 中国地区手动搜索优先使用本地城市数据库，覆盖省/市/区县，支持简体/繁体中文
- 内置世界城市库，覆盖各国首都/一级行政中心、人口 10 万以上城市以及已有译名城市，按当前界面语言显示
- 显示名称可随时手动修改；支持手动填写城市名称、经纬度，并可在全屏可缩放的 OpenStreetMap 地图上选点
- 使用 `MET Norway` 作为主天气源，`Open-Meteo` 作为运行时兜底

## 快速开始

### 构建

```bash
mkdir -p build && cd build
cmake .. -DCMAKE_INSTALL_PREFIX=/usr
cmake --build . -j$(nproc)
```

### 安装

```bash
sudo cmake --install build
```

### Debian/Deepin 打包

```bash
dpkg-buildpackage -us -uc -b
```

## 地点名称说明

- **城市名称仅供参考**。除中华人民共和国全境外或较小城市可能暂无当前语言译名，名称可能不准确或回退为原文/英文名称。
- 在位置设置中选中城市后，可随时修改“显示名称”；修改只影响显示文字，不影响经纬度和天气查询。
- 指定城市时可手动填写显示名称和经纬度，也可以通过 OpenStreetMap 地图点击选择经纬度；地图在设置界面内全屏打开，支持放大/缩小、拖动平移，右下角可完成退出或取消（地图瓦片需要网络连接）。
- 世界城市库数据来自 [GeoNames](https://www.geonames.org/)（[CC BY 4.0](https://creativecommons.org/licenses/by/4.0/)）。
- 地图选点默认使用 Esri ArcGIS Online CDN 道路瓦片，失败时自动回退到 OpenStreetMap 官方瓦片；相关地图数据和署名归各自提供方所有。
- 内置轻量离线世界底图（Natural Earth 1:110m 国家边界与中/英文国名，public domain）：在线瓦片不可用或放大后缺少细节时自动显示，并提示用户可取消后手动填写经纬度。
- 全屏地图底部提供“地图源”选择：Esri 街道地图、Esri 地形地图、OpenStreetMap，以及“自定义瓦片”（填写 URL 模板与署名）；选择会保存并在下次打开时沿用。
- 也可以通过环境变量 `DS_WEATHER_TILE_URL` 配置自建/国内瓦片服务地址（支持 `{z}/{x}/{y}` 占位符，可选 `{s}`）作为默认源。
- 中国行政区划数据来自 AreaCity-JsSpider-StatsGov（MIT）。

## 文档

- [开发与技术说明](docs/development.md)
- [天气源选型说明](docs/weather-provider-candidates.md)

## 技术概览

- 后端：C++17、Qt 6 Network、Qt 6 DBus
- 前端：QML、Qt Quick Controls 2、DTK 6
- 运行模式：DDE Shell 插件
- 数据源：MET Norway、Open-Meteo；地点数据：AreaCity、GeoNames、OpenStreetMap

项目主要目录：

```text
.
├── src/       C++ 后端与插件入口
├── package/   QML 界面、图标与插件元数据
├── debian/    Debian/Deepin 打包配置
└── docs/      设计、开发与补充文档
```

## 适用环境

- CMake >= 3.16
- Qt 6
- DTK 6
- DDE Shell 开发包
- 支持 C++17 的编译器

更完整的构建依赖、可选定位后端、打包依赖和运行时说明，见 [开发与技术说明](docs/development.md)。

## 贡献

欢迎提交 Issue 和 Pull Request。

## 许可证

GPL-3.0-or-later

## 致谢

- [MET Norway](https://api.met.no/)
- [Open-Meteo](https://open-meteo.com/)
- [DDE Shell](https://github.com/linuxdeepin/dde-shell)

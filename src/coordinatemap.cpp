// SPDX-FileCopyrightText: 2024 UnionTech Software Technology Co., Ltd.
// SPDX-License-Identifier: GPL-3.0-or-later

#include "coordinatemap.h"

#include <QDateTime>
#include <QImage>
#include <QLocale>
#include <QFontMetrics>
#include <QMouseEvent>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPainter>
#include <QPaintEvent>
#include <QResizeEvent>
#include <QSettings>
#include <QSet>
#include <QShowEvent>
#include <QUrl>
#include <QWheelEvent>
#include <QtMath>

#include <algorithm>
#include <cmath>
#include <limits>

namespace
{
constexpr int kTileSize = 256;
constexpr int kMinZoom = 1;
constexpr int kMaxZoom = 19;
constexpr int kInitialZoom = 2;
constexpr int kInitialLatitude = 20.0;
constexpr int kInitialLongitude = 0;
constexpr int kMaxCachedTiles = 256;
constexpr double kMaxMercatorLatitude = 85.05112878;
constexpr double kDragThresholdPx = 3.0;

bool
isPlaceholderTile (const QPixmap &pixmap)
{
  if (pixmap.isNull ())
    {
      return true;
    }
  const QImage image = pixmap.toImage ().convertToFormat (QImage::Format_RGB32);
  if (image.isNull ())
    {
      return true;
    }
  const int stepX = std::max (1, image.width () / 32);
  const int stepY = std::max (1, image.height () / 32);
  int total = 0;
  int placeholder = 0;
  for (int y = stepY / 2; y < image.height (); y += stepY)
    {
      for (int x = stepX / 2; x < image.width (); x += stepX)
        {
          const QRgb pixel = image.pixel (x, y);
          const int red = qRed (pixel);
          const int green = qGreen (pixel);
          const int blue = qBlue (pixel);
          if (std::abs (red - 204) <= 4 && std::abs (green - 204) <= 4
              && std::abs (blue - 204) <= 4)
            {
              ++placeholder;
            }
          ++total;
        }
    }
  return total > 0 && placeholder * 100 >= total * 85;
}
} // namespace

CoordinateMapWidget::CoordinateMapWidget (QWidget *parent)
    : QWidget (parent),
      m_networkManager (new QNetworkAccessManager (this)),
      m_hasCoordinates (false), m_latitude (0), m_longitude (0),
      m_centerLatitude (kInitialLatitude),
      m_centerLongitude (kInitialLongitude), m_zoom (kInitialZoom),
      m_generation (0), m_dragging (false), m_dragMoved (false),
      m_pressPosition (0, 0), m_pressCenterWorld (0, 0)
{
  loadTileSources ();
  loadOfflineMap ();
  setMinimumHeight (260);
  setSizePolicy (QSizePolicy::Expanding, QSizePolicy::Expanding);
  setCursor (Qt::CrossCursor);
  setFocusPolicy (Qt::StrongFocus);
}

void
CoordinateMapWidget::loadTileSources ()
{
  QSettings settings (QStringLiteral ("deepin"),
                      QStringLiteral ("dde-shell-weather-plugin"));
  const QString savedProvider
      = settings.value (QStringLiteral ("mapTileProvider")).toString ().trimmed ();
  const QString savedCustomUrl
      = settings.value (QStringLiteral ("mapCustomTileUrl")).toString ().trimmed ();
  const QString savedCustomAttribution
      = settings.value (QStringLiteral ("mapCustomTileAttribution"))
            .toString ()
            .trimmed ();
  const QString envUrl = qEnvironmentVariable ("DS_WEATHER_TILE_URL").trimmed ();
  const QString envAttribution
      = qEnvironmentVariable ("DS_WEATHER_TILE_ATTRIBUTION").trimmed ();

  if (savedProvider.isEmpty ())
    {
      if (!envUrl.isEmpty ())
        {
          m_provider = QStringLiteral ("custom");
          m_customUrl = envUrl;
          m_customAttribution = envAttribution;
        }
      else
        {
          m_provider = QStringLiteral ("esri-street");
          m_customUrl.clear ();
          m_customAttribution.clear ();
        }
    }
  else
    {
      m_provider = savedProvider;
      m_customUrl = savedCustomUrl;
      m_customAttribution = savedCustomAttribution;
      if (m_customUrl.isEmpty () && !envUrl.isEmpty ())
        {
          m_customUrl = envUrl;
          if (m_customAttribution.isEmpty ())
            {
              m_customAttribution = envAttribution;
            }
        }
    }
  if (m_provider == QLatin1String ("custom") && m_customUrl.isEmpty ())
    {
      m_provider = QStringLiteral ("esri-street");
    }
  rebuildTileSources ();
}

void
CoordinateMapWidget::rebuildTileSources ()
{
  m_sources.clear ();
  const QString osmUrl
      = QStringLiteral ("https://tile.openstreetmap.org/{z}/{x}/{y}.png");
  const QString osmAttribution
      = QStringLiteral ("\u00a9 OpenStreetMap contributors");
  const auto addOsmFallback = [this, &osmUrl, &osmAttribution] () {
    m_sources.append (TileSource{ osmUrl, osmAttribution });
  };

  if (m_provider == QLatin1String ("custom"))
    {
      QString attribution = m_customAttribution.trimmed ();
      if (attribution.isEmpty ())
        {
          attribution = osmAttribution;
        }
      if (!m_customUrl.trimmed ().isEmpty ())
        {
          m_sources.append (TileSource{ m_customUrl.trimmed (), attribution });
        }
      addOsmFallback ();
    }
  else if (m_provider == QLatin1String ("osm"))
    {
      addOsmFallback ();
    }
  else if (m_provider == QLatin1String ("esri-topo"))
    {
      m_sources.append (TileSource{
          QStringLiteral ("https://server.arcgisonline.com/ArcGIS/rest/"
                          "services/World_Topo_Map/MapServer/tile/"
                          "{z}/{y}/{x}"),
          QStringLiteral ("\u00a9 Esri, HERE, Garmin, FAO, NOAA, USGS, "
                          "\u00a9 OpenStreetMap contributors") });
      addOsmFallback ();
    }
  else
    {
      m_provider = QStringLiteral ("esri-street");
      m_sources.append (TileSource{
          QStringLiteral ("https://server.arcgisonline.com/ArcGIS/rest/"
                          "services/World_Street_Map/MapServer/tile/"
                          "{z}/{y}/{x}"),
          QStringLiteral ("\u00a9 Esri, HERE, Garmin, "
                          "\u00a9 OpenStreetMap contributors") });
      addOsmFallback ();
    }
}

QString
CoordinateMapWidget::tileProvider () const
{
  return m_provider;
}

QString
CoordinateMapWidget::customTileUrl () const
{
  return m_customUrl;
}

QString
CoordinateMapWidget::customTileAttribution () const
{
  return m_customAttribution;
}

void
CoordinateMapWidget::clearTileCache ()
{
  ++m_generation;
  m_tileCache.clear ();
  m_usedSources.clear ();
  update ();
}

void
CoordinateMapWidget::setTileProvider (const QString &provider,
                                      const QString &customUrl,
                                      const QString &customAttribution)
{
  const QString normalizedProvider
      = provider.trimmed ().isEmpty () ? QStringLiteral ("esri-street")
                                       : provider.trimmed ();
  m_provider = normalizedProvider;
  if (normalizedProvider == QLatin1String ("custom"))
    {
      m_customUrl = customUrl.trimmed ();
      m_customAttribution = customAttribution.trimmed ();
      if (m_customUrl.isEmpty ())
        {
          m_provider = QStringLiteral ("esri-street");
        }
    }
  clearTileCache ();
  rebuildTileSources ();
  QSettings settings (QStringLiteral ("deepin"),
                      QStringLiteral ("dde-shell-weather-plugin"));
  settings.setValue (QStringLiteral ("mapTileProvider"), m_provider);
  settings.setValue (QStringLiteral ("mapCustomTileUrl"), m_customUrl);
  settings.setValue (QStringLiteral ("mapCustomTileAttribution"),
                     m_customAttribution);
  settings.sync ();
  requestVisibleTiles ();
  update ();
}

void
CoordinateMapWidget::loadOfflineMap ()
{
  QString suffix = QStringLiteral ("en");
  const QStringList uiLanguages = QLocale::system ().uiLanguages ();
  const QString firstLanguage
      = uiLanguages.isEmpty () ? QString () : uiLanguages.constFirst ();
  if (firstLanguage.startsWith (QLatin1String ("zh"),
                                Qt::CaseInsensitive))
    {
      if (firstLanguage.contains (QLatin1String ("TW"),
                                  Qt::CaseInsensitive)
          || firstLanguage.contains (QLatin1String ("HK"),
                                     Qt::CaseInsensitive)
          || firstLanguage.contains (QLatin1String ("MO"),
                                     Qt::CaseInsensitive)
          || firstLanguage.contains (QLatin1String ("Hant"),
                                     Qt::CaseInsensitive))
        {
          suffix = QStringLiteral ("zh_hant");
        }
      else
        {
          suffix = QStringLiteral ("zh_hans");
        }
    }
  m_offlineMap
      = QPixmap (QStringLiteral (
          ":/org/deepin/ds/weather/worldmap_offline_%1.png")
                     .arg (suffix));
  if (m_offlineMap.isNull ())
    {
      m_offlineMap = QPixmap (QStringLiteral (
          ":/org/deepin/ds/weather/worldmap_offline_en.png"));
    }
}

QString
CoordinateMapWidget::attributionText () const
{
  QString text;
  for (int i = 0; i < m_sources.size (); ++i)
    {
      if (!m_usedSources.contains (i))
        {
          continue;
        }
      if (!text.isEmpty ())
        {
          text += QStringLiteral ("   ");
        }
      text += m_sources.at (i).attribution;
    }
  if (text.isEmpty () && !m_sources.isEmpty ())
    {
      text = m_sources.first ().attribution;
    }
  return text;
}

CoordinateMapWidget::~CoordinateMapWidget () = default;

void
CoordinateMapWidget::setCoordinates (double latitude, double longitude)
{
  if (!std::isfinite (latitude) || !std::isfinite (longitude))
    {
      clearCoordinates ();
      return;
    }
  m_hasCoordinates = true;
  m_latitude = clampedLatitude (latitude);
  m_longitude = normalizedLongitude (longitude);
  update ();
}

void
CoordinateMapWidget::clearCoordinates ()
{
  m_hasCoordinates = false;
  update ();
}

bool
CoordinateMapWidget::hasCoordinates () const
{
  return m_hasCoordinates;
}

double
CoordinateMapWidget::latitude () const
{
  return m_latitude;
}

double
CoordinateMapWidget::longitude () const
{
  return m_longitude;
}

double
CoordinateMapWidget::zoom () const
{
  return static_cast<double> (m_zoom);
}

double
CoordinateMapWidget::clampedLatitude (double latitude)
{
  return std::clamp (latitude, -kMaxMercatorLatitude, kMaxMercatorLatitude);
}

double
CoordinateMapWidget::normalizedLongitude (double longitude)
{
  double normalized = std::fmod (longitude + 180.0, 360.0);
  if (normalized < 0.0)
    {
      normalized += 360.0;
    }
  return normalized - 180.0;
}

QPointF
CoordinateMapWidget::coordinateToWorld (double latitude, double longitude,
                                        int zoom)
{
  const double worldSize = static_cast<double> (kTileSize)
                           * static_cast<double> (quint64 (1) << zoom);
  const double clamped = clampedLatitude (latitude);
  const double x = (longitude + 180.0) / 360.0 * worldSize;
  const double latitudeRadians = qDegreesToRadians (clamped);
  const double mercator
      = std::log (std::tan (latitudeRadians)
                  + 1.0 / std::cos (latitudeRadians));
  const double y = (1.0 - mercator / M_PI) / 2.0 * worldSize;
  return QPointF (x, y);
}

QPointF
CoordinateMapWidget::worldToCoordinate (const QPointF &worldPosition, int zoom)
{
  const double worldSize = static_cast<double> (kTileSize)
                           * static_cast<double> (quint64 (1) << zoom);
  if (worldSize <= 0.0)
    {
      return QPointF (0, 0);
    }
  const double longitude
      = normalizedLongitude (worldPosition.x () / worldSize * 360.0 - 180.0);
  const double n = M_PI
                   * (1.0 - 2.0 * worldPosition.y () / worldSize);
  const double latitude
      = qRadiansToDegrees (std::atan (std::sinh (n)));
  return QPointF (longitude, clampedLatitude (latitude));
}

void
CoordinateMapWidget::centerOn (double latitude, double longitude, double zoom)
{
  m_centerLatitude = clampedLatitude (latitude);
  m_centerLongitude = normalizedLongitude (longitude);
  m_zoom = std::clamp (qRound (zoom), kMinZoom, kMaxZoom);
  clampView ();
  requestVisibleTiles ();
  update ();
}

void
CoordinateMapWidget::zoomIn ()
{
  zoomBy (1, mapArea ().center ());
}

void
CoordinateMapWidget::zoomOut ()
{
  zoomBy (-1, mapArea ().center ());
}

void
CoordinateMapWidget::resetView ()
{
  m_centerLatitude = kInitialLatitude;
  m_centerLongitude = kInitialLongitude;
  m_zoom = kInitialZoom;
  clampView ();
  requestVisibleTiles ();
  update ();
}

QRectF
CoordinateMapWidget::mapArea () const
{
  return QRectF (rect ()).adjusted (4, 4, -4, -4);
}

void
CoordinateMapWidget::clampView ()
{
  m_centerLatitude = clampedLatitude (m_centerLatitude);
  m_centerLongitude = normalizedLongitude (m_centerLongitude);
}

void
CoordinateMapWidget::zoomBy (int levelDelta, const QPointF &anchor)
{
  if (levelDelta == 0)
    {
      return;
    }
  const int newZoom = std::clamp (m_zoom + levelDelta, kMinZoom, kMaxZoom);
  if (newZoom == m_zoom)
    {
      return;
    }
  const QRectF area = mapArea ();
  if (area.isEmpty ())
    {
      m_zoom = newZoom;
      return;
    }
  const QPointF centerWorld
      = coordinateToWorld (m_centerLatitude, m_centerLongitude, m_zoom);
  const QPointF anchorOffset = anchor - area.center ();
  const QPointF anchoredWorld = centerWorld + anchorOffset;
  const QPointF anchoredCoordinate
      = worldToCoordinate (anchoredWorld, m_zoom);
  const QPointF newAnchorWorld
      = coordinateToWorld (anchoredCoordinate.y (), anchoredCoordinate.x (),
                           newZoom);
  const QPointF newCenterWorld = newAnchorWorld - anchorOffset;
  const QPointF newCenterCoordinate
      = worldToCoordinate (newCenterWorld, newZoom);
  m_centerLongitude = newCenterCoordinate.x ();
  m_centerLatitude = newCenterCoordinate.y ();
  m_zoom = newZoom;
  clampView ();
  requestVisibleTiles ();
  update ();
}

void
CoordinateMapWidget::requestTile (int zoom, int x, int y)
{
  const QString key = QStringLiteral ("%1/%2/%3").arg (zoom).arg (x).arg (y);
  TileEntry &entry = m_tileCache[key];
  entry.lastUsed = QDateTime::currentMSecsSinceEpoch ();
  if (entry.loading || !entry.pixmap.isNull () || entry.failed)
    {
      return;
    }
  entry.zoom = zoom;
  entry.x = x;
  entry.y = y;
  if (entry.sourceIndex < 0 || entry.sourceIndex >= m_sources.size ())
    {
      entry.failed = true;
      return;
    }
  startTileRequest (key);
}

void
CoordinateMapWidget::startTileRequest (const QString &key)
{
  auto entryIt = m_tileCache.find (key);
  if (entryIt == m_tileCache.end ())
    {
      return;
    }
  TileEntry &entry = *entryIt;
  if (entry.sourceIndex >= m_sources.size ())
    {
      entry.loading = false;
      entry.failed = true;
      update ();
      return;
    }
  entry.loading = true;
  const int sourceIndex = entry.sourceIndex;
  QString urlText = m_sources.at (sourceIndex).urlTemplate;
  urlText.replace (QStringLiteral ("{z}"), QString::number (entry.zoom));
  urlText.replace (QStringLiteral ("{x}"), QString::number (entry.x));
  urlText.replace (QStringLiteral ("{y}"), QString::number (entry.y));
  urlText.replace (QStringLiteral ("{s}"),
                   QString (QChar (QLatin1Char ('a' + (entry.x + entry.y) % 4))));
  const QUrl url (urlText);
  if (!url.isValid ())
    {
      entry.loading = false;
      entry.sourceIndex += 1;
      if (entry.sourceIndex < m_sources.size ())
        {
          startTileRequest (key);
        }
      else
        {
          entry.failed = true;
          update ();
        }
      return;
    }

  QNetworkRequest request (url);
  request.setTransferTimeout (10000);
  request.setRawHeader (
      "User-Agent",
      "dde-shell-weather-plugin/1.6.4 "
      "(https://github.com/hualet/dde-shell-weather-plugin)");
  request.setRawHeader ("Accept", "image/png,image/jpeg,image/*;q=0.8");
  const quint64 generation = m_generation;
  QNetworkReply *reply = m_networkManager->get (request);
  connect (reply, &QNetworkReply::finished, this,
           [this, reply, key, generation] () {
    if (generation != m_generation)
      {
        reply->deleteLater ();
        return;
      }
    const QVariant httpStatus
        = reply->attribute (QNetworkRequest::HttpStatusCodeAttribute);
    const QByteArray data = reply->readAll ();
    const bool networkOk = reply->error () == QNetworkReply::NoError;
    reply->deleteLater ();

    auto entryIt = m_tileCache.find (key);
    if (entryIt == m_tileCache.end ())
      {
        return;
      }
    entryIt->loading = false;
    entryIt->lastUsed = QDateTime::currentMSecsSinceEpoch ();
    const bool httpOk = !httpStatus.isValid () || httpStatus.toInt () == 200;
    if (networkOk && httpOk && !data.isEmpty ())
      {
        QPixmap pixmap;
        if (pixmap.loadFromData (data) && !pixmap.isNull ()
            && !isPlaceholderTile (pixmap))
          {
            entryIt->pixmap = pixmap;
            entryIt->failed = false;
            m_usedSources.insert (entryIt->sourceIndex);
            update ();
            return;
          }
      }
    const int nextIndex = entryIt->sourceIndex + 1;
    if (nextIndex < m_sources.size ())
      {
        entryIt->sourceIndex = nextIndex;
        entryIt->failed = false;
        startTileRequest (key);
        return;
      }
    entryIt->failed = true;
    update ();
  });
}

void
CoordinateMapWidget::pruneCache ()
{
  if (m_tileCache.size () <= kMaxCachedTiles)
    {
      return;
    }
  while (m_tileCache.size () > kMaxCachedTiles)
    {
      QString oldestKey;
      qint64 oldestTime = std::numeric_limits<qint64>::max ();
      for (auto it = m_tileCache.constBegin (); it != m_tileCache.constEnd ();
           ++it)
        {
          if (it.value ().loading)
            {
              continue;
            }
          if (it.value ().lastUsed < oldestTime)
            {
              oldestTime = it.value ().lastUsed;
              oldestKey = it.key ();
            }
        }
      if (oldestKey.isEmpty ())
        {
          break;
        }
      m_tileCache.remove (oldestKey);
    }
}

void
CoordinateMapWidget::requestVisibleTiles ()
{
  const QRectF area = mapArea ();
  if (area.isEmpty () || !isVisible ())
    {
      return;
    }
  const QPointF centerWorld
      = coordinateToWorld (m_centerLatitude, m_centerLongitude, m_zoom);
  const double left = centerWorld.x () - area.width () / 2.0;
  const double right = centerWorld.x () + area.width () / 2.0;
  const double top = centerWorld.y () - area.height () / 2.0;
  const double bottom = centerWorld.y () + area.height () / 2.0;
  const int minTileX = static_cast<int> (std::floor (left / kTileSize));
  const int maxTileX = static_cast<int> (std::floor (right / kTileSize));
  const int minTileY = static_cast<int> (std::floor (top / kTileSize));
  const int maxTileY = static_cast<int> (std::floor (bottom / kTileSize));
  const int tileCount = 1 << m_zoom;
  const int minY = std::clamp (minTileY, 0, tileCount - 1);
  const int maxY = std::clamp (maxTileY, 0, tileCount - 1);
  for (int y = minY; y <= maxY; ++y)
    {
      for (int x = minTileX; x <= maxTileX; ++x)
        {
          int wrappedX = x % tileCount;
          if (wrappedX < 0)
            {
              wrappedX += tileCount;
            }
          requestTile (m_zoom, wrappedX, y);
        }
    }
  pruneCache ();
}

void
CoordinateMapWidget::paintEvent (QPaintEvent *event)
{
  Q_UNUSED (event);
  QPainter painter (this);
  painter.setRenderHint (QPainter::SmoothPixmapTransform, true);

  const QRectF area = mapArea ();
  if (area.isEmpty ())
    {
      return;
    }

  painter.fillRect (area, QColor (0xdc, 0xe7, 0xef));

  const QPointF centerWorld
      = coordinateToWorld (m_centerLatitude, m_centerLongitude, m_zoom);

  const double left = centerWorld.x () - area.width () / 2.0;
  const double top = centerWorld.y () - area.height () / 2.0;
  const double right = centerWorld.x () + area.width () / 2.0;
  const double bottom = centerWorld.y () + area.height () / 2.0;
  const int minTileX = static_cast<int> (std::floor (left / kTileSize));
  const int maxTileX = static_cast<int> (std::floor (right / kTileSize));
  const int minTileY = static_cast<int> (std::floor (top / kTileSize));
  const int maxTileY = static_cast<int> (std::floor (bottom / kTileSize));
  const int tileCount = 1 << m_zoom;
  const int minY = std::clamp (minTileY, 0, tileCount - 1);
  const int maxY = std::clamp (maxTileY, 0, tileCount - 1);

  int visibleTileCount = 0;
  bool anyTileLoaded = false;
  bool anyTileLoading = false;
  bool allTilesFailed = true;
  for (int y = minY; y <= maxY; ++y)
    {
      for (int x = minTileX; x <= maxTileX; ++x)
        {
          int wrappedX = x % tileCount;
          if (wrappedX < 0)
            {
              wrappedX += tileCount;
            }
          const QString key
              = QStringLiteral ("%1/%2/%3").arg (m_zoom).arg (wrappedX).arg (y);
          const auto it = m_tileCache.constFind (key);
          if (it == m_tileCache.constEnd ())
            {
              allTilesFailed = false;
              continue;
            }
          ++visibleTileCount;
          if (!it->pixmap.isNull ())
            {
              anyTileLoaded = true;
              allTilesFailed = false;
            }
          if (it->loading)
            {
              anyTileLoading = true;
            }
          if (!it->failed)
            {
              allTilesFailed = false;
            }
        }
    }
  const bool showOfflineFallback = !anyTileLoaded && !anyTileLoading
                                   && allTilesFailed
                                   && visibleTileCount > 0
                                   && !m_offlineMap.isNull ();

  if (showOfflineFallback)
    {
      const double worldSize = static_cast<double> (kTileSize)
                               * static_cast<double> (quint64 (1) << m_zoom);
      if (worldSize > 0.0)
        {
          const QRectF sourceRect (
              (centerWorld.x () - area.width () / 2.0) / worldSize
                  * m_offlineMap.width (),
              (centerWorld.y () - area.height () / 2.0) / worldSize
                  * m_offlineMap.height (),
              area.width () / worldSize * m_offlineMap.width (),
              area.height () / worldSize * m_offlineMap.height ());
          if (sourceRect.width () >= 0.05 && sourceRect.height () >= 0.05)
            {
              painter.save ();
              painter.setClipRect (area);
              painter.drawPixmap (area, m_offlineMap, sourceRect);
              painter.restore ();
            }
        }
    }

  if (!anyTileLoaded && anyTileLoading)
    {
      painter.setPen (palette ().color (QPalette::WindowText));
      painter.drawText (area, Qt::AlignCenter, tr ("Loading map..."));
    }

  painter.save ();
  painter.setClipRect (area);
  for (int y = minY; y <= maxY; ++y)
    {
      for (int x = minTileX; x <= maxTileX; ++x)
        {
          int wrappedX = x % tileCount;
          if (wrappedX < 0)
            {
              wrappedX += tileCount;
            }
          const QString key
              = QStringLiteral ("%1/%2/%3").arg (m_zoom).arg (wrappedX).arg (y);
          const auto it = m_tileCache.constFind (key);
          if (it == m_tileCache.constEnd () || it->pixmap.isNull ())
            {
              continue;
            }
          const double screenX = area.center ().x ()
                                 + x * kTileSize - centerWorld.x ();
          const double screenY = area.center ().y ()
                                 + y * kTileSize - centerWorld.y ();
          painter.drawPixmap (QPointF (screenX, screenY), it->pixmap);
        }
    }

  if (m_hasCoordinates)
    {
      const QPointF markerWorld
          = coordinateToWorld (m_latitude, m_longitude, m_zoom);
      const QPointF marker
          = area.center () + (markerWorld - centerWorld);
      if (area.contains (marker))
        {
          const QColor accent (0xd6, 0x35, 0x2b);
          painter.setPen (QPen (accent, 1.5, Qt::DashLine));
          painter.drawLine (QPointF (marker.x (), area.top ()),
                            QPointF (marker.x (), area.bottom ()));
          painter.drawLine (QPointF (area.left (), marker.y ()),
                            QPointF (area.right (), marker.y ()));
          painter.setPen (QPen (Qt::white, 2));
          painter.setBrush (accent);
          painter.drawEllipse (marker, 6, 6);
        }
    }
  painter.restore ();

  painter.setPen (QPen (palette ().color (QPalette::Mid), 1));
  painter.setBrush (Qt::NoBrush);
  painter.drawRoundedRect (area, 8, 8);

  // Attribution required by the active tile source(s).
  const QString attribution
      = showOfflineFallback ? QStringLiteral ("Natural Earth")
                            : attributionText ();
  QFont attributionFont = painter.font ();
  attributionFont.setPointSizeF (std::max (8.0, attributionFont.pointSizeF () * 0.85));
  painter.setFont (attributionFont);
  const QFontMetrics metrics (painter.font ());
  const QRect textBounds = metrics.boundingRect (attribution);
  const QRectF backgroundRect (
      area.right () - textBounds.width () - 12,
      area.bottom () - textBounds.height () - 8,
      textBounds.width () + 8, textBounds.height () + 2);
  painter.setPen (Qt::NoPen);
  painter.setBrush (QColor (255, 255, 255, 190));
  painter.drawRoundedRect (backgroundRect, 3, 3);
  painter.setPen (QColor (30, 30, 30));
  painter.drawText (backgroundRect, Qt::AlignCenter, attribution);
}

void
CoordinateMapWidget::selectAt (const QPointF &position)
{
  const QRectF area = mapArea ();
  if (!area.contains (position))
    {
      return;
    }
  const QPointF centerWorld
      = coordinateToWorld (m_centerLatitude, m_centerLongitude, m_zoom);
  const QPointF selectedWorld
      = centerWorld + (position - area.center ());
  const QPointF coordinate = worldToCoordinate (selectedWorld, m_zoom);
  const double longitude = coordinate.x ();
  const double latitude = coordinate.y ();
  setCoordinates (latitude, longitude);
  Q_EMIT coordinatePicked (latitude, longitude);
}

void
CoordinateMapWidget::mousePressEvent (QMouseEvent *event)
{
  if (event->button () == Qt::LeftButton)
    {
      m_dragging = true;
      m_dragMoved = false;
      m_pressPosition = event->position ();
      m_pressCenterWorld
          = coordinateToWorld (m_centerLatitude, m_centerLongitude, m_zoom);
      event->accept ();
      return;
    }
  QWidget::mousePressEvent (event);
}

void
CoordinateMapWidget::mouseMoveEvent (QMouseEvent *event)
{
  if (m_dragging && (event->buttons () & Qt::LeftButton) != 0)
    {
      const QPointF delta = event->position () - m_pressPosition;
      if (!m_dragMoved
          && (std::abs (delta.x ()) > kDragThresholdPx
              || std::abs (delta.y ()) > kDragThresholdPx))
        {
          m_dragMoved = true;
          setCursor (Qt::ClosedHandCursor);
        }
      if (m_dragMoved)
        {
          const QPointF newCenterWorld = m_pressCenterWorld - delta;
          const QPointF newCenterCoordinate
              = worldToCoordinate (newCenterWorld, m_zoom);
          m_centerLongitude = newCenterCoordinate.x ();
          m_centerLatitude = newCenterCoordinate.y ();
          clampView ();
          requestVisibleTiles ();
          update ();
          event->accept ();
          return;
        }
    }
  QWidget::mouseMoveEvent (event);
}

void
CoordinateMapWidget::mouseReleaseEvent (QMouseEvent *event)
{
  if (event->button () == Qt::LeftButton && m_dragging)
    {
      const bool wasDrag = m_dragMoved;
      m_dragging = false;
      m_dragMoved = false;
      setCursor (Qt::CrossCursor);
      if (!wasDrag)
        {
          selectAt (event->position ());
        }
      event->accept ();
      return;
    }
  QWidget::mouseReleaseEvent (event);
}

void
CoordinateMapWidget::wheelEvent (QWheelEvent *event)
{
  const int deltaY = event->angleDelta ().y ();
  if (deltaY == 0)
    {
      event->ignore ();
      return;
    }
  zoomBy (deltaY > 0 ? 1 : -1, event->position ());
  event->accept ();
}

void
CoordinateMapWidget::resizeEvent (QResizeEvent *event)
{
  QWidget::resizeEvent (event);
  requestVisibleTiles ();
  update ();
}

void
CoordinateMapWidget::showEvent (QShowEvent *event)
{
  QWidget::showEvent (event);
  requestVisibleTiles ();
  update ();
}

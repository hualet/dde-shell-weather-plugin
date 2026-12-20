// SPDX-FileCopyrightText: 2024 UnionTech Software Technology Co., Ltd.
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QHash>
#include <QPixmap>
#include <QPointF>
#include <QSet>
#include <QVector>
#include <QWidget>

class QNetworkAccessManager;
class QNetworkReply;

class CoordinateMapWidget : public QWidget
{
  Q_OBJECT

public:
  explicit CoordinateMapWidget (QWidget *parent = nullptr);
  ~CoordinateMapWidget () override;

  void setCoordinates (double latitude, double longitude);
  void clearCoordinates ();
  bool hasCoordinates () const;
  double latitude () const;
  double longitude () const;

  void centerOn (double latitude, double longitude, double zoom);
  void zoomIn ();
  void zoomOut ();
  void resetView ();
  double zoom () const;

  QString tileProvider () const;
  QString customTileUrl () const;
  QString customTileAttribution () const;
  void setTileProvider (const QString &provider,
                        const QString &customUrl = QString (),
                        const QString &customAttribution = QString ());

Q_SIGNALS:
  void coordinatePicked (double latitude, double longitude);

protected:
  void paintEvent (QPaintEvent *event) override;
  void mousePressEvent (QMouseEvent *event) override;
  void mouseMoveEvent (QMouseEvent *event) override;
  void mouseReleaseEvent (QMouseEvent *event) override;
  void wheelEvent (QWheelEvent *event) override;
  void resizeEvent (QResizeEvent *event) override;
  void showEvent (QShowEvent *event) override;

private:
  struct TileSource
  {
    QString urlTemplate;
    QString attribution;
  };

  struct TileEntry
  {
    QPixmap pixmap;
    bool loading = false;
    bool failed = false;
    qint64 lastUsed = 0;
    int zoom = 0;
    int x = 0;
    int y = 0;
    int sourceIndex = 0;
  };

  QRectF mapArea () const;
  static double clampedLatitude (double latitude);
  static double normalizedLongitude (double longitude);
  static QPointF worldToCoordinate (const QPointF &worldPosition, int zoom);
  static QPointF coordinateToWorld (double latitude, double longitude,
                                    int zoom);
  void clampView ();
  void zoomBy (int levelDelta, const QPointF &anchor);
  void loadTileSources ();
  void rebuildTileSources ();
  void clearTileCache ();
  void loadOfflineMap ();
  QString attributionText () const;
  void requestVisibleTiles ();
  void requestTile (int zoom, int x, int y);
  void startTileRequest (const QString &key);
  void pruneCache ();
  void selectAt (const QPointF &position);

  QNetworkAccessManager *m_networkManager;
  QPixmap m_offlineMap;
  QString m_provider;
  QString m_customUrl;
  QString m_customAttribution;
  quint64 m_generation;
  QVector<TileSource> m_sources;
  QSet<int> m_usedSources;
  QHash<QString, TileEntry> m_tileCache;
  bool m_hasCoordinates;
  double m_latitude;
  double m_longitude;
  double m_centerLatitude;
  double m_centerLongitude;
  int m_zoom;
  bool m_dragging;
  bool m_dragMoved;
  QPointF m_pressPosition;
  QPointF m_pressCenterWorld;
};

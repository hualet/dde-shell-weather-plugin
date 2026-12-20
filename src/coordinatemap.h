// SPDX-FileCopyrightText: 2024 UnionTech Software Technology Co., Ltd.
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QPointF>
#include <QRectF>
#include <QWidget>

class QSvgRenderer;

class CoordinateMapWidget : public QWidget
{
  Q_OBJECT

public:
  explicit CoordinateMapWidget (QWidget *parent = nullptr);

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

Q_SIGNALS:
  void coordinatePicked (double latitude, double longitude);

protected:
  void paintEvent (QPaintEvent *event) override;
  void mousePressEvent (QMouseEvent *event) override;
  void mouseMoveEvent (QMouseEvent *event) override;
  void mouseReleaseEvent (QMouseEvent *event) override;
  void mouseDoubleClickEvent (QMouseEvent *event) override;
  void wheelEvent (QWheelEvent *event) override;
  void resizeEvent (QResizeEvent *event) override;

private:
  QRectF mapArea () const;
  double baseScale () const;
  double currentScale () const;
  QPointF coordinateToScreen (double latitude, double longitude) const;
  bool screenToCoordinate (const QPointF &position, double *latitude,
                           double *longitude) const;
  void zoomAt (double factor, const QPointF &anchor);
  void clampCenter ();
  void selectAt (const QPointF &position);

  QSvgRenderer *m_renderer;
  bool m_hasCoordinates;
  double m_latitude;
  double m_longitude;
  double m_centerX;
  double m_centerY;
  double m_zoom;
  bool m_dragging;
  bool m_dragMoved;
  QPointF m_pressPosition;
  QPointF m_dragStartCenter;
};

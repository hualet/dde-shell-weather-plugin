// SPDX-FileCopyrightText: 2024 UnionTech Software Technology Co., Ltd.
// SPDX-License-Identifier: GPL-3.0-or-later

#include "coordinatemap.h"

#include <QMouseEvent>
#include <QPainter>
#include <QPaintEvent>
#include <QResizeEvent>
#include <QSvgRenderer>
#include <QWheelEvent>

#include <algorithm>
#include <cmath>

namespace
{
constexpr double kWorldWidth = 1000.0;
constexpr double kWorldHeight = 500.0;
constexpr double kMinLatitude = -90.0;
constexpr double kMaxLatitude = 90.0;
constexpr double kMinLongitude = -180.0;
constexpr double kMaxLongitude = 180.0;
constexpr double kMinZoom = 1.0;
constexpr double kMaxZoom = 128.0;
constexpr double kZoomStep = 1.5;
constexpr double kWheelZoomBase = 1.0015;
constexpr double kDragThresholdPx = 3.0;
} // namespace

CoordinateMapWidget::CoordinateMapWidget (QWidget *parent)
    : QWidget (parent),
      m_renderer (new QSvgRenderer (
          QStringLiteral (":/org/deepin/ds/weather/worldmap.svg"), this)),
      m_hasCoordinates (false), m_latitude (0), m_longitude (0),
      m_centerX (kWorldWidth / 2.0), m_centerY (kWorldHeight / 2.0),
      m_zoom (1.0), m_dragging (false), m_dragMoved (false),
      m_pressPosition (0, 0), m_dragStartCenter (m_centerX, m_centerY)
{
  setMinimumHeight (220);
  setSizePolicy (QSizePolicy::Expanding, QSizePolicy::Expanding);
  setMouseTracking (false);
  setCursor (Qt::CrossCursor);
  setFocusPolicy (Qt::StrongFocus);
}

void
CoordinateMapWidget::setCoordinates (double latitude, double longitude)
{
  if (!std::isfinite (latitude) || !std::isfinite (longitude))
    {
      clearCoordinates ();
      return;
    }
  m_hasCoordinates = true;
  m_latitude = std::clamp (latitude, kMinLatitude, kMaxLatitude);
  m_longitude = std::clamp (longitude, kMinLongitude, kMaxLongitude);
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
  return m_zoom;
}

void
CoordinateMapWidget::centerOn (double latitude, double longitude, double zoom)
{
  const double clampedLatitude
      = std::clamp (latitude, kMinLatitude, kMaxLatitude);
  const double clampedLongitude
      = std::clamp (longitude, kMinLongitude, kMaxLongitude);
  m_zoom = std::clamp (zoom, kMinZoom, kMaxZoom);
  m_centerX = (clampedLongitude - kMinLongitude)
              / (kMaxLongitude - kMinLongitude) * kWorldWidth;
  m_centerY = (kMaxLatitude - clampedLatitude)
              / (kMaxLatitude - kMinLatitude) * kWorldHeight;
  clampCenter ();
  update ();
}

void
CoordinateMapWidget::zoomIn ()
{
  zoomAt (kZoomStep, mapArea ().center ());
}

void
CoordinateMapWidget::zoomOut ()
{
  zoomAt (1.0 / kZoomStep, mapArea ().center ());
}

void
CoordinateMapWidget::resetView ()
{
  m_zoom = kMinZoom;
  m_centerX = kWorldWidth / 2.0;
  m_centerY = kWorldHeight / 2.0;
  clampCenter ();
  update ();
}

void
CoordinateMapWidget::clampCenter ()
{
  const QRectF area = mapArea ();
  if (area.isEmpty ())
    {
      return;
    }
  const double scale = currentScale ();
  const double halfWidth = area.width () / (2.0 * scale);
  const double halfHeight = area.height () / (2.0 * scale);
  if (halfWidth >= kWorldWidth / 2.0)
    {
      m_centerX = kWorldWidth / 2.0;
    }
  else
    {
      m_centerX = std::clamp (m_centerX, halfWidth,
                              kWorldWidth - halfWidth);
    }
  if (halfHeight >= kWorldHeight / 2.0)
    {
      m_centerY = kWorldHeight / 2.0;
    }
  else
    {
      m_centerY = std::clamp (m_centerY, halfHeight,
                              kWorldHeight - halfHeight);
    }
}

QRectF
CoordinateMapWidget::mapArea () const
{
  return QRectF (rect ()).adjusted (4, 4, -4, -4);
}

double
CoordinateMapWidget::baseScale () const
{
  const QRectF area = mapArea ();
  if (area.width () <= 0 || area.height () <= 0)
    {
      return 0.0;
    }
  return std::min (area.width () / kWorldWidth,
                   area.height () / kWorldHeight);
}

double
CoordinateMapWidget::currentScale () const
{
  return baseScale () * m_zoom;
}

QPointF
CoordinateMapWidget::coordinateToScreen (double latitude,
                                          double longitude) const
{
  const QRectF area = mapArea ();
  const double scale = currentScale ();
  const double x = (longitude - kMinLongitude)
                   / (kMaxLongitude - kMinLongitude) * kWorldWidth;
  const double y = (kMaxLatitude - latitude)
                   / (kMaxLatitude - kMinLatitude) * kWorldHeight;
  return QPointF (area.center ().x () + (x - m_centerX) * scale,
                  area.center ().y () + (y - m_centerY) * scale);
}

bool
CoordinateMapWidget::screenToCoordinate (const QPointF &position,
                                         double *latitude,
                                         double *longitude) const
{
  const QRectF area = mapArea ();
  const double scale = currentScale ();
  if (scale <= 0 || area.isEmpty ())
    {
      return false;
    }
  const double logicalX
      = m_centerX + (position.x () - area.center ().x ()) / scale;
  const double logicalY
      = m_centerY + (position.y () - area.center ().y ()) / scale;
  if (logicalX < 0.0 || logicalX > kWorldWidth || logicalY < 0.0
      || logicalY > kWorldHeight)
    {
      return false;
    }
  if (latitude)
    {
      *latitude = kMaxLatitude
                  - logicalY / kWorldHeight
                        * (kMaxLatitude - kMinLatitude);
    }
  if (longitude)
    {
      *longitude = kMinLongitude
                   + logicalX / kWorldWidth
                         * (kMaxLongitude - kMinLongitude);
    }
  return true;
}

void
CoordinateMapWidget::zoomAt (double factor, const QPointF &anchor)
{
  const QRectF area = mapArea ();
  const double oldScale = currentScale ();
  if (area.isEmpty () || oldScale <= 0)
    {
      return;
    }
  const double newZoom = std::clamp (m_zoom * factor, kMinZoom, kMaxZoom);
  if (qFuzzyCompare (newZoom, m_zoom))
    {
      return;
    }
  const QPointF anchorOffset = anchor - area.center ();
  const double logicalX = m_centerX + anchorOffset.x () / oldScale;
  const double logicalY = m_centerY + anchorOffset.y () / oldScale;
  m_zoom = newZoom;
  const double newScale = currentScale ();
  m_centerX = logicalX - anchorOffset.x () / newScale;
  m_centerY = logicalY - anchorOffset.y () / newScale;
  clampCenter ();
  update ();
}

void
CoordinateMapWidget::paintEvent (QPaintEvent *event)
{
  Q_UNUSED (event);
  QPainter painter (this);
  painter.setRenderHint (QPainter::Antialiasing, true);
  painter.setRenderHint (QPainter::SmoothPixmapTransform, true);

  const QRectF area = mapArea ();
  if (area.isEmpty ())
    {
      return;
    }

  painter.setPen (Qt::NoPen);
  painter.setBrush (palette ().color (QPalette::Base));
  painter.drawRoundedRect (area, 8, 8);

  const double scale = currentScale ();
  if (scale > 0 && m_renderer && m_renderer->isValid ())
    {
      painter.save ();
      painter.setClipRect (area);
      QTransform transform;
      transform.translate (area.center ().x (), area.center ().y ());
      transform.scale (scale, scale);
      transform.translate (-m_centerX, -m_centerY);
      painter.setTransform (transform);
      m_renderer->render (&painter, QRectF (0, 0, kWorldWidth, kWorldHeight));
      painter.restore ();
    }

  painter.setPen (QPen (palette ().color (QPalette::Mid), 1));
  painter.setBrush (Qt::NoBrush);
  painter.drawRoundedRect (area, 8, 8);

  if (m_hasCoordinates)
    {
      const QPointF marker
          = coordinateToScreen (m_latitude, m_longitude);
      if (area.contains (marker))
        {
          const QColor accent = palette ().color (QPalette::Highlight);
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
}

void
CoordinateMapWidget::selectAt (const QPointF &position)
{
  double latitude = 0;
  double longitude = 0;
  if (!screenToCoordinate (position, &latitude, &longitude))
    {
      return;
    }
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
      m_dragStartCenter = QPointF (m_centerX, m_centerY);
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
          const double scale = currentScale ();
          if (scale > 0)
            {
              m_centerX = m_dragStartCenter.x () - delta.x () / scale;
              m_centerY = m_dragStartCenter.y () - delta.y () / scale;
              clampCenter ();
              update ();
            }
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
CoordinateMapWidget::mouseDoubleClickEvent (QMouseEvent *event)
{
  if (event->button () == Qt::LeftButton)
    {
      zoomAt (kZoomStep, event->position ());
      event->accept ();
      return;
    }
  QWidget::mouseDoubleClickEvent (event);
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
  const double factor = std::pow (kWheelZoomBase, deltaY);
  zoomAt (factor, event->position ());
  event->accept ();
}

void
CoordinateMapWidget::resizeEvent (QResizeEvent *event)
{
  QWidget::resizeEvent (event);
  clampCenter ();
  update ();
}

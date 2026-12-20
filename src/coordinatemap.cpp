// SPDX-FileCopyrightText: 2024 UnionTech Software Technology Co., Ltd.
// SPDX-License-Identifier: GPL-3.0-or-later

#include "coordinatemap.h"

#include <QMouseEvent>
#include <QPainter>
#include <QPaintEvent>
#include <QResizeEvent>
#include <QSvgRenderer>

#include <algorithm>
#include <cmath>

namespace
{
constexpr double kMinLatitude = -90.0;
constexpr double kMaxLatitude = 90.0;
constexpr double kMinLongitude = -180.0;
constexpr double kMaxLongitude = 180.0;
} // namespace

CoordinateMapWidget::CoordinateMapWidget (QWidget *parent)
    : QWidget (parent),
      m_renderer (new QSvgRenderer (
          QStringLiteral (":/org/deepin/ds/weather/worldmap.svg"), this)),
      m_hasCoordinates (false), m_latitude (0), m_longitude (0)
{
  setMinimumHeight (190);
  setSizePolicy (QSizePolicy::Expanding, QSizePolicy::Fixed);
  setCursor (Qt::CrossCursor);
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

QRectF
CoordinateMapWidget::mapRect () const
{
  const QRectF area = QRectF (rect ()).adjusted (2, 2, -2, -2);
  if (area.width () <= 0 || area.height () <= 0)
    {
      return {};
    }
  constexpr double kMapAspect = 2.0;
  QRectF target = area;
  if (area.width () / area.height () > kMapAspect)
    {
      target.setWidth (area.height () * kMapAspect);
      target.moveLeft (area.center ().x () - target.width () / 2.0);
    }
  else
    {
      target.setHeight (area.width () / kMapAspect);
      target.moveTop (area.center ().y () - target.height () / 2.0);
    }
  return target;
}

bool
CoordinateMapWidget::positionToCoordinate (const QPointF &position,
                                           double *latitude,
                                           double *longitude) const
{
  const QRectF target = mapRect ();
  if (target.isEmpty () || !target.contains (position))
    {
      return false;
    }
  const double xRatio = std::clamp (
      (position.x () - target.left ()) / target.width (), 0.0, 1.0);
  const double yRatio = std::clamp (
      (position.y () - target.top ()) / target.height (), 0.0, 1.0);
  if (latitude)
    {
      *latitude = kMaxLatitude - yRatio * (kMaxLatitude - kMinLatitude);
    }
  if (longitude)
    {
      *longitude = kMinLongitude + xRatio * (kMaxLongitude - kMinLongitude);
    }
  return true;
}

void
CoordinateMapWidget::paintEvent (QPaintEvent *event)
{
  Q_UNUSED (event);
  QPainter painter (this);
  painter.setRenderHint (QPainter::Antialiasing, true);
  painter.setRenderHint (QPainter::SmoothPixmapTransform, true);

  const QRectF target = mapRect ();
  if (target.isEmpty ())
    {
      return;
    }

  painter.setPen (Qt::NoPen);
  painter.setBrush (palette ().color (QPalette::Base));
  painter.drawRoundedRect (target, 6, 6);

  if (m_renderer && m_renderer->isValid ())
    {
      painter.save ();
      painter.setClipRect (target);
      m_renderer->render (&painter, target);
      painter.restore ();
    }

  painter.setPen (QPen (palette ().color (QPalette::Mid), 1));
  painter.setBrush (Qt::NoBrush);
  painter.drawRoundedRect (target, 6, 6);

  if (m_hasCoordinates)
    {
      const double xRatio
          = (m_longitude - kMinLongitude) / (kMaxLongitude - kMinLongitude);
      const double yRatio
          = (kMaxLatitude - m_latitude) / (kMaxLatitude - kMinLatitude);
      const QPointF marker (target.left () + xRatio * target.width (),
                            target.top () + yRatio * target.height ());
      const QColor accent = palette ().color (QPalette::Highlight);
      painter.setPen (QPen (accent, 1.5, Qt::DashLine));
      painter.drawLine (QPointF (marker.x (), target.top ()),
                        QPointF (marker.x (), target.bottom ()));
      painter.drawLine (QPointF (target.left (), marker.y ()),
                        QPointF (target.right (), marker.y ()));
      painter.setPen (QPen (Qt::white, 2));
      painter.setBrush (accent);
      painter.drawEllipse (marker, 5, 5);
    }
}

void
CoordinateMapWidget::mousePressEvent (QMouseEvent *event)
{
  double latitude = 0;
  double longitude = 0;
  if (event->button () == Qt::LeftButton
      && positionToCoordinate (event->position (), &latitude, &longitude))
    {
      setCoordinates (latitude, longitude);
      Q_EMIT coordinatePicked (latitude, longitude);
      event->accept ();
      return;
    }
  QWidget::mousePressEvent (event);
}

void
CoordinateMapWidget::mouseMoveEvent (QMouseEvent *event)
{
  if ((event->buttons () & Qt::LeftButton) != 0)
    {
      double latitude = 0;
      double longitude = 0;
      if (positionToCoordinate (event->position (), &latitude, &longitude))
        {
          setCoordinates (latitude, longitude);
          Q_EMIT coordinatePicked (latitude, longitude);
          event->accept ();
          return;
        }
    }
  QWidget::mouseMoveEvent (event);
}

void
CoordinateMapWidget::resizeEvent (QResizeEvent *event)
{
  QWidget::resizeEvent (event);
  update ();
}

// SPDX-FileCopyrightText: 2024 UnionTech Software Technology Co., Ltd.
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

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

Q_SIGNALS:
  void coordinatePicked (double latitude, double longitude);

protected:
  void paintEvent (QPaintEvent *event) override;
  void mousePressEvent (QMouseEvent *event) override;
  void mouseMoveEvent (QMouseEvent *event) override;
  void resizeEvent (QResizeEvent *event) override;

private:
  QRectF mapRect () const;
  bool positionToCoordinate (const QPointF &position, double *latitude,
                             double *longitude) const;

  QSvgRenderer *m_renderer;
  bool m_hasCoordinates;
  double m_latitude;
  double m_longitude;
};

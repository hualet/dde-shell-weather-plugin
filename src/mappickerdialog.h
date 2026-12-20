// SPDX-FileCopyrightText: 2024 UnionTech Software Technology Co., Ltd.
// SPDX-License-Identifier: GPL-3.0-or-later

#pragma once

#include <QDialog>

class QComboBox;
class QLabel;
class QPushButton;
class CoordinateMapWidget;

class MapPickerDialog : public QDialog
{
  Q_OBJECT

public:
  explicit MapPickerDialog (bool hasInitialCoordinates, double latitude,
                            double longitude, QWidget *parent = nullptr);

  double selectedLatitude () const;
  double selectedLongitude () const;
  bool hasSelection () const;

private slots:
  void onCoordinatePicked (double latitude, double longitude);
  void onTileSourceChanged (int index);

private:
  void updateCoordinateLabel ();
  void restoreSourceCombo ();

  CoordinateMapWidget *m_mapWidget;
  QLabel *m_coordinateLabel;
  QLabel *m_hintLabel;
  QComboBox *m_sourceCombo;
  QPushButton *m_zoomOutButton;
  QPushButton *m_zoomInButton;
  QPushButton *m_resetButton;
  QPushButton *m_cancelButton;
  QPushButton *m_finishButton;
  QString m_lastProvider;
  double m_selectedLatitude;
  double m_selectedLongitude;
  bool m_hasSelection;
};

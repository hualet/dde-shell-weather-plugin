// SPDX-FileCopyrightText: 2024 UnionTech Software Technology Co., Ltd.
// SPDX-License-Identifier: GPL-3.0-or-later

#include "mappickerdialog.h"
#include "coordinatemap.h"

#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QSignalBlocker>
#include <QVBoxLayout>

namespace
{
QString
formatCoordinate (double value)
{
  QString text = QString::number (value, 'f', 6);
  while (text.contains (QLatin1Char ('.'))
         && text.endsWith (QLatin1Char ('0')))
    {
      text.chop (1);
    }
  if (text.endsWith (QLatin1Char ('.')))
    {
      text.chop (1);
    }
  if (text == QLatin1String ("-0"))
    {
      text = QStringLiteral ("0");
    }
  return text;
}
} // namespace

MapPickerDialog::MapPickerDialog (bool hasInitialCoordinates, double latitude,
                                  double longitude, QWidget *parent)
    : QDialog (parent), m_mapWidget (nullptr), m_coordinateLabel (nullptr),
      m_hintLabel (nullptr), m_sourceCombo (nullptr),
      m_zoomOutButton (nullptr), m_zoomInButton (nullptr),
      m_resetButton (nullptr), m_cancelButton (nullptr),
      m_finishButton (nullptr), m_selectedLatitude (latitude),
      m_selectedLongitude (longitude), m_hasSelection (hasInitialCoordinates)
{
  setWindowTitle (tr ("Select coordinates"));
  setModal (true);
  setSizeGripEnabled (false);

  m_coordinateLabel = new QLabel (this);
  m_coordinateLabel->setTextInteractionFlags (Qt::TextSelectableByMouse);
  m_hintLabel = new QLabel (
      tr ("Scroll to zoom, drag to pan, click to select a location. If the "
          "map has no detail when zoomed in, cancel and enter latitude and "
          "longitude manually."),
      this);
  m_hintLabel->setWordWrap (true);

  m_mapWidget = new CoordinateMapWidget (this);
  if (hasInitialCoordinates)
    {
      m_mapWidget->setCoordinates (latitude, longitude);
      m_mapWidget->centerOn (latitude, longitude, 10.0);
    }

  m_sourceCombo = new QComboBox (this);
  m_sourceCombo->addItem (tr ("Esri Street Map"),
                          QStringLiteral ("esri-street"));
  m_sourceCombo->addItem (tr ("Esri Topo Map"),
                          QStringLiteral ("esri-topo"));
  m_sourceCombo->addItem (tr ("OpenStreetMap"), QStringLiteral ("osm"));
  m_sourceCombo->addItem (tr ("Custom tiles"), QStringLiteral ("custom"));
  m_lastProvider = m_mapWidget->tileProvider ();
  {
    QSignalBlocker blocker (m_sourceCombo);
    const int providerIndex = m_sourceCombo->findData (m_lastProvider);
    m_sourceCombo->setCurrentIndex (providerIndex >= 0 ? providerIndex : 0);
  }

  m_zoomOutButton = new QPushButton (tr ("Zoom out"), this);
  m_zoomInButton = new QPushButton (tr ("Zoom in"), this);
  m_resetButton = new QPushButton (tr ("Reset view"), this);
  m_cancelButton = new QPushButton (tr ("Cancel"), this);
  m_finishButton = new QPushButton (tr ("Finish and exit"), this);
  m_finishButton->setDefault (true);
  m_cancelButton->setAutoDefault (false);
  m_zoomOutButton->setAutoDefault (false);
  m_zoomInButton->setAutoDefault (false);
  m_resetButton->setAutoDefault (false);
  m_zoomOutButton->setMinimumWidth (88);
  m_zoomInButton->setMinimumWidth (88);
  m_resetButton->setMinimumWidth (96);
  m_cancelButton->setMinimumWidth (96);
  m_finishButton->setMinimumWidth (120);

  QHBoxLayout *headerLayout = new QHBoxLayout;
  headerLayout->setContentsMargins (0, 0, 0, 0);
  headerLayout->setSpacing (12);
  QLabel *titleLabel = new QLabel (tr ("Select coordinates"), this);
  QFont titleFont = titleLabel->font ();
  titleFont.setBold (true);
  titleFont.setPointSizeF (titleFont.pointSizeF () * 1.15);
  titleLabel->setFont (titleFont);
  headerLayout->addWidget (titleLabel);
  headerLayout->addStretch ();
  headerLayout->addWidget (m_coordinateLabel);

  QHBoxLayout *footerLayout = new QHBoxLayout;
  footerLayout->setContentsMargins (0, 0, 0, 0);
  footerLayout->setSpacing (10);
  footerLayout->addWidget (m_zoomOutButton);
  footerLayout->addWidget (m_zoomInButton);
  footerLayout->addWidget (m_resetButton);
  footerLayout->addSpacing (12);
  footerLayout->addWidget (new QLabel (tr ("Map source:"), this));
  footerLayout->addWidget (m_sourceCombo);
  footerLayout->addStretch ();
  footerLayout->addWidget (m_cancelButton);
  footerLayout->addWidget (m_finishButton);

  QVBoxLayout *mainLayout = new QVBoxLayout (this);
  mainLayout->setContentsMargins (20, 16, 20, 16);
  mainLayout->setSpacing (10);
  mainLayout->addLayout (headerLayout);
  mainLayout->addWidget (m_hintLabel);
  mainLayout->addWidget (m_mapWidget, 1);
  mainLayout->addLayout (footerLayout);

  connect (m_mapWidget, &CoordinateMapWidget::coordinatePicked, this,
           &MapPickerDialog::onCoordinatePicked);
  connect (m_sourceCombo,
           qOverload<int> (&QComboBox::currentIndexChanged), this,
           &MapPickerDialog::onTileSourceChanged);
  connect (m_zoomOutButton, &QPushButton::clicked, m_mapWidget,
           &CoordinateMapWidget::zoomOut);
  connect (m_zoomInButton, &QPushButton::clicked, m_mapWidget,
           &CoordinateMapWidget::zoomIn);
  connect (m_resetButton, &QPushButton::clicked, m_mapWidget,
           &CoordinateMapWidget::resetView);
  connect (m_cancelButton, &QPushButton::clicked, this, &QDialog::reject);
  connect (m_finishButton, &QPushButton::clicked, this, [this] () {
    if (m_hasSelection)
      {
        accept ();
      }
  });

  m_finishButton->setEnabled (m_hasSelection);
  updateCoordinateLabel ();
}

double
MapPickerDialog::selectedLatitude () const
{
  return m_selectedLatitude;
}

double
MapPickerDialog::selectedLongitude () const
{
  return m_selectedLongitude;
}

bool
MapPickerDialog::hasSelection () const
{
  return m_hasSelection;
}

void
MapPickerDialog::restoreSourceCombo ()
{
  if (!m_sourceCombo)
    {
      return;
    }
  QSignalBlocker blocker (m_sourceCombo);
  const int providerIndex = m_sourceCombo->findData (m_lastProvider);
  m_sourceCombo->setCurrentIndex (providerIndex >= 0 ? providerIndex : 0);
}

void
MapPickerDialog::onTileSourceChanged (int index)
{
  if (!m_sourceCombo || index < 0)
    {
      return;
    }
  const QString provider = m_sourceCombo->itemData (index).toString ();
  if (provider == QLatin1String ("custom"))
    {
      QDialog dialog (this);
      dialog.setWindowTitle (tr ("Custom tile source"));
      dialog.setMinimumWidth (520);
      QFormLayout *form = new QFormLayout (&dialog);
      QLineEdit *urlEdit = new QLineEdit (m_mapWidget->customTileUrl (),
                                           &dialog);
      urlEdit->setPlaceholderText (
          QStringLiteral ("https://example.com/{z}/{x}/{y}.png"));
      QLineEdit *attributionEdit
          = new QLineEdit (m_mapWidget->customTileAttribution (), &dialog);
      attributionEdit->setPlaceholderText (
          QStringLiteral ("\u00a9 OpenStreetMap contributors"));
      form->addRow (tr ("Tile URL template"), urlEdit);
      form->addRow (tr ("Tile attribution"), attributionEdit);
      QDialogButtonBox *buttons = new QDialogButtonBox (
          QDialogButtonBox::Ok | QDialogButtonBox::Cancel, Qt::Horizontal,
          &dialog);
      form->addRow (buttons);
      connect (buttons, &QDialogButtonBox::accepted, &dialog,
               &QDialog::accept);
      connect (buttons, &QDialogButtonBox::rejected, &dialog,
               &QDialog::reject);
      if (dialog.exec () != QDialog::Accepted)
        {
          restoreSourceCombo ();
          return;
        }
      const QString url = urlEdit->text ().trimmed ();
      if (url.isEmpty () || !url.contains (QStringLiteral ("{z}"))
          || !url.contains (QStringLiteral ("{x}"))
          || !url.contains (QStringLiteral ("{y}")))
        {
          QMessageBox::warning (
              this, tr ("Custom tile source"),
              tr ("Tile URL must contain {z}, {x} and {y} placeholders."));
          restoreSourceCombo ();
          return;
        }
      m_mapWidget->setTileProvider (QStringLiteral ("custom"), url,
                                    attributionEdit->text ().trimmed ());
      m_lastProvider = m_mapWidget->tileProvider ();
    }
  else
    {
      m_mapWidget->setTileProvider (provider);
      m_lastProvider = m_mapWidget->tileProvider ();
    }
}

void
MapPickerDialog::onCoordinatePicked (double latitude, double longitude)
{
  m_selectedLatitude = latitude;
  m_selectedLongitude = longitude;
  m_hasSelection = true;
  if (m_finishButton)
    {
      m_finishButton->setEnabled (true);
    }
  updateCoordinateLabel ();
}

void
MapPickerDialog::updateCoordinateLabel ()
{
  if (!m_coordinateLabel)
    {
      return;
    }
  if (!m_hasSelection)
    {
      m_coordinateLabel->setText (tr ("No location selected"));
      return;
    }
  m_coordinateLabel->setText (
      tr ("Coordinates: %1, %2")
          .arg (formatCoordinate (m_selectedLatitude),
                formatCoordinate (m_selectedLongitude)));
}

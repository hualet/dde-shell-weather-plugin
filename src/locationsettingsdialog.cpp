// SPDX-FileCopyrightText: 2024 UnionTech Software Technology Co., Ltd.
// SPDX-License-Identifier: GPL-3.0-or-later

#include "locationsettingsdialog.h"
#include "coordinatemap.h"
#include "weatherprovider.h"

#include <DLineEdit>
#include <DSpinner>

#include <QAbstractButton>
#include <QCompleter>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPalette>
#include <QPushButton>
#include <QRadioButton>
#include <QSignalBlocker>
#include <QStandardItem>
#include <QStandardItemModel>
#include <QTimer>
#include <QVBoxLayout>

#include <cmath>

DWIDGET_USE_NAMESPACE

namespace
{
constexpr int kSearchDelayMs = 250;
constexpr auto kSuggestionRole = Qt::UserRole + 1;
constexpr int kDialogWidth = 520;
constexpr int kContentSpacing = 12;
constexpr int kFieldLabelWidth = 78;
constexpr int kFieldHorizontalSpacing = 14;
constexpr int kFieldVerticalSpacing = 12;
constexpr int kModeOptionSpacing = 24;
constexpr int kCityControlSpacing = 12;
constexpr int kLocateButtonWidth = 110;
constexpr int kStatusAreaHeight = 22;
constexpr int kCoordinateEditWidth = 150;

bool
isValidCoordinatePair (double latitude, double longitude)
{
  return std::isfinite (latitude) && std::isfinite (longitude)
         && latitude >= -90.0 && latitude <= 90.0 && longitude >= -180.0
         && longitude <= 180.0;
}

QString
formatCoordinate (double value)
{
  QString text = QString::number (value, 'f', 6);
  while (text.contains (QLatin1Char ('.'))
         && (text.endsWith (QLatin1Char ('0'))))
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

LocationSettingsDialog::LocationSettingsDialog (WeatherProvider *provider,
                                                QWidget *parent)
    : DDialog (parent), m_provider (provider), m_autoRadio (nullptr),
      m_manualRadio (nullptr), m_cityEdit (nullptr),
      m_displayNameLabel (nullptr), m_displayNameWidget (nullptr),
      m_displayNameEdit (nullptr), m_nameHintLabel (nullptr),
      m_coordinatesLabel (nullptr), m_coordinatesWidget (nullptr),
      m_latitudeEdit (nullptr), m_longitudeEdit (nullptr),
      m_mapButton (nullptr), m_mapWidget (nullptr),
      m_locateButton (nullptr), m_statusWidget (nullptr),
      m_statusSpinner (nullptr), m_statusLabel (nullptr),
      m_cancelButton (nullptr), m_saveButton (nullptr), m_completer (nullptr),
      m_completerModel (nullptr), m_searchTimer (new QTimer (this)),
      m_manualLatitude (0), m_manualLongitude (0),
      m_manualCoordinatesValid (false), m_manualCityNameCustomized (false),
      m_mapVisible (false), m_cancelButtonIndex (-1), m_saveButtonIndex (-1)
{
  setTitle (tr ("Weather Location Settings"));
  setMessage (tr ("Choose whether the weather applet follows your current "
                  "location or stays fixed on a city."));
  setWordWrapMessage (true);
  setOnButtonClickedClose (false);
  setContentLayoutContentsMargins (QMargins (24, 8, 24, 24));
  setFixedWidth (kDialogWidth);

  setupUi ();
  populateInitialState ();

  connect (m_provider, &WeatherProvider::citySuggestionsChanged, this,
           &LocationSettingsDialog::onCitySuggestionsChanged);
  connect (m_provider, &WeatherProvider::citySearchFinished, this,
           &LocationSettingsDialog::onCitySearchFinished);
  connect (m_provider, &WeatherProvider::locationPreviewStarted, this,
           &LocationSettingsDialog::onLocationPreviewStarted);
  connect (m_provider, &WeatherProvider::locationPreviewResolved, this,
           &LocationSettingsDialog::onLocationPreviewResolved);
  connect (m_provider, &WeatherProvider::locationPreviewFailed, this,
           &LocationSettingsDialog::onLocationPreviewFailed);
  connect (this, &DDialog::buttonClicked, this,
           &LocationSettingsDialog::onDialogButtonClicked);
}

bool
LocationSettingsDialog::autoLocationEnabled () const
{
  return m_autoRadio && m_autoRadio->isChecked ();
}

QString
LocationSettingsDialog::manualCity () const
{
  return m_manualCity.trimmed ();
}

QString
LocationSettingsDialog::manualCityTag () const
{
  return m_manualCityTag.trimmed ();
}

QString
LocationSettingsDialog::manualCityLanguage () const
{
  return m_manualCityLanguage.trimmed ();
}

bool
LocationSettingsDialog::manualCityNameCustomized () const
{
  return m_manualCityNameCustomized;
}

double
LocationSettingsDialog::manualLatitude () const
{
  return m_manualLatitude;
}

double
LocationSettingsDialog::manualLongitude () const
{
  return m_manualLongitude;
}

void
LocationSettingsDialog::onModeChanged ()
{
  setBusyState (false);
  setStatusMessage (QString (), false);
  updateUiForMode ();
}

void
LocationSettingsDialog::onCityTextEdited (const QString &text)
{
  Q_UNUSED (text);
  if (autoLocationEnabled ())
    {
      return;
    }

  setBusyState (false);
  setStatusMessage (QString (), false);
  m_searchTimer->start ();
}

void
LocationSettingsDialog::onSearchTimeout ()
{
  if (autoLocationEnabled ())
    {
      return;
    }

  m_provider->searchCities (m_cityEdit->text ());
}

void
LocationSettingsDialog::onSuggestionActivated (const QModelIndex &index)
{
  applyManualSuggestion (index.data (kSuggestionRole).toMap ());
}

void
LocationSettingsDialog::onDisplayNameEdited (const QString &text)
{
  if (autoLocationEnabled ())
    {
      return;
    }

  m_manualCity = text.trimmed ();
  m_manualCityNameCustomized = true;
  setStatusMessage (QString (), false);
  updateAcceptState ();
}

void
LocationSettingsDialog::onCoordinatesEdited ()
{
  if (autoLocationEnabled ())
    {
      return;
    }

  double latitude = 0.0;
  double longitude = 0.0;
  const bool valid = parseCoordinateEdits (&latitude, &longitude);
  m_manualCoordinatesValid = valid;
  if (valid)
    {
      m_manualLatitude = latitude;
      m_manualLongitude = longitude;
      m_manualCityTag = QStringLiteral ("geo:%1,%2")
                            .arg (latitude, 0, 'f', 6)
                            .arg (longitude, 0, 'f', 6);
      m_manualCityLanguage = m_provider->currentLanguageTag ();
      m_manualCityNameCustomized = true;
      if (m_mapWidget)
        {
          m_mapWidget->setCoordinates (latitude, longitude);
        }
      setStatusMessage (QString (), false);
    }
  else if (!m_latitudeEdit->text ().trimmed ().isEmpty ()
           || !m_longitudeEdit->text ().trimmed ().isEmpty ())
    {
      setStatusMessage (
          tr ("Enter a valid latitude (-90 to 90) and longitude (-180 to "
              "180)."),
          true);
    }
  else
    {
      setStatusMessage (QString (), false);
    }
  updateAcceptState ();
}

void
LocationSettingsDialog::onMapButtonClicked ()
{
  m_mapVisible = !m_mapVisible;
  if (m_mapButton)
    {
      m_mapButton->setText (m_mapVisible ? tr ("Hide map")
                                         : tr ("Pick on map"));
    }
  if (m_mapWidget)
    {
      m_mapWidget->setVisible (!autoLocationEnabled () && m_mapVisible);
      if (m_mapVisible && m_manualCoordinatesValid
          && isValidCoordinatePair (m_manualLatitude, m_manualLongitude))
        {
          m_mapWidget->setCoordinates (m_manualLatitude, m_manualLongitude);
        }
    }
  if (layout ())
    {
      layout ()->activate ();
    }
  adjustSize ();
}

void
LocationSettingsDialog::onMapCoordinatePicked (double latitude,
                                               double longitude)
{
  if (autoLocationEnabled ())
    {
      return;
    }
  {
    QSignalBlocker latitudeBlocker (m_latitudeEdit);
    QSignalBlocker longitudeBlocker (m_longitudeEdit);
    m_latitudeEdit->setText (formatCoordinate (latitude));
    m_longitudeEdit->setText (formatCoordinate (longitude));
  }
  m_manualCoordinatesValid = true;
  m_manualLatitude = latitude;
  m_manualLongitude = longitude;
  m_manualCityTag = QStringLiteral ("geo:%1,%2")
                        .arg (latitude, 0, 'f', 6)
                        .arg (longitude, 0, 'f', 6);
  m_manualCityLanguage = m_provider->currentLanguageTag ();
  m_manualCityNameCustomized = true;
  setStatusMessage (QString (), false);
  updateAcceptState ();
}

void
LocationSettingsDialog::onLocateClicked ()
{
  setBusyState (true);
  m_provider->requestLocationPreview ();
}

void
LocationSettingsDialog::onLocationPreviewStarted ()
{
  setBusyState (true);
  m_locateButton->setEnabled (false);
}

void
LocationSettingsDialog::onLocationPreviewResolved (const QString &city,
                                                   double latitude,
                                                   double longitude)
{
  setBusyState (false);
  m_locateButton->setEnabled (true);
  m_locateButton->setText (tr ("Locate"));

  if (autoLocationEnabled ())
    {
      m_autoPreviewCity = city.trimmed ();
      {
        QSignalBlocker blocker (m_cityEdit);
        m_cityEdit->setText (m_autoPreviewCity);
      }
      setStatusMessage (tr ("Current city refreshed."), false);
      return;
    }

  m_manualCity = city.trimmed ();
  m_manualLatitude = latitude;
  m_manualLongitude = longitude;
  m_manualCityTag
      = isValidCoordinatePair (latitude, longitude)
            ? QStringLiteral ("geo:%1,%2")
                  .arg (latitude, 0, 'f', 6)
                  .arg (longitude, 0, 'f', 6)
            : QString ();
  m_manualCityLanguage = m_provider->currentLanguageTag ();
  m_manualCityNameCustomized = false;
  m_manualCoordinatesValid
      = isValidCoordinatePair (latitude, longitude) && !m_manualCity.isEmpty ();
  {
    QSignalBlocker cityBlocker (m_cityEdit);
    QSignalBlocker displayNameBlocker (m_displayNameEdit);
    m_cityEdit->setText (m_manualCity);
    m_displayNameEdit->setText (m_manualCity);
  }
  setCoordinateEdits (latitude, longitude);
  if (m_mapWidget)
    {
      if (isValidCoordinatePair (latitude, longitude))
        {
          m_mapWidget->setCoordinates (latitude, longitude);
        }
      else
        {
          m_mapWidget->clearCoordinates ();
        }
    }
  updateAcceptState ();
  setStatusMessage (tr ("Current city filled in."), false);
}

void
LocationSettingsDialog::onLocationPreviewFailed (const QString &message)
{
  setBusyState (false);
  m_locateButton->setEnabled (true);
  m_locateButton->setText (tr ("Locate"));
  setStatusMessage (message, true);
}

void
LocationSettingsDialog::onCitySuggestionsChanged ()
{
  m_completerModel->clear ();

  const QVariantList suggestions = m_provider->citySuggestions ();
  for (const QVariant &suggestionValue : suggestions)
    {
      const QVariantMap suggestion = suggestionValue.toMap ();
      QStandardItem *item
          = new QStandardItem (suggestion.value ("displayName").toString ());
      item->setData (suggestion, kSuggestionRole);
      m_completerModel->appendRow (item);
    }

  if (!autoLocationEnabled () && !suggestions.isEmpty ()
      && m_cityEdit->lineEdit ()->hasFocus ())
    {
      m_completer->complete ();
    }
}

void
LocationSettingsDialog::onCitySearchFinished (bool hasResults)
{
  if (autoLocationEnabled ())
    {
      return;
    }

  if (hasResults)
    {
      setStatusMessage (QString (), false);
      return;
    }

  if (m_cityEdit->text ().trimmed ().size () < 2)
    {
      return;
    }

  setStatusMessage (
      tr ("No matching city found. Check the spelling, or fill in a custom "
          "city name and coordinates below."),
      true);
}

void
LocationSettingsDialog::setupUi ()
{
  m_searchTimer->setSingleShot (true);
  m_searchTimer->setInterval (kSearchDelayMs);

  m_autoRadio = new QRadioButton (tr ("Automatic location"), this);
  m_manualRadio = new QRadioButton (tr ("Manual city"), this);

  QWidget *modeWidget = new QWidget (this);
  QHBoxLayout *modeLayout = new QHBoxLayout (modeWidget);
  modeLayout->setContentsMargins (0, 0, 0, 0);
  modeLayout->setSpacing (kModeOptionSpacing);
  modeLayout->addWidget (m_autoRadio);
  modeLayout->addWidget (m_manualRadio);
  modeLayout->addStretch ();

  m_cityEdit = new DLineEdit (this);
  m_cityEdit->setClearButtonEnabled (true);
  m_locateButton = new QPushButton (tr ("Locate"), this);
  m_locateButton->setMinimumWidth (kLocateButtonWidth);
  m_locateButton->setAutoDefault (false);
  m_locateButton->setDefault (false);
  {
    QSizePolicy locateButtonPolicy = m_locateButton->sizePolicy ();
    locateButtonPolicy.setRetainSizeWhenHidden (true);
    m_locateButton->setSizePolicy (locateButtonPolicy);
  }

  QWidget *cityWidget = new QWidget (this);
  QHBoxLayout *cityLayout = new QHBoxLayout (cityWidget);
  cityLayout->setContentsMargins (0, 0, 0, 0);
  cityLayout->setSpacing (kCityControlSpacing);
  cityLayout->addWidget (m_cityEdit, 1);
  cityLayout->addWidget (m_locateButton);

  m_displayNameLabel = new QLabel (tr ("Display name (editable)"), this);
  m_displayNameLabel->setMinimumWidth (kFieldLabelWidth);
  m_displayNameLabel->setAlignment (Qt::AlignLeft | Qt::AlignTop);

  m_displayNameWidget = new QWidget (this);
  QVBoxLayout *displayNameLayout = new QVBoxLayout (m_displayNameWidget);
  displayNameLayout->setContentsMargins (0, 0, 0, 0);
  displayNameLayout->setSpacing (6);
  m_displayNameEdit = new DLineEdit (m_displayNameWidget);
  m_displayNameEdit->setClearButtonEnabled (true);
  m_displayNameEdit->setPlaceholderText (tr ("Enter a display name"));
  displayNameLayout->addWidget (m_displayNameEdit);

  m_nameHintLabel = new QLabel (
      tr ("City names are for reference only. Names for foreign or smaller "
          "cities may be inaccurate or fall back to the original or English "
          "name. You can edit the display name at any time; changing it does "
          "not affect weather lookup."),
      m_displayNameWidget);
  m_nameHintLabel->setWordWrap (true);
  {
    QPalette hintPalette = m_nameHintLabel->palette ();
    hintPalette.setColor (QPalette::WindowText,
                          hintPalette.color (QPalette::PlaceholderText));
    m_nameHintLabel->setPalette (hintPalette);
  }
  displayNameLayout->addWidget (m_nameHintLabel);

  m_coordinatesLabel = new QLabel (tr ("Coordinates"), this);
  m_coordinatesLabel->setMinimumWidth (kFieldLabelWidth);
  m_coordinatesLabel->setAlignment (Qt::AlignLeft | Qt::AlignVCenter);

  m_coordinatesWidget = new QWidget (this);
  QHBoxLayout *coordinatesLayout = new QHBoxLayout (m_coordinatesWidget);
  coordinatesLayout->setContentsMargins (0, 0, 0, 0);
  coordinatesLayout->setSpacing (kCityControlSpacing);
  m_latitudeEdit = new DLineEdit (m_coordinatesWidget);
  m_latitudeEdit->setMinimumWidth (kCoordinateEditWidth);
  m_latitudeEdit->setPlaceholderText (tr ("Latitude (-90 to 90)"));
  m_latitudeEdit->setClearButtonEnabled (true);
  m_longitudeEdit = new DLineEdit (m_coordinatesWidget);
  m_longitudeEdit->setMinimumWidth (kCoordinateEditWidth);
  m_longitudeEdit->setPlaceholderText (tr ("Longitude (-180 to 180)"));
  m_longitudeEdit->setClearButtonEnabled (true);
  m_mapButton = new QPushButton (tr ("Pick on map"), m_coordinatesWidget);
  m_mapButton->setAutoDefault (false);
  m_mapButton->setDefault (false);
  m_mapButton->setMinimumWidth (96);
  coordinatesLayout->addWidget (m_latitudeEdit, 1);
  coordinatesLayout->addWidget (m_longitudeEdit, 1);
  coordinatesLayout->addWidget (m_mapButton);

  m_mapWidget = new CoordinateMapWidget (this);
  m_mapWidget->setToolTip (tr ("Click the map to pick coordinates"));
  m_mapWidget->hide ();

  m_statusWidget = new QWidget (this);
  m_statusWidget->setMinimumHeight (kStatusAreaHeight);
  {
    QSizePolicy statusWidgetPolicy = m_statusWidget->sizePolicy ();
    statusWidgetPolicy.setRetainSizeWhenHidden (true);
    m_statusWidget->setSizePolicy (statusWidgetPolicy);
  }
  QHBoxLayout *statusLayout = new QHBoxLayout (m_statusWidget);
  statusLayout->setContentsMargins (0, 0, 0, 0);
  statusLayout->setSpacing (10);
  statusLayout->setAlignment (Qt::AlignLeft | Qt::AlignVCenter);

  m_statusSpinner = new DSpinner (m_statusWidget);
  m_statusSpinner->setFixedSize (18, 18);
  m_statusSpinner->hide ();
  statusLayout->addWidget (m_statusSpinner, 0, Qt::AlignVCenter);

  m_statusLabel = new QLabel (m_statusWidget);
  m_statusLabel->setWordWrap (true);
  m_statusLabel->hide ();
  statusLayout->addWidget (m_statusLabel, 0, Qt::AlignVCenter);
  statusLayout->addStretch ();

  QLabel *modeLabel = new QLabel (tr ("Mode"), this);
  modeLabel->setMinimumWidth (kFieldLabelWidth);
  modeLabel->setAlignment (Qt::AlignLeft | Qt::AlignTop);

  QLabel *cityLabel = new QLabel (tr ("Search city"), this);
  cityLabel->setMinimumWidth (kFieldLabelWidth);
  cityLabel->setAlignment (Qt::AlignLeft | Qt::AlignTop);

  QWidget *contentWidget = new QWidget (this);
  QVBoxLayout *contentLayout = new QVBoxLayout (contentWidget);
  contentLayout->setContentsMargins (0, 4, 0, 0);
  contentLayout->setSpacing (kContentSpacing);

  QGridLayout *gridLayout = new QGridLayout;
  gridLayout->setContentsMargins (0, 0, 0, 0);
  gridLayout->setHorizontalSpacing (kFieldHorizontalSpacing);
  gridLayout->setVerticalSpacing (kFieldVerticalSpacing);
  gridLayout->setColumnStretch (1, 1);
  gridLayout->addWidget (modeLabel, 0, 0);
  gridLayout->addWidget (modeWidget, 0, 1);
  gridLayout->addWidget (cityLabel, 1, 0);
  gridLayout->addWidget (cityWidget, 1, 1);
  gridLayout->addWidget (m_displayNameLabel, 2, 0);
  gridLayout->addWidget (m_displayNameWidget, 2, 1);
  gridLayout->addWidget (m_coordinatesLabel, 3, 0);
  gridLayout->addWidget (m_coordinatesWidget, 3, 1);
  gridLayout->addWidget (m_mapWidget, 4, 1);
  gridLayout->addItem (new QSpacerItem (kFieldLabelWidth, 0,
                                        QSizePolicy::Fixed,
                                        QSizePolicy::Minimum),
                       5, 0);
  gridLayout->addWidget (m_statusWidget, 5, 1);

  contentLayout->addLayout (gridLayout);
  addContent (contentWidget);

  m_cancelButtonIndex = addButton (tr ("Cancel"));
  m_saveButtonIndex = addButton (tr ("Save"), true, DDialog::ButtonRecommend);
  m_cancelButton = getButton (m_cancelButtonIndex);
  m_saveButton = getButton (m_saveButtonIndex);
  if (QPushButton *cancelButton = qobject_cast<QPushButton *> (m_cancelButton))
    {
      cancelButton->setMinimumWidth (96);
    }
  if (QPushButton *saveButton = qobject_cast<QPushButton *> (m_saveButton))
    {
      saveButton->setMinimumWidth (96);
    }

  m_completerModel = new QStandardItemModel (this);
  m_completer = new QCompleter (m_completerModel, this);
  m_completer->setCaseSensitivity (Qt::CaseInsensitive);
  m_completer->setCompletionMode (QCompleter::UnfilteredPopupCompletion);
  m_cityEdit->lineEdit ()->setCompleter (m_completer);

  connect (m_autoRadio, &QRadioButton::toggled, this,
           &LocationSettingsDialog::onModeChanged);
  connect (m_cityEdit, &DLineEdit::textEdited, this,
           &LocationSettingsDialog::onCityTextEdited);
  connect (m_displayNameEdit, &DLineEdit::textEdited, this,
           &LocationSettingsDialog::onDisplayNameEdited);
  connect (m_latitudeEdit, &DLineEdit::textEdited, this,
           [this] (const QString &) { onCoordinatesEdited (); });
  connect (m_longitudeEdit, &DLineEdit::textEdited, this,
           [this] (const QString &) { onCoordinatesEdited (); });
  connect (m_searchTimer, &QTimer::timeout, this,
           &LocationSettingsDialog::onSearchTimeout);
  connect (m_mapButton, &QPushButton::clicked, this,
           &LocationSettingsDialog::onMapButtonClicked);
  connect (m_mapWidget, &CoordinateMapWidget::coordinatePicked, this,
           &LocationSettingsDialog::onMapCoordinatePicked);
  connect (m_locateButton, &QPushButton::clicked, this,
           &LocationSettingsDialog::onLocateClicked);
  connect (m_completer,
           qOverload<const QModelIndex &> (&QCompleter::activated), this,
           &LocationSettingsDialog::onSuggestionActivated);
}

void
LocationSettingsDialog::populateInitialState ()
{
  const bool providerAutoMode = m_provider->autoLocationEnabled ();
  m_autoPreviewCity = m_provider->autoLocationCity ();
  m_manualCity = m_provider->manualLocationCity ();
  m_manualCityTag = m_provider->manualLocationTag ();
  m_manualCityLanguage = m_provider->manualLocationLanguage ();
  if (m_manualCityLanguage.isEmpty ())
    {
      m_manualCityLanguage = m_provider->currentLanguageTag ();
    }
  m_manualCityNameCustomized = m_provider->manualLocationNameCustomized ();
  m_manualLatitude = m_provider->manualLocationLatitude ();
  m_manualLongitude = m_provider->manualLocationLongitude ();
  m_manualCoordinatesValid
      = !m_manualCity.isEmpty ()
        && isValidCoordinatePair (m_manualLatitude, m_manualLongitude);

  {
    QSignalBlocker displayNameBlocker (m_displayNameEdit);
    m_displayNameEdit->setText (m_manualCity);
  }
  if (!m_manualCity.isEmpty () && m_manualCoordinatesValid)
    {
      setCoordinateEdits (m_manualLatitude, m_manualLongitude);
      if (m_mapWidget)
        {
          m_mapWidget->setCoordinates (m_manualLatitude, m_manualLongitude);
        }
    }

  m_autoRadio->setChecked (providerAutoMode);
  m_manualRadio->setChecked (!providerAutoMode);
  updateUiForMode ();
}

void
LocationSettingsDialog::updateUiForMode ()
{
  if (autoLocationEnabled ())
    {
      m_searchTimer->stop ();
      m_completerModel->clear ();
      m_statusWidget->setVisible (true);
      m_cityEdit->lineEdit ()->setReadOnly (true);
      m_cityEdit->setClearButtonEnabled (false);
      m_cityEdit->setPlaceholderText (
          tr ("Use the locate button to refresh the current city"));
      {
        QSignalBlocker blocker (m_cityEdit);
        m_cityEdit->setText (m_autoPreviewCity);
      }
      m_locateButton->setVisible (true);
      m_locateButton->setToolTip (
          tr ("Refresh the automatically detected city"));
      m_displayNameLabel->setVisible (false);
      m_displayNameWidget->setVisible (false);
      m_coordinatesLabel->setVisible (false);
      m_coordinatesWidget->setVisible (false);
      if (m_mapWidget)
        {
          m_mapWidget->setVisible (false);
        }
    }
  else
    {
      m_statusWidget->setVisible (false);
      m_cityEdit->lineEdit ()->setReadOnly (false);
      m_cityEdit->setClearButtonEnabled (true);
      m_cityEdit->setPlaceholderText (
          tr ("Type a city name and choose a suggestion"));
      if (m_cityEdit->text ().trimmed ().isEmpty ())
        {
          QSignalBlocker blocker (m_cityEdit);
          m_cityEdit->setText (m_manualCity);
        }
      m_locateButton->setVisible (false);
      m_displayNameLabel->setVisible (true);
      m_displayNameWidget->setVisible (true);
      m_coordinatesLabel->setVisible (true);
      m_coordinatesWidget->setVisible (true);
      if (m_mapWidget)
        {
          m_mapWidget->setVisible (m_mapVisible);
          if (m_mapButton)
            {
              m_mapButton->setText (m_mapVisible ? tr ("Hide map")
                                                 : tr ("Pick on map"));
            }
        }
    }

  updateAcceptState ();
}

void
LocationSettingsDialog::updateAcceptState ()
{
  if (!m_saveButton)
    {
      return;
    }

  m_saveButton->setEnabled (autoLocationEnabled ()
                            || hasValidManualSelection ());
}

void
LocationSettingsDialog::applyManualSuggestion (const QVariantMap &suggestion)
{
  if (suggestion.isEmpty ())
    {
      return;
    }

  const QString displayName
      = suggestion.value ("shortName").toString ().trimmed ();
  if (displayName.isEmpty ())
    {
      return;
    }
  m_manualCity = displayName;
  m_manualLatitude = suggestion.value ("latitude").toDouble ();
  m_manualLongitude = suggestion.value ("longitude").toDouble ();
  m_manualCityTag = suggestion.value ("tag").toString ().trimmed ();
  if (m_manualCityTag.isEmpty ()
      && isValidCoordinatePair (m_manualLatitude, m_manualLongitude))
    {
      m_manualCityTag = QStringLiteral ("geo:%1,%2")
                            .arg (m_manualLatitude, 0, 'f', 6)
                            .arg (m_manualLongitude, 0, 'f', 6);
    }
  m_manualCityLanguage
      = suggestion.value ("language").toString ().trimmed ();
  if (m_manualCityLanguage.isEmpty ())
    {
      m_manualCityLanguage = m_provider->currentLanguageTag ();
    }
  m_manualCityNameCustomized = false;
  m_manualCoordinatesValid
      = !m_manualCity.isEmpty ()
        && isValidCoordinatePair (m_manualLatitude, m_manualLongitude);
  {
    QSignalBlocker cityBlocker (m_cityEdit);
    QSignalBlocker displayNameBlocker (m_displayNameEdit);
    m_cityEdit->setText (m_manualCity);
    m_displayNameEdit->setText (m_manualCity);
  }
  setCoordinateEdits (m_manualLatitude, m_manualLongitude);
  if (m_mapWidget)
    {
      if (isValidCoordinatePair (m_manualLatitude, m_manualLongitude))
        {
          m_mapWidget->setCoordinates (m_manualLatitude, m_manualLongitude);
        }
      else
        {
          m_mapWidget->clearCoordinates ();
        }
    }
  updateAcceptState ();
  if (suggestion.value ("translationFallback").toBool ())
    {
      setStatusMessage (
          tr ("No translation is available for the current language; showing "
              "the original name. You can edit the display name above."),
          false);
    }
  else
    {
      setStatusMessage (QString (), false);
    }
}

void
LocationSettingsDialog::setCoordinateEdits (double latitude, double longitude)
{
  QSignalBlocker latitudeBlocker (m_latitudeEdit);
  QSignalBlocker longitudeBlocker (m_longitudeEdit);
  m_latitudeEdit->setText (formatCoordinate (latitude));
  m_longitudeEdit->setText (formatCoordinate (longitude));
}

bool
LocationSettingsDialog::parseCoordinateEdits (double *latitude,
                                              double *longitude) const
{
  bool latitudeOk = false;
  bool longitudeOk = false;
  const double parsedLatitude
      = m_latitudeEdit->text ().trimmed ().toDouble (&latitudeOk);
  const double parsedLongitude
      = m_longitudeEdit->text ().trimmed ().toDouble (&longitudeOk);
  if (!latitudeOk || !longitudeOk
      || !isValidCoordinatePair (parsedLatitude, parsedLongitude))
    {
      return false;
    }
  if (latitude)
    {
      *latitude = parsedLatitude;
    }
  if (longitude)
    {
      *longitude = parsedLongitude;
    }
  return true;
}

void
LocationSettingsDialog::setStatusMessage (const QString &message, bool error)
{
  if (message.isEmpty ())
    {
      m_statusLabel->clear ();
      m_statusLabel->hide ();
      if (!autoLocationEnabled () && m_statusSpinner
          && !m_statusSpinner->isVisible ())
        {
          m_statusWidget->setVisible (false);
        }
      return;
    }

  QPalette statusPalette = m_statusLabel->palette ();
  if (error)
    {
      statusPalette.setColor (QPalette::WindowText,
                              QColor (QStringLiteral ("#c42b1c")));
    }
  else
    {
      statusPalette.setColor (
          QPalette::WindowText,
          this->palette ().color (QPalette::PlaceholderText));
    }

  m_statusLabel->setPalette (statusPalette);
  m_statusLabel->setText (message);
  m_statusLabel->show ();
  m_statusWidget->setVisible (true);
}

bool
LocationSettingsDialog::hasValidManualSelection () const
{
  return m_manualCoordinatesValid
         && isValidCoordinatePair (m_manualLatitude, m_manualLongitude)
         && !m_manualCity.trimmed ().isEmpty ();
}

void
LocationSettingsDialog::setBusyState (bool busy)
{
  if (!m_statusWidget || !m_statusSpinner)
    {
      return;
    }

  if (busy)
    {
      QPalette statusPalette = m_statusLabel->palette ();
      statusPalette.setColor (
          QPalette::WindowText,
          this->palette ().color (QPalette::PlaceholderText));
      m_statusLabel->setPalette (statusPalette);
      m_statusLabel->setText (tr ("Locating..."));
      m_statusLabel->show ();
      m_statusSpinner->show ();
      m_statusSpinner->start ();
      m_statusWidget->show ();
      return;
    }

  m_statusSpinner->stop ();
  m_statusSpinner->hide ();
}

void
LocationSettingsDialog::onDialogButtonClicked (int index, const QString &text)
{
  Q_UNUSED (text);

  if (index == m_cancelButtonIndex)
    {
      reject ();
      return;
    }

  if (index == m_saveButtonIndex
      && (autoLocationEnabled () || hasValidManualSelection ()))
    {
      accept ();
    }
}

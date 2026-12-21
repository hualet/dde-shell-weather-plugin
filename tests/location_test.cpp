// SPDX-FileCopyrightText: 2024 UnionTech Software Technology Co., Ltd.
// SPDX-License-Identifier: GPL-3.0-or-later

#include "locationsettingsdialog.h"
#include "weatherprovider.h"
#include <DLineEdit>
#include <QFutureWatcher>
#include <QRadioButton>
#include <QSignalSpy>
#include <QTest>

DWIDGET_USE_NAMESPACE

class LocationTest : public QObject
{
  Q_OBJECT
private slots:
  void
  offlineSearch ()
  {
    WeatherProvider provider;
    QSignalSpy finished (&provider, &WeatherProvider::citySearchFinished);
    QElapsedTimer timer;
    timer.start ();
    provider.searchCities ("Tokyo");
    qInfo () << "Cold search dispatch (us)" << timer.nsecsElapsed () / 1000;
    QVERIFY (provider.isSearchingCities ());
    QTRY_COMPARE (finished.size (), 1);
    QVERIFY (provider.citySuggestions ()
                 .value (0)
                 .toMap ()
                 .value ("tag")
                 .toString ()
                 .startsWith ("geonames:"));
    provider.searchCities ("Paris");
    provider.searchCities ("Beijing");
    QTRY_COMPARE (finished.size (), 2);
    QCOMPARE (provider.citySuggestions ()
                  .value (0)
                  .toMap ()
                  .value ("tag")
                  .toString (),
              "cn:11");
  }

  void
  staleLocalization ()
  {
    WeatherProvider provider;
    QSignalSpy localized (&provider,
                          &WeatherProvider::manualLocationLocalized);
    provider.restoreLocationPreference (false, "Beijing", 39.9, 116.4, "cn:11",
                                        "fr");
    QVERIFY (QMetaObject::invokeMethod (&provider,
                                        "requestManualCityLocalization"));
    QTRY_COMPARE (localized.count (), 1);
    provider.restoreLocationPreference (false, "Beijing", 39.9, 116.4, "cn:11",
                                        "fr");
    QVERIFY (QMetaObject::invokeMethod (&provider,
                                        "requestManualCityLocalization"));
    provider.setLocationPreference (false, "Home", 39.9, 116.4, "cn:11", "en",
                                    true);
    QTRY_VERIFY (provider.findChildren<QFutureWatcherBase *> ().isEmpty ());
    QCOMPARE (localized.count (), 1);
    QCOMPARE (provider.manualLocationCity (), "Home");
    QVERIFY (provider.manualLocationNameCustomized ());
  }

  void
  locationModes ()
  {
    WeatherProvider provider;
    provider.restoreLocationPreference (false, "Home", 20, 30,
                                        "geo:20.000000,30.000000", "en", true);
    LocationSettingsDialog dialog (&provider);
    const auto radios = dialog.findChildren<QRadioButton *> ();
    QCOMPARE (radios.size (), 3);
    auto button = [&] (QString text) -> QRadioButton * {
      for (auto *r : radios)
        if (r->text () == text)
          return r;
      return nullptr;
    };
    auto *coords = button ("Coordinates");
    auto *manual = button ("Manual city");
    auto *automatic = button ("Automatic location");
    QVERIFY (coords && manual && automatic);
    QVERIFY (coords->isChecked ());
    QCOMPARE (dialog.manualCity (), "Home");
    QCOMPARE (dialog.manualLatitude (), 20.0);
    QCOMPARE (dialog.manualLongitude (), 30.0);
    DLineEdit *latitude = nullptr;
    for (auto *edit : dialog.findChildren<DLineEdit *> ())
      if (edit->lineEdit ()->placeholderText ().startsWith ("Latitude"))
        latitude = edit;
    QVERIFY (latitude);
    auto editLat = [latitude] (QString text) {
      latitude->lineEdit ()->selectAll ();
      QTest::keyClicks (latitude->lineEdit (), text);
    };
    editLat ("91");
    QVERIFY (!dialog.getButton (1)->isEnabled ());
    editLat ("-45.5");
    QVERIFY (dialog.getButton (1)->isEnabled ());
    QCOMPARE (dialog.manualCityTag (), "geo:-45.500000,30.000000");
    manual->click ();
    QVERIFY (latitude->parentWidget ()->isHidden ());
    QVERIFY (!dialog.getButton (1)->isEnabled ());
    automatic->click ();
    QVERIFY (dialog.autoLocationEnabled ());
    QVERIFY (dialog.getButton (1)->isEnabled ());
    coords->click ();
    QCOMPARE (dialog.manualLatitude (), -45.5);
    QCOMPARE (dialog.manualCity (), "Home");
    QVERIFY (dialog.manualCityNameCustomized ());
  }
};
QTEST_MAIN (LocationTest)
#include "location_test.moc"

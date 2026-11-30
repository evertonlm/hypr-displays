// The omarchy-app template tests for Theme and Translator, plus the shipped
// English and Brazilian Portuguese catalogs.

#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QTemporaryDir>
#include <QtTest>

#include "theme.h"
#include "translator.h"

class ThemeTests : public QObject {
    Q_OBJECT

private slots:
    void themeFallsBack()
    {
        QTemporaryDir dir;
        Theme theme(dir.path());
        QCOMPARE(theme.accent(), QString("#FFD60A"));
        QCOMPARE(theme.accentForeground(), QString("black"));
    }

    void themeReadsAccent()
    {
        QTemporaryDir dir;
        QDir(dir.path()).mkpath("theme");
        write(dir.path() + "/theme/colors.toml", "accent = \"#112233\"\n");

        Theme theme(dir.path());
        QCOMPARE(theme.accent(), QString("#112233"));
        QCOMPARE(theme.accentForeground(), QString("white"));
    }

    void themeFollowsHyprlandRounding()
    {
        QTemporaryDir dir;
        const QString response = dir.filePath("response.json"), command = dir.filePath("hyprctl");
        write(command, "#!/bin/sh\ncat '" + response.toUtf8() + "'\n");
        QVERIFY(QFile::setPermissions(command, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner));
        write(response, "{\"int\":0}");

        Theme theme(dir.path(), nullptr, command);
        QCOMPARE(theme.radius(), 0);
        write(response, "{\"int\":6}");
        QTRY_COMPARE(theme.radius(), 6);
    }

    void translatorFallsBackToEnglish()
    {
        QTemporaryDir dir;
        Translator translator(dir.path() + "/language", dir.path());
        QCOMPARE(translator.language(), QString("en"));
        QVERIFY(translator.translate("Main", "Save").isNull());
    }

    void translatorFollowsTheLanguageFile()
    {
        QTemporaryDir dir;
        write(dir.path() + "/language", "pt-BR\n");
        write(dir.path() + "/pt.json", R"({"Save": "Guardar", "Open": "Abrir"})");
        write(dir.path() + "/pt-BR.json", R"({"Save": "Salvar"})");

        Translator translator(dir.path() + "/language", dir.path());
        QCOMPARE(translator.language(), QString("pt-BR"));
        QCOMPARE(translator.translate("Main", "Save"), QString("Salvar"));
        QCOMPARE(translator.translate("Main", "Open"), QString("Abrir"));
        QVERIFY(translator.translate("Main", "Quit").isNull());
    }

    void translatorPicksPluralForms()
    {
        QTemporaryDir dir;
        write(dir.path() + "/language", "ru\n");
        write(dir.path() + "/en.json", R"({"%n clips": {"one": "%n clip", "other": "%n clips"}})");
        write(dir.path() + "/ru.json", R"({"%n clips": {"one": "%n клип", "few": "%n клипа", "many": "%n клипов", "other": "%n клипа"}})");

        Translator translator(dir.path() + "/language", dir.path());
        QCOMPARE(translator.translate("Main", "%n clips", nullptr, 21), QString("%n клип"));
        QCOMPARE(translator.translate("Main", "%n clips", nullptr, 22), QString("%n клипа"));
        QCOMPARE(translator.translate("Main", "%n clips", nullptr, 25), QString("%n клипов"));
        QCOMPARE(Translator::pluralCategory("ar", 11), QString("many"));
        QCOMPARE(Translator::pluralCategory("ja", 1), QString("other"));
    }

    // The shipped catalogs: the same string is English with "en" and
    // Portuguese with "pt-BR"; any other language falls back to English.
    void shippedCatalogsGiveEnglishAndPortuguese_data()
    {
        QTest::addColumn<QByteArray>("language");
        QTest::addColumn<QString>("title");
        QTest::newRow("en") << QByteArray("en\n") << QString("Displays");
        QTest::newRow("pt-BR") << QByteArray("pt-BR\n") << QString("Telas");
        QTest::newRow("da falls back to English") << QByteArray("da\n") << QString("Displays");
    }

    void shippedCatalogsGiveEnglishAndPortuguese()
    {
        QFETCH(QByteArray, language);
        QFETCH(QString, title);
        QTemporaryDir dir;
        write(dir.path() + "/language", language);

        Translator translator(dir.path() + "/language");
        const QString translated = translator.translate("Main", "Displays");
        QCOMPARE(translated.isNull() ? QString("Displays") : translated, title);
    }

    // Every visible string, from qsTr() in the QML compiled into the app and
    // from tr()/translate() in the C++ sources, has a Portuguese entry that
    // keeps its %1 placeholders. A new string without a translation fails here.
    void portugueseCatalogCoversEveryVisibleString()
    {
        QFile catalogFile(":/i18n/pt-BR.json");
        QVERIFY(catalogFile.open(QIODevice::ReadOnly));
        const QJsonObject catalog = QJsonDocument::fromJson(catalogFile.readAll()).object();
        QVERIFY(!catalog.isEmpty());

        const auto unescape = [](QString s) { return s.replace("\\\"", "\"").replace("\\\\", "\\"); };
        // A C string literal: "...", with \" and \\ inside (no raw string: moc cannot read one with quotes).
        const QString literal = "\"((?:[^\"\\\\]|\\\\.)*)\"";
        QStringList sources, found;
        for (const char *qml : {":/Main.qml", ":/MonitorCanvas.qml", ":/MonitorPanel.qml", ":/WorkspacePanel.qml"})
            sources << qml;
        for (const char *cpp : {"backend.cpp", "configfile.cpp", "hyprland.cpp", "layout.cpp", "luaconfig.cpp"})
            sources << QFINDTESTDATA(QString("../src/") + cpp);
        const QRegularExpression patterns[] = {
            QRegularExpression("qsTr\\(" + literal),
            QRegularExpression("(?<![\\w:])tr\\(" + literal),
            QRegularExpression("translate\\(\"\\w+\",\\s*" + literal),
        };
        for (const QString &path : sources) {
            QFile source(path);
            QVERIFY2(source.open(QIODevice::ReadOnly), qPrintable(path));
            const QString text = QString::fromUtf8(source.readAll());
            for (const auto &pattern : patterns)
                for (auto it = pattern.globalMatch(text); it.hasNext();)
                    found << unescape(it.next().captured(1));
        }
        found.removeDuplicates();
        QVERIFY2(found.size() > 50, qPrintable(QString::number(found.size())));

        const QRegularExpression placeholder("%\\d");
        for (const QString &english : std::as_const(found)) {
            QVERIFY2(catalog.contains(english), qPrintable("no pt-BR entry for: " + english));
            QStringList want, got;
            for (auto it = placeholder.globalMatch(english); it.hasNext();) want << it.next().captured();
            for (auto it = placeholder.globalMatch(catalog.value(english).toString()); it.hasNext();) got << it.next().captured();
            want.sort();
            got.sort();
            QVERIFY2(want == got, qPrintable("placeholders differ in: " + english));
        }
    }

    // Picking a language in Omarchy rewrites the file; the window follows it
    // without a restart.
    void translatorFollowsALanguageSwitchLive()
    {
        QTemporaryDir dir;
        const QString file = dir.path() + "/language";
        write(file, "en\n");

        Translator translator(file);
        QSignalSpy changed(&translator, &Translator::changed);
        QVERIFY(translator.translate("Main", "Displays").isNull());

        // omarchy-language replaces the file rather than editing it in place.
        write(file + ".new", "pt-BR\n");
        QVERIFY(QFile::remove(file));
        QVERIFY(QFile::rename(file + ".new", file));
        QTRY_COMPARE(translator.language(), QString("pt-BR"));
        QCOMPARE(translator.translate("Main", "Displays"), QString("Telas"));
        QCOMPARE(changed.count(), 1);
    }

private:
    static void write(const QString &path, const QByteArray &contents)
    {
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        QCOMPARE(file.write(contents), contents.size());
    }
};

int runThemeTests(int argc, char *argv[])
{
    ThemeTests tests;
    return QTest::qExec(&tests, argc, argv);
}

#include "theme_tests.moc"

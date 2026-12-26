#pragma once

#include <QMainWindow>
#include <QByteArray>
#include <QJsonObject>
#include <QString>
#include <QNetworkAccessManager>
#include <functional>
#include <qjsonobject.h>
#include <qobject.h>
#include <qurl.h>
#include <QList>
#include <QPair>
#include <memory>

QT_BEGIN_NAMESPACE
namespace Ui { class MainWindow; }
QT_END_NAMESPACE


struct Version
{
    int major = 0;
    int minor = 0;
    int patch = 0;

    static bool isValidString(const QString &str)
    {
        static const QRegularExpression regex(R"(^v?\d+\.\d+\.\d+$)", QRegularExpression::CaseInsensitiveOption);
        return regex.match(str.trimmed()).hasMatch();
    }

    static Version fromString(const QString &str)
    {
        Version v;
        QString clean = str.trimmed();
        if (clean.startsWith('v', Qt::CaseInsensitive))
        {
            clean.remove(0, 1);
        }

        const QStringList parts = clean.split('.');
        if (parts.size() >= 1) v.major = parts[0].toInt();
        if (parts.size() >= 2) v.minor = parts[1].toInt();
        if (parts.size() >= 3) v.patch = parts[2].toInt();

        return v;
    }

    bool isValid() const
    {
        return major >= 0 && minor >= 0 && patch >= 0 && !(major == 0 && minor == 0 && patch == 0);
    }

    QString toString() const
    {
        return QString("%1.%2.%3").arg(major).arg(minor).arg(patch);
    }

    bool operator==(const Version &other) const
    {
        return major == other.major && minor == other.minor && patch == other.patch;
    }

    bool operator<(const Version &other) const
    {
        if (major != other.major) return major < other.major;
        if (minor != other.minor) return minor < other.minor;
        return patch < other.patch;
    }

    bool operator>(const Version &other) const
    {
        return other < *this;
    }
};


class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;
    void initItems();
    void initMarket();
    const Version LAUNCHER_VERSION = {1,0,0};
    const QUrl getversion_url = QUrl("https://github.com/topdatop01/PeatNanoLauncher/raw/refs/heads/apps/actual_version.txt");
    const QUrl market_url = QUrl("https://github.com/topdatop01/PeatNanoLauncher/raw/refs/heads/apps/market.json");

private:
    Ui::MainWindow *ui = nullptr;
    QString currentAppPath;
    QString appsDir;
    void runGame(const QString &appImagePath);
    void removeApp(const QString &configPatch);
    QJsonObject parseJsonObject(const QByteArray &data);
    void getBytesFromUrl(const QUrl &url, std::function<void(const QByteArray &bytes)> callback);
    void downloadFile(const QUrl &url, const QString &savePath, std::function<void()> onDone = nullptr);
    QNetworkAccessManager *netManager = nullptr;
    void downloadFile(const QUrl &url, const QString &savePath, std::function<void(bool ok)> onDone = nullptr);
    void downloadMultipleFiles(const QList<QPair<QUrl, QString>> &files, std::function<void(bool allOk)> onAllDone);
    QJsonObject catalog_list;
    bool saveJsonToFile(const QString &filePath, const QJsonObject &json);
};

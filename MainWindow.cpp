#include "MainWindow.h"
#include "ui_MainWindow.h"

#include <QProcess>
#include <QCoreApplication>
#include <QDir>
#include <QProcessEnvironment>
#include <QFileInfo>
#include <QFile>
#include <QMessageBox>
#include <qdir.h>
#include <qfileinfo.h>
#include <qjsonobject.h>
#include <qobject.h>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QDebug>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QUrl>


MainWindow::MainWindow(QWidget *parent): QMainWindow(parent), ui(new Ui::MainWindow)
{
    ui->setupUi(this);

    netManager = new QNetworkAccessManager(this);

    currentAppPath = QCoreApplication::applicationDirPath();
    appsDir = QDir(QCoreApplication::applicationDirPath()).filePath("PNLauncher_apps");
    QFileInfo appsDirInfo(appsDir);

    {
        QDir dir;
        if (!appsDirInfo.exists())
        {
            if (!appsDirInfo.isDir())
            {
                QFile::remove(appsDir);
            }
            dir.mkpath(appsDir);
        }
    }

    initItems();

    ui->instance_settings->setEnabled(true);

    connect(ui->playButton, &QPushButton::clicked, this, [this]()
    {
        auto *current = ui->games_list->currentItem();
        if (!current) return;

        QString path = current->data(Qt::UserRole+1).toString();
        runGame(path);
    });
    connect(ui->deleteButton, &QPushButton::clicked, this, [this]()
    {
        auto *current = ui->games_list->currentItem();
        if (!current) return;

        QString path = current->data(Qt::UserRole).toString();
        removeApp(path);
    });


    getBytesFromUrl(getversion_url, [this](const QByteArray &bytes)
    {
        QString data = QString::fromUtf8(bytes);
        Version latest;
        if(Version::isValidString(data)) { latest = Version::fromString(data); }
        else { return; }

        if(LAUNCHER_VERSION < latest) { QMessageBox::information(this, "Update", "Вышло обновление " + latest.toString() + "!"); }
    });
}


MainWindow::~MainWindow()
{
    delete ui;
}


void MainWindow::initItems()
{
    ui->instance_settings->setEnabled(false);
    ui->games_list->clear();

    QDir targetDir(appsDir);

    targetDir.setFilter(QDir::Files | QDir::NoDotAndDotDot);
    targetDir.setNameFilters({"*.pnlg","*.PNLG"});

    QStringList fileNames = targetDir.entryList();

    QFileInfoList fileInfos = targetDir.entryInfoList();
    for (const QFileInfo &info : fileInfos)
    {
        QString fullPath = info.absoluteFilePath();
        QFile file(fullPath);
        QByteArray rawData;
        if (file.open(QIODevice::ReadOnly | QIODevice::Text))
        {
            rawData = file.readAll();
            file.close();
        }
        else { continue; }

        QJsonObject config = parseJsonObject(rawData);
        if(!(
            config.contains("name") && config.contains("displayName") && config.contains("appImage") && config.contains("version") && config.contains("os")
        )) { QMessageBox::warning(this, "Error", "Invaild PNLG content in " + info.fileName()); continue; }
        if(config["os"].toString() != "linux") { continue; }

        auto *item = new QListWidgetItem(config["displayName"].toString() + " (" + config["version"].toString() + ")");
        item->setData(Qt::UserRole, info.absoluteFilePath());
        item->setData(Qt::UserRole+1, targetDir.filePath(config["appImage"].toString("default.AppImage")));
        ui->games_list->addItem(item);
    }

    ui->instance_settings->setEnabled(true);
}


void MainWindow::runGame(const QString &appImagePath)
{
    QFileInfo info(appImagePath);
    if (!info.exists() || !info.isFile())
    {
        QMessageBox::warning(this, "Error", "File not found:\n" + appImagePath);
        return;
    }

    if (!info.isExecutable())
    {
        QFile file(appImagePath);
        file.setPermissions(file.permissions()
            | QFileDevice::ExeOwner
            | QFileDevice::ExeGroup
            | QFileDevice::ExeOther);
    }

    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    env.remove("APPIMAGE");
    env.remove("APPDIR");
    env.remove("OWD");
    env.remove("LD_LIBRARY_PATH");

    auto *process = new QProcess(this);
    process->setProgram(appImagePath);
    process->setWorkingDirectory(info.absolutePath());
    process->setProcessEnvironment(env);

    connect(process, &QProcess::started, this, [this]()
    {
        ui->instance_settings->setEnabled(false);
        ui->statusbar->showMessage("App started...");
        this->hide();
    });

    connect(process, &QProcess::finished, this, [this, process](int exitCode, QProcess::ExitStatus exitStatus)
    {
        this->show();

        ui->instance_settings->setEnabled(true);

        if (exitStatus == QProcess::CrashExit || exitCode != 0)
        {
            QMessageBox::warning(this, "Error", "App exit with error (code: " + QString::number(exitCode) + ")");
        }
        else
        {
            ui->statusbar->showMessage("App exit", 5000);
        }

        process->deleteLater();
    });

    connect(process, &QProcess::errorOccurred, this, [this, process](QProcess::ProcessError error)
    {
        ui->instance_settings->setEnabled(true);
        QMessageBox::critical(this, "Error", "Error to create process: " + process->errorString());
        process->deleteLater();
    });

    ui->instance_settings->setEnabled(false);
    process->start();
}


void MainWindow::getBytesFromUrl(const QUrl &url, std::function<void(const QByteArray &bytes)> callback)
{
    QNetworkRequest request(url);
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);

    QNetworkReply *reply = netManager->get(request);

    connect(reply, &QNetworkReply::finished, this, [this, reply, callback]()
    {
        if (reply->error() != QNetworkReply::NoError)
        {
            QMessageBox::warning(this, "Error", "Net error: " + reply->errorString());
            reply->deleteLater();
            return;
        }

        QByteArray data = reply->readAll();
        reply->deleteLater();

        if (callback)
        {
            callback(data);
        }
    });
}


void MainWindow::downloadFile(const QUrl &url, const QString &savePath, std::function<void()> onDone)
{
    auto *file = new QFile(savePath, this);
    if (!file->open(QIODevice::WriteOnly))
    {
        QMessageBox::warning(this, "Error", "Error to mkfile");
        file->deleteLater();
        return;
    }

    QNetworkRequest request(url);
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);

    QNetworkReply *reply = netManager->get(request);
    ui->statusbar->showMessage("Downloading...");

    connect(reply, &QNetworkReply::readyRead, this, [reply, file]()
    {
        file->write(reply->readAll());
    });

    connect(reply, &QNetworkReply::finished, this, [this, reply, file, savePath, onDone]()
    {
        file->close();
        file->deleteLater();

        if (reply->error() != QNetworkReply::NoError)
        {
            QFile::remove(savePath);
            QMessageBox::warning(this, "Error", "Error downloading: " + reply->errorString());
            reply->deleteLater();
            return;
        }

        reply->deleteLater();
        ui->statusbar->showMessage("Download ended!", 3000);

        if (onDone) onDone();
    });
}


void MainWindow::removeApp(const QString &configPatch)
{
    QFile file(configPatch);
    QByteArray rawData;
    if (file.open(QIODevice::ReadOnly | QIODevice::Text))
    {
        rawData = file.readAll();
        file.close();
    }
    else { return; }

    QJsonObject config = parseJsonObject(rawData);
    if(!(
        config.contains("appImage") && config.contains("displayName")
    )) { QMessageBox::warning(this, "Error", "Invaild PNLG content in " + configPatch); return; }

    QFileInfo appimageinfo(QDir(appsDir).filePath(config["appImage"].toString()));
    if(appimageinfo.exists())
    {
        QFile::remove(appimageinfo.absoluteFilePath());
    }
    file.remove();
    initItems();
    ui->statusbar->showMessage("App " + config["displayName"].toString() + " sucefully deleted!", 5000);
}


QJsonObject MainWindow::parseJsonObject(const QByteArray &data)
{
    QJsonParseError error;
    QJsonDocument doc = QJsonDocument::fromJson(data, &error);

    if (error.error != QJsonParseError::NoError || !doc.isObject())
    {
        qDebug() << "Error parsing JSON:" << error.errorString();
        return QJsonObject();
    }

    return doc.object();
}

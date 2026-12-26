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
#include <QList>
#include <QPair>
#include <memory>
#include <qpushbutton.h>
#include <qurl.h>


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


    connect(ui->download_bttn, &QPushButton::clicked, this, [this]()
    {
        QDir targetDir(appsDir);
        auto *current = ui->download_list->currentItem();
        if (!current) return;

        QJsonObject app_obj = catalog_list[current->data(Qt::UserRole).toString()].toObject();
        QList<QPair<QUrl, QString>> queue;
        auto files_list = app_obj["files"].toArray();

        for(const auto &file_val : files_list)
        {
            if(!file_val.isObject()) { continue; }
            auto file_obj = file_val.toObject();
            if(!(
                file_obj.contains("url") && file_obj.contains("name")
            )) { continue; }
            queue.append({QUrl(file_obj["url"].toString()), targetDir.filePath(file_obj["name"].toString())});
        }

        downloadMultipleFiles(queue, [this,targetDir,app_obj](const bool ok)
        {
            if(ok){
                bool cfg_ok = saveJsonToFile(targetDir.filePath(app_obj["name"].toString()+".pnlg"), app_obj);
                if(cfg_ok)
                {
                    initItems();
                }
                ui->download_bttns->setEnabled(true);
            }
        });
    });


    getBytesFromUrl(getversion_url, [this](const QByteArray &bytes)
    {
        QString data = QString::fromUtf8(bytes);
        Version latest;
        if(Version::isValidString(data)) { latest = Version::fromString(data); }
        else { return; }

        if(LAUNCHER_VERSION < latest) { QMessageBox::information(this, "Update", "Вышло обновление " + latest.toString() + "!"); }
    });

    initMarket();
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


void MainWindow::initMarket()
{
    ui->download_bttns->setEnabled(false);
    ui->download_list->clear();

    QDir targetDir(appsDir);

    getBytesFromUrl(market_url, [this, targetDir](const QByteArray &bytes)
    {
        QJsonObject market_repo = parseJsonObject(bytes);

        if(!(
            market_repo.contains("minVersion") && market_repo.contains("catalog")
        )) { QMessageBox::warning(this, "Error", "Invaild content in market!"); return; }
        if(!(
            market_repo["catalog"].isObject()
        )) { QMessageBox::warning(this, "Error", "Invaild content in market!"); return; }

        if(LAUNCHER_VERSION < Version::fromString(market_repo["minVersion"].toString())) { QMessageBox::warning(this, "Error", "Чтобы продолжить использовать market обновите лаунчер!"); return; }

        catalog_list = market_repo["catalog"].toObject();

        for(const auto &key_app_inst : catalog_list.keys())
        {
            auto app_inst = catalog_list[key_app_inst];
            if(!app_inst.isObject()) continue;
            QJsonObject app_obj = app_inst.toObject();

            if(!(
                app_obj.contains("name") && app_obj.contains("displayName") && app_obj.contains("version") && app_obj.contains("appImage") && app_obj.contains("files") && app_obj.contains("os")
            )) { continue; }
            if(!(
                app_obj["files"].isArray()
            )) { continue; }

            auto *item = new QListWidgetItem(app_obj["displayName"].toString() + " (" + app_obj["version"].toString() + ")");
            item->setData(Qt::UserRole, key_app_inst);
            ui->download_list->addItem(item);
        }
        ui->download_bttns->setEnabled(true);
    });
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


void MainWindow::downloadFile(const QUrl &url, const QString &savePath, std::function<void(bool ok)> onDone)
{
    auto *file = new QFile(savePath, this);
    if (!file->open(QIODevice::WriteOnly))
    {
        ui->statusbar->showMessage("Не удалось создать файл: " + savePath, 5000);
        file->deleteLater();
        if (onDone) onDone(false);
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
            ui->statusbar->showMessage("Ошибка загрузки: " + reply->errorString(), 5000);
            reply->deleteLater();
            if (onDone) onDone(false);
            return;
        }

        reply->deleteLater();
        if (onDone) onDone(true);
    });
}


void MainWindow::downloadMultipleFiles(const QList<QPair<QUrl, QString>> &files, std::function<void(bool allOk)> onAllDone)
{
    if (files.isEmpty())
    {
        if (onAllDone) onAllDone(true);
        return;
    }

    auto remaining = std::make_shared<int>(files.size());
    auto allOk     = std::make_shared<bool>(true);

    ui->statusbar->showMessage(QString("Загрузка файлов (0/%1)...").arg(files.size()));

    for (const auto &item : files)
    {
        const QUrl &url     = item.first;
        const QString &path = item.second;

        downloadFile(url, path, [this, files, remaining, allOk, onAllDone](bool ok)
        {
            if (!ok)
            {
                *allOk = false;
            }

            (*remaining)--;
            int doneCount = files.size() - *remaining;
            ui->statusbar->showMessage(QString("Загрузка файлов (%1/%2)...").arg(doneCount).arg(files.size()));

            if (*remaining == 0)
            {
                if (!(*allOk))
                {
                    for (const auto &f : files)
                    {
                        if (QFile::exists(f.second))
                        {
                            QFile::remove(f.second);
                        }
                    }

                    ui->statusbar->showMessage("Download error: скачанные файлы удалены", 5000);
                    if (onAllDone) onAllDone(false);
                    return;
                }

                ui->statusbar->showMessage("Все файлы успешно загружены!", 3000);
                if (onAllDone) onAllDone(true);
            }
        });
    }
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


bool MainWindow::saveJsonToFile(const QString &filePath, const QJsonObject &json)
{
    QFile file(filePath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text))
    {
        return false;
    }

    QJsonDocument doc(json);
    file.write(doc.toJson(QJsonDocument::Indented)); // Indented — красивый формат с отступами
    return true;
}


QJsonObject MainWindow::parseJsonObject(const QByteArray &data)
{
    QJsonParseError error;
    QJsonDocument doc = QJsonDocument::fromJson(data, &error);

    if (error.error != QJsonParseError::NoError || !doc.isObject())
    {
        qDebug() << "Error parsing JSON:" << error.errorString() << "at offset:" << error.offset;
        qDebug() << "Data size:" << data.size();
        qDebug() << "Tail around error:" << data.mid(qMax(0, error.offset - 30), 60);
        return QJsonObject();
    }

    return doc.object();
}

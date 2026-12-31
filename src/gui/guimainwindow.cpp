/* Copyright (c) 2020-2026 hors<horsicq@gmail.com>
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in all
 * copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 * SOFTWARE.
 */
#include "guimainwindow.h"

#include <QDialog>
#include <QDialogButtonBox>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QLabel>
#include <QMessageBox>
#include <QMimeData>
#include <QProgressDialog>
#include <QVBoxLayout>

#include "dieupdater.h"
#include "ui_guimainwindow.h"

static void _applyUserDatabase(XOptions *pOptions)
{
    if (!pOptions || !pOptions->isIDPresent(XOptions::ID_SCAN_DIE_DATABASE_MAIN_PATH)) {
        return;
    }

    QString sCurrent = pOptions->getValue(XOptions::ID_SCAN_DIE_DATABASE_MAIN_PATH).toString();
    QString sResolved = DieUpdater::resolveDatabasePath(sCurrent);

    if (sResolved != sCurrent) {
        pOptions->setValue(XOptions::ID_SCAN_DIE_DATABASE_MAIN_PATH, sResolved);
    }
}

static void _showUpdateMessage(QWidget *pParent, QMessageBox::Icon icon, const QString &sTitle, const QString &sText)
{
    if (QGuiApplication::platformName() == QString("offscreen")) {
        QDialog dialog(pParent);
        QVBoxLayout layout(&dialog);
        QLabel label(sText, &dialog);
        QDialogButtonBox buttons(QDialogButtonBox::Ok, &dialog);
        dialog.setWindowTitle(sTitle);
        dialog.setProperty("dieUpdateDialogText", sText);
        label.setWordWrap(true);
        layout.addWidget(&label);
        layout.addWidget(&buttons);
        QObject::connect(&buttons, SIGNAL(accepted()), &dialog, SLOT(accept()));
        dialog.exec();
        return;
    }
    QMessageBox messageBox(icon, sTitle, sText, QMessageBox::Ok, pParent);
    messageBox.exec();
}

GuiMainWindow::GuiMainWindow(QWidget *pParent)
    : QMainWindow(pParent),
      ui(new Ui::GuiMainWindow),
      m_pUpdateProcess(nullptr),
      m_pUpdateProgress(nullptr),
      m_bUpdateCancelled(false),
      m_bScanRunning(false)
{
    ui->setupUi(this);

#ifdef USE_XSIMD
    xsimd_init();
#endif

#ifdef USE_YARA
    XYara::initialize();
#endif

    XOptions::registerCodecs();

    XOptions::adjustToolButton(ui->toolButtonAbout, XOptions::ICONTYPE_INFO);
    XOptions::adjustToolButton(ui->toolButtonOptions, XOptions::ICONTYPE_OPTION);
    XOptions::adjustToolButton(ui->toolButtonDemangle, XOptions::ICONTYPE_DEMANGLE);
    XOptions::adjustToolButton(ui->toolButtonExit, XOptions::ICONTYPE_EXIT);
    XOptions::adjustToolButton(ui->toolButtonOpenFile, XOptions::ICONTYPE_OPEN, Qt::ToolButtonIconOnly);
    XOptions::adjustToolButton(ui->toolButtonShortcuts, XOptions::ICONTYPE_SHORTCUT);
    XOptions::adjustToolButton(ui->toolButtonRecentFiles, XOptions::ICONTYPE_LIST, Qt::ToolButtonIconOnly);

    ui->toolButtonAbout->setToolTip(tr("About"));
    ui->toolButtonOptions->setToolTip(tr("Options"));
    ui->toolButtonDemangle->setToolTip(tr("Demangle"));
    ui->toolButtonUpdateDatabase->setToolTip(tr("Update database"));
    ui->toolButtonExit->setToolTip(tr("Exit"));
    ui->toolButtonOpenFile->setToolTip(tr("Open file"));
    ui->toolButtonShortcuts->setToolTip(tr("Shortcuts"));
    ui->toolButtonRecentFiles->setToolTip(tr("Recent files"));
    ui->lineEditFileName->setToolTip(tr("File name"));
    ui->lineEditFileName->setClearButtonEnabled(true);
    ui->checkBoxAdvanced->setToolTip(tr("Advanced"));

    connect(ui->widgetFormats, SIGNAL(scanStarted()), this, SLOT(databaseScanStarted()));
    connect(ui->widgetFormats, SIGNAL(scanFinished()), this, SLOT(databaseScanFinished()));

    setWindowTitle(XOptions::getTitle(X_APPLICATIONDISPLAYNAME, X_APPLICATIONVERSION));

    setAcceptDrops(true);

    g_xOptions.setName(X_OPTIONSFILE);

#ifdef Q_OS_WIN
    g_xOptions.addID(XOptions::ID_VIEW_QSS, "orange_fix");
#else
    g_xOptions.addID(XOptions::ID_VIEW_QSS, "");
#endif
    g_xOptions.addID(XOptions::ID_VIEW_ADVANCED, false);
    g_xOptions.addID(XOptions::ID_VIEW_SIZES, "");
    g_xOptions.addID(XOptions::ID_VIEW_STYLE, "Fusion");
    g_xOptions.addID(XOptions::ID_VIEW_COLORSCHEME, "");
    g_xOptions.addID(XOptions::ID_VIEW_LANG, "System");
    g_xOptions.addID(XOptions::ID_VIEW_FONT_CONTROLS, XOptions::getDefaultFont().toString());
    g_xOptions.addID(XOptions::ID_VIEW_FONT_TABLEVIEWS, XOptions::getMonoFont().toString());
    g_xOptions.addID(XOptions::ID_VIEW_FONT_TREEVIEWS, XOptions::getDefaultFont().toString());
    g_xOptions.addID(XOptions::ID_VIEW_FONT_TEXTEDITS, XOptions::getMonoFont().toString());
    g_xOptions.addID(XOptions::ID_VIEW_STAYONTOP, false);
    g_xOptions.addID(XOptions::ID_VIEW_SINGLEAPPLICATION, false);
    g_xOptions.addID(XOptions::ID_FILE_SAVELASTDIRECTORY, true);
    g_xOptions.addID(XOptions::ID_FILE_SAVEBACKUP, true);
    g_xOptions.addID(XOptions::ID_FILE_SAVERECENTFILES, true);
#ifdef Q_OS_WIN
    if (!g_xOptions.isNative()) {
        g_xOptions.addID(XOptions::ID_FILE_CONTEXT, "*");
    }
#endif

    g_xOptions.addID(XOptions::ID_FEATURE_READBUFFERSIZE, 8 * 1024);
    g_xOptions.addID(XOptions::ID_FEATURE_FILEBUFFERSIZE, 2 * 1024 * 1024);

#ifdef USE_XSIMD
#ifdef Q_PROCESSOR_X86
    g_xOptions.addID(XOptions::ID_FEATURE_SSE2, true);
    g_xOptions.addID(XOptions::ID_FEATURE_AVX2, true);
#endif
#endif

    g_xOptions.addID(XOptions::ID_SCAN_ENGINE_DIE_ENABLED, true);
    g_xOptions.addID(XOptions::ID_SCAN_ENGINE_NFD_ENABLED, true);
#ifdef USE_PEID
    g_xOptions.addID(XOptions::ID_SCAN_ENGINE_PEID_ENABLED, true);
#endif
#ifdef USE_YARA
    g_xOptions.addID(XOptions::ID_SCAN_ENGINE_YARA_ENABLED, true);
#endif

    XScanEngineOptionsWidget::setDefaultValues(&g_xOptions);
    SearchSignaturesOptionsWidget::setDefaultValues(&g_xOptions);
    XHexViewOptionsWidget::setDefaultValues(&g_xOptions);
    XDisasmViewOptionsWidget::setDefaultValues(&g_xOptions);
    XOnlineToolsOptionsWidget::setDefaultValues(&g_xOptions);
    XInfoDBOptionsWidget::setDefaultValues(&g_xOptions);

    g_xOptions.addID(XOptions::ID_SCAN_ENGINE, "auto");

    g_xOptions.load();
    _applyUserDatabase(&g_xOptions);
#if defined(Q_OS_WIN) && defined(X_BUILD_INSTALL)
    checkMsixResources();
#endif
    g_xShortcuts.setName(X_SHORTCUTSFILE);
    g_xShortcuts.setNative(g_xOptions.isNative(), g_xOptions.getApplicationDataPath());

    g_xShortcuts.addId(X_ID_FILE_OPEN);
    g_xShortcuts.addId(X_ID_FILE_EXIT);
    g_xShortcuts.addId(X_ID_VIEW_FULLSCREEN);

    g_xShortcuts.addGroup(XShortcuts::GROUPID_HEX);
    g_xShortcuts.addGroup(XShortcuts::GROUPID_DISASM);
    g_xShortcuts.addGroup(XShortcuts::GROUPID_TABLE);
    g_xShortcuts.load();

    ui->widgetFormats->setGlobal(&g_xShortcuts, &g_xOptions);

    connect(&g_xOptions, SIGNAL(openFile(QString)), this, SLOT(_process(QString)));
    connect(&g_xOptions, SIGNAL(errorMessage(QString)), this, SLOT(errorMessageSlot(QString)));

    g_pRecentFilesMenu = g_xOptions.createRecentFilesMenu(this);

    ui->toolButtonRecentFiles->setEnabled(g_xOptions.getRecentFiles().count());

    adjustView();
    memset(shortCuts, 0, sizeof shortCuts);
    updateShortcuts();

    bool bIsAdvanced = g_xOptions.getValue(XOptions::ID_VIEW_ADVANCED).toBool();

    // Apply the saved value to the checkbox and to the widgets in one place. This used to
    // be split: setAdvanced() was called directly only for the "off" case and the "on" case
    // was left to setChecked() emitting toggled(). That worked, but only for as long as the
    // checkbox default in the .ui stayed unchecked - the two branches covered different
    // halves of the same decision.
    const bool bBlocked = ui->checkBoxAdvanced->blockSignals(true);
    ui->checkBoxAdvanced->setChecked(bIsAdvanced);
    ui->checkBoxAdvanced->blockSignals(bBlocked);

    setAdvanced(bIsAdvanced);

    {
        QByteArray baGeometry = g_xOptions.getSizeRecord("MainWindow");

        if (!baGeometry.isEmpty()) {
            restoreGeometry(baGeometry);
        }
    }
}

GuiMainWindow::~GuiMainWindow()
{
    if (m_pUpdateProcess && (m_pUpdateProcess->state() != QProcess::NotRunning)) {
        m_pUpdateProcess->kill();
        m_pUpdateProcess->waitForFinished();
    }

    g_xOptions.setValue(XOptions::ID_VIEW_ADVANCED, ui->checkBoxAdvanced->isChecked());

    g_xOptions.save();
    g_xShortcuts.save();

    delete ui;
#ifdef USE_YARA
    XYara::finalize();
#endif
#ifdef USE_XSIMD
    xsimd_cleanup();
#endif
}

void GuiMainWindow::closeEvent(QCloseEvent *pEvent)
{
    // All window/widget sizes go through XOptions (serialized into ID_VIEW_SIZES),
    // so they honor the same native-vs-portable storage as every other option.
    // Saved here rather than in the destructor: the window is still laid out at
    // this point, and ~GuiMainWindow() runs g_xOptions.save() afterwards.
    g_xOptions.setSizeRecord("MainWindow", saveGeometry());

    QMainWindow::closeEvent(pEvent);
}

void GuiMainWindow::on_toolButtonExit_clicked()
{
    exitSlot();
}

void GuiMainWindow::on_toolButtonAbout_clicked()
{
    DialogAbout dialogAbout(this);
    dialogAbout.setGlobal(&g_xShortcuts, &g_xOptions);

    dialogAbout.exec();
}

void GuiMainWindow::on_toolButtonOptions_clicked()
{
    DialogOptions dialogOptions(this, &g_xOptions, XOptions::GROUPID_FILE);
    dialogOptions.setGlobal(&g_xShortcuts, &g_xOptions);

    dialogOptions.exec();

    XOptions::adjustApplicationView(X_APPLICATIONNAME, &g_xOptions);
    adjustView();
    adjustFile();
}

void GuiMainWindow::on_toolButtonDemangle_clicked()
{
    DialogDemangle dialogDemangle(this);
    dialogDemangle.setGlobal(&g_xShortcuts, &g_xOptions);

    dialogDemangle.exec();
}

void GuiMainWindow::on_toolButtonUpdateDatabase_clicked()
{
    if (m_pUpdateProcess || m_bScanRunning || !ui->toolButtonUpdateDatabase->isEnabled()) {
        return;
    }

    QString sProgram = DieUpdater::getProgramPath();
    if (!QFileInfo(sProgram).isFile()) {
        _showUpdateMessage(this, QMessageBox::Critical, tr("Update database"),
                           tr("Cannot find the database updater: %1").arg(sProgram));
        if (qApp->property("dieUpdateSmoke").toBool()) {
            qApp->exit(DieUpdater::CANNOT_RUN);
        }
        return;
    }

    m_pUpdateProgress = new QProgressDialog(tr("Updating the signature database..."), tr("Cancel"), 0, 0, this);
    m_pUpdateProgress->setWindowTitle(tr("Update database"));
    m_pUpdateProgress->setMinimumDuration(0);
    m_pUpdateProgress->setWindowModality(Qt::WindowModal);
    if (QGuiApplication::platformName() != QString("offscreen")) {
        m_pUpdateProgress->show();
    }

    ui->toolButtonUpdateDatabase->setEnabled(false);
    m_bUpdateCancelled = false;
    m_pUpdateProcess = new QProcess(this);
    m_pUpdateProcess->setProcessChannelMode(QProcess::MergedChannels);
    connect(m_pUpdateProcess, SIGNAL(finished(int,QProcess::ExitStatus)), this, SLOT(updateDatabaseFinished(int,QProcess::ExitStatus)));
    connect(m_pUpdateProcess, SIGNAL(errorOccurred(QProcess::ProcessError)), this, SLOT(updateDatabaseError(QProcess::ProcessError)));
    connect(m_pUpdateProgress, SIGNAL(canceled()), this, SLOT(cancelDatabaseUpdate()));
    m_pUpdateProcess->start(sProgram, DieUpdater::getArguments(false, QString(), false));
}

void GuiMainWindow::updateDatabaseFinished(int nExitCode, QProcess::ExitStatus exitStatus)
{
    if (!m_pUpdateProcess) {
        return;
    }
    QString sOutput;
    if (m_pUpdateProcess) {
        sOutput = QString::fromUtf8(m_pUpdateProcess->readAll());
        m_pUpdateProcess->deleteLater();
        m_pUpdateProcess = nullptr;
    }
    if (m_pUpdateProgress) {
        m_pUpdateProgress->close();
        m_pUpdateProgress->deleteLater();
        m_pUpdateProgress = nullptr;
    }
    ui->toolButtonUpdateDatabase->setEnabled(!m_bScanRunning);

    bool bSuccess = !m_bUpdateCancelled && (exitStatus == QProcess::NormalExit) && (nExitCode == 0);
    bool bReloaded = false;
    if (bSuccess) {
        _applyUserDatabase(&g_xOptions);
        ui->widgetFormats->adjustView();
        ui->widgetFormats->reloadData(true);
        bReloaded = true;
    }
    emit databaseUpdateCompleted(bSuccess, bReloaded);

    sOutput.replace(QChar('\r'), QChar('\n'));
    sOutput = sOutput.trimmed();
    if (sOutput.isEmpty()) {
        sOutput = bSuccess ? tr("The database is up to date.") : tr("The database update failed (exit code %1).").arg(nExitCode);
    }

    if (qApp->property("dieUpdateSmoke").toBool()) {
        qApp->exit(m_bUpdateCancelled ? 6 : (bSuccess ? 0 : nExitCode));
    } else if (m_bUpdateCancelled) {
        return;
    } else if (bSuccess) {
        _showUpdateMessage(this, QMessageBox::Information, tr("Update database"), sOutput);
    } else {
        _showUpdateMessage(this, QMessageBox::Critical, tr("Update database"), sOutput);
    }
}

void GuiMainWindow::updateDatabaseError(QProcess::ProcessError error)
{
    if ((error != QProcess::FailedToStart) || !m_pUpdateProcess) {
        return;
    }

    QString sError = tr("Cannot run %1: %2").arg(DieUpdater::getProgramPath(), m_pUpdateProcess->errorString());
    m_pUpdateProcess->deleteLater();
    m_pUpdateProcess = nullptr;
    if (m_pUpdateProgress) {
        m_pUpdateProgress->close();
        m_pUpdateProgress->deleteLater();
        m_pUpdateProgress = nullptr;
    }
    ui->toolButtonUpdateDatabase->setEnabled(!m_bScanRunning);
    emit databaseUpdateCompleted(false, false);

    if (qApp->property("dieUpdateSmoke").toBool()) {
        qApp->exit(m_bUpdateCancelled ? 6 : DieUpdater::CANNOT_RUN);
    } else if (!m_bUpdateCancelled) {
        _showUpdateMessage(this, QMessageBox::Critical, tr("Update database"), sError);
    }
}

void GuiMainWindow::cancelDatabaseUpdate()
{
    if (!m_pUpdateProcess || m_bUpdateCancelled || m_pUpdateProcess->state() == QProcess::NotRunning) {
        return;
    }
    m_bUpdateCancelled = true;
    if (m_pUpdateProgress) {
        m_pUpdateProgress->setCancelButton(nullptr);
    }
    // Before exec the child may still have the parent's signal handlers.
    // Wait for Qt to confirm startup without blocking the GUI thread.
    if (m_pUpdateProcess->state() == QProcess::Starting) {
        connect(m_pUpdateProcess, &QProcess::started, m_pUpdateProcess, &QProcess::terminate);
    } else {
        m_pUpdateProcess->terminate();
    }
}

void GuiMainWindow::databaseScanStarted()
{
    m_bScanRunning = true;
    ui->toolButtonUpdateDatabase->setEnabled(false);
}

void GuiMainWindow::databaseScanFinished()
{
    m_bScanRunning = false;
    ui->toolButtonUpdateDatabase->setEnabled(m_pUpdateProcess == nullptr);
}

QString GuiMainWindow::getCurrentFileName()
{
    return m_sLoadedFileName;
}

void GuiMainWindow::adjustView()
{
    g_xOptions.adjustStayOnTop(this);
    g_xOptions.adjustWidget(this, XOptions::ID_VIEW_FONT_CONTROLS);

    ui->widgetFormats->adjustView();
}

void GuiMainWindow::updateShortcuts()
{
    for (qint32 i = 0; i < __SC_SIZE; i++) {
        if (shortCuts[i]) {
            delete shortCuts[i];
            shortCuts[i] = nullptr;
        }
    }

    shortCuts[SC_OPENFILE] = new QShortcut(g_xShortcuts.getShortcut(X_ID_FILE_OPEN), this, SLOT(openFileSlot()));
    shortCuts[SC_EXIT] = new QShortcut(g_xShortcuts.getShortcut(X_ID_FILE_EXIT), this, SLOT(exitSlot()));
    shortCuts[SC_FULLSCREEN] = new QShortcut(g_xShortcuts.getShortcut(X_ID_VIEW_FULLSCREEN), this, SLOT(fullScreenSlot()));
}

void GuiMainWindow::adjustFile()
{
    QString sFileName = getCurrentFileName();

    g_xOptions.setLastFileName(sFileName);

    // The edit is narrow and elides long paths; the tooltip is the only place the
    // whole name stays readable.
    ui->lineEditFileName->setToolTip(sFileName.isEmpty() ? tr("File name") : sFileName);

    ui->toolButtonRecentFiles->setEnabled(g_xOptions.getRecentFiles().count());
}

void GuiMainWindow::setAdvanced(bool bState)
{
    if (bState) {
        ui->toolButtonDemangle->show();

    } else {
        ui->toolButtonDemangle->hide();
    }

    ui->widgetFormats->setAdvanced(bState);
}

void GuiMainWindow::errorMessageSlot(const QString &sText)
{
    _showUpdateMessage(this, QMessageBox::Critical, tr("Error"), sText);
}

void GuiMainWindow::_process(const QString &sName)
{
    if (sName.isEmpty()) {
        ui->lineEditFileName->setText(m_sLoadedFileName);
        return;
    }

    // All open requests, including drops and Return in the name edit, arrive here.
    QFileInfo fileInfo(sName);
    QString sError;

    if (!fileInfo.exists()) {
        sError = QString("%1: %2").arg(tr("Cannot find file"), sName);
    } else if (fileInfo.isDir()) {
        sError = QString("%1: %2").arg(tr("Cannot open file"), sName);
    } else if (fileInfo.isFile()) {
        // A sharing violation can prevent opening an existing file. Close the
        // probe before handing off to FormatsWidget. Devices open there directly.
        QFile file(sName);
        if (!file.open(QIODevice::ReadOnly)) {
            sError = QString("%1: %2\n%3").arg(tr("Cannot open file"), sName, file.errorString());
        }
    }

    if (!sError.isEmpty()) {
        ui->lineEditFileName->setText(m_sLoadedFileName);
        errorMessageSlot(sError);
        return;
    }

    m_sLoadedFileName = QDir::toNativeSeparators(sName);
    ui->lineEditFileName->setText(m_sLoadedFileName);
    ui->widgetFormats->setFileName(sName, g_xOptions.isScanAfterOpen());

    adjustFile();
}

static bool _isLocalFileDrag(const QMimeData *pMimeData)
{
    bool bResult = false;

    if (pMimeData->hasUrls()) {
        QList<QUrl> urlList = pMimeData->urls();

        if (urlList.count() && urlList.at(0).isLocalFile() && QFileInfo(urlList.at(0).toLocalFile()).isFile()) {
            bResult = true;
        }
    }

    return bResult;
}

void GuiMainWindow::dragEnterEvent(QDragEnterEvent *event)
{
    // Accepting unconditionally advertised a drop the window cannot service: dropping
    // selected text or a remote URL showed the "copy" cursor and then did nothing.
    if (_isLocalFileDrag(event->mimeData())) {
        event->acceptProposedAction();
    }
}

void GuiMainWindow::dragMoveEvent(QDragMoveEvent *event)
{
    if (_isLocalFileDrag(event->mimeData())) {
        event->acceptProposedAction();
    }
}

void GuiMainWindow::dropEvent(QDropEvent *event)
{
    const QMimeData *mimeData = event->mimeData();

    if (mimeData->hasUrls()) {
        QList<QUrl> urlList = mimeData->urls();

        if (urlList.count()) {
            QString sFileName = urlList.at(0).toLocalFile();

            if (!sFileName.isEmpty()) {
                sFileName = XBinary::convertFileName(sFileName);

                event->acceptProposedAction();

                _process(sFileName);
            }
        }
    }
}

void GuiMainWindow::on_toolButtonOpenFile_clicked()
{
    openFileSlot();
}

void GuiMainWindow::on_toolButtonShortcuts_clicked()
{
    DialogShortcuts dialogShortcuts(this);
    dialogShortcuts.setGlobal(&g_xShortcuts, &g_xOptions);
    dialogShortcuts.setData(&g_xShortcuts);

    dialogShortcuts.exec();

    updateShortcuts();
}

void GuiMainWindow::on_toolButtonRecentFiles_clicked()
{
    g_pRecentFilesMenu->exec(QCursor::pos());

    ui->toolButtonRecentFiles->setEnabled(g_xOptions.getRecentFiles().count());
}

void GuiMainWindow::on_checkBoxAdvanced_toggled(bool bChecked)
{
    setAdvanced(bChecked);
}

void GuiMainWindow::on_lineEditFileName_returnPressed()
{
    QString sFileName = XBinary::convertFileName(ui->lineEditFileName->text());

    _process(sFileName);
}

void GuiMainWindow::exitSlot()
{
    this->close();
}

void GuiMainWindow::openFileSlot()
{
    QString sDirectory = g_xOptions.getLastDirectory();

    QString sFileName = QFileDialog::getOpenFileName(this, tr("Open file") + QString("..."), sDirectory, tr("All files") + QString(" (*)"));

    if (!sFileName.isEmpty()) {
        _process(sFileName);
    }
}

void GuiMainWindow::fullScreenSlot()
{
    // TODO mainWindow->setWindowFlags(Qt::CustomizeWindowHint | Qt::FramelessWindowHint)
    // Ask the window, do not track the state in a member: the window manager can leave
    // full screen without going through this slot (title bar, WM shortcut), after which
    // a cached flag is inverted and the shortcut needs pressing twice to take effect.
    if (isFullScreen()) {
        showNormal();
    } else {
        showFullScreen();
    }
}

#if defined(Q_OS_WIN) && defined(X_BUILD_INSTALL)
void GuiMainWindow::checkMsixResources()
{
    if (g_xOptions.isMsixPackage()) {
        QString localStatePath = g_xOptions.getApplicationDataPath();
        // Check for db directory
        QString dbPath = localStatePath + QDir::separator() + "db";
        bool dbExists = QDir(dbPath).exists();
        // Check for yara_rules directory
        QString yaraPath = localStatePath + QDir::separator() + "yara_rules";
        bool yaraExists = QDir(yaraPath).exists();
        if (!dbExists || !yaraExists) {
            // Resources missing - launch the downloader
            QString missingResources;
            if (!dbExists) missingResources += "Database (db)\n";
            if (!yaraExists) missingResources += "YARA Rules (yara_rules)\n";
            QMessageBox::StandardButton reply =
                QMessageBox::question(this, tr("Missing Resources"),
                                      tr("The following resources are missing from the MSIX package") + QString(":\n\n") + missingResources + QString("\n") + tr("Path") +
                                          QString(": ") + localStatePath + tr("\n\nWould you like to download them now?"),
                                      QMessageBox::Yes | QMessageBox::No);
            if (reply == QMessageBox::Yes) {
                launchResourceDownloader(localStatePath);
            } else {
            }
        } else {
            // Both exist - optionally verify they're not empty
        }
    }
}

void GuiMainWindow::launchResourceDownloader(const QString &targetPath)
{
    XUpdate *updateDialog = new XUpdate(this, targetPath);
    updateDialog->setWindowModality(Qt::ApplicationModal);
    updateDialog->setAttribute(Qt::WA_DeleteOnClose);
    updateDialog->show();
}
#endif  // Q_OS_WIN && X_BUILD_INSTALL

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
#include "litemainwindow.h"

#include <QFileInfo>

#include "ui_litemainwindow.h"

LiteMainWindow::LiteMainWindow(QWidget *pParent) : QMainWindow(pParent), ui(new Ui::LiteMainWindow)
{
    ui->setupUi(this);

    g_bInit = false;

    XOptions::registerCodecs();

    setWindowTitle(XOptions::getTitle(X_APPLICATIONDISPLAYNAME, X_APPLICATIONVERSION));

    g_xOptions.setName(X_OPTIONSFILELITE);

    g_xOptions.addID(XOptions::ID_SCAN_FLAG_RECURSIVE, true);
    g_xOptions.addID(XOptions::ID_SCAN_FLAG_DEEP, true);
    g_xOptions.addID(XOptions::ID_SCAN_FLAG_HEURISTIC, false);
    g_xOptions.addID(XOptions::ID_SCAN_FLAG_VERBOSE, true);
    g_xOptions.addID(XOptions::ID_SCAN_FLAG_ALLTYPES, false);
    g_xOptions.addID(XOptions::ID_SCAN_DIE_DATABASE_MAIN_PATH, "$data/db");
    g_xOptions.addID(XOptions::ID_SCAN_DIE_DATABASE_CUSTOM_PATH, "$data/db_custom");
    g_xOptions.addID(XOptions::ID_SCAN_DIE_DATABASE_CUSTOM_ENABLED, false);

    g_xOptions.load();

    ui->comboBoxFlags->setData(XScanEngine::getScanFlags(), XComboBoxEx::CBTYPE_FLAGS, 0, tr("Flags"));
    ui->comboBoxFlags->setValue(XScanEngine::getScanFlagsFromGlobalOptions(&g_xOptions));

    ui->comboBoxDatabases->setData(XScanEngine::getDatabases(), XComboBoxEx::CBTYPE_FLAGS, 0, tr("Databases"));
    ui->comboBoxDatabases->setValue(XScanEngine::getDatabasesFromGlobalOptions(&g_xOptions));

    ui->comboBoxDatabases->setItemEnabled(1, false);
    connect(ui->comboBoxDatabases, &XComboBoxEx::valueChanged, this, [this]() { g_bInit = false; });

    setAcceptDrops(true);
    installEventFilter(this);

    XOptions::setMonoFont(ui->plainTextEditResult);

    g_pDieScript = new DiE_Script;

    if (QCoreApplication::arguments().count() > 1) {
        QString sFileName = QCoreApplication::arguments().at(1);

        processFile(sFileName);
    }
}

LiteMainWindow::~LiteMainWindow()
{
    XScanEngine::setScanFlagsToGlobalOptions(&g_xOptions, ui->comboBoxFlags->getValue().toULongLong());
    XScanEngine::setDatabasesToGlobalOptions(&g_xOptions, ui->comboBoxDatabases->getValue().toULongLong());

    g_xOptions.save();

    delete ui;
    delete g_pDieScript;
}

void LiteMainWindow::processFile(const QString &sFileName)
{
    ui->lineEditFileName->setText(QDir::toNativeSeparators(sFileName));
    ui->comboBoxType->clear();
    process();
}

void LiteMainWindow::on_pushButtonScan_clicked()
{
    if (ui->lineEditFileName->isModified()) {
        processFile(ui->lineEditFileName->text().trimmed());
    } else {
        process();
    }
}

void LiteMainWindow::on_pushButtonExit_clicked()
{
    this->close();
}

void LiteMainWindow::on_pushButtonOpenFile_clicked()
{
    QString sDirectory = "";  // mb TODO

    QString sFileName = QFileDialog::getOpenFileName(this, tr("Open file") + QString("..."), sDirectory, tr("All files") + QString(" (*)"));

    if (!sFileName.isEmpty()) {
        processFile(sFileName);
    }
}

void LiteMainWindow::process()
{
    QString _sFileName = ui->lineEditFileName->text().trimmed();

    ui->plainTextEditResult->clear();
    ui->labelScanTime->clear();

    if (_sFileName != "") {
        QFileInfo fileInfo(_sFileName);
        if (!fileInfo.exists() || fileInfo.isDir()) {
            ui->comboBoxType->clear();
            QString sError = fileInfo.exists() ? tr("Cannot open file") : tr("Cannot find file");
            ui->plainTextEditResult->setPlainText(QString("%1: %2").arg(sError, _sFileName));
            return;
        }

        if (ui->comboBoxType->count() == 0) {
            XFormats::setFileTypeComboBox(XBinary::FT_UNKNOWN, _sFileName, ui->comboBoxType);
        }

        XScanEngine::SCAN_OPTIONS scanOptions = {};

        scanOptions.bShowType = true;
        scanOptions.bShowVersion = true;
        scanOptions.bShowInfo = true;
        scanOptions.fileType = (XBinary::FT)(ui->comboBoxType->currentData().toInt());
        scanOptions.sMainDatabasePath = g_xOptions.getValue(XOptions::ID_SCAN_DIE_DATABASE_MAIN_PATH).toString();
        scanOptions.sCustomDatabasePath = g_xOptions.getValue(XOptions::ID_SCAN_DIE_DATABASE_CUSTOM_PATH).toString();

        XScanEngine::setScanFlags(&scanOptions, ui->comboBoxFlags->getValue().toULongLong());
        XScanEngine::setDatabases(&scanOptions, ui->comboBoxDatabases->getValue().toULongLong());

        XBinary::PDSTRUCT pdStruct = XBinary::createPdStruct();
        if (!g_bInit) {
            g_bInit = g_pDieScript->loadDatabase(&scanOptions, &pdStruct);
        }

        XScanEngine::SCAN_RESULT scanResult = g_pDieScript->scanFile(_sFileName, &scanOptions, &pdStruct);

        ScanItemModel model(&scanOptions, &(scanResult.listRecords), 1, nullptr);

        ui->plainTextEditResult->setPlainText(model.toFormattedString());

        ui->labelScanTime->setText(QString("%1 %2").arg(scanResult.nScanTime).arg(tr("msec")));
    }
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

void LiteMainWindow::dragEnterEvent(QDragEnterEvent *event)
{
    // Accepting unconditionally advertised a drop the window cannot service: dropping
    // selected text or a remote URL showed the "copy" cursor and then did nothing.
    if (_isLocalFileDrag(event->mimeData())) {
        event->acceptProposedAction();
    }
}

void LiteMainWindow::dragMoveEvent(QDragMoveEvent *event)
{
    if (_isLocalFileDrag(event->mimeData())) {
        event->acceptProposedAction();
    }
}

void LiteMainWindow::dropEvent(QDropEvent *event)
{
    const QMimeData *mimeData = event->mimeData();

    if (mimeData->hasUrls()) {
        QList<QUrl> urlList = mimeData->urls();

        if (urlList.count()) {
            QString sFileName = urlList.at(0).toLocalFile();

            if (!sFileName.isEmpty()) {
                sFileName = XBinary::convertFileName(sFileName);

                event->acceptProposedAction();

                processFile(sFileName);
            }
        }
    }
}

void LiteMainWindow::keyPressEvent(QKeyEvent *pEvent)
{
    if (pEvent->key() == Qt::Key_Escape) {
        this->close();
    }

    QWidget::keyPressEvent(pEvent);
}

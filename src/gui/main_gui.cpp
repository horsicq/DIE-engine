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
#include <QApplication>
#include <QStyleFactory>
#include <QTimer>

#include "guimainwindow.h"
#include "xsingleapplication.h"

int main(int argc, char *argv[])
{
#if QT_VERSION >= QT_VERSION_CHECK(5, 6, 0) && QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
    // Qt 6 always scales; the attribute is deprecated there and does nothing.
    QCoreApplication::setAttribute(Qt::AA_EnableHighDpiScaling);
#endif
#if QT_VERSION >= QT_VERSION_CHECK(5, 14, 0)
    QApplication::setHighDpiScaleFactorRoundingPolicy(Qt::HighDpiScaleFactorRoundingPolicy::PassThrough);
#endif
    QCoreApplication::setOrganizationName(X_ORGANIZATIONNAME);
    QCoreApplication::setOrganizationDomain(X_ORGANIZATIONDOMAIN);
    QCoreApplication::setApplicationName(X_APPLICATIONNAME);
    QCoreApplication::setApplicationVersion(X_APPLICATIONVERSION);

    if ((argc == 2) && ((QString(argv[1]) == "--version") || (QString(argv[1]) == "-v"))) {
        QString sInfo = QString("%1 v%2").arg(X_APPLICATIONDISPLAYNAME, X_APPLICATIONVERSION);
        printf("%s\n", sInfo.toUtf8().data());

        return 0;
    }

    XSingleApplication app(argc, argv);

    const QStringList listArguments = QCoreApplication::arguments();
    const bool bUpdateSmoke = listArguments.contains(QString("--smoke-update"));
    app.setProperty("dieUpdateSmoke", bUpdateSmoke);

    app.setProperty("dataPathAlt0", "/opt/detect-it-easy");

#ifdef Q_OS_LINUX
#if QT_VERSION >= QT_VERSION_CHECK(5, 7, 0)
    app.setDesktopFileName("io.github.horsicq.detect-it-easy");
#endif
#endif

#ifndef Q_OS_WIN
    QApplication::setWindowIcon(QIcon(":/images/main.png"));
#endif

    XOptions xOptions;

    xOptions.setName(X_OPTIONSFILE);

#ifdef Q_OS_WIN
    // xOptions.addID(XOptions::ID_VIEW_QSS, "orange_fix");
    xOptions.addID(XOptions::ID_VIEW_QSS, "");
    // xOptions.addID(XOptions::ID_VIEW_SELECTSTYLE, xOptions.isWritable());
    xOptions.addID(XOptions::ID_VIEW_SELECTSTYLE, false);
#else
    xOptions.addID(XOptions::ID_VIEW_QSS, "");
    xOptions.addID(XOptions::ID_VIEW_SELECTSTYLE, false);
#endif
    xOptions.addID(XOptions::ID_VIEW_LANG, "System");
    xOptions.addID(XOptions::ID_VIEW_STYLE, "Fusion");
    xOptions.addID(XOptions::ID_VIEW_COLORSCHEME, "");
    xOptions.addID(XOptions::ID_VIEW_SINGLEAPPLICATION, false);

    xOptions.load();

    if (xOptions.isSingleApplication()) {
        app.enableSingleInstance();
    }

    qint32 nResult = 0;

    if (app.isPrimary()) {
        if (xOptions.getValue(XOptions::ID_VIEW_SELECTSTYLE).toBool()) {
            DialogSelectStyle dialogSelectStyle;
            dialogSelectStyle.exec();
            qint32 nStyleCode = dialogSelectStyle.getStyleCode();

            if (nStyleCode == 2) {
                xOptions.setValue(XOptions::ID_VIEW_QSS, "orange_fix");
                xOptions.setValue(XOptions::ID_VIEW_STYLE, "Fusion");
            } else {
                xOptions.setValue(XOptions::ID_VIEW_QSS, "");
                xOptions.setValue(XOptions::ID_VIEW_STYLE, "Fusion");
            }

            xOptions.setValue(XOptions::ID_VIEW_SELECTSTYLE, false);
        }

        XOptions::adjustApplicationView(X_APPLICATIONNAME, &xOptions);

        xOptions.save();

        GuiMainWindow mainWindow;

        QObject::connect(&app, SIGNAL(messageText(QString)), &mainWindow, SLOT(_process(QString)));

        mainWindow.show();

        if (bUpdateSmoke) {
            QTimer::singleShot(0, &mainWindow, SLOT(on_toolButtonUpdateDatabase_clicked()));
        }

        // The window used to read QCoreApplication::arguments() from its own constructor.
        // argv belongs to main(): a file passed on the command line now arrives through the
        // same slot a second instance uses, against a window that is already on screen.
        if ((listArguments.count() > 1) && !bUpdateSmoke) {
            mainWindow._process(listArguments.at(1));
        }

        nResult = app.exec();
    }

    return nResult;
}

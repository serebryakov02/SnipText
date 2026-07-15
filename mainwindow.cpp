#include "mainwindow.h"
#include "capturesession.h"
#include "ocrservice.h"
#include <QCheckBox>
#include <QClipboard>
#include <QColorDialog>
#include <QCoreApplication>
#include <QDateTime>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QFileDialog>
#include <QFormLayout>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QHotkey>
#include <QIcon>
#include <QImage>
#include <QKeySequenceEdit>
#include <QLineEdit>
#include <QMessageBox>
#include <QPixmap>
#include <QPushButton>
#include <QSettings>
#include <QStandardPaths>

#ifndef SNIPTEXT_OCR_LANGUAGE_SPEC
#define SNIPTEXT_OCR_LANGUAGE_SPEC "eng"
#endif

static QString bundledTessdataPath()
{
    const QDir executableDirectory(QCoreApplication::applicationDirPath());
    return QDir::cleanPath(executableDirectory.filePath(QStringLiteral("../Resources/tessdata")));
}

static QString desktopSavePath()
{
    QString path = QStandardPaths::writableLocation(QStandardPaths::DesktopLocation);
    if (path.isEmpty())
        path = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
    if (path.isEmpty())
        path = QDir::currentPath();
    return path;
}

void MainWindow::initGUI()
{
    auto *cw = new QWidget(this);
    setCentralWidget(cw);

    auto *layout = new QFormLayout(cw);

    auto *colorButton = new QPushButton(tr("Choose…"), cw);
    const auto updateColorButton = [colorButton](const QColor &color) {
        QPixmap swatch(18, 18);
        swatch.fill(color);
        colorButton->setIcon(QIcon(swatch));
    };
    updateColorButton(m_color);
    layout->addRow(tr("Overlay color:"), colorButton);

    auto *saveScreenshotCheck = new QCheckBox(tr("Also save screenshot"), cw);
    saveScreenshotCheck->setChecked(m_saveScreenshot);
    layout->addRow(QString(), saveScreenshotCheck);

    auto *folderRow = new QWidget(cw);
    auto *folderLayout = new QHBoxLayout(folderRow);
    folderLayout->setContentsMargins(0, 0, 0, 0);
    auto *folderPath = new QLineEdit(m_dir, folderRow);
    folderPath->setReadOnly(true);
    folderPath->setMinimumWidth(280);
    folderPath->setCursorPosition(0);
    auto *folderButton = new QPushButton(tr("Choose…"), folderRow);
    folderLayout->addWidget(folderPath, 1);
    folderLayout->addWidget(folderButton);
    folderPath->setEnabled(m_saveScreenshot);
    folderButton->setEnabled(m_saveScreenshot);
    layout->addRow(tr("Screenshot folder:"), folderRow);

    auto *multiAreaCheck = new QCheckBox(tr("Capture multiple areas"), cw);
    multiAreaCheck->setChecked(m_captureMultipleAreas);
    layout->addRow(QString(), multiAreaCheck);

    auto *shortcutRow = new QWidget(cw);
    auto *shortcutLayout = new QHBoxLayout(shortcutRow);
    shortcutLayout->setContentsMargins(0, 0, 0, 0);
    auto *shortcutValue = new QLineEdit(shortcutRow);
    shortcutValue->setReadOnly(true);
    shortcutValue->setText(
        QKeySequence(m_captureShortcut).toString(QKeySequence::NativeText));
    auto *shortcutButton = new QPushButton(tr("Change…"), shortcutRow);
    shortcutLayout->addWidget(shortcutValue, 1);
    shortcutLayout->addWidget(shortcutButton);
    layout->addRow(tr("Capture shortcut:"), shortcutRow);

    m_shortcutHandler = new QHotkey(QKeySequence(m_captureShortcut), true, this);
    connect(m_shortcutHandler, &QHotkey::activated,
            this, &MainWindow::startCapture);

    connect(colorButton, &QPushButton::clicked, this, [this, updateColorButton]() {
        const QColor chosen = QColorDialog::getColor(
            m_color, this, tr("Choose Overlay Color"));
        if (!chosen.isValid())
            return;

        m_color = chosen;
        updateColorButton(m_color);
        m_settings->setValue("overlayColor", m_color);
    });

    connect(saveScreenshotCheck, &QCheckBox::toggled,
            this, [this, folderPath, folderButton](bool on) {
        m_saveScreenshot = on;
        folderPath->setEnabled(on);
        folderButton->setEnabled(on);
        m_settings->setValue("alsoSaveScreenshot", m_saveScreenshot);
    });

    connect(folderButton, &QPushButton::clicked, this, [this, folderPath]() {
        const QString dir = QFileDialog::getExistingDirectory(
            this, tr("Choose Screenshot Folder"), m_dir);
        if (dir.isEmpty())
            return;

        m_dir = dir;
        folderPath->setText(m_dir);
        folderPath->setCursorPosition(0);
        m_settings->setValue("saveFolderPath", m_dir);
    });

    connect(multiAreaCheck, &QCheckBox::toggled, this, [this](bool on) {
        m_captureMultipleAreas = on;
        m_settings->setValue("multiCaptureEnabled", m_captureMultipleAreas);
    });

    connect(shortcutButton, &QPushButton::clicked, this, [this, shortcutValue]() {
        QDialog dialog(this);
        dialog.setWindowTitle(tr("Capture Shortcut"));

        auto *layout = new QFormLayout(&dialog);
        auto *keyEdit = new QKeySequenceEdit(QKeySequence(m_captureShortcut), &dialog);
        keyEdit->setMaximumSequenceLength(1);
        layout->addRow(tr("Shortcut:"), keyEdit);

        auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel,
                                            Qt::Horizontal,
                                            &dialog);
        layout->addWidget(buttons);

        connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
        connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);

        if (dialog.exec() != QDialog::Accepted)
            return;

        const QKeySequence seq = keyEdit->keySequence();
        if (seq.isEmpty())
            return;

        const QKeySequence currentShortcut(m_captureShortcut);
        if (!m_shortcutHandler->setShortcut(seq, true)) {
            const bool restored = m_shortcutHandler->setShortcut(currentShortcut, true);
            QMessageBox::warning(
                this,
                tr("Shortcut unavailable"),
                restored
                    ? tr("%1 could not be registered. It may already be in use by another "
                         "application or by macOS. Your current shortcut remains active.")
                          .arg(seq.toString(QKeySequence::NativeText))
                    : tr("%1 could not be registered, and SnipText could not restore the "
                         "previous shortcut. Choose another shortcut and try again.")
                          .arg(seq.toString(QKeySequence::NativeText)));
            return;
        }

        m_captureShortcut = seq.toString(QKeySequence::NativeText);
        shortcutValue->setText(m_captureShortcut);
        m_settings->setValue("captureShortcut", m_captureShortcut);
    });

    setWindowTitle(tr("Settings"));
    adjustSize();
    setFixedSize(sizeHint());
}

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , m_ocrService(new OcrService)
    , m_color(QColor("red"))
    , m_saveScreenshot(true)
    , m_captureMultipleAreas(false)
    , m_shortcutHandler(nullptr)
    , m_settings(new QSettings("MySoft", "SnipText", this))
{
    m_dir = desktopSavePath();

    if (m_settings) {
        const QColor color = m_settings->value("overlayColor").value<QColor>();
        if (color.isValid())
            m_color = color;

        const QString storedDir = m_settings->value("saveFolderPath").toString();
        if (!storedDir.isEmpty())
            m_dir = storedDir;

        if (m_settings->contains("alsoSaveScreenshot"))
            m_saveScreenshot = m_settings->value("alsoSaveScreenshot").toBool();

        if (m_settings->contains("multiCaptureEnabled"))
            m_captureMultipleAreas = m_settings->value("multiCaptureEnabled").toBool();

        m_captureShortcut = m_settings->value("captureShortcut", QStringLiteral("Ctrl+Shift+S")).toString();
    }
    if (m_captureShortcut.isEmpty())
        m_captureShortcut = QStringLiteral("Ctrl+Shift+S");

    initGUI();
    if (!m_shortcutHandler->isRegistered()) {
        QMessageBox::warning(this,
                             tr("Capture shortcut unavailable"),
                             tr("%1 could not be registered. It may already be in use by "
                                "another application or by macOS. Choose a different "
                                "shortcut from Settings.")
                                 .arg(QKeySequence(m_captureShortcut)
                                          .toString(QKeySequence::NativeText)));
    }

    const QString tessdataPath = bundledTessdataPath();
    const QString languages = QString::fromUtf8(SNIPTEXT_OCR_LANGUAGE_SPEC);
    QString ocrError;
    if (!m_ocrService->initialize(tessdataPath, languages, &ocrError)) {
        QMessageBox::warning(this,
                             tr("OCR unavailable"),
                             tr("SnipText can still capture screenshots, but text recognition is unavailable.\n\n%1")
                                 .arg(ocrError));
    }
}

MainWindow::~MainWindow()
{
    delete m_ocrService;
    m_ocrService = nullptr;
}

void MainWindow::startCapture()
{
    if (m_activeCaptureSession)
        return;

    m_activeCaptureSession = createCaptureSession();
    if (!m_activeCaptureSession)
        return;

    if (m_captureMultipleAreas)
        m_multiCaptureTexts.clear();

    m_activeCaptureSession->start();
}

void MainWindow::processCapturedImage(const QImage &image, bool multiCapture)
{
    QString text;
    if (m_ocrService && m_ocrService->isReady())
        text = m_ocrService->extractText(image);

    if (!text.isEmpty()) {
        if (multiCapture) {
            m_multiCaptureTexts.append(text);
        } else {
            if (QClipboard *cb = QGuiApplication::clipboard())
                cb->setText(text, QClipboard::Clipboard);
        }
    }

    if (m_saveScreenshot)
        saveScreenshot(image);
}

void MainWindow::finalizeMultiCapture()
{
    if (m_multiCaptureTexts.isEmpty())
        return;

    const QString finalText = m_multiCaptureTexts.join("\n\n");
    m_multiCaptureTexts.clear();

    if (finalText.isEmpty())
        return;

    if (QClipboard *cb = QGuiApplication::clipboard())
        cb->setText(finalText, QClipboard::Clipboard);
}

void MainWindow::saveScreenshot(const QImage &image)
{
    const QString fileName =
        QString("snip_%1.png").arg(QDateTime::currentDateTime().toString("yyyyMMdd_HHmmss"));
    QDir dir(m_dir);
    if (!dir.exists())
        dir.mkpath(".");
    const QString filePath = dir.filePath(fileName);

    if (!image.save(filePath, "PNG")) {
        QMessageBox::critical(this, tr("Error"),
                              tr("Failed to save screenshot to:\n%1").arg(filePath));
    }
}

void MainWindow::handleCaptureError(const QString &errorMessage, bool fatal)
{
    if (errorMessage.isEmpty())
        return;

    if (fatal)
        QMessageBox::critical(this, tr("Error"), errorMessage);
    else
        QMessageBox::warning(this, tr("Warning"), errorMessage);
}

CaptureSession *MainWindow::createCaptureSession()
{
    auto *session = new CaptureSession(this);
    session->setOverlayColor(m_color);
    session->setCaptureDelay(m_captureDelayMs);
    session->setMultiSelectionEnabled(m_captureMultipleAreas);

    connect(session, &CaptureSession::captureReady,
            this, [this, session](const QImage &image) {
                const bool multi = session->multiSelectionEnabled();
                processCapturedImage(image, multi);
                if (!multi)
                    session->deleteLater();
            });

    connect(session, &CaptureSession::captureFailed,
            this, [this, session](const QString &error, bool fatal) {
                if (session->multiSelectionEnabled())
                    m_multiCaptureTexts.clear();
                session->deleteLater();
                handleCaptureError(error, fatal);
            });

    connect(session, &CaptureSession::multiCaptureFinished,
            this, [this, session]() {
                finalizeMultiCapture();
                session->deleteLater();
            });

    return session;
}

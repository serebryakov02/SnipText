#include "mainwindow.h"
#include "capturesession.h"
#include "ocrservice.h"
#include <QPushButton>
#include <QVBoxLayout>
#include <QCoreApplication>
#include <QGuiApplication>
#include <QMessageBox>
#include <QStandardPaths>
#include <QDir>
#include <QClipboard>
#include <QMenuBar>
#include <QAction>
#include <QColorDialog>
#include <QFileDialog>
#include <QImage>
#include <QDateTime>
#include <QSettings>
#include <QShortcut>
#include <QInputDialog>
#include <QLineEdit>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QKeySequenceEdit>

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

    m_captureTextBtn = new QPushButton(tr("Capture Text"), cw);

    auto *layout = new QVBoxLayout;
    layout->addWidget(m_captureTextBtn, 0, Qt::AlignCenter);
    layout->addStretch(1);
    cw->setLayout(layout);

    connect(m_captureTextBtn, &QPushButton::clicked,
            this, &MainWindow::startCapture);

    m_shortcutHandler = new QShortcut(QKeySequence(m_captureShortcut), this);
    connect(m_shortcutHandler, &QShortcut::activated,
            this, &MainWindow::startCapture);

    auto settingsMenu = menuBar()->addMenu(tr("Settings"));

    auto colorAct = new QAction(tr("Choose Overlay Color..."), this);
    connect(colorAct, &QAction::triggered, this, [this](){
        const QColor chosen = QColorDialog::getColor(m_color, this);
        if (!chosen.isValid())
            return;

        m_color = chosen;
        m_settings->setValue("overlayColor", m_color);
    });
    auto saveScreenshotAct = new QAction(tr("Also Save Screenshot"), this);
    saveScreenshotAct->setCheckable(true);
    saveScreenshotAct->setChecked(m_saveScreenshot);

    auto selectFolderAct = new QAction(tr("Change Screenshot Save Folder..."), this);
    selectFolderAct->setEnabled(m_saveScreenshot);
    connect(selectFolderAct, &QAction::triggered, this, [this](){
        const QString dir = QFileDialog::getExistingDirectory(this, {}, m_dir);
        if (dir.isEmpty())
            return;

        m_dir = dir;
        m_settings->setValue("saveFolderPath", m_dir);
    });
    auto multiAreaAct = new QAction(tr("Capture Multiple Areas"), this);
    multiAreaAct->setCheckable(true);
    multiAreaAct->setChecked(m_captureMultipleAreas);
    connect(multiAreaAct, &QAction::toggled, this, [this](bool on){
        m_captureMultipleAreas = on;
        m_settings->setValue("multiCaptureEnabled", m_captureMultipleAreas);
    });
    auto shortcutAct = new QAction(tr("Change Capture Shortcut..."), this);
    connect(shortcutAct, &QAction::triggered, this, [this]() {
        QDialog dialog(this);
        dialog.setWindowTitle(tr("Capture Shortcut"));

        auto *layout = new QFormLayout(&dialog);
        auto *keyEdit = new QKeySequenceEdit(QKeySequence(m_captureShortcut), &dialog);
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

        m_captureShortcut = seq.toString(QKeySequence::NativeText);
        if (m_shortcutHandler)
            m_shortcutHandler->setKey(seq);
        m_settings->setValue("captureShortcut", m_captureShortcut);
    });
    m_settingsActions = {
        colorAct,
        saveScreenshotAct,
        selectFolderAct,
        multiAreaAct,
        shortcutAct,
    };
    populateSettingsMenu(settingsMenu);

    // This connect() is placed below the action definition because it should go into
    // the menu first, but we also need to access an action that is defined after it in the slot.
    connect(saveScreenshotAct, &QAction::toggled, this, [this, selectFolderAct](bool on){
        m_saveScreenshot = on;
        selectFolderAct->setEnabled(on);
        m_settings->setValue("alsoSaveScreenshot", m_saveScreenshot);
    });

    setWindowTitle("SnipText");
}

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , m_captureTextBtn(nullptr)
    , m_color(QColor("red"))
    , m_saveScreenshot(true)
    , m_captureMultipleAreas(false)
    , m_shortcutHandler(nullptr)
    , m_ocrService(new OcrService)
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

void MainWindow::populateSettingsMenu(QMenu *menu) const
{
    if (!menu)
        return;

    for (QAction *action : m_settingsActions)
        menu->addAction(action);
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

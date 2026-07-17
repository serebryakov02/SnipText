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
#include <QFrame>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QHotkey>
#include <QImage>
#include <QKeySequenceEdit>
#include <QLabel>
#include <QMessageBox>
#include <QPainter>
#include <QPushButton>
#include <QSettings>
#include <QStandardPaths>
#include <QVBoxLayout>

#ifndef SNIPTEXT_OCR_LANGUAGE_SPEC
#define SNIPTEXT_OCR_LANGUAGE_SPEC "eng"
#endif

namespace {

class SettingsPanel final : public QFrame
{
public:
    explicit SettingsPanel(QWidget *parent = nullptr)
        : QFrame(parent)
    {
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);

        const QPalette panelPalette = palette();
        QColor background = panelPalette.color(QPalette::Window);
        const bool darkAppearance = background.lightness() < 128;
        background = darkAppearance ? background.lighter(125) : background.darker(103);

        QColor border = panelPalette.color(QPalette::WindowText);
        border.setAlpha(darkAppearance ? 38 : 28);

        painter.setBrush(background);
        painter.setPen(QPen(border, 1));
        painter.drawRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5),
                                10,
                                10);
    }
};

class ColorSwatch final : public QWidget
{
public:
    explicit ColorSwatch(QWidget *parent = nullptr)
        : QWidget(parent)
    {
        setFixedSize(24, 24);
    }

    void setColor(const QColor &color)
    {
        m_color = color;
        setToolTip(color.name(QColor::HexRgb));
        update();
    }

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);

        QColor outline = palette().color(QPalette::WindowText);
        outline.setAlpha(70);
        painter.setPen(QPen(outline, 1));
        painter.setBrush(m_color);
        painter.drawRoundedRect(QRectF(rect()).adjusted(1, 1, -1, -1), 5, 5);
    }

private:
    QColor m_color;
};

struct SettingsRow
{
    QWidget *widget;
    QHBoxLayout *layout;
    QLabel *title;
    QLabel *detail;
};

static SettingsRow createSettingsRow(const QString &title,
                                     const QString &detail,
                                     QWidget *parent)
{
    auto *row = new QWidget(parent);
    auto *rowLayout = new QHBoxLayout(row);
    rowLayout->setContentsMargins(0, 8, 0, 8);
    rowLayout->setSpacing(10);

    auto *textLayout = new QVBoxLayout;
    textLayout->setContentsMargins(0, 0, 0, 0);
    textLayout->setSpacing(1);

    auto *titleLabel = new QLabel(title, row);
    QFont titleFont = titleLabel->font();
    titleFont.setWeight(QFont::DemiBold);
    titleLabel->setFont(titleFont);
    textLayout->addWidget(titleLabel);

    QLabel *detailLabel = nullptr;
    if (!detail.isEmpty()) {
        detailLabel = new QLabel(detail, row);
        QFont detailFont = detailLabel->font();
        if (detailFont.pointSizeF() > 1.0)
            detailFont.setPointSizeF(detailFont.pointSizeF() - 1.0);
        detailLabel->setFont(detailFont);
        detailLabel->setForegroundRole(QPalette::PlaceholderText);
        textLayout->addWidget(detailLabel);
    }

    rowLayout->addLayout(textLayout, 1);
    return {row, rowLayout, titleLabel, detailLabel};
}

static QLabel *createSectionTitle(const QString &title, QWidget *parent)
{
    auto *label = new QLabel(title, parent);
    QFont font = label->font();
    font.setWeight(QFont::DemiBold);
    label->setFont(font);
    return label;
}

static QWidget *createSettingsSeparator(QWidget *parent)
{
    auto *separator = new QWidget(parent);
    separator->setAutoFillBackground(true);
    separator->setBackgroundRole(QPalette::Mid);
    separator->setFixedHeight(1);
    return separator;
}

} // namespace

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
    cw->setMinimumWidth(460);

    auto *layout = new QVBoxLayout(cw);
    layout->setSpacing(0);

    auto *captureTitle = createSectionTitle(tr("Capture"), cw);
    auto *capturePanel = new SettingsPanel(cw);
    capturePanel->setAccessibleName(tr("Capture settings"));
    auto *captureLayout = new QVBoxLayout(capturePanel);
    captureLayout->setContentsMargins(12, 4, 12, 4);
    captureLayout->setSpacing(0);

    const SettingsRow shortcutRow = createSettingsRow(
        tr("Shortcut"), tr("Start a capture from anywhere."), capturePanel);
    auto *shortcutValue = new QLabel(capturePanel);
    shortcutValue->setText(
        QKeySequence(m_captureShortcut).toString(QKeySequence::NativeText));
    shortcutValue->setTextInteractionFlags(Qt::TextSelectableByMouse);
    auto *shortcutButton = new QPushButton(tr("Change…"), capturePanel);
    shortcutRow.title->setBuddy(shortcutButton);
    shortcutRow.layout->addWidget(shortcutValue, 0, Qt::AlignVCenter);
    shortcutRow.layout->addWidget(shortcutButton, 0, Qt::AlignVCenter);
    captureLayout->addWidget(shortcutRow.widget);
    captureLayout->addWidget(createSettingsSeparator(capturePanel));

    const SettingsRow multiAreaRow = createSettingsRow(
        tr("Capture multiple areas"),
        tr("Select several regions in one capture session."),
        capturePanel);
    auto *multiAreaCheck = new QCheckBox(capturePanel);
    multiAreaCheck->setAccessibleName(tr("Capture multiple areas"));
    multiAreaCheck->setChecked(m_captureMultipleAreas);
    multiAreaRow.title->setBuddy(multiAreaCheck);
    multiAreaRow.layout->addWidget(multiAreaCheck, 0, Qt::AlignVCenter);
    captureLayout->addWidget(multiAreaRow.widget);

    auto *screenshotsTitle = createSectionTitle(tr("Screenshots"), cw);
    auto *screenshotsPanel = new SettingsPanel(cw);
    screenshotsPanel->setAccessibleName(tr("Screenshot settings"));
    auto *screenshotsLayout = new QVBoxLayout(screenshotsPanel);
    screenshotsLayout->setContentsMargins(12, 4, 12, 4);
    screenshotsLayout->setSpacing(0);

    const SettingsRow saveScreenshotRow = createSettingsRow(
        tr("Save screenshots"),
        tr("Keep a PNG copy of each capture."),
        screenshotsPanel);
    auto *saveScreenshotCheck = new QCheckBox(screenshotsPanel);
    saveScreenshotCheck->setAccessibleName(tr("Save screenshots"));
    saveScreenshotCheck->setChecked(m_saveScreenshot);
    saveScreenshotRow.title->setBuddy(saveScreenshotCheck);
    saveScreenshotRow.layout->addWidget(saveScreenshotCheck, 0, Qt::AlignVCenter);
    screenshotsLayout->addWidget(saveScreenshotRow.widget);
    screenshotsLayout->addWidget(createSettingsSeparator(screenshotsPanel));

    const SettingsRow folderRow = createSettingsRow(tr("Folder"), m_dir, screenshotsPanel);
    const auto updateFolderPath = [folderDetail = folderRow.detail](const QString &path) {
        folderDetail->setText(
            folderDetail->fontMetrics().elidedText(path, Qt::ElideMiddle, 270));
        folderDetail->setToolTip(path);
    };
    updateFolderPath(m_dir);
    auto *folderButton = new QPushButton(tr("Choose…"), screenshotsPanel);
    folderRow.title->setBuddy(folderButton);
    folderRow.layout->addWidget(folderButton, 0, Qt::AlignVCenter);
    folderRow.widget->setEnabled(m_saveScreenshot);
    screenshotsLayout->addWidget(folderRow.widget);

    auto *appearanceTitle = createSectionTitle(tr("Appearance"), cw);
    auto *appearancePanel = new SettingsPanel(cw);
    appearancePanel->setAccessibleName(tr("Appearance settings"));
    auto *appearanceLayout = new QVBoxLayout(appearancePanel);
    appearanceLayout->setContentsMargins(12, 4, 12, 4);
    appearanceLayout->setSpacing(0);

    const SettingsRow colorRow = createSettingsRow(
        tr("Overlay color"), tr("Color used while selecting an area."), appearancePanel);
    auto *colorSwatch = new ColorSwatch(appearancePanel);
    colorSwatch->setAccessibleName(tr("Current overlay color"));
    colorSwatch->setColor(m_color);
    auto *colorButton = new QPushButton(tr("Choose…"), appearancePanel);
    colorRow.title->setBuddy(colorButton);
    colorRow.layout->addWidget(colorSwatch, 0, Qt::AlignVCenter);
    colorRow.layout->addWidget(colorButton, 0, Qt::AlignVCenter);
    appearanceLayout->addWidget(colorRow.widget);

    layout->addWidget(captureTitle);
    layout->addSpacing(6);
    layout->addWidget(capturePanel);
    layout->addSpacing(16);
    layout->addWidget(screenshotsTitle);
    layout->addSpacing(6);
    layout->addWidget(screenshotsPanel);
    layout->addSpacing(16);
    layout->addWidget(appearanceTitle);
    layout->addSpacing(6);
    layout->addWidget(appearancePanel);

    m_shortcutHandler = new QHotkey(QKeySequence(m_captureShortcut), true, this);
    connect(m_shortcutHandler, &QHotkey::activated,
            this, &MainWindow::startCapture);

    connect(colorButton, &QPushButton::clicked, this, [this, colorSwatch]() {
        const QColor chosen = QColorDialog::getColor(
            m_color, this, tr("Choose Overlay Color"));
        if (!chosen.isValid())
            return;

        m_color = chosen;
        colorSwatch->setColor(m_color);
        m_settings->setValue("overlayColor", m_color);
    });

    connect(saveScreenshotCheck, &QCheckBox::toggled,
            this, [this, folderWidget = folderRow.widget](bool on) {
        m_saveScreenshot = on;
        folderWidget->setEnabled(on);
        m_settings->setValue("alsoSaveScreenshot", m_saveScreenshot);
    });

    connect(folderButton, &QPushButton::clicked, this, [this, updateFolderPath]() {
        const QString dir = QFileDialog::getExistingDirectory(
            this, tr("Choose Screenshot Folder"), m_dir);
        if (dir.isEmpty())
            return;

        m_dir = dir;
        updateFolderPath(m_dir);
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

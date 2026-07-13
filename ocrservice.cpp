#include "ocrservice.h"

#include <QDir>
#include <QFileInfo>
#include <QImage>
#include <QStringList>

#include <tesseract/baseapi.h>

class OcrService::Impl
{
public:
    std::unique_ptr<tesseract::TessBaseAPI> api;
};

OcrService::OcrService()
    : m_impl(std::make_unique<Impl>())
{
}

OcrService::~OcrService() = default;

bool OcrService::initialize(const QString &dataPath,
                            const QString &language,
                            QString *errorMessage)
{
    m_impl->api.reset();

    const QDir dataDirectory(dataPath);
    if (!dataDirectory.exists()) {
        if (errorMessage)
            *errorMessage = QStringLiteral("OCR data directory does not exist: %1").arg(dataPath);
        return false;
    }

    const QStringList languages = language.split(QLatin1Char('+'), Qt::SkipEmptyParts);
    for (const QString &languageCode : languages) {
        const QString modelPath = dataDirectory.filePath(languageCode + QStringLiteral(".traineddata"));
        if (!QFileInfo(modelPath).isReadable()) {
            if (errorMessage)
                *errorMessage = QStringLiteral("OCR language model is missing or unreadable: %1")
                                    .arg(modelPath);
            return false;
        }
    }

    auto api = std::make_unique<tesseract::TessBaseAPI>();

    const QByteArray data = dataPath.toUtf8();
    const QByteArray lang = language.toUtf8();
    if (api->Init(data.constData(), lang.constData(), tesseract::OEM_LSTM_ONLY) != 0) {
        if (errorMessage) {
            *errorMessage = QStringLiteral("Tesseract could not initialize language '%1' from %2")
                                .arg(language, dataPath);
        }
        return false;
    }

    m_impl->api = std::move(api);
    return true;
}

bool OcrService::isReady() const
{
    return m_impl->api != nullptr;
}

QString OcrService::extractText(const QImage &image)
{
    if (!isReady())
        return {};

    // Tesseract performs best on grayscale data, so convert before feeding it.
    QImage gray = image.convertToFormat(QImage::Format_Grayscale8);
    if (gray.isNull())
        return {};

    m_impl->api->SetImage(gray.constBits(),
                         gray.width(),
                         gray.height(),
                         1,
                         gray.bytesPerLine());

    QString result;
    if (char *utf8 = m_impl->api->GetUTF8Text()) {
        result = QString::fromUtf8(utf8);
        delete [] utf8;

        // Remove page-break leftovers to avoid polluting clipboard text.
        result.remove(QChar::fromLatin1('\f'));
        result = result.trimmed();
    }

    m_impl->api->Clear();
    return result;
}

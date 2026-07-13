#ifndef OCRSERVICE_H
#define OCRSERVICE_H

#include <memory>

#include <QString>

class QImage;

// Backend boundary for OCR. Tesseract details stay entirely in the
// implementation so a native backend can be evaluated without changing UI
// code.
class OcrService
{
public:
    OcrService();
    ~OcrService();

    bool initialize(const QString &dataPath,
                    const QString &language,
                    QString *errorMessage = nullptr);
    bool isReady() const;
    QString extractText(const QImage &image);

private:
    class Impl;
    std::unique_ptr<Impl> m_impl;
};

#endif // OCRSERVICE_H

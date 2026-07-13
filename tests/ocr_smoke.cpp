#include "../ocrservice.h"

#include <QColor>
#include <QFont>
#include <QGuiApplication>
#include <QImage>
#include <QPainter>
#include <QString>

#include <iostream>

int main(int argc, char *argv[])
{
    QGuiApplication application(argc, argv);
    if (argc != 3) {
        std::cerr << "Expected tessdata path and language specification\n";
        return 2;
    }

    OcrService ocr;
    QString error;
    if (!ocr.initialize(QString::fromUtf8(argv[1]), QString::fromUtf8(argv[2]), &error)) {
        std::cerr << error.toStdString() << '\n';
        return 3;
    }

    QImage image(900, 180, QImage::Format_RGB32);
    image.fill(Qt::white);

    QPainter painter(&image);
    painter.setPen(Qt::black);
    painter.setFont(QFont(QStringLiteral("Helvetica"), 64, QFont::Bold));
    painter.drawText(image.rect(), Qt::AlignCenter, QStringLiteral("SNIPTEXT 123"));
    painter.end();

    const QString result = ocr.extractText(image).toUpper();
    if (!result.contains(QStringLiteral("SNIPTEXT")) || !result.contains(QStringLiteral("123"))) {
        std::cerr << "Unexpected OCR result: " << result.toStdString() << '\n';
        return 4;
    }

    return 0;
}

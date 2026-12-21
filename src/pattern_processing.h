#pragma once
#include "pattern.h"
#include <atomic>
#include <memory>

namespace pattern_processing {
using CancelFlag = std::shared_ptr<std::atomic_bool>;
enum class IllustrationMode { Off, Auto, On };

struct Preview {
    Pattern pattern;
    std::array<int,65> counts{};
    int total = 0;
    QRect bounds;
    QImage masked;
    QImage mosaic;
    QString warning;
    int suggestedLength = 0;
    int suggestedColors = 0;
    bool illustrationRecommended = false;
    bool illustrationApplied = false;
};

// Byte value per source pixel. 0 inherits the auto mask, 1 hides, 2 restores.
struct Settings {
    QRect crop;
    int longEdge = 64;
    int maxColors = 16;
    bool removeBackground = true;
    QByteArray overrides;
    QRect maskCrop;
    bool adaptive = true;
    IllustrationMode illustration = IllustrationMode::Off;
};

QVector<QColor> beadPalette();
QImage decode(const QString& path, QString& error, const CancelFlag& flag = {});
QImage normalizeImage(QImage image, QString& error, const CancelFlag& flag = {});
Preview generate(const QImage& source, const Settings& settings, const CancelFlag& flag = {});
}

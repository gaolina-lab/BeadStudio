#pragma once
#include "model.h"
#include <optional>

// All image data stays local. The returned Pattern is independent of the input file.
QVector<Pattern> builtins();
QVector<Pattern> museumPatterns();
std::optional<Pattern> importPattern(QWidget* parent,
                                    std::function<bool(const Pattern&)> onConfirm = {});

namespace pattern_processing {
// File drops and pasted pixels share the same local preview and save guard.
std::optional<Pattern> previewImage(QWidget* parent, const QString& path,
                                    std::function<bool(const Pattern&)> onConfirm = {});
std::optional<Pattern> previewImage(QWidget* parent, const QImage& image,
                                    std::function<bool(const Pattern&)> onConfirm = {});
}

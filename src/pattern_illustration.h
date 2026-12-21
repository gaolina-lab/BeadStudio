#pragma once
#include "pattern_processing.h"

namespace pattern_processing::illustration {

// All coordinates and colours are measured after masking the user's source.
// A detector is a recommendation, never a precondition for the manual mode.
struct Traits {
    bool recommended=false;
    bool boldInk=false;
    bool flat=false;
    QRgb contour=0;
    QVector<QRgb> paints;
};

Traits inspect(const QImage& image, QRect area, const CancelFlag& flag);
void resample(const QImage& image, QRect area, int columns, int rows, const Traits& traits,
              QVector<QRgb>& cells, const CancelFlag& flag);
void consolidate(Pattern& pattern,const Traits& traits,const CancelFlag& flag);
}

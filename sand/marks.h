/*
Sandgram: the drawings of the own badges. By woyd (@alacud).
License: GPL-3.0-or-later with OpenSSL exception, same as Telegram Desktop.
*/
#pragma once

#include <QtGui/QColor>

class QPainter;

namespace SandMarks {

// White, flat, one form for all, only the sign inside is different.
[[nodiscard]] const std::vector<DocumentId> &All();
// Marks from emoji packs of the old versions become a check mark.
[[nodiscard]] DocumentId Known(DocumentId id);
[[nodiscard]] QString Name(DocumentId id);
void Paint(QPainter &p, QRectF rect, DocumentId id, const QColor &color);

} // namespace SandMarks

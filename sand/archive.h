#pragma once

#include "base/basic_types.h"
#include <QtCore/QPoint>

class DocumentData;
class HistoryItem;
class QPainter;
class QColor;
namespace Window { class SessionController; }

namespace SandArchive {

void Received(not_null<HistoryItem*> item);
void Deleted(not_null<HistoryItem*> item);
bool Finishing(not_null<DocumentData*> document);
void Show(not_null<Window::SessionController*> controller);
QString Marks();
void Cycle();
bool Paint(QPainter &p, QPoint point, int outer, bool unread, QColor color);

} // namespace SandArchive

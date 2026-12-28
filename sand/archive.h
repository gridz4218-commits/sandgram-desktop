#pragma once

#include "base/basic_types.h"
#include "data/data_types.h"
#include <QtCore/QPoint>

class History;
class QPainter;
class QColor;
namespace Window { class SessionController; }

namespace SandArchive {

QString Marks();
void ChooseMarks(not_null<Window::SessionController*> window, Fn<void()> changed);
void Paint(QPainter &p, QPoint center, bool unread, QColor color);

} // namespace SandArchive

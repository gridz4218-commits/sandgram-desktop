#pragma once

#include "base/basic_types.h"
#include "data/data_types.h"
#include <QtCore/QPoint>

class History;
class QPainter;
class QColor;
namespace Main { class Session; }
namespace Window { class SessionController; }

namespace SandArchive {

bool Enabled(not_null<Main::Session*> session);
void Enable(not_null<Main::Session*> session, bool on);
void Remember(not_null<HistoryItem*> item, const MTPMessage &message);
bool Deleted(not_null<HistoryItem*> item);
bool Kept(not_null<HistoryItem*> item);
bool Forget(not_null<HistoryItem*> item);
void Clear(not_null<History*> history);
QVector<MTPMessage> Merge(not_null<History*> history,
	const QVector<MTPMessage> &slice, bool older);
void SendCopy(Window::SessionController *window, const HistoryItemsList &items);
QString Label();
QString Marks();
void ChooseMarks(not_null<Window::SessionController*> window, Fn<void()> changed);
void Paint(QPainter &p, QPoint center, bool unread, QColor color);

} // namespace SandArchive

// Local retention of received, ordinary messages. GPL-3.0-or-later.
#pragma once

#include "data/data_types.h"

class History;
class HistoryItem;
namespace Main { class Session; }

namespace SandKept {
bool Enabled(not_null<Main::Session*> session);
void SetEnabled(not_null<Main::Session*> session, bool on);
void Observe(not_null<HistoryItem*> item, const MTPMessage &message, bool fresh);
bool Keep(not_null<HistoryItem*> item);
bool Deleted(not_null<const HistoryItem*> item);
void Forget(not_null<HistoryItem*> item);
void Clear(not_null<History*> history);
std::vector<MTPMessage> InRange(not_null<History*> history, TimeId first, TimeId last);
} // namespace SandKept

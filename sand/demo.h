/*
Sandgram: example chats for pictures of the interface. By woyd (@alacud).
License: GPL-3.0-or-later with OpenSSL exception, same as Telegram Desktop.
*/
#pragma once

#include <QtGui/QImage>

namespace Ui::Sand {

// Works only with the SANDGRAM_DEMO variable and only without any account.
void StartDemo();
[[nodiscard]] QImage DemoGift(int index, int side);

} // namespace Ui::Sand

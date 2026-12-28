/*
Sandgram: Russian words typed with the English keyboard.
By woyd (@alacud).
License: GPL-3.0-or-later with OpenSSL exception, same as Telegram Desktop.
*/
#pragma once

#include <QtCore/QString>

namespace SandKeyboard {

// The start of the last word, if it is clearly a Russian one typed with the
// English keyboard. Two letters are enough. Otherwise -1.
[[nodiscard]] int WrongWord(const QString &text);

[[nodiscard]] QString ToRussian(const QString &text);
[[nodiscard]] QString ToLatin(const QString &text);

// Turns on the Russian or the English keyboard of this program.
// False if there is no such keyboard in the system.
bool Switch(bool russian);

} // namespace SandKeyboard

/*
Sandgram: updates from GitHub and one folder for the data. By woyd (@alacud).
License: GPL-3.0-or-later with OpenSSL exception, same as Telegram Desktop.
*/
#pragma once

#include "base/basic_types.h"

#include <rpl/producer.h>

namespace SandUpdate {

inline constexpr auto kVersion = "0.17";

enum class State {
	Idle,
	Checking,
	Latest,
	Found,
	Loading,
	Ready,
	Failed,
};

struct Status {
	State state = State::Idle;
	QString version; // The one that was found.
	int percent = 0;

	friend inline bool operator==(const Status&, const Status&) = default;
};

// Starts quiet checks. A new version is installed only with a signature made
// by a key that is not on GitHub, the restart is always left to the person.
void Start();

[[nodiscard]] rpl::producer<Status> Value();
[[nodiscard]] Status Current();

// Checks, then loads and installs, then restarts.
void Next();

// Testers also get the versions that are marked as a pre-release.
void SetTester(bool tester);

struct Release {
	QString version;
	int count = 0;
	TimeId date = 0;
};
// How many times every version was downloaded, empty when it failed.
void Downloads(Fn<void(std::vector<Release>)> done);

// Text for the left side and text for the button, it may be empty.
[[nodiscard]] QString Text(const Status &status);
[[nodiscard]] QString Action(const Status &status);

// The folder for all versions: the account stays after an update. Empty
// if the data should stay near the program.
[[nodiscard]] QString DataFolder(const QString &exe, const QString &home);

} // namespace SandUpdate

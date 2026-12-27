/*
Sandgram: small smooth changes for painted buttons. By woyd (@alacud).
License: GPL-3.0-or-later with OpenSSL exception, same as Telegram Desktop.
*/
#pragma once

#include "ui/effects/animations.h"

#include <map>

namespace Ui::Sand {

// Keeps a value from 0 to 1 for every key, a new target is reached smoothly
// and only the place of this key is repainted.
class Soft final {
public:
	explicit Soft(Fn<void(int)> repaint) : _repaint(std::move(repaint)) {
	}

	[[nodiscard]] double to(
			int key,
			double target,
			crl::time duration = 150,
			anim::transition transition = anim::easeOutCubic) {
		const auto i = _list.find(key);
		if (i == end(_list)) {
			if (!target) {
				return 0.; // Nothing to remember.
			}
			// The first value of a button under the mouse goes from zero.
			_list[key].target = _started ? 0. : target;
			if (!_started) {
				return target;
			}
			return to(key, target, duration, transition);
		}
		auto &entry = i->second;
		if (entry.target != target) {
			const auto from = entry.value.value(entry.target);
			entry.target = target;
			entry.value.start(
				[=] { _repaint(key); },
				from,
				target,
				duration,
				transition);
		}
		return entry.value.value(entry.target);
	}
	// Before it the values are taken at once.
	void start() {
		_started = true;
	}
	void forget() {
		_list.clear();
	}

private:
	struct Entry {
		Ui::Animations::Simple value;
		double target = 0.;
	};

	const Fn<void(int)> _repaint;
	std::map<int, Entry> _list;
	bool _started = false;

};

} // namespace Ui::Sand

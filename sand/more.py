"""0.06: themes, check marks, a turning figure in profiles, own figures and a rounded chats list."""
import os, re, shutil, sys

here = os.path.dirname(os.path.abspath(__file__))

ACCENT = 'activeButtonBg activeButtonBgOver activeButtonBgRipple windowBgActive dialogsBgActive dialogsUnreadBg dialogsOnlineBadgeFg msgOutBg msgOutBgSelected msgFileInBg sliderBgActive sideBarBadgeBg mediaPlayerActiveFg activeLineFg historyLinkInFg dialogsVerifiedIconBg profileVerifiedCheckBg'.split()


def on_accent(names):
    rule = re.compile(r'(dialogs\w*Active|history\w*Out\w*Fg\w*|msgOut\w*Fg\w*|msgOutReplyBar\w*|mediaOutFg\w*|msgWaveformOut\w*|msgFileThumbLinkOut\w*|activeButtonFg\w*|windowFgActive|dialogsUnreadFg|dialogsVerifiedIconFg|sideBarIconFgActive|sideBarBadgeFg|historyFileInIconFg\w*|profileVerifiedCheckFg|overviewCheckFgActive|msgFileOutBg\w*)$')
    return [n for n in names if rule.match(n) and n not in ACCENT]


def apply(root, S, edit, names):
    for name in ('cpp', 'h'):
        shutil.copy(os.path.join(here, 'badges.' + name), S('ui/effects/sand_badges.' + name))
    edit(os.path.join(root, 'CMakeLists.txt'),
        ('    ui/effects/sand_demo.cpp\n', '    ui/effects/sand_badges.cpp\n    ui/effects/sand_badges.h\n    ui/effects/sand_demo.cpp\n'))
    themes(root, S, edit, names)
    badges(S, edit)
    figures(S, edit)
    fix_panels(root, S, edit)
    profile_privacy(S, edit)
    album_button(S, edit)
    import brand
    brand.desktop_icon(root, S, edit)


def themes(root, S, edit, names):
    path = S('window/themes/window_themes_embedded.cpp')
    with open(path, encoding='utf-8', newline='') as f:
        text = f.read()
    crlf = '\r\n' in text
    text = text.replace('\r\n', '\n')
    a = text.index('	const auto name = [](auto key) {')
    b = text.index('\n}\n', a)
    def scheme(kind, back, sent, received, inactive, title, file, accent):
        path = f'":/gui/{file}.tdesktop-theme"' if file else 'QString()'
        return f'''		EmbeddedScheme{{
			EmbeddedType::{kind},
			qColor("{back}"),
			qColor("{sent}"),
			qColor("{received}"),
			qColor("{sent}"),
			qColor("{inactive}"),
			rpl::deferred([] {{ return rpl::single(Ui::Sand::Word({title})); }}),
			{path},
			qColor("{accent}")
		}},
'''
    text = text.replace('#include "window/themes/window_themes_embedded.h"\n', '#include "window/themes/window_themes_embedded.h"\n\n#include "ui/effects/sand.h"\n', 1)
    a = text.index('	const auto name = [](auto key) {')
    b = text.index('\n}\n', a)
    text = text[:a] + '	return {\n' + (
        scheme('Default', '000000', 'ffffff', '262629', '77777c', '"Black", "Чёрная"', '', 'f1f1f3')
        + scheme('DayBlue', 'ffffff', '0e0e0c', 'e3e3e6', '9a9a9f', '"White", "Белая"', 'day-blue', '0e0e0c')
        + scheme('Night', '1d1d20', 'f1f1f3', '3a3a3e', '8a8a90', '"Graphite", "Графит"', 'night', 'f1f1f3')
        + scheme('NightGreen', '191510', 'f3e6cf', '3a3126', '93856e', '"Sand", "Песок"', 'night-green', 'f1f1f3')
    ) + '	};' + text[b:]
    # The chosen colour is taken as it is, any one.
    text = re.sub(r'result\.lightnessMax = 160;', 'result.lightnessMax = 240;', text)
    text = re.sub(r'result\.lightnessMin = 64;', 'result.lightnessMin = 20;', text)
    text = text.replace('''	const auto colors = {
		&EmbeddedScheme::background,
		&EmbeddedScheme::sent,
		&EmbeddedScheme::received,
		&EmbeddedScheme::radiobuttonActive,
		&EmbeddedScheme::radiobuttonInactive
	};
	for (const auto color : colors) {
		if (const auto changed = style::colorize(scheme.*color, colorizer)) {
			scheme.*color = changed->toRgb();
		}
	}
''', '''	const auto accent = QColor::fromHsv(
		std::max(colorizer.now.hue, 0),
		colorizer.now.saturation,
		colorizer.now.value).toRgb();
	scheme.sent = scheme.radiobuttonActive = accent;
''')
    text = text.replace('	return std::abs(hue - colorizer.was.hue) < colorizer.hueThreshold;\n', '	return false;\n')
    with open(path, 'w', encoding='utf-8', newline='') as f:
        f.write(text.replace('\n', '\r\n') if crlf else text)

    quote = lambda items: ''.join(f'		"{n}"_q,\n' for n in sorted(items))
    keys = lambda items: ''.join(f'	QLatin1String("{n}"),\n' for n in sorted(items))
    path = os.path.join(root, 'lib_ui', 'ui', 'style', 'style_palette_colorizer.cpp')
    edit(path,
        ('constexpr auto kEnoughLightnessForContrast = 64;\n', '''constexpr auto kEnoughLightnessForContrast = 64;

// Themes of Sandgram are grey, the chosen colour paints only these names.
const auto kSandAccent = base::flat_set<QLatin1String>{ {
''' + keys([n for n in ACCENT if n in names]) + '''} };
const auto kSandOnAccent = base::flat_set<QLatin1String>{ {
''' + keys(on_accent(names)) + '''} };

[[nodiscard]] bool SandColorizer(const colorizer &with) {
	return bool(with) && (with.was.saturation < 40);
}

void SandColorize(
		QLatin1String name,
		uchar &r,
		uchar &g,
		uchar &b,
		const colorizer &with) {
	const auto accent = QColor::fromHsv(
		std::max(with.now.hue, 0),
		with.now.saturation,
		with.now.value).toRgb();
	const auto write = [&](const QColor &color) {
		r = uchar(color.red());
		g = uchar(color.green());
		b = uchar(color.blue());
	};
	if (kSandAccent.contains(name)) {
		write(accent);
	} else if (kSandOnAccent.contains(name)) {
		// Black or white, what is easier to read on this colour.
		const auto light = accent.red() * 299
			+ accent.green() * 587
			+ accent.blue() * 114;
		const auto text = (light > 150000)
			? QColor(0, 0, 0)
			: QColor(255, 255, 255);
		const auto far = std::clamp(
			std::abs(int(g) - with.was.value) / 235.,
			0.,
			1.);
		const auto mix = [&](int from, int to) {
			return int(from + (to - from) * far);
		};
		write(QColor(
			mix(accent.red(), text.red()),
			mix(accent.green(), text.green()),
			mix(accent.blue(), text.blue())));
	}
}
'''),
        ('	if (with.ignoreKeys.contains(name)) {\n		return;\n	}\n', '	if (SandColorizer(with)) {\n		SandColorize(name, r, g, b, with);\n		return;\n	} else if (with.ignoreKeys.contains(name)) {\n		return;\n	}\n'))
    # Room for the round buttons with colours.
    edit(S('settings/sections/settings_chat.cpp'),
        ('	const auto y = st::defaultVerticalListSkip * 2;\n', '	const auto y = style::ConvertScale(12);\n'),
        ('	inner->resize(inner->width(), y + size + st::defaultVerticalListSkip);\n', '	inner->resize(inner->width(), y + size + style::ConvertScale(10));\n'))


def badges(S, edit):
    edit(S('data/data_peer.cpp'),
        ('#include "data/data_peer.h"\n', '#include "data/data_peer.h"\n\n#include "ui/effects/sand_badges.h"\n'),
        ('EmojiStatusId PeerData::emojiStatusId() const {\n', 'EmojiStatusId PeerData::emojiStatusId() const {\n	if (const auto mark = SandBadges::Mark(this)) {\n		return EmojiStatusId{ .documentId = mark };\n	}\n'))
    edit(S('ui/unread_badge.cpp'),
        ('#include "ui/unread_badge.h"\n', '#include "ui/unread_badge.h"\n\n#include "ui/effects/sand_badges.h"\n'),
        ('	const auto premiumMark = descriptor.premium\n		&& peer->session().premiumBadgesShown();\n', '	const auto sandMark = (SandBadges::Mark(peer) != 0);\n	const auto premiumMark = descriptor.premium\n		&& (sandMark || peer->session().premiumBadgesShown());\n'),
        ('		&& (peer->isPremium() || peer->isChannel())\n		&& !peer->hideEmojiStatus();\n', '		&& (sandMark || peer->isPremium() || peer->isChannel())\n		&& (sandMark || !peer->hideEmojiStatus());\n'))
    edit(S('info/profile/info_profile_badge.cpp'),
        ('#include "info/profile/info_profile_badge.h"\n', '#include "info/profile/info_profile_badge.h"\n\n#include "ui/effects/sand_badges.h"\n'),
        ('	) | rpl::map([=](BadgeType badge, EmojiStatusId emojiStatusId) {\n', '	) | rpl::map([=](BadgeType badge, EmojiStatusId emojiStatusId) {\n		if (const auto mark = SandBadges::Mark(peer)) {\n			return Badge::Content{\n				BadgeType::Premium,\n				EmojiStatusId{ .documentId = mark },\n			};\n		}\n'),
        ('		|| (!_session->premiumBadgesShown()\n', '		|| (!_session->premiumBadgesShown()\n			&& content.emojiStatusId.documentId != SandBadges::kOwnMark\n'))
    edit(S('info/profile/info_profile_top_bar.cpp'),
        ('#include "ui/effects/sand.h"\n', '#include "ui/effects/sand.h"\n#include "ui/effects/sand_badges.h"\n'),
        ('			::Settings::ShowEmojiStatusPremium(controller, peer);\n', '''			if (SandBadges::Mark(peer)) {
				const auto title = SandBadges::Title(peer);
				controller->showToast(title.isEmpty()
					? Ui::Sand::Word("Sandgram badge", "Галочка Sandgram")
					: Ui::Sand::Word("Sandgram badge: %1", "Галочка Sandgram: %1").arg(title));
				return;
			}
			::Settings::ShowEmojiStatusPremium(controller, peer);
'''))
    edit(S('window/window_filters_menu.cpp'),
        ('#include "ui/effects/sand.h"\n', '#include "ui/effects/sand.h"\n#include "ui/effects/sand_badges.h"\n'),
        ('void FiltersMenu::setupSandMe() {\n', 'void FiltersMenu::setupSandMe() {\n	SandBadges::Start(&_session->session());\n'))


def figures(S, edit):
    # The photo may stay calm, then a click opens it as usual.
    edit(S('info/profile/info_profile_top_bar.cpp'),
        ('				sandToggle();\n', '				if (Ui::Sand::ProfileTouch()) {\n					sandToggle();\n				} else {\n					openPhoto();\n				}\n'))
    # The chats are a rounded panel, like the folders.
    path = S('dialogs/dialogs_widget.cpp')
    edit(path,
        ('	_sandCompose->setAccessibleName(tr::lng_menu_contacts(tr::now));\n', '	if (_layout == Layout::Main) {\n		Ui::Sand::RoundPanel(this);\n	}\n	_sandCompose->setAccessibleName(tr::lng_menu_contacts(tr::now));\n'))
    path = S('settings/sections/settings_main.cpp')
    edit(path,
        ('#include "ui/effects/sand.h"\n', '#include "ui/effects/sand.h"\n#include "ui/effects/sand_badges.h"\n#include "core/file_utilities.h"\n#include "mainwidget.h"\n#include "ui/widgets/fields/input_field.h"\n'),
        ('void BuildInterfaceScale(SectionBuilder &builder);\n', OWN + 'void BuildInterfaceScale(SectionBuilder &builder);\n'),
        ('	builder.addSkip();\n	builder.addDivider();\n	builder.addSkip();\n	builder.addSubsectionTitle(rpl::single(Ui::Sand::Word("Sand", "Песок")));\n', PROFILE + '	builder.addSkip();\n	builder.addDivider();\n	builder.addSkip();\n	builder.addSubsectionTitle(rpl::single(Ui::Sand::Word("Sand", "Песок")));\n'),
        ('	builder.addSkip();\n	builder.addDividerText(rpl::single(Ui::Sand::Word("Sandgram 0.12 by woyd", "Sandgram 0.12, автор woyd")));\n', ADMIN + '	builder.addSkip();\n	builder.addDividerText(rpl::single(Ui::Sand::Word("Sandgram 0.12 by woyd", "Sandgram 0.12, автор woyd")));\n'))


OWN = r"""void SandWordBox(
		not_null<Ui::GenericBox*> box,
		Fn<void()> done) {
	box->setTitle(rpl::single(Ui::Sand::Word("Text made of sand", "Надпись из песка")));
	const auto field = box->addRow(object_ptr<Ui::InputField>(
		box,
		st::defaultInputField,
		rpl::single(Ui::Sand::Word("A word, up to 16 letters", "Слово, до 16 букв")),
		Ui::Sand::OwnWord()));
	field->setMaxLength(16);
	const auto save = [=] {
		const auto text = field->getLastText().trimmed();
		if (text.isEmpty()) {
			field->showError();
			return;
		}
		Ui::Sand::SetOwn(text, QString());
		done();
		box->closeBox();
	};
	field->submits() | rpl::on_next(save, field->lifetime());
	box->setFocusCallback([=] { field->setFocusFast(); });
	box->addButton(tr::lng_settings_save(), save);
	box->addButton(tr::lng_cancel(), [=] { box->closeBox(); });
}

[[nodiscard]] QString ProfileSandName(int mode) {
	return !mode
		? Ui::Sand::Word("Nothing", "Ничего")
		: (mode < Ui::Sand::kProfileFigure)
		? Ui::Sand::Word("Flying sand", "Летящий песок")
		: Ui::Sand::FormName(mode - Ui::Sand::kProfileFigure);
}

"""

PROFILE = r"""	builder.addButton({
		.id = u"sandgram/own-word"_q,
		.title = rpl::single(Ui::Sand::Word("Own text made of sand", "Своя надпись из песка")),
		.icon = { &st::menuIconEdit },
		.onClick = [=, window = builder.controller()] {
			window->show(Box(SandWordBox, [=] {
				*form = Ui::Sand::ForcedForm();
			}));
		},
		.keywords = { u"sandgram"_q, u"word"_q, u"text"_q },
	});
	builder.addButton({
		.id = u"sandgram/own-picture"_q,
		.title = rpl::single(Ui::Sand::Word("Own picture made of sand", "Своя картинка из песка")),
		.icon = { &st::menuIconPhoto },
		.onClick = [=, window = builder.controller()] {
			FileDialog::GetOpenPath(
				window->content().get(),
				tr::lng_choose_image(tr::now),
				FileDialog::ImagesFilter(),
				[=](const FileDialog::OpenResult &result) {
					if (!result.paths.isEmpty()) {
						Ui::Sand::SetOwn(QString(), result.paths.front());
						*form = Ui::Sand::ForcedForm();
					}
				});
		},
		.keywords = { u"sandgram"_q, u"picture"_q, u"image"_q },
	});
	builder.addSkip();
	builder.addDivider();
	builder.addSkip();
	builder.addSubsectionTitle(rpl::single(Ui::Sand::Word("Profile", "Профиль")));
	const auto around = std::make_shared<rpl::variable<int>>(
		Ui::Sand::ProfileSand());
	builder.addButton({
		.id = u"sandgram/profile-sand"_q,
		.title = rpl::single(Ui::Sand::Word("Around the photo", "Вокруг фото крутится")),
		.icon = { &st::menuIconPalette },
		.label = around->value() | rpl::map(ProfileSandName),
		.onClick = [=] {
			const auto count = Ui::Sand::kProfileFigure
				+ Ui::Sand::FormCount();
			Ui::Sand::SetProfileSand((around->current() + 1) % count);
			*around = Ui::Sand::ProfileSand();
		},
		.keywords = { u"sandgram"_q, u"galaxy"_q, u"profile"_q },
	});
	const auto touch = builder.addButton({
		.id = u"sandgram/profile-touch"_q,
		.title = rpl::single(Ui::Sand::Word("Photo crumbles on click", "Фото рассыпается от нажатия")),
		.icon = { &st::menuIconManage },
		.toggled = rpl::single(Ui::Sand::ProfileTouch()),
		.keywords = { u"sandgram"_q, u"profile"_q, u"photo"_q },
	});
	if (touch) {
		touch->toggledValue() | rpl::on_next([](bool on) {
			Ui::Sand::SetProfileTouch(on);
		}, touch->lifetime());
	}
	const auto bursts = builder.addButton({
		.id = u"sandgram/bursts"_q,
		.title = rpl::single(Ui::Sand::Word("Sand from buttons", "Песок от кнопок")),
		.icon = { &st::menuIconEdit },
		.toggled = rpl::single(Ui::Sand::Bursts()),
		.keywords = { u"sandgram"_q, u"buttons"_q },
	});
	if (bursts) {
		bursts->toggledValue() | rpl::on_next([](bool on) {
			Ui::Sand::SetBursts(on);
		}, bursts->lifetime());
	}
"""

ADMIN = r"""	builder.addButton({
		.id = u"sandgram/report"_q,
		.title = rpl::single(Ui::Sand::Word(
			"Report a problem",
			"Сообщить о баге")),
		.icon = { &st::menuIconReport },
		.onClick = [window = builder.controller()] {
			SandBadges::Report(window);
		},
		.keywords = { u"sandgram"_q, u"bug"_q, u"problem"_q },
	});
	if (SandBadges::Admin(builder.session())) {
		builder.addSkip();
		builder.addDivider();
		builder.addSkip();
		builder.addButton({
			.id = u"sandgram/admin"_q,
			.title = rpl::single(Ui::Sand::Word("Admin panel", "Админ-панель")),
			.icon = { &st::menuIconLock },
			.onClick = [window = builder.controller()] {
				SandBadges::ShowPanel(window);
			},
			.keywords = { u"sandgram"_q, u"admin"_q },
		});
	}
"""


def fix_panels(root, S, edit):
    # A decorative divider paints rounded edges over its children. Keep the
    # separator, but put the interactive tabs in their own layout row.
    edit(S('info/stories/info_stories_inner_widget.cpp'),
        ('	_albumsWrap = _top->add(object_ptr<Ui::BoxContentDivider>(_top));',
         '''	_top->add(object_ptr<Ui::BoxContentDivider>(_top));
	_albumsWrap = _top->add(object_ptr<Ui::RpWidget>(_top));
	_albumsWrap->resize(_albumsWrap->width(), 0);'''),
        ('		if (base::take(_albumsTabs)) {\n			resizeToWidth(width());',
         '		if (base::take(_albumsTabs)) {\n			_albumsWrap->resize(_albumsWrap->width(), 0);\n			resizeToWidth(width());'),
        ('''		_albumsWrap->resize(
			_albumsWrap->width(),
			padding.top() + _albumsTabs->height() + padding.top());''',
         '''		_albumsTabs->heightValue() | rpl::on_next([=](int height) {
			_albumsWrap->resize(_albumsWrap->width(), height + 2 * padding.top());
		}, _albumsTabs->lifetime());'''))

    # The panel mask covers 16 logical pixels at the bottom and 4 at right.
    edit(S('dialogs/dialogs_widget.cpp'),
        ('		_scrollToTop->height() + st::connectingMargin.top(),',
         '		_scrollToTop->height() + st::connectingMargin.top()\n			+ ((_layout == Layout::Main) ? 2 * Ui::Sand::Gap() : 0),'),
        ('	_scrollToTop->moveToRight(\n		st::historyToDownPosition.x(),',
         '	_scrollToTop->moveToRight(\n		st::historyToDownPosition.x()\n			+ ((_layout == Layout::Main) ? Ui::Sand::Gap() : 0),'))

    # Draw a static, theme-aware figure. A preview should never subscribe
    # to chat animation timers or the user's Telegram wallpaper.
    preview = S('settings/settings_scale_preview.cpp')
    with open(preview, encoding='utf-8') as f:
        source = f.read()
    start = source.index('	const auto background = Window::Theme::Background();')
    end = source.index('	_widget.paintRequest(', start)
    edit(preview,
        ('#include "ui/chat/chat_theme.h"', '#include "ui/chat/chat_theme.h"\n#include "ui/effects/sand.h"'),
        ('	Ui::ChatTheme _theme;\n', ''),
        (source[start:end], ''),
        ('''	Window::SectionWidget::PaintBackground(
		p,
		&_theme,
		QSize(_inner.width(), _inner.width() * 3),
		clip);''',
         '''	p.fillRect(clip, Ui::Sand::Bg());
	const auto size = _inner.height() * 2;
	const auto form = Ui::Sand::ForcedForm();
	p.save();
	p.setOpacity(0.72);
	Ui::Sand::PaintForm(p, QRect(
		_inner.width() - size * 2 / 3,
		(_inner.height() - size) / 2,
		size,
		size), (form < 0) ? 1 : form);
	p.restore();'''))

    # Bound the accumulated input itself, so reversing after a long pull
    # immediately moves the list back. Keep the action threshold reachable.
    edit(os.path.join(root, 'lib_ui', 'ui', 'widgets', 'elastic_scroll.cpp'),
        ('		_overscrollAccumulated = accumulated;\n	}\n	applyAccumulatedScroll();',
         '''		if (accumulated > 0 && type == OverscrollType::Real
				&& _overscrollPullTill > 0 && !_overscrollDefaultTill) {
			const auto distance = overscrollPullDistance(1);
			const auto limit = PullAccumulatedFromOverscroll(
				distance * 1.25,
				distance);
			_overscrollAccumulated = std::min(accumulated, int(limit));
		} else {
			_overscrollAccumulated = accumulated;
		}
	}
	applyAccumulatedScroll();'''))


def profile_privacy(S, edit):
    # Independent of Telegram's spoiler option. No phone data is persisted.
    with open(S('ui/effects/sand_privacy.h'), 'w', encoding='utf-8', newline='\n') as f:
        f.write(r'''#pragma once

#include <QtCore/QSettings>
#include <rpl/variable.h>

namespace Ui::Sand {

inline rpl::variable<bool> &HideOwnPhone() {
	static auto hidden = rpl::variable<bool>(
		QSettings(QStringLiteral("woyd"), QStringLiteral("Sandgram"))
			.value(QStringLiteral("hideOwnPhone"), false).toBool());
	return hidden;
}

inline void SetHideOwnPhone(bool on) {
	if (HideOwnPhone().current() == on) {
		return;
	}
	QSettings(QStringLiteral("woyd"), QStringLiteral("Sandgram"))
		.setValue(QStringLiteral("hideOwnPhone"), on);
	HideOwnPhone() = on;
}

} // namespace Ui::Sand
''')
    include = '#include "ui/effects/sand_privacy.h"\n'
    edit(S('settings/sections/settings_main.cpp'),
        ('#include "ui/effects/sand.h"\n', '#include "ui/effects/sand.h"\n' + include),
        ('void BuildSandgram(SectionBuilder &builder) {\n', '''void BuildSandgram(SectionBuilder &builder) {
	builder.addSkip();
	const auto hidePhone = builder.addButton({
		.id = u"sandgram/hide-own-phone"_q,
		.title = rpl::single(Ui::Sand::Word("Hide my phone number", "Скрыть мой номер телефона")),
		.icon = { &st::menuIconLock },
		.toggled = rpl::single(Ui::Sand::HideOwnPhone().current()),
		.keywords = { u"phone"_q, u"номер"_q, u"телефон"_q, u"sandgram"_q },
	});
	if (hidePhone) {
		hidePhone->toggledChanges() | rpl::on_next([](bool on) {
			Ui::Sand::SetHideOwnPhone(on);
		}, hidePhone->lifetime());
	}
	builder.addDividerText(rpl::single(
		u"Скрывает номер в вашем профиле на этом устройстве. Видимость номера для других людей задаётся в настройках конфиденциальности Telegram."_q));
'''),
        ('	refreshPhoneGeometry(width());\n}', '''	_phone->setVisible(!_phoneText.isEmpty());
	refreshPhoneGeometry(width());
	refreshUsernameGeometry(width());
}'''),
        ('	const auto usernameTop = st::settingsUsernameTop;', '''	const auto usernameTop = _phoneText.isEmpty()
		? st::settingsPhoneTop
		: st::settingsUsernameTop;'''),
        ('''			rpl::single(
				Ui::FormatPhone(controller->session().user()->phone()))),''',
         '''			Ui::Sand::HideOwnPhone().value() | rpl::map([=](bool hidden) {
				return hidden ? u"••••••"_q : Ui::FormatPhone(controller->session().user()->phone());
			})),'''))
    edit(S('info/profile/info_profile_values.cpp'),
        ('#include "info/profile/info_profile_values.h"\n',
         '#include "info/profile/info_profile_values.h"\n' + include),
        ('''rpl::producer<TextWithEntities> PhoneValue(not_null<UserData*> user) {
	return rpl::merge(''', '''rpl::producer<TextWithEntities> PhoneValue(not_null<UserData*> user) {
	return rpl::merge(
		Ui::Sand::HideOwnPhone().changes() | rpl::to_empty,'''),
        ('		return tr::marked(Ui::FormatPhone(user->phone()));',
         '''		if (user->isSelf() && Ui::Sand::HideOwnPhone().current()) {
			return TextWithEntities();
		}
		return tr::marked(Ui::FormatPhone(user->phone()));'''),
        ('		if (phone.text.isEmpty() && username.isEmpty() && about.isEmpty()) {',
         '''		if (user->isSelf() && Ui::Sand::HideOwnPhone().current()) {
			return TextWithEntities();
		} else if (phone.text.isEmpty() && username.isEmpty() && about.isEmpty()) {'''))


def album_button(S, edit):
    edit(S('info/stories/info_stories_inner_widget.h'),
        ('	Ui::RpWidget *_albumsWrap = nullptr;',
         '	rpl::variable<bool> _sandCanAddAlbum{ false };\n	Ui::RpWidget *_albumsWrap = nullptr;'))
    path = S('info/stories/info_stories_inner_widget.cpp')
    with open(path, encoding='utf-8') as f:
        source = f.read()
    start = source.index('	if (has) {\n		tabs.push_back({')
    end = source.index('	if (!_albumsTabs) {', start)
    first = source.index('			if (id == u"add"_q) {', end)
    last = source.index('		}, _albumsTabs->lifetime());', first)
    pinned = '''		if (has) {
			_albumsTabs->setPinnedInterval(tabsCount - 1, tabsCount);
		}
'''
    edit(path,
        ('	_top->add(object_ptr<Ui::BoxContentDivider>(_top));\n	_albumsWrap = _top->add(object_ptr<Ui::RpWidget>(_top));',
         '''	_sandCanAddAlbum = false;
	const auto row = _top->add(object_ptr<Ui::SlideWrap<Ui::SettingsButton>>(
		_top,
		object_ptr<Ui::SettingsButton>(
			_top,
			tr::lng_stories_album_add(),
			st::infoSharedMediaButton)));
	const auto addAlbum = row->entity();
	object_ptr<Profile::FloatingIcon>(
		addAlbum,
		st::infoIconMediaPhoto,
		st::infoSharedMediaButtonIconPosition)->show();
	addAlbum->addClickHandler([=] {
		if (!_sandCanAddAlbum.current()) {
			return;
		}
		_controller->uiShow()->show(Box(
			NewAlbumBox, _controller, _peer, StoryId(),
			[=](Data::StoryAlbum album) { albumAdded(album); }));
	});
	row->toggleOn(_sandCanAddAlbum.value());
	row->finishAnimating();
	_top->add(object_ptr<Ui::BoxContentDivider>(_top));
	_albumsWrap = _top->add(object_ptr<Ui::RpWidget>(_top));'''),
        ('	if (_albums.empty() && !has) {', '''	_sandCanAddAlbum = has;
	if (_albums.empty()) {'''),
        (source[start:end], ''),
        (source[first:last], '''			_albumIdChanges.fire((id == u"all"_q) ? 0 : id.toInt());
'''),
        ('		const auto tabsCount = tabs.size();\n', ''),
        (pinned, ''),
        ('		const auto tabsCount = tabs.size();\n', ''),
        (pinned, ''),
        ('id == u"add"_q || id == u"all"_q', 'id == u"all"_q'))

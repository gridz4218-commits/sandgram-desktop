"""0.16: the settings of Sandgram in sections, gifts without bubbles."""


def apply(root, S, edit):
    settings(S, edit)
    gifts(S, edit)
    # The same badges in the profile, now counted from the height of the line.
    edit(S('info/profile/info_profile_top_bar.cpp'),
        ('		style::ConvertScale(13),\n		style::ConvertScale(16),\n		progressCurrent);', '		style::ConvertScale(16),\n		style::ConvertScale(20),\n		progressCurrent);'))


def settings(S, edit):
    edit(S('settings/sections/settings_main.h'),
        ('[[nodiscard]] Type SandgramId();\n', '''[[nodiscard]] Type SandgramId();

// The sections of Sandgram, the first one is SandgramId().
[[nodiscard]] int SandgramPartsCount();
[[nodiscard]] Type SandgramPartId(int index);
[[nodiscard]] QString SandgramPartTitle(int index);
[[nodiscard]] const style::icon *SandgramPartIcon(int index);
'''))
    path = S('settings/sections/settings_main.cpp')
    with open(path, encoding='utf-8', newline='') as f:
        text = f.read().replace('\r\n', '\n')
    start = text.index('void BuildSandgram(SectionBuilder &builder) {')
    finish = text.index('void BuildSectionButtons(SectionBuilder &builder) {', start)
    old = text[start:finish]

    def piece(first, last):
        a = old.index(first)
        return old[a:old.index(last, a) + len(last)]

    banner = piece(
        '	builder.add([](const WidgetContext &ctx) {\n		auto banner',
        '		return SectionBuilder::WidgetToAdd{ .widget = std::move(banner) };\n	});\n')
    update = piece('	builder.addButton({\n		.id = u"sandgram/update"_q', '\n	});\n')
    winter = piece('	{\n		const auto snow = std::make_shared<rpl::variable<int>>(', '\n	}\n')
    figures = piece('	const auto form = std::make_shared<rpl::variable<int>>(', '		.keywords = { u"sandgram"_q, u"picture"_q, u"image"_q },\n	});\n')
    around = piece('	const auto around = std::make_shared<rpl::variable<int>>(', '\n	});\n')
    fireworks = piece('	if (SandNewYear::Season()) {', '\n	}\n')
    typing = piece('	{\n		const auto snow = std::make_shared<rpl::variable<bool>>(', '\n	}\n')
    receipts = piece('		const auto marks = std::make_shared<rpl::variable<QString>>(SandArchive::Marks());', '\n		});\n')
    quiet = piece('		const auto time = std::make_shared<rpl::variable<QString>>(', '\n		});\n')
    waiting = piece('		builder.addButton({\n			.id = u"sandgram/waiting"_q', '\n		});\n')
    hide = piece('		builder.addButton({\n			.id = u"sandgram/hide"_q', '\n		});\n')
    report = piece('	builder.addButton({\n		.id = u"sandgram/report"_q', '\n	});\n')
    admin = piece('	if (SandBadges::Admin(builder.session())) {', '\n	}\n').replace('		builder.addDivider();\n', '')
    version = piece('	builder.addDividerText(rpl::single(Ui::Sand::Word("Sandgram 0.17', '\n')

    def left(code):
        return ''.join(line[1:] if line.startswith('\t') else line for line in code.splitlines(True))

    gap = '	builder.addSkip();\n	builder.addDivider();\n	builder.addSkip();\n'

    def title(en, ru):
        return f'	builder.addSubsectionTitle(rpl::single(Ui::Sand::Word("{en}", "{ru}")));\n'

    def switch(name, en, ru, icon, now, change, words):
        keys = ', '.join(f'u"{word}"_q' for word in words)
        return (f'	SandSwitch(builder, u"sandgram/{name}"_q, Ui::Sand::Word("{en}", "{ru}"), '
            f'&st::{icon}, {now}, {change}, {{ u"sandgram"_q, {keys} }});\n')

    def tool(name, kind, en, ru, icon):
        return switch(name, en, ru, icon, f'SandTools::On(SandTools::Tool::{kind})',
            f'[](bool on) {{ SandTools::SetOn(SandTools::Tool::{kind}, on); }}', [name])

    def own(name, value, en, ru, icon, words):
        return switch(name, en, ru, icon, f'Ui::Sand::{value}()',
            f'[](bool on) {{ Ui::Sand::Set{value}(on); }}', words)

    parts = [
        ('Main', 'Главное', 'menuIconSettings',
            banner + '	SandPartButtons(builder);\n' + update + gap
            + title('Interface size', 'Размер интерфейса')
            + '	BuildInterfaceScale(builder);\n' + gap
            + own('weak', 'Weak', 'Weak computer', 'Слабый ПК', 'menuIconPowerUsage', ['weak', 'fps'])
            + report + admin + version),
        ('Appearance', 'Внешний вид', 'menuIconPalette',
            '	builder.addSkip();\n' + title('Background shape', 'Фигура на фоне') + figures + gap
            + title('Chats', 'Чаты')
            + own('chat-list-view', 'ThreeLineChatList', 'Three lines in the chat list', 'Три строки в списке чатов', 'menuIconChatBubble', ['chat list', 'lines'])
            + own('photo-light', 'PhotoLight', 'Light around photos', 'Свет вокруг фото', 'menuIconPhoto', ['photo', 'light'])
            + '	builder.addSkip();\n'),
        ('Sand and snow', 'Песок и снег', 'menuIconExperimental',
            '	builder.addSkip();\n' + title('Sand', 'Песок')
            + own('interactive-sand', 'InteractiveSand', 'React to mouse and scroll', 'Реакция на мышь и прокрутку', 'menuIconManage', ['mouse', 'scroll'])
            + own('bursts', 'Bursts', 'Sand from buttons', 'Песок от кнопок', 'menuIconCustomize', ['buttons'])
            + own('typing-sparks', 'TypingSparks', 'Sparks while typing', 'Искры при наборе текста', 'menuIconEdit', ['typing', 'sparks'])
            + typing + gap + title('Winter', 'Зима') + winter + fireworks + '	builder.addSkip();\n'),
        ('Profile', 'Профиль', 'menuIconProfile',
            '	builder.addSkip();\n' + title('Photo', 'Фото') + around
            + own('profile-touch', 'ProfileTouch', 'Photo crumbles on click', 'Фото рассыпается от нажатия', 'menuIconPhoto', ['profile', 'photo'])
            + '	builder.addSkip();\n'),
        ('Tools', 'Удобства', 'menuIconFave',
            '	builder.addSkip();\n' + title('Messages', 'Сообщения')
            + tool('layout', 'Layout', 'Fix the keyboard layout', 'Исправлять раскладку', 'menuIconEdit')
            + tool('undo', 'Undo', '5 seconds to undo sending', 'Отмена отправки, 5 секунд', 'menuIconSchedule')
            + left(waiting) + gap + title('Quiet hours', 'Тихие часы')
            + tool('quiet', 'Quiet', 'Turn on quiet hours', 'Включить тихие часы', 'menuIconMute')
            + left(quiet) + gap + title('Order', 'Порядок')
            + tool('folders', 'Folders', 'Sort downloads by folders', 'Загрузки по папкам', 'menuIconDownload')
            + tool('plain', 'Plain', 'No stories, no similar channels', 'Без историй и похожих каналов', 'menuIconStoriesArchive')
            + '	builder.addDividerText(rpl::single(Ui::Sand::Word("Stories disappear after a restart.", "Истории исчезнут после перезапуска.")));\n'),
        ('Privacy', 'Приватность', 'menuIconLock',
            '	builder.addSkip();\n' + title('On this device', 'На этом устройстве')
            + switch('hide-own-phone', 'Hide my phone number', 'Скрыть мой номер телефона', 'menuIconPhone',
                'Ui::Sand::HideOwnPhone().current()', '[](bool on) { Ui::Sand::SetHideOwnPhone(on); }', ['phone', 'номер', 'телефон'])
            + left(hide) + left(receipts)
            + '	builder.addDividerText(rpl::single(Ui::Sand::Word("Only hides your number on this device. Visibility to others is controlled in Telegram privacy settings.", "Скрывает номер только на этом устройстве. Видимость для других задаётся в настройках конфиденциальности Telegram.")));\n'),
    ]
    count = len(parts)
    new = f'''struct SandPart {{
	const char *en = nullptr;
	const char *ru = nullptr;
	const style::icon *icon = nullptr;
}};

constexpr auto kSandParts = {count};

[[nodiscard]] SandPart SandPartInfo(int index) {{
	switch (index) {{
'''
    for i, (en, ru, icon, code) in enumerate(parts):
        new += f'	case {i}: return {{ "{en}", "{ru}", &st::{icon} }};\n'
    new += '''	}
	return {};
}

template <int Index>
class SandSection final : public Section<SandSection<Index>> {
public:
	SandSection(QWidget *parent, not_null<Window::SessionController*> controller);

	rpl::producer<QString> title() override {
		return rpl::single(SandgramPartTitle(Index));
	}
};

void SandSwitch(
		SectionBuilder &builder,
		const QString &id,
		const QString &title,
		const style::icon *icon,
		bool now,
		Fn<void(bool)> change,
		QStringList keywords) {
	const auto button = builder.addButton({
		.id = id,
		.title = rpl::single(title),
		.icon = { icon },
		.toggled = rpl::single(now),
		.keywords = std::move(keywords),
	});
	if (button) {
		button->toggledChanges(
		) | rpl::on_next(std::move(change), button->lifetime());
	}
}

// In a narrow window there is no column on the left, so the sections are here.
void SandPartButtons(SectionBuilder &builder) {
	const auto window = builder.controller();
	const auto showOther = builder.showOther();
	if (!window || !showOther) {
		return;
	}
	const auto needed = st::infoDesiredWidth
		+ SandNav::Column::Width()
		+ 2 * st::infoMinimalLayerMargin;
	for (auto i = 1; i != kSandParts; ++i) {
		builder.addButton({
			.title = rpl::single(SandgramPartTitle(i)),
			.icon = { SandgramPartIcon(i) },
			.onClick = [=] { showOther(SandgramPartId(i)); },
			.shown = window->widget()->bodyWidget()->widthValue(
			) | rpl::map([=](int width) { return width < needed; }),
		});
	}
}

'''
    for i, (en, ru, icon, code) in enumerate(parts):
        new += f'void BuildSandgram{i}(SectionBuilder &builder) {{\n{code}}}\n\n'
    for i in range(count):
        kind = 'SandgramSection' if not i else f'SandSection<{i}>'
        parent = 'MainId()' if not i else 'SandgramSection::Id()'
        new += f'''const auto kSandgramMeta{i} = BuildHelper({{
	.id = {kind}::Id(),
	.parentId = {parent},
	.title = &tr::lng_settings_sandgram,
	.icon = &st::menuIconPalette,
}}, BuildSandgram{i});

'''
    new += '''SandgramSection::SandgramSection(
	QWidget *parent,
	not_null<Window::SessionController*> controller)
: Section(parent, controller) {
	const auto content = Ui::CreateChild<Ui::VerticalLayout>(this);
	build(content, kSandgramMeta0.build);
	Ui::ResizeFitChild(this, content);
}

template <int Index>
SandSection<Index>::SandSection(
	QWidget *parent,
	not_null<Window::SessionController*> controller)
: Section<SandSection<Index>>(parent, controller) {
	const auto content = Ui::CreateChild<Ui::VerticalLayout>(this);
'''
    new += '	' + ' else '.join(
        f'if constexpr (Index == {i}) {{\n		this->build(content, kSandgramMeta{i}.build);\n	}}' for i in range(1, count))
    new += '''
	Ui::ResizeFitChild(this, content);
}

'''
    text = text[:start] + new + text[finish:]
    marker = 'Type SandgramId() {\n	return SandgramSection::Id();\n}\n'
    if text.count(marker) != 1:
        raise SystemExit('sixteen: SandgramId')
    ids = ''.join(f'	case {i}: return SandSection<{i}>::Id();\n' for i in range(1, count))
    text = text.replace(marker, marker + f'''
int SandgramPartsCount() {{
	return kSandParts;
}}

Type SandgramPartId(int index) {{
	switch (index) {{
{ids}	}}
	return SandgramId();
}}

QString SandgramPartTitle(int index) {{
	const auto part = SandPartInfo(index);
	return Ui::Sand::Word(part.en, part.ru);
}}

const style::icon *SandgramPartIcon(int index) {{
	return SandPartInfo(index).icon;
}}
''')
    text = text.replace('#include "ui/effects/sand.h"\n', '#include "ui/effects/sand.h"\n#include "ui/effects/sand_nav.h"\n#include "styles/style_info.h"\n', 1)
    with open(path, 'w', encoding='utf-8', newline='\n') as f:
        f.write(text)
    # Sandgram has a column of its own on the left.
    edit(S('info/info_layer_widget.cpp'),
        ('	if (section.type() == Section::Type::Settings\n			&& section.settingsType() != ::Settings::SandgramId()) {\n', '	if (section.type() == Section::Type::Settings) {\n'))
    edit(S('ui/effects/sand_nav.cpp'),
        ('	setMouseTracking(true);\n	resize(Width(), 0);\n', '''	auto sand = std::vector<Entry>();
	auto inside = false;
	for (auto i = 0; i != ::Settings::SandgramPartsCount(); ++i) {
		const auto type = ::Settings::SandgramPartId(i);
		inside = inside || (type == _active);
		sand.push_back({
			type,
			::Settings::SandgramPartIcon(i),
			::Settings::SandgramPartTitle(i),
		});
	}
	if (inside) {
		sand.push_back({
			::Settings::MainId(),
			&st::menuIconManage,
			Word("All settings", "Все настройки"),
		});
		_entries = std::move(sand);
	}
	setMouseTracking(true);
	resize(Width(), 0);
'''))


def gifts(S, edit):
    header = S('info/profile/info_profile_top_bar.h')
    edit(header,
        ('		float64 over = 0.;\n', '		float64 over = 0.;\n		QPointF off;\n		QPointF speed;\n'))
    path = S('info/profile/info_profile_top_bar.cpp')
    with open(path, encoding='utf-8', newline='') as f:
        text = f.read().replace('\r\n', '\n')

    def once(old, new):
        nonlocal text
        if text.count(old) != 1:
            raise SystemExit(f'sixteen: {text.count(old)} of {old[:70]!r}')
        text = text.replace(old, new)

    once('			_sandGiftMotion.start();\n		}\n', '			_sandGiftMotion.start();\n			sandPlaceRing();\n		}\n')
    a = text.index('	if (_sandGiftHolds) {\n		_sandGiftPull += (1. - _sandGiftPull)')
    b = text.index('	if (!_sandGiftHolds) {\n		updateGiftButtonsGeometry(', a)
    text = text[:a] + r'''	const auto held = _sandGiftHolds && _sandGiftMoved;
	_sandGiftPull = held
		? (_sandGiftPull + (1. - _sandGiftPull) * std::min(passed * 16., 1.))
		: (_sandGiftPull * std::exp(-passed * 9.));

	// Every gift is on a spring, they push each other, the photo and the
	// edges of the header.
	const auto one = style::ConvertScale(1000) / 1000.;
	const auto radius = st::infoProfileTopBarGiftSize * 0.6;
	const auto photo = QRectF(userpicGeometry());
	const auto center = photo.center();
	const auto stop = photo.width() / 2. + 9. * one + radius;
	const auto edges = QRectF(
		QPointF(radius + 4. * one, radius + 4. * one),
		QPointF(
			width() - radius - 4. * one,
			center.y() + 54. * one + radius));
	auto homes = std::vector<QPointF>();
	auto was = std::vector<QPointF>();
	for (auto &gift : _pinnedToTopGifts) {
		was.push_back(std::exchange(gift.off, QPointF()));
		homes.push_back(calculateGiftPosition(
			gift.position,
			_progress.current(),
			userpicGeometry()));
	}
	const auto count = int(homes.size());
	auto places = std::vector<QPointF>();
	for (auto i = 0; i != count; ++i) {
		places.push_back(homes[i] + was[i]);
	}
	const auto dot = [](QPointF a, QPointF b) {
		return a.x() * b.x() + a.y() * b.y();
	};
	const auto length = [](QPointF a) {
		return std::hypot(a.x(), a.y());
	};
	const auto steps = std::max(int(std::ceil(passed / 0.007)), 1);
	const auto part = passed / steps;
	for (auto step = 0; step != steps; ++step) {
		for (auto i = 0; i != count; ++i) {
			auto &gift = _pinnedToTopGifts[i];
			auto &place = places[i];
			auto &speed = gift.speed;
			const auto mine = held && (gift.position == _sandGiftPulled);
			const auto to = mine ? _sandGiftAt : homes[i];
			const auto hard = mine ? 620. : 46.;
			const auto soft = 2. * (mine ? 0.8 : 0.5) * std::sqrt(hard);
			speed += ((to - place) * hard - speed * soft) * part;
			const auto fast = length(speed);
			const auto most = 1500. * one;
			if (fast > most) {
				speed *= most / fast;
			}
			place += speed * part;
			const auto wall = [&](QPointF out, float64 deep) {
				if (deep >= 0.) {
					return;
				}
				place -= out * deep;
				const auto into = -dot(speed, out);
				if (into > 0.) {
					speed += out * into * 1.5;
				}
			};
			wall({ 1., 0. }, place.x() - edges.left());
			wall({ -1., 0. }, edges.right() - place.x());
			wall({ 0., 1. }, place.y() - edges.top());
			wall({ 0., -1. }, edges.bottom() - place.y());
			const auto from = place - center;
			const auto apart = std::max(length(from), 0.01);
			if (apart < stop) {
				wall(from / apart, apart - stop);
			}
		}
		for (auto i = 0; i != count; ++i) {
			for (auto j = i + 1; j != count; ++j) {
				const auto between = places[j] - places[i];
				const auto apart = std::max(length(between), 0.01);
				const auto close = radius * 1.84;
				if (apart >= close) {
					continue;
				}
				auto &first = _pinnedToTopGifts[i];
				auto &second = _pinnedToTopGifts[j];
				const auto fixed = [&](const PinnedToTopGiftEntry &gift) {
					return held && (gift.position == _sandGiftPulled);
				};
				const auto a = fixed(first) ? 0. : 1.;
				const auto b = fixed(second) ? 0. : 1.;
				const auto sum = std::max(a + b, 1.);
				const auto out = between / apart;
				const auto deep = (close - apart) / sum;
				places[i] -= out * (deep * a);
				places[j] += out * (deep * b);
				const auto into = dot(first.speed - second.speed, out);
				if (into > 0.) {
					const auto push = into * 1.7 / sum;
					first.speed -= out * (push * a);
					second.speed += out * (push * b);
				}
			}
		}
	}
	auto quiet = !held && (_sandGiftPull < 0.01);
	for (auto i = 0; i != count; ++i) {
		auto &gift = _pinnedToTopGifts[i];
		gift.off = places[i] - homes[i];
		quiet = quiet
			&& (length(gift.off) < 0.5 * one)
			&& (length(gift.speed) < 5. * one);
	}
	if (quiet) {
		for (auto &gift : _pinnedToTopGifts) {
			gift.off = gift.speed = QPointF();
		}
		_sandGiftPull = 0.;
		_sandGiftPulled = -1;
		_sandGiftMotion.stop();
		sandPlaceRing();
	} else if (_sandRing) {
		_sandRing->follow();
	}
''' + text[b:]
    once('''	if (position == _sandGiftPulled) {
		giftPos += (_sandGiftAt - giftPos) * _sandGiftPull;
	}
''', '')
    once('''			acy + (giftPos.y() - acy) * collapse);
	}

	return giftPos;
''', '''			acy + (giftPos.y() - acy) * collapse);
	}
	for (const auto &gift : _pinnedToTopGifts) {
		if (gift.position == position) {
			giftPos += gift.off * collapse;
			break;
		}
	}

	return giftPos;
''')
    # Only the gifts, without anything around them.
    a = text.index('				Ui::Sand::PaintBubble(\n')
    b = text.index('				p.drawImage(\n', a)
    text = text[:a] + text[b:]
    # While they fly the ring is painted by the header, below the gifts.
    once('		&& !_sandOpen\n		&& !_sandOpenAnimation.animating()\n		&& !(_giftsAppearing',
         '		&& !_sandOpen\n		&& !_sandGiftMotion.animating()\n		&& !_sandOpenAnimation.animating()\n		&& !(_giftsAppearing')
    with open(path, 'w', encoding='utf-8', newline='\n') as f:
        f.write(text)

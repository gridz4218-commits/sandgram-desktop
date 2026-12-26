"""0.10: a sharp photo in the profile, the sign near the clock, a calm avatar."""
import os
import shutil


def apply(root, S, edit):
    here = os.path.dirname(os.path.abspath(__file__))
    for name in ('h', 'cpp'):
        for part in ('player.', 'picture.'):
            shutil.copy(os.path.join(here, part + name), S('ui/effects/sand_' + part + name))
    edit(os.path.join(root, 'CMakeLists.txt'),
        ('    ui/effects/sand_tools.cpp\n', '    ui/effects/sand_picture.cpp\n    ui/effects/sand_picture.h\n    ui/effects/sand_player.cpp\n    ui/effects/sand_player.h\n    ui/effects/sand_tools.cpp\n'))
    # No white dot on the own photo, the menu shows other accounts anyway.
    path = S('window/window_filters_menu.cpp')
    with open(path, encoding='utf-8') as f:
        text = f.read()
    start = text.index('		if (_sandOthers > 0) {\n')
    end = text.index('\n		}\n', start) + 5
    with open(path, 'w', encoding='utf-8', newline='\n') as f:
        f.write(text[:start] + text[end:])

    # The circle in the profile is made from the large photo when it is here.
    edit(S('info/profile/info_profile_top_bar.cpp'),
        ('	auto chooseProfilePhoto = setupUserpicButton(controller);\n', '	auto chooseProfilePhoto = setupUserpicButton(controller);\n	sandLoadPhoto();\n'),
        ('		_cachedUserpic = std::move(image);\n		_cachedUserpic.setDevicePixelRatio(style::DevicePixelRatio());\n	}\n	if (_communityEffect) {\n', """		if (_sandPhotoReady
			&& !_sandPhoto.isNull()
			&& !_peer->monoforumBroadcast()
			&& _source != Source::Community
			&& _peer->userpicShape() == Ui::PeerUserpicShape::Circle) {
			const auto side = std::min(
				_sandPhoto.width(),
				_sandPhoto.height());
			image = Images::Circle(_sandPhoto.copy(
				(_sandPhoto.width() - side) / 2,
				(_sandPhoto.height() - side) / 2,
				side,
				side).scaled(
					scaled,
					scaled,
					Qt::IgnoreAspectRatio,
					Qt::SmoothTransformation));
		}
		_cachedUserpic = std::move(image);
		_cachedUserpic.setDevicePixelRatio(style::DevicePixelRatio());
	}
	if (_communityEffect) {
"""))

    # Near the clock: the dot has a gap around it and the colour of the sign.
    edit(S('platform/win/tray_win.cpp'),
        ('[[nodiscard]] QImage MonochromeWithDot(QImage image, style::color color) {\n', '[[nodiscard]] QImage MonochromeWithDot(QImage image, bool darkMode) {\n'),
        ('	p.setBrush(color);\n	p.setPen(Qt::NoPen);\n', """	p.setPen(Qt::NoPen);
	p.setBrush(Qt::black);
	p.setCompositionMode(QPainter::CompositionMode_Clear);
	p.drawEllipse(QRectF(9.4 * xm, 9.4 * ym, 7.2 * xm, 7.2 * ym));
	p.setCompositionMode(QPainter::CompositionMode_SourceOver);
	p.setBrush(darkMode ? Qt::white : Qt::black);
"""),
        ('		1.7 * xm,\n		10.5 * ym,\n', '		10.7 * xm,\n		10.7 * ym,\n'),
        ('MonochromeWithDot(std::move(result), args.bg)', 'MonochromeWithDot(std::move(result), *darkMode)'))

    # The profile in the color of the photo: people, groups and channels.
    edit(S('info/profile/info_profile_top_bar.cpp'),
        ('		: (colorProfile && !colorProfile->bg.empty())\n		? std::optional<QColor>(colorProfile->bg.front())\n		: std::nullopt);\n}\n', """		: _sandTint.isValid()
		? std::optional<QColor>(Ui::BlendColors(
			_sandTint,
			Ui::Sand::Bg(),
			0.55))
		: std::nullopt);
}
"""),
        ('	if (!_hasGradientBg) {\n		paintEdges(p, clipBounds);\n', '	if (_sandTint.isValid()) {\n		sandPaintTint(p, clipBounds);\n	} else if (!_hasGradientBg) {\n		paintEdges(p, clipBounds);\n'))
    edit(S('info/profile/info_profile_top_bar_action_button.cpp'),
        ('				anim::with_alpha(Ui::Sand::Panel(), 0.92),\n				anim::with_alpha(Ui::Sand::Hover(), 0.96),\n', """				(_fgColor
					? _bgColor
					: anim::with_alpha(Ui::Sand::Panel(), 0.92)),
				(_fgColor
					? _bgColor.lighter(125)
					: anim::with_alpha(Ui::Sand::Hover(), 0.96)),
"""),
        ('	p.setPen(Ui::Sand::Sub());\n	p.drawText(\n', '	p.setPen(_fgColor\n		? anim::with_alpha(Ui::Sand::Fg(), 0.78)\n		: Ui::Sand::Sub());\n	p.drawText(\n'))

    # The messages go under the header, only a dark shade is above them.
    edit(S('history/view/history_view_top_bar_widget.h'),
        ('public:\n', 'public:\n	void setSandUnder(Fn<void(QPainter&, QRect)> under) {\n		_sandUnder = std::move(under);\n	}\n\n'),
        ('	[[nodiscard]] bool sandBig() const;\n', '	[[nodiscard]] bool sandBig() const;\n	Fn<void(QPainter&, QRect)> _sandUnder;\n'))
    edit(S('history/view/history_view_top_bar_widget.cpp'),
        ('		p.fillRect(QRect(0, 0, width(), barHeight()), Ui::Sand::Bg());\n', """		p.fillRect(QRect(0, 0, width(), barHeight()), Ui::Sand::Bg());
		if (_sandUnder) {
			_sandUnder(p, e->rect());
			Ui::Sand::PaintHeadShade(p, QRect(0, 0, width(), barHeight()));
		}
"""))
    edit(S('history/history_widget.cpp'),
        ('	_scroll->scrolls() | rpl::on_next([=] {\n', """	_topBar->setSandUnder([=](QPainter &p, QRect clip) {
		if (!_list || _list->isHidden() || _scroll->isHidden()) {
			return;
		}
		const auto left = _scroll->x();
		const auto shift = _scroll->y() - _scroll->scrollTop();
		const auto part = clip.translated(-left, -shift).intersected(
			QRect(0, 0, _list->width(), _scroll->scrollTop()));
		if (!part.isEmpty()) {
			_list->render(
				&p,
				part.topLeft() + QPoint(left, shift),
				QRegion(part),
				QWidget::RenderFlags());
		}
	});
	_scroll->scrolls() | rpl::on_next([=] {
		_topBar->update();
	}, lifetime());
	_scroll->scrolls() | rpl::on_next([=] {
"""))

    # Music has its own player: a capsule below the chats and a large card.
    edit(S('media/player/media_player_instance.h'),
        ('	[[nodiscard]] bool nextAvailable(AudioMsgId::Type type) const;\n', '	[[nodiscard]] std::vector<HistoryItem*> sandQueue();\n\n	[[nodiscard]] bool nextAvailable(AudioMsgId::Type type) const;\n'))
    edit(S('media/player/media_player_instance.cpp'),
        ('HistoryItem *Instance::itemByIndex(', """std::vector<HistoryItem*> Instance::sandQueue() {
	constexpr auto kLimit = 200;
	auto result = std::vector<HistoryItem*>();
	const auto data = &_songData;
	if (!data->history || !data->playlistSlice) {
		if (const auto document = data->current.audio()) {
			if (const auto item = document->owner().message(
					data->current.contextId())) {
				result.push_back(item);
			}
		}
		return result;
	}
	// The newest is the first one, as in the list of music of a chat.
	const auto size = int(data->playlistSlice->size());
	for (auto i = size; i != 0 && int(result.size()) < kLimit;) {
		if (const auto item = itemByIndex(data, --i)) {
			result.push_back(item);
		}
	}
	return result;
}

HistoryItem *Instance::itemByIndex("""))
    path = S('mainwidget.cpp')
    edit(path,
        ('		if (!ttlSeconds) {\n			createPlayer();\n		}\n', """		const auto own = (state.id.type() == AudioMsgId::Type::Song)
			&& !isOneColumn()
			&& _dialogs;
		if (own && _player && _player->toggled()) {
			closeBothPlayers();
		} else if (!ttlSeconds && !own) {
			createPlayer();
		}
"""))
    edit(S('dialogs/dialogs_widget.h'),
        ('	object_ptr<BottomButton> _loadMoreChats', '	base::unique_qptr<Ui::RpWidget> _sandPlayer;\n	object_ptr<BottomButton> _loadMoreChats'))
    edit(S('dialogs/dialogs_widget.cpp'),
        ('#include "dialogs/dialogs_widget.h"\n', '#include "dialogs/dialogs_widget.h"\n\n#include "ui/effects/sand_player.h"\n'),
        ('		setupDownloadBar();\n', """		setupDownloadBar();
		_sandPlayer = SandPlayer::CreateBar(this, controller, [=] {
			crl::on_main(this, [=] { updateControlsGeometry(); });
		});
"""),
        ('	putBottomButton(_updateTelegram);\n', '	putBottomButton(_sandPlayer);\n	putBottomButton(_updateTelegram);\n'))

    # The music of a profile is a capsule right below the name.
    edit(S('info/profile/info_profile_music_button.h'),
        ('namespace Info::Profile {\n', 'class DocumentData;\n\nnamespace SandPlayer {\nclass MiniCover;\n} // namespace SandPlayer\n\nnamespace Info::Profile {\n'),
        ('	Ui::Text::FormatSongName name;\n', '	Ui::Text::FormatSongName name;\n	DocumentData *document = nullptr;\n'),
        ('	QImage _cache;\n', '	QImage _cache;\n	std::shared_ptr<SandPlayer::MiniCover> _sandCover;\n'))
    edit(S('info/profile/info_profile_music_button.cpp'),
        ('#include "info/profile/info_profile_music_button.h"\n', '#include "info/profile/info_profile_music_button.h"\n\n#include "ui/effects/sand_player.h"\n'),
        (', _noteWidth(st::infoProfileBalancePillLabelFont->width(_noteSymbol))\n', ', _noteWidth(st::infoProfileBalancePillHeight\n	- st::infoProfileBalancePillPadding.left() / 2)\n'),
        ('	const auto result = data.name.textWithEntities();\n', '	const auto result = data.name.textWithEntities();\n	_sandCover = data.document\n		? SandPlayer::CreateMiniCover(this, data.document)\n		: nullptr;\n'),
        ('	p.drawImage(0, 0, _cache);\n', """	p.drawImage(0, 0, _cache);
	if (_sandCover) {
		const auto skip = st::infoProfileBalancePillHeight / 10;
		const auto side = height() - 2 * skip;
		_sandCover->paint(
			p,
			QRect(skip * 2, skip, side, side),
			_colors.primary);
	}
"""),
        ('	p.drawText(left, _baseline, _noteSymbol);\n', ''))
    edit(S('info/profile/info_profile_pills.cpp'),
        ('#include "info/profile/info_profile_pills.h"\n', '#include "info/profile/info_profile_pills.h"\n\n#include "ui/effects/sand_player.h"\n'),
        ('	const auto music = _music.get();\n	music->setClickedCallback([=] {\n		if (music->actionable() && showSavedMusic) {\n', """	const auto music = _music.get();
	const auto track = _lifetime.make_state<DocumentData*>(nullptr);
	music->setClickedCallback([=] {
		if (music->actionable()
			&& *track
			&& SandPlayer::PlayFrom(controller, user, *track)) {
			return;
		} else if (music->actionable() && showSavedMusic) {
"""),
        ('	) | rpl::on_next([=](DocumentData *document) {\n		if (document) {\n			music->updateData({ Ui::Text::FormatSongNameFor(document) });\n', """	) | rpl::on_next([=](DocumentData *document) {
		*track = document;
		if (document) {
			music->updateData({
				Ui::Text::FormatSongNameFor(document),
				document });
"""))
    edit(S('info/profile/info_profile_top_bar.cpp'),
        ('			- padding.bottom()\n			- int(base::SafeRound(reserve * progress));\n', '			- padding.bottom();\n'),
        ('			_pills->place(bottom + st::infoProfileTopBarPillsSkip, progress);\n', '			_pills->place(bottom - resultHeight - reserve, progress);\n'))

    # A picture of the chosen messages.
    edit(S('history/history_inner_widget.h'),
        ('	void clearSelected(bool onlyTextSelection = false);\n', '	void clearSelected(bool onlyTextSelection = false);\n	void sandPicture();\n'))
    path = S('history/history_inner_widget.cpp')
    with open(path, encoding='utf-8') as f:
        text = f.read()
    old = '			_menu->addAction(tr::lng_context_clear_selection(tr::now), [=] {\n'
    assert text.count(old) == 2
    text = text.replace(old, """			if (selectedState.count > 0 && !hasCopyRestrictionForSelected()) {
				_menu->addAction(Ui::Sand::Word(
					"Make a picture",
					"Сделать картинку"
				), [=] {
					sandPicture();
				}, &st::menuIconPhoto);
			}
""" + old)
    with open(path, 'w', encoding='utf-8', newline='\n') as f:
        f.write(text)
    edit(path,
        ('#include "history/history_inner_widget.h"\n', '#include "history/history_inner_widget.h"\n\n#include "ui/effects/sand.h"\n#include "ui/effects/sand_picture.h"\n'),
        ('	enumerateUserpics([&](not_null<Element*> view, int userpicTop) {\n		// stop the enumeration if the userpic is below', '	enumerateUserpics([&](not_null<Element*> view, int userpicTop) {\n		if (SandPicture::HideNames()) {\n			return false;\n		}\n		// stop the enumeration if the userpic is below'),
        ('int HistoryInner::itemTop(const HistoryItem *item) const {\n', """void HistoryInner::sandPicture() {
	auto parts = std::vector<SandPicture::Part>();
	for (const auto &item : _selected) {
		const auto view = viewByItem(item);
		const auto top = view ? itemTop(view) : -1;
		if (top >= 0) {
			parts.push_back({ top, view->height() });
		}
	}
	_widget->clearSelected();
	SandPicture::Make(_controller, this, std::move(parts));
}

int HistoryInner::itemTop(const HistoryItem *item) const {
"""))

    # Names may be hidden on it, and photos have a light of their colors.
    edit(S('history/view/history_view_message.cpp'),
        ('#include "history/view/history_view_message.h"\n', """#include "history/view/history_view_message.h"

#include "data/data_photo.h"
#include "data/data_photo_media.h"
#include "ui/effects/sand.h"
#include "ui/effects/sand_picture.h"
#include "ui/image/image.h"
"""),
        ('	const auto item = data();\n	if (!displayFromName()) {\n		return;\n	}\n	const auto badgeWidth = rightBadgeWidth();\n', """	const auto item = data();
	if (!displayFromName()) {
		return;
	} else if (SandPicture::HideNames()) {
		const auto height = st::msgNameFont->height / 2;
		auto color = Ui::Sand::Sub();
		color.setAlphaF(0.4);
		Ui::Sand::PaintPanel(p, QRect(
			trect.left(),
			trect.top() + (st::msgNameFont->height - height) / 2,
			std::min(trect.width(), st::msgNameFont->height * 4),
			height), color);
		trect.setTop(trect.top() + st::msgNameFont->height);
		return;
	}
	const auto badgeWidth = rightBadgeWidth();
"""),
        ('	const auto roll = media ? media->bubbleRoll() : Media::BubbleRoll();\n', """	if (mediaDisplayed && Ui::Sand::PhotoLight()) {
		const auto original = item->media();
		if (const auto photo = original ? original->photo() : nullptr) {
			Ui::Sand::PaintLight(
				p,
				g,
				0,
				width(),
				SandPhotoColor(photo));
		}
	}
	const auto roll = media ? media->bubbleRoll() : Media::BubbleRoll();
"""),
        ('void Message::draw(QPainter &p, PaintContext context) const {\n', """namespace {

// Counted once for every photo.
[[nodiscard]] QColor SandPhotoColor(not_null<PhotoData*> photo) {
	static auto Cache = base::flat_map<PhotoId, QColor>();
	const auto i = Cache.find(photo->id);
	if (i != end(Cache)) {
		return i->second;
	}
	const auto media = photo->activeMediaView();
	if (!media) {
		return QColor();
	}
	const auto image = [&]() -> Image* {
		using Size = Data::PhotoSize;
		for (const auto size : { Size::Small, Size::Thumbnail, Size::Large }) {
			if (const auto result = media->image(size)) {
				return result;
			}
		}
		return media->thumbnailInline();
	}();
	if (!image) {
		return QColor();
	}
	if (Cache.size() > 2000) {
		Cache.clear();
	}
	const auto color = Ui::Sand::MainColor(image->original());
	Cache.emplace(photo->id, color);
	return color;
}

} // namespace

void Message::draw(QPainter &p, PaintContext context) const {
"""))
    edit(S('settings/sections/settings_main.cpp'),
        ('	const auto sparks = builder.addButton({\n', """	const auto light = builder.addButton({
		.id = u"sandgram/photo-light"_q,
		.title = rpl::single(Ui::Sand::Word(
			"Light around photos",
			"Свет вокруг фото")),
		.icon = { &st::menuIconPhoto },
		.toggled = rpl::single(Ui::Sand::PhotoLight()),
		.keywords = { u"sandgram"_q, u"photo"_q, u"light"_q },
	});
	if (light) {
		light->toggledValue() | rpl::on_next([](bool on) {
			Ui::Sand::SetPhotoLight(on);
		}, light->lifetime());
	}
	const auto sparks = builder.addButton({
"""))
    chats(S, edit)


def chats(S, edit):
    # Chats are opened by the new view, the old one is only a spare.
    path = S('history/view/history_view_chat_section.cpp')
    edit(path,
        ('	setupSendingLanding();\n	if (session().supportMode()', """	_topBar->setSandUnder([=](QPainter &p, QRect clip) {
		if (!_inner || _inner->isHidden() || _scroll->isHidden()) {
			return;
		}
		const auto shift = _inner->mapTo(this, QPoint());
		const auto part = clip.translated(-shift).intersected(
			QRect(0, 0, _inner->width(), _scroll->y() - shift.y()));
		if (!part.isEmpty()) {
			_inner->render(
				&p,
				part.topLeft() + shift,
				QRegion(part),
				QWidget::RenderFlags());
		}
	});
	_scroll->scrolls() | rpl::on_next([=] {
		_topBar->update();
	}, lifetime());
	setupSendingLanding();
	if (session().supportMode()"""),
        ('		? _bottom->contentHeight()\n', '		? (_bottom->contentHeight() + Ui::Sand::Gap())\n'),
        ('	Ui::Sand::Fade(_scroll.get());\n', '	Ui::Sand::Fade(_scroll.get(), true);\n'),
        ('		_bottom->setGeometry(0, bottom - bottomHeight, width(), bottomHeight);\n', '		bottom -= gap;\n		_bottom->setGeometry(0, bottom - bottomHeight, width(), bottomHeight);\n'))
    edit(S('history/view/controls/history_view_bottom_controls.cpp'),
        ('#include "history/view/controls/history_view_bottom_controls.h"\n', '#include "history/view/controls/history_view_bottom_controls.h"\n\n#include "ui/effects/sand.h"\n'),
        ('BottomControls::BottomControls(\n', """namespace {

// A capsule in the middle instead of a bar on the whole width.
[[nodiscard]] QRect SandCapsule(int width) {
	const auto wide = std::min(
		width - 2 * Ui::Sand::Gap(),
		style::ConvertScale(330));
	return QRect(
		(width - wide) / 2,
		0,
		wide,
		st::historyComposeButton.height);
}

void SandPlace(QWidget *button, int width) {
	const auto rect = SandCapsule(width);
	button->setGeometry(rect);
	Ui::Sand::RoundWidget(button, rect.height() / 2);
}

} // namespace

BottomControls::BottomControls(
"""),
        ('			button->moveToRight(0, 0, width);\n', '			button->moveToRight(0, 0, SandCapsule(width).width());\n'),
        ('			button->moveToLeft(0, 0, width);\n', '			button->moveToLeft(0, 0, SandCapsule(width).width());\n'),
        ('	const auto fullRect = QRect(0, 0, w, st::historyComposeButton.height);\n', ''),
        *[('		_' + name + '->setGeometry(fullRect);\n', '		SandPlace(_' + name + '.get(), w);\n') for name in (
            'botStart', 'unblock', 'joinChannel', 'joinGroup', 'muteUnmute', 'reportMessages')])
    edit(S('history/view/history_view_list_widget.h'),
        ('	void cancelSelection();\n', '	void cancelSelection();\n	void sandPicture();\n'))
    edit(S('history/view/history_view_list_widget.cpp'),
        ('#include "ui/effects/sand.h"\n', '#include "ui/effects/sand.h"\n#include "ui/effects/sand_picture.h"\n'),
        ('	if (_context == Context::ShortcutMessages) {\n		return;\n	}\n	const auto session = &this->session();\n	enumerateUserpics(', '	if (_context == Context::ShortcutMessages\n		|| SandPicture::HideNames()) {\n		return;\n	}\n	const auto session = &this->session();\n	enumerateUserpics('),
        ('void ListWidget::cancelSelection() {\n', """void ListWidget::sandPicture() {
	const auto window = controller();
	auto parts = std::vector<SandPicture::Part>();
	for (const auto &id : collectSelectedIds()) {
		if (const auto view = viewForItem(id)) {
			parts.push_back({ itemTop(view), view->height() });
		}
	}
	cancelSelection();
	SandPicture::Make(window, this, std::move(parts));
}

void ListWidget::cancelSelection() {
"""))
    edit(S('history/view/history_view_context_menu.cpp'),
        ('#include "history/view/history_view_context_menu.h"\n', '#include "history/view/history_view_context_menu.h"\n\n#include "ui/effects/sand.h"\n'),
        ('	menu->addAction(tr::lng_context_clear_selection(tr::now), [=] {\n		list->cancelSelection();\n', """	if (!list->hasCopyRestrictionForSelected()) {
		menu->addAction(Ui::Sand::Word(
			"Make a picture",
			"Сделать картинку"
		), [=] {
			list->sandPicture();
		}, &st::menuIconPhoto);
	}
	menu->addAction(tr::lng_context_clear_selection(tr::now), [=] {
		list->cancelSelection();
"""))

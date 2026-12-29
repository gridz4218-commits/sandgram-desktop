"""Apply after layout, translations and the split settings sections."""
from pathlib import Path
import shutil


def apply(root, S, edit):
    for ext in ('h', 'cpp'):
        name = 'kept.' + ext
        shutil.copy(Path(__file__).with_name(name), S('ui/effects/sand_' + name))
    edit(Path(root) / 'CMakeLists.txt',
         ('    ui/effects/sand_archive.cpp\n',
          '    ui/effects/sand_archive.cpp\n    ui/effects/sand_kept.h\n    ui/effects/sand_kept.cpp\n'))

    def patch(name, *pairs):
        header = f'#include "{name}.h"'
        edit(S(name + '.cpp'), (header, header + '\n#include "ui/effects/sand_kept.h"'), *pairs)

    # Insert into the final Privacy section, immediately below the receipt picker.
    main = S('settings/sections/settings_main.cpp')
    code = Path(main).read_text(encoding='utf-8')
    start = code.index('.id = u"sandgram/receipts"_q')
    end = code.index('\n	});', start) + len('\n	});')
    row = code[start:end]
    patch('settings/sections/settings_main', (row, row + '''
	SandSwitch(builder, u"sandgram/keep-deleted"_q,
		Ui::Sand::Word("Keep deleted messages", "Сохранять удалённые сообщения"),
		&st::menuIconClear, SandKept::Enabled(builder.session()),
		[session = builder.session()](bool on) { SandKept::SetEnabled(session, on); },
		{ u"sandgram"_q, u"deleted"_q, u"видалені"_q, u"удалённые"_q });
	builder.addDividerText(rpl::single(Ui::Sand::Word(
		"Local copies only. Turning this off removes saved copies. Media depends on the cache.",
		"Копии только на устройстве. Отключение удаляет копии. Медиа зависят от кеша.")));'''))
    patch('apiwrap',
        ('		forwardMessages(std::move(toForward), action);',
         '''		// A deleted server id cannot be forwarded. Re-send its content only
		// when the user explicitly confirms a normal forward in the composer.
		auto &items = toForward.items;
		for (auto i = items.begin(); i != items.end();) {
			const auto item = *i;
			if (!SandKept::Deleted(item) || !item->allowsForward()) {
				++i;
				continue;
			}
			const auto media = item->media();
			const auto doc = (media && !media->webpage()) ? media->document() : nullptr;
			const auto photo = (media && !media->webpage()) ? media->photo() : nullptr;
			const auto &text = item->originalText();
			if (!doc && !photo && text.text.isEmpty()) {
				++i;
				continue;
			}
			auto copy = MessageToSend(SendAction(action));
			copy.action.clearDraft = false;
			if ((!doc && !photo) || toForward.options != Data::ForwardOptions::NoNamesAndCaptions) {
				copy.textWithTags = { text.text, TextUtilities::ConvertEntitiesToTextTags(text.entities) };
			}
			if (doc) {
				Api::SendExistingDocument(std::move(copy), doc);
			} else if (photo) {
				Api::SendExistingPhoto(std::move(copy), photo);
			} else {
				sendMessage(std::move(copy));
			}
			i = items.erase(i);
		}
		if (!items.empty()) {
			forwardMessages(std::move(toForward), action);
		}'''))
    patch('history/history',
        ('	if (newMessage && result->out() && result->isRegular()) {',
         '	SandKept::Observe(result, message, newMessage);\n	if (newMessage && result->out() && result->isRegular()) {'),
        ('void History::destroyMessage(not_null<HistoryItem*> item) {',
         'void History::destroyMessage(not_null<HistoryItem*> item) {\n	SandKept::Forget(item);'),
        ('void History::clear(ClearType type, bool markEmpty) {',
         '''void History::clear(ClearType type, bool markEmpty) {
	if (type != ClearType::Unload) {
		SandKept::Clear(this);
	}'''),
        ('	const auto goodDate = [&](TimeId date) {\n		return (date >= firstDate && date < lastDate);',
         '''	for (const auto &message : SandKept::InRange(this, firstDate, lastDate)) {
		const auto id = IdFromMessage(message);
		const auto item = createItem(id, message, MessageFlags(), false);
		if (!item->mainView()) {
			insertMessageToBlocks(item);
		}
	}
	const auto goodDate = [&](TimeId date) {
		return (date >= firstDate && date < lastDate);'''))
    patch('data/data_session',
        ('		existing->applyEdition(HistoryMessageEdition(_session, data));\n	});',
         '		existing->applyEdition(HistoryMessageEdition(_session, data));\n	});\n	SandKept::Observe(existing, data, false);'),
        ('			history->rememberDeletedMessage(messageId.v);\n			toDestroy.push_back(i->second);',
         '''			if (SandKept::Keep(i->second)) {
				continue;
			}
			history->rememberDeletedMessage(messageId.v);
			toDestroy.push_back(i->second);'''),
        ('		if (const auto item = nonChannelMessage(messageId.v)) {\n			const auto history = item->history();',
         '''		if (const auto item = nonChannelMessage(messageId.v)) {
			if (SandKept::Keep(item)) {
				continue;
			}
			const auto history = item->history();'''))
    patch('history/view/history_view_element',
        ('bool Element::sandHidesInfo() const {\n	const auto item = data();',
         '''bool Element::sandHidesInfo() const {
	const auto item = data();
	if (SandKept::Deleted(item)) {
		return false;
	}'''))
    patch('history/view/history_view_bottom_info',
        ('	if (const auto editedDate = message->displayedEditDate()) {',
         '''	if (SandKept::Deleted(item)) {
		const auto label = Ui::Sand::Word("Deleted", "Удалено");
		result.author = result.author.isEmpty() ? label : (label + u" · "_q + result.author);
	}
	if (const auto editedDate = message->displayedEditDate()) {'''),
        ('#include "ui/effects/sand_kept.h"', '#include "ui/effects/sand_kept.h"\n#include "ui/effects/sand.h"'))

    layout(S, edit)


def layout(S, edit):
    top = S('ui/effects/premium_top_bar.cpp')
    edit(top,
        ('	const auto availableWidth = width() - padding.left() - padding.right();',
         '''	const auto sand = property("sandSettingsCover").toBool();
	const auto availableWidth = std::max(1, width() - padding.left() - padding.right()
		- (sand ? 2 * Ui::Sand::CardSide() : 0));'''),
        ('''	_about->resizeToWidth(_aboutMaxWidth ? _aboutMaxWidth : availableWidth);
	_about->moveToLeft(
		padding.left()
			+ (_aboutMaxWidth ? (availableWidth - _about->width()) / 2 : 0),
		aboutTop);''',
         '''	_about->resizeToWidth(_aboutMaxWidth
		? (sand ? std::min(_aboutMaxWidth, availableWidth) : _aboutMaxWidth)
		: availableWidth);
	_about->moveToLeft(
		sand ? (width() - _about->width()) / 2
			: padding.left() + (_aboutMaxWidth ? (availableWidth - _about->width()) / 2 : 0),
		aboutTop);'''),
        ('			_particles3d->paint(p, field);',
         '''			p.save();
			if (property("sandSettingsCover").toBool()) {
				p.setClipRect(QRect(0, 0, width(), int(rect::bottom(_starRect))
					+ style::ConvertScale(5)), Qt::IntersectClip);
			}
			_particles3d->paint(p, field);
			p.restore();'''),
        ('			_ministars.paint(p);',
         '''			p.save();
			if (property("sandSettingsCover").toBool()) {
				p.setClipRect(QRect(0, 0, width(), int(rect::bottom(_starRect))
					+ style::ConvertScale(5)), Qt::IntersectClip);
			}
			_ministars.paint(p);
			p.restore();'''))
    edit(S('settings/sections/settings_business.cpp'),
        ('''	content->setMaximumHeight(st::settingsPremiumTopHeight);
	content->setMinimumHeight(st::settingsPremiumTopHeight);

	content->resize(content->width(), content->maximumHeight());''',
         '''	content->additionalHeight() | rpl::on_next([=](int extra) {
		const auto h = st::settingsPremiumTopHeight + extra;
		content->setFixedHeight(h);
	}, content->lifetime());'''))
    edit(S('settings/sections/settings_credits.cpp'),
        ('	const auto state = content->lifetime().make_state<State>();\n\n	{\n		const auto button = content->add(',
         '''	const auto state = content->lifetime().make_state<State>();
	Ui::AddSkip(content, st::settingsPrivacySkip);

	{
		const auto button = content->add('''),
        ('		button->setContext([&]() -> Ui::Text::MarkedContext {',
         '		button->setFullRadius(true);\n		button->setContext([&]() -> Ui::Text::MarkedContext {'),
        ('	Ui::AddSkip(content);\n	Ui::AddSkip(content);\n	Ui::AddSkip(content, st::lineWidth);',
         '	Ui::AddSkip(content, st::settingsPrivacySkip / 2);'),
        ('	Ui::AddSkip(content, st::lineWidth);\n	Ui::AddSkip(content, st::lineWidth);\n	Ui::AddSkip(content);\n\n	Ui::AddSkip(content);\n	if (isCurrency) {',
         '	Ui::AddSkip(content, st::settingsPrivacySkip / 2);\n	if (isCurrency) {'))
    # SandGap draws 14 logical pixels of each adjacent card in the divider.
    # Restore the same end cap at the end of the help group.
    edit(S('settings/sections/settings_main.cpp'),
        ('	builder.addSkip();\n}\n\nvoid BuildValidationSuggestions(',
         '	builder.addSkip(st::settingsPrivacySkip + 4 * st::lineWidth);\n}\n\nvoid BuildValidationSuggestions('))
    edit(S('settings/settings_builder.cpp'),
        ('void SectionBuilder::addSkip() {\n	v::match(_context, [&](const WidgetContext &ctx) {\n		Ui::AddSkip(ctx.container);',
         '''void SectionBuilder::addSkip() {
	v::match(_context, [&](const WidgetContext &ctx) {
		Ui::AddSkip(ctx.container, st::lineWidth * 4);'''))

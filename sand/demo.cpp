/*
Sandgram: example chats for pictures of the interface. By woyd (@alacud).
License: GPL-3.0-or-later with OpenSSL exception, same as Telegram Desktop.
*/
#include "ui/effects/sand_demo.h"

#include "base/call_delayed.h"
#include "base/unixtime.h"
#include "core/application.h"
#include "data/data_chat_filters.h"
#include "data/data_folder.h"
#include "data/data_peer_id.h"
#include "data/data_session.h"
#include "data/data_emoji_statuses.h"
#include "data/data_user.h"
#include "ui/effects/sand_badges.h"
#include "data/data_user.h"
#include "history/history.h"
#include "history/history_item.h"
#include "main/main_account.h"
#include "main/main_domain.h"
#include "main/main_session.h"
#include "main/main_session_settings.h"
#include "storage/storage_facade.h"
#include "ui/effects/sand_player.h"
#include "storage/storage_shared_media.h"
#include "window/themes/window_theme.h"
#include "window/window_controller.h"
#include "window/window_session_controller.h"

#include <QtCore/QBuffer>
#include <QtGui/QImage>
#include <QtGui/QPainter>

namespace Ui::Sand {
namespace {

struct Line {
	bool out = false;
	int minutes = 0;
	QString text;
	bool pinned = false;
	QString song; // File name, the first one has no cover and no duration.
	int seconds = 0;
};

struct Chat {
	uint64 id = 0;
	QString name;
	bool online = false;
	int unread = 0;
	std::vector<Line> lines;
};

[[nodiscard]] std::vector<Chat> Chats() {
	return {
		{ 1001, u"Песочница"_q, true, 0, {
			{ false, 42, u"Это песочница. Напишите что угодно — сообщение улетит песком, а я отвечу."_q, true },
			{ false, 41, u"Ещё попробуйте:\n• открыть другой чат\n• поводить мышкой по фону\n• написать длинное сообщение"_q },
			{ true, 9, u"привет"_q },
			{ false, 8, u"Ещё!"_q },
			{ true, 6, u"красиво рассыпалось"_q, true },
			{ false, 5, u"Долетело. Ни одной песчинки не потерял."_q },
			{ true, 3, u"че делаешь"_q },
			{ false, 2, u"Собираю галактику."_q, true },
			{ false, 1, u"Песок говорит «да»."_q },
		} },
		{ 1002, u"Марк"_q, false, 2, {
			{ true, 300, u"смотри какой фон"_q },
			{ false, 290, u"Откройте другой чат — фигура на фоне пересыплется"_q },
			{ false, 288, u"каждому чату своя"_q },
		} },
		{ 1003, u"Алиса"_q, true, 0, {
			{ false, 420, u"готово?"_q },
			{ true, 410, u"всё, ушёл играться"_q },
		} },
		{ 1004, u"Дана"_q, false, 0, {
			{ false, 1500, u"как тебе?"_q },
			{ true, 1490, u"сильно"_q },
			{ false, 1480, QString(), false, u"The Long Dark - Road Elegy.mp3"_q },
			{ false, 1479, QString(), false, u"Демо Sandgram - Дюны.mp3"_q, 192 },
		} },
		{ 1005, u"Тимур"_q, false, 1, {
			{ true, 4300, u"в субботу играем?"_q },
			{ false, 4290, u"да, давай в субботу"_q },
		} },
	};
}

[[nodiscard]] MTPUser User(
		uint64 id,
		const QString &name,
		bool self,
		bool online) {
	using Flag = MTPDuser::Flag;
	return MTP_user(
		MTP_flags(Flag::f_first_name
			| Flag::f_access_hash
			| Flag::f_status
			| (self ? Flag::f_self : Flag::f_contact)),
		MTP_long(id),
		MTP_long(1), // access_hash
		MTP_string(name),
		MTPstring(), // last_name
		MTPstring(), // username
		MTPstring(), // phone
		MTPUserProfilePhoto(),
		(online
			? MTP_userStatusOnline(MTP_int(base::unixtime::now() + 86400))
			: MTP_userStatusRecently(MTP_flags(0))),
		MTPint(), // bot_info_version
		MTPVector<MTPRestrictionReason>(),
		MTPstring(), // bot_inline_placeholder
		MTPstring(), // lang_code
		MTPEmojiStatus(),
		MTPVector<MTPUsername>(),
		MTPRecentStory(),
		MTPPeerColor(), // color
		MTPPeerColor(), // profile_color
		MTPint(), // bot_active_users
		MTPlong(), // bot_verification_icon
		MTPlong(), // send_paid_messages_stars
		MTPlong()); // linked_community_id
}

[[nodiscard]] MTPChat Channel(uint64 id, const QString &name) {
	using Flag = MTPDchannel::Flag;
	return MTP_channel(
		MTP_flags(Flag::f_broadcast | Flag::f_access_hash),
		MTP_long(id),
		MTP_long(1), // access_hash
		MTP_string(name),
		MTPstring(), // username
		MTP_chatPhotoEmpty(),
		MTP_int(base::unixtime::now()),
		MTPVector<MTPRestrictionReason>(),
		MTPChatAdminRights(),
		MTPChatBannedRights(),
		MTPChatBannedRights(),
		MTPint(), // participants_count
		MTPVector<MTPUsername>(),
		MTPRecentStory(),
		MTPPeerColor(), // color
		MTPPeerColor(), // profile_color
		MTPEmojiStatus(),
		MTPint(), // level
		MTPint(), // subscription_until_date
		MTPlong(), // bot_verification_icon
		MTPlong(), // send_paid_messages_stars
		MTPlong(), // linked_monoforum_id
		MTPlong(), // linked_community_id
		MTPint()); // pinned_msg_id
}

[[nodiscard]] QByteArray Cover() {
	auto image = QImage(320, 320, QImage::Format_RGB32);
	{
		auto p = QPainter(&image);
		p.setRenderHint(QPainter::Antialiasing);
		auto sky = QLinearGradient(0, 0, 0, 320);
		sky.setColorAt(0., QColor(0x2b, 0x1b, 0x5e));
		sky.setColorAt(0.5, QColor(0xc2, 0x43, 0x6f));
		sky.setColorAt(1., QColor(0xff, 0xb0, 0x67));
		p.fillRect(image.rect(), sky);
		p.setPen(Qt::NoPen);
		p.setBrush(QColor(0xff, 0xe3, 0xad));
		p.drawEllipse(QPointF(208, 188), 53, 53);
		p.setBrush(QColor(0x5a, 0x24, 0x53));
		p.drawEllipse(QPointF(70, 390), 230, 150);
		p.setBrush(QColor(0x25, 0x10, 0x2e));
		p.drawEllipse(QPointF(250, 410), 260, 140);
	}
	auto result = QByteArray();
	auto buffer = QBuffer(&result);
	image.save(&buffer, "JPG", 88);
	return result;
}

[[nodiscard]] MTPMessageMedia Song(int id, const Line &line) {
	auto thumbs = QVector<MTPPhotoSize>();
	if (line.seconds) {
		thumbs.push_back(MTP_photoCachedSize(
			MTP_string("m"),
			MTP_int(320),
			MTP_int(320),
			MTP_bytes(Cover())));
	}
	using Flag = MTPDdocument::Flag;
	return MTP_messageMediaDocument(
		MTP_flags(MTPDmessageMediaDocument::Flag::f_document),
		MTP_document(
			MTP_flags(thumbs.isEmpty() ? Flag() : Flag::f_thumbs),
			MTP_long(9000 + id),
			MTP_long(1), // access_hash
			MTP_bytes(),
			MTP_int(base::unixtime::now()),
			MTP_string("audio/mpeg"),
			MTP_long(4 * 1024 * 1024),
			MTP_vector<MTPPhotoSize>(thumbs),
			MTPVector<MTPVideoSize>(),
			MTP_int(2),
			MTP_vector<MTPDocumentAttribute>({
				MTP_documentAttributeFilename(MTP_string(line.song)),
				MTP_documentAttributeAudio(
					MTP_flags(0),
					MTP_int(line.seconds),
					MTPstring(),
					MTPstring(),
					MTPbytes()) })),
		MTPVector<MTPDocument>(), // alt_documents
		MTPPhoto(), // video_cover
		MTPint(), // video_timestamp
		MTPint()); // ttl_seconds
}

[[nodiscard]] MTPMessage Message(
		int id,
		uint64 self,
		uint64 chat,
		const Line &line) {
	using Flag = MTPDmessage::Flag;
	return MTP_message(
		MTP_flags(Flag::f_from_id
			| (line.out ? Flag::f_out : Flag())
			| (line.pinned ? Flag::f_pinned : Flag())
			| (line.song.isEmpty() ? Flag() : Flag::f_media)),
		MTP_int(id),
		MTP_peerUser(MTP_long(line.out ? self : chat)),
		MTPint(), // from_boosts_applied
		MTPstring(), // from_rank
		MTP_peerUser(MTP_long(chat)),
		MTPPeer(), // saved_peer_id
		MTPMessageFwdHeader(),
		MTPlong(), // via_bot_id
		MTPlong(), // via_business_bot_id
		MTPPeer(), // guestchat_via_from
		MTPMessageReplyHeader(),
		MTP_int(base::unixtime::now() - line.minutes * 60),
		MTP_string(line.text),
		line.song.isEmpty() ? MTPMessageMedia() : Song(id, line),
		MTPReplyMarkup(),
		MTPVector<MTPMessageEntity>(),
		MTPint(), // views
		MTPint(), // forwards
		MTPMessageReplies(),
		MTPint(), // edit_date
		MTPstring(), // post_author
		MTPlong(), // grouped_id
		MTPMessageReactions(),
		MTPVector<MTPRestrictionReason>(),
		MTPint(), // ttl_period
		MTPint(), // quick_reply_shortcut_id
		MTPlong(), // effect
		MTPFactCheck(),
		MTPint(), // report_delivery_until_date
		MTPlong(), // paid_message_stars
		MTPSuggestedPost(),
		MTPint(), // schedule_repeat_period
		MTPstring(), // summary_from_language
		MTPRichMessage());
}

[[nodiscard]] MTPDialogFilter Filter(
		int id,
		const QString &name,
		MTPDdialogFilter::Flags flags) {
	return MTP_dialogFilter(
		MTP_flags(flags),
		MTP_int(id),
		MTP_textWithEntities(
			MTP_string(name),
			MTP_vector<MTPMessageEntity>()),
		MTPstring(), // emoticon
		MTPint(), // color
		MTP_vector<MTPInputPeer>(),
		MTP_vector<MTPInputPeer>(),
		MTP_vector<MTPInputPeer>());
}

void Fill(not_null<Main::Session*> session, uint64 self) {
	auto &data = session->data();
	auto id = 1;
	auto dialogs = QVector<MTPDialog>();
	auto songs = std::vector<not_null<HistoryItem*>>();
	data.processChat(Channel(2001, u"Новости Sandgram"_q));
	for (const auto &chat : Chats()) {
		data.processUser(User(chat.id, chat.name, false, chat.online));
		auto older = QVector<MTPMessage>();
		auto pinned = std::vector<MsgId>();
		for (const auto &line : chat.lines) {
			if (line.pinned) {
				pinned.push_back(MsgId(id));
			}
			older.prepend(Message(id++, self, chat.id, line));
		}
		const auto history = data.history(peerFromUser(UserId(chat.id)));
		history->addOlderSlice(older);
		history->addNewerSlice(QVector<MTPMessage>());
		history->addOlderSlice(QVector<MTPMessage>());
		if (!pinned.empty()) {
			const auto count = int(pinned.size());
			session->storage().add(Storage::SharedMediaAddSlice(
				history->peer->id,
				MsgId(0), // topicRootId
				PeerId(0), // monoforumPeerId
				Storage::SharedMediaType::Pinned,
				std::move(pinned),
				{ 0, ServerMaxMsgId },
				count));
			history->setHasPinnedMessages(true);
		}
		for (auto i = 0; i != int(chat.lines.size()); ++i) {
			const auto item = data.message(
				history->peer,
				MsgId(id - int(chat.lines.size()) + i));
			if (item && !chat.lines[i].song.isEmpty()) {
				songs.push_back(item);
			}
		}
		const auto last = id - 1;
		dialogs.push_back(MTP_dialog(
			MTP_flags(0),
			MTP_peerUser(MTP_long(chat.id)),
			MTP_int(last),
			MTP_int(last - chat.unread),
			MTP_int(last),
			MTP_int(chat.unread),
			MTP_int(0), // unread_mentions_count
			MTP_int(0), // unread_reactions_count
			MTP_int(0), // unread_poll_votes_count
			MTP_peerNotifySettings(
				MTP_flags(0),
				MTPBool(),
				MTPBool(),
				MTPint(),
				MTPNotificationSound(),
				MTPNotificationSound(),
				MTPNotificationSound(),
				MTPBool(),
				MTPBool(),
				MTPNotificationSound(),
				MTPNotificationSound(),
				MTPNotificationSound()),
			MTPint(), // pts
			MTPDraftMessage(),
			MTPint(), // folder_id
			MTPint())); // ttl_period
	}
	SandPlayer::SetDemo(std::move(songs));
	data.applyDialogs(nullptr, QVector<MTPMessage>(), dialogs);
	using Flag = MTPDdialogFilter::Flag;
	data.chatsFilters().setPreloaded({
		MTP_dialogFilterDefault(),
		Filter(2, u"Личные"_q, Flag::f_contacts | Flag::f_non_contacts),
		Filter(3, u"Каналы"_q, Flag::f_broadcasts),
	}, false);
	data.chatsListDone(nullptr);
	data.chatsListChanged((Data::Folder*)nullptr);
}

} // namespace

void StartDemo() {
	if (qEnvironmentVariableIsEmpty("SANDGRAM_DEMO")) {
		return;
	}
	const auto account = &Core::App().domain().active();
	if (account->sessionExists()) {
		return;
	}
	constexpr auto kSelf = uint64(1000);
	account->createSession(User(kSelf, u"woyd"_q, true, true));
	const auto session = &account->session();
	Fill(session, kSelf);
	base::call_delayed(1500, session, [=] {
		const auto window = Core::App().activePrimaryWindow();
		const auto controller = window
			? window->sessionController()
			: nullptr;
		if (controller) {
			// The other themes for pictures: day-blue, night, night-green.
			const auto theme = qEnvironmentVariable("SANDGRAM_DEMO");
			if (theme.size() > 1) {
				const auto path = u":/gui/%1.tdesktop-theme"_q.arg(theme);
				Core::App().settings().setSystemDarkModeEnabled(false);
				if (theme.startsWith(u"night"_q)) {
					Window::Theme::ToggleNightMode(path);
				} else {
					Window::Theme::ApplyDefaultWithPath(path);
				}
				Window::Theme::KeepApplied();
			}
			const auto dress = [&](uint64 id, QColor center, QColor edge) {
				// The colors of real gifts, without their pictures.
				auto gift = std::make_shared<Data::EmojiStatusCollectible>();
				gift->id = id;
				gift->title = u"Example"_q;
				gift->centerColor = center;
				gift->edgeColor = edge;
				gift->patternColor = edge.darker(140);
				gift->textColor = QColor(255, 255, 255);
				controller->session().data().user(UserId(id))->setEmojiStatus(
					EmojiStatusId{ .collectible = gift });
			};
			dress(1002, QColor(0x9d, 0x70, 0xc2), QColor(0x7a, 0x4c, 0x9f));
			dress(1004, QColor(0xe0, 0x67, 0x95), QColor(0xc7, 0x45, 0x7a));
			controller->showPeerHistory(peerFromUser(UserId(1001)));
			if (!qEnvironmentVariableIsEmpty("SANDGRAM_DESK")) {
				SandBadges::ShowPanel(controller);
			}
		}
	});
}

} // namespace Ui::Sand
